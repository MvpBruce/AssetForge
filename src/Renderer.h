#pragma once

#include <string>

#include "Camera.h"
#include "Mesh.h"
#include "Shader.h"

class Framebuffer;

// Draws the current mesh into a framebuffer with simple diffuse lighting.
class Renderer {
public:
    bool init(std::string* error); // compile shaders; needs a live GL context
    void setMesh(const CpuMesh& mesh);
    bool hasMesh() const { return m_mesh.valid(); }

    void render(Framebuffer& target, const OrbitCamera& camera);

private:
    Shader m_shader;
    GpuMesh m_mesh;
};
