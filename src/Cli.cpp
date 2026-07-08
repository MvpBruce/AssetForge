#include "Cli.h"

#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <cgltf.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <nlohmann/json.hpp>

#include "GltfLoader.h"
#include "Mesh.h"

namespace fs = std::filesystem;

namespace {

std::string extLower(const std::string& path) {
    std::string ext = fs::path(path).extension().string();
    for (char& c : ext)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return ext;
}

// One placed mesh: a source ("" = procedural cube) and its world transform.
struct SceneEntry {
    std::string name;
    std::string source;
    glm::mat4 transform{1.0f};
};

bool readScene(const std::string& path, std::vector<SceneEntry>& out,
               std::string* error) {
    std::ifstream file(path);
    if (!file) {
        if (error)
            *error = "cannot open " + path;
        return false;
    }
    nlohmann::json doc;
    try {
        file >> doc;
    } catch (const std::exception& e) {
        if (error)
            *error = e.what();
        return false;
    }

    for (const auto& jn : doc.value("nodes", nlohmann::json::array())) {
        SceneEntry e;
        e.name = jn.value("name", std::string("node"));
        e.source = jn.value("source", std::string());
        const auto& p = jn["position"];
        const auto& r = jn["rotation"]; // x, y, z, w
        const auto& s = jn["scale"];
        const glm::vec3 pos(p[0].get<float>(), p[1].get<float>(),
                            p[2].get<float>());
        const glm::quat rot(r[3].get<float>(), r[0].get<float>(),
                            r[1].get<float>(), r[2].get<float>());
        const glm::vec3 scl(s[0].get<float>(), s[1].get<float>(),
                            s[2].get<float>());
        glm::mat4 m = glm::translate(glm::mat4(1.0f), pos);
        m *= glm::mat4_cast(rot);
        m = glm::scale(m, scl);
        e.transform = m;
        out.push_back(e);
    }
    return true;
}

// Validates a single glTF/glb; prints findings and returns the error count.
int validateGltf(const std::string& path, std::size_t maxTriangles) {
    cgltf_options options{};
    cgltf_data* data = nullptr;
    if (cgltf_parse_file(&options, path.c_str(), &data) !=
        cgltf_result_success) {
        std::printf("  ERROR: failed to parse glTF\n");
        return 1;
    }

    int errors = 0;
    int warnings = 0;

    if (cgltf_validate(data) != cgltf_result_success) {
        std::printf("  ERROR: glTF failed structural validation\n");
        ++errors;
    }

    std::size_t totalTriangles = 0;
    for (cgltf_size m = 0; m < data->meshes_count; ++m) {
        const cgltf_mesh& mesh = data->meshes[m];
        if (!mesh.name || mesh.name[0] == '\0') {
            std::printf("  WARN: mesh %zu has no name (naming convention)\n", m);
            ++warnings;
        }
        for (cgltf_size p = 0; p < mesh.primitives_count; ++p) {
            const cgltf_primitive& prim = mesh.primitives[p];
            if (prim.type != cgltf_primitive_type_triangles) {
                std::printf("  WARN: mesh %zu primitive %zu is not triangles\n",
                            m, p);
                ++warnings;
                continue;
            }
            bool hasNormal = false;
            cgltf_size vertexCount = 0;
            for (cgltf_size a = 0; a < prim.attributes_count; ++a) {
                if (prim.attributes[a].type == cgltf_attribute_type_normal)
                    hasNormal = true;
                if (prim.attributes[a].type == cgltf_attribute_type_position)
                    vertexCount = prim.attributes[a].data->count;
            }
            if (!hasNormal) {
                std::printf("  WARN: mesh %zu primitive %zu has no normals\n", m,
                            p);
                ++warnings;
            }
            const cgltf_size indexCount =
                prim.indices ? prim.indices->count : vertexCount;
            totalTriangles += indexCount / 3;
        }
    }

    // External textures that are referenced but not present on disk.
    const fs::path baseDir = fs::path(path).parent_path();
    for (cgltf_size i = 0; i < data->images_count; ++i) {
        const cgltf_image& img = data->images[i];
        if (!img.uri || std::strncmp(img.uri, "data:", 5) == 0)
            continue; // embedded or data URI
        const fs::path texPath = baseDir / img.uri;
        if (!fs::exists(texPath)) {
            std::printf("  ERROR: missing texture '%s'\n", img.uri);
            ++errors;
        }
    }

    std::printf("  triangles: %zu (budget %zu)\n", totalTriangles,
                maxTriangles);
    if (totalTriangles > maxTriangles) {
        std::printf("  ERROR: triangle budget exceeded\n");
        ++errors;
    }

    cgltf_free(data);
    std::printf("  %d error(s), %d warning(s)\n", errors, warnings);
    return errors;
}

// Appends one CpuMesh (already in world space) to an open OBJ stream.
void writeObjMesh(std::ofstream& out, const CpuMesh& mesh,
                  const glm::mat4& transform, std::size_t& vertexOffset) {
    const glm::mat3 normalMat = glm::transpose(glm::inverse(glm::mat3(transform)));
    for (const Vertex& v : mesh.vertices) {
        const glm::vec3 p = glm::vec3(transform * glm::vec4(v.position, 1.0f));
        out << "v " << p.x << ' ' << p.y << ' ' << p.z << '\n';
    }
    for (const Vertex& v : mesh.vertices) {
        const glm::vec3 n = glm::normalize(normalMat * v.normal);
        out << "vn " << n.x << ' ' << n.y << ' ' << n.z << '\n';
    }
    for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        const std::size_t a = vertexOffset + mesh.indices[i] + 1;
        const std::size_t b = vertexOffset + mesh.indices[i + 1] + 1;
        const std::size_t c = vertexOffset + mesh.indices[i + 2] + 1;
        out << "f " << a << "//" << a << ' ' << b << "//" << b << ' ' << c
            << "//" << c << '\n';
    }
    vertexOffset += mesh.vertices.size();
}

} // namespace

