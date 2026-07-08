#pragma once

#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

#include "Material.h"

struct Vertex {
    glm::vec3 position;
    glm::vec3 normal;
};

// A mesh on the CPU, as produced by the glTF loader.
struct CpuMesh {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    Material material;
    glm::vec3 boundsMin{0.0f};
    glm::vec3 boundsMax{0.0f};

    bool empty() const { return indices.empty(); }
    glm::vec3 center() const { return 0.5f * (boundsMin + boundsMax); }
    float radius() const { return 0.5f * glm::length(boundsMax - boundsMin); }
};

// The same mesh uploaded to the GPU (VAO/VBO/EBO). Owns its GL objects.
class GpuMesh {
public:
    GpuMesh() = default;
    ~GpuMesh();
    GpuMesh(const GpuMesh&) = delete;
    GpuMesh& operator=(const GpuMesh&) = delete;

    void upload(const CpuMesh& mesh);
    void draw() const;
    void destroy();
    bool valid() const { return m_indexCount > 0; }

private:
    unsigned int m_vao = 0;
    unsigned int m_vbo = 0;
    unsigned int m_ebo = 0;
    int m_indexCount = 0;
};
