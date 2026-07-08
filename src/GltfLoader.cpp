#include "GltfLoader.h"

#include <cgltf.h>

#include <glm/glm.hpp>

#include <limits>

namespace {

// Finds the first triangle primitive that has a POSITION attribute.
const cgltf_primitive* firstTrianglePrimitive(const cgltf_data* data) {
    for (cgltf_size m = 0; m < data->meshes_count; ++m) {
        const cgltf_mesh& mesh = data->meshes[m];
        for (cgltf_size p = 0; p < mesh.primitives_count; ++p) {
            const cgltf_primitive& prim = mesh.primitives[p];
            if (prim.type != cgltf_primitive_type_triangles)
                continue;
            for (cgltf_size a = 0; a < prim.attributes_count; ++a) {
                if (prim.attributes[a].type == cgltf_attribute_type_position)
                    return &prim;
            }
        }
    }
    return nullptr;
}

const cgltf_accessor* findAttribute(const cgltf_primitive* prim,
                                    cgltf_attribute_type type) {
    for (cgltf_size a = 0; a < prim->attributes_count; ++a) {
        if (prim->attributes[a].type == type)
            return prim->attributes[a].data;
    }
    return nullptr;
}

void computeNormals(CpuMesh& mesh) {
    for (Vertex& v : mesh.vertices)
        v.normal = glm::vec3(0.0f);
    for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        const uint32_t i0 = mesh.indices[i];
        const uint32_t i1 = mesh.indices[i + 1];
        const uint32_t i2 = mesh.indices[i + 2];
        const glm::vec3& p0 = mesh.vertices[i0].position;
        const glm::vec3& p1 = mesh.vertices[i1].position;
        const glm::vec3& p2 = mesh.vertices[i2].position;
        const glm::vec3 n = glm::cross(p1 - p0, p2 - p0);
        mesh.vertices[i0].normal += n;
        mesh.vertices[i1].normal += n;
        mesh.vertices[i2].normal += n;
    }
    for (Vertex& v : mesh.vertices) {
        if (glm::dot(v.normal, v.normal) > 0.0f)
            v.normal = glm::normalize(v.normal);
        else
            v.normal = glm::vec3(0.0f, 1.0f, 0.0f);
    }
}

} // namespace

bool loadGltf(const std::string& path, CpuMesh& out, std::string* error) {
    cgltf_options options{};
    cgltf_data* data = nullptr;

    if (cgltf_parse_file(&options, path.c_str(), &data) != cgltf_result_success) {
        if (error)
            *error = "failed to parse " + path;
        return false;
    }
    if (cgltf_load_buffers(&options, data, path.c_str()) !=
        cgltf_result_success) {
        if (error)
            *error = "failed to load buffers for " + path;
        cgltf_free(data);
        return false;
    }

    const cgltf_primitive* prim = firstTrianglePrimitive(data);
    if (!prim) {
        if (error)
            *error = "no triangle mesh found in " + path;
        cgltf_free(data);
        return false;
    }

    const cgltf_accessor* posAcc =
        findAttribute(prim, cgltf_attribute_type_position);
    const cgltf_accessor* nrmAcc =
        findAttribute(prim, cgltf_attribute_type_normal);

    CpuMesh mesh;
    const cgltf_size vertexCount = posAcc->count;
    mesh.vertices.resize(vertexCount);

    glm::vec3 bmin(std::numeric_limits<float>::max());
    glm::vec3 bmax(std::numeric_limits<float>::lowest());
    for (cgltf_size i = 0; i < vertexCount; ++i) {
        float p[3] = {0, 0, 0};
        cgltf_accessor_read_float(posAcc, i, p, 3);
        const glm::vec3 pos(p[0], p[1], p[2]);
        mesh.vertices[i].position = pos;
        bmin = glm::min(bmin, pos);
        bmax = glm::max(bmax, pos);

        if (nrmAcc) {
            float n[3] = {0, 1, 0};
            cgltf_accessor_read_float(nrmAcc, i, n, 3);
            mesh.vertices[i].normal = glm::vec3(n[0], n[1], n[2]);
        }
    }
    mesh.boundsMin = bmin;
    mesh.boundsMax = bmax;

    if (prim->indices) {
        const cgltf_size indexCount = prim->indices->count;
        mesh.indices.resize(indexCount);
        for (cgltf_size i = 0; i < indexCount; ++i)
            mesh.indices[i] =
                static_cast<uint32_t>(cgltf_accessor_read_index(prim->indices, i));
    } else {
        // Non-indexed: synthesize a sequential index buffer.
        mesh.indices.resize(vertexCount);
        for (cgltf_size i = 0; i < vertexCount; ++i)
            mesh.indices[i] = static_cast<uint32_t>(i);
    }

    if (!nrmAcc)
        computeNormals(mesh);

    // Pull the metallic-roughness factors from the material, if any.
    if (prim->material && prim->material->has_pbr_metallic_roughness) {
        const cgltf_pbr_metallic_roughness& pbr =
            prim->material->pbr_metallic_roughness;
        mesh.material.baseColor = glm::vec3(pbr.base_color_factor[0],
                                            pbr.base_color_factor[1],
                                            pbr.base_color_factor[2]);
        mesh.material.metallic = pbr.metallic_factor;
        mesh.material.roughness = pbr.roughness_factor;
    }

    cgltf_free(data);
    out = std::move(mesh);
    return true;
}