int cli::validate(const std::string& path, std::size_t maxTriangles) {
    std::printf("[validate] %s\n", path.c_str());

    if (extLower(path) == ".json") {
        std::vector<SceneEntry> scene;
        std::string err;
        if (!readScene(path, scene, &err)) {
            std::printf("  ERROR: %s\n", err.c_str());
            return 1;
        }
        int errors = 0;
        for (const SceneEntry& e : scene) {
            if (e.source.empty())
                continue; // procedural cube
            if (!fs::exists(e.source)) {
                std::printf("  ERROR: node '%s' references missing '%s'\n",
                            e.name.c_str(), e.source.c_str());
                ++errors;
                continue;
            }
            std::printf("- node '%s' -> %s\n", e.name.c_str(),
                        e.source.c_str());
            errors += validateGltf(e.source, maxTriangles);
        }
        std::printf("[validate] %s: %d error(s)\n", path.c_str(), errors);
        return errors == 0 ? 0 : 1;
    }

    const int errors = validateGltf(path, maxTriangles);
    return errors == 0 ? 0 : 1;
}

int cli::exportScene(const std::string& input, const std::string& output) {
    std::printf("[export] %s -> %s\n", input.c_str(), output.c_str());

    std::vector<SceneEntry> entries;
    if (extLower(input) == ".json") {
        std::string err;
        if (!readScene(input, entries, &err)) {
            std::printf("  ERROR: %s\n", err.c_str());
            return 1;
        }
    } else {
        entries.push_back({"root", input, glm::mat4(1.0f)});
    }

    std::ofstream out(output);
    if (!out) {
        std::printf("  ERROR: cannot write %s\n", output.c_str());
        return 1;
    }
    out << "# Exported by AssetForge\n";

    std::size_t vertexOffset = 0;
    int written = 0;
    for (const SceneEntry& e : entries) {
        if (e.source.empty())
            continue; // skip the procedural cube
        CpuMesh mesh;
        std::string err;
        if (!loadGltf(e.source, mesh, &err)) {
            std::printf("  WARN: skipping '%s': %s\n", e.source.c_str(),
                        err.c_str());
            continue;
        }
        out << "o " << e.name << '\n';
        writeObjMesh(out, mesh, e.transform, vertexOffset);
        ++written;
    }

    std::printf("  wrote %d mesh(es), %zu vertices to %s\n", written,
                vertexOffset, output.c_str());
    return written > 0 ? 0 : 1;
}
