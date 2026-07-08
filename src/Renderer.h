#pragma once

#include <string>

#include <glm/glm.hpp>

#include "Shader.h"

class Framebuffer;
class GpuMesh;

// Draws meshes into a framebuffer with simple diffuse lighting. Usage per frame:
//   begin(fb, view, proj); draw(mesh, model) for each node; end(fb);
class Renderer {
public:
    bool init(std::string* error); // compile shaders; needs a live GL context

    void begin(Framebuffer& target, const glm::mat4& view, const glm::mat4& proj);
    void draw(const GpuMesh& mesh, const glm::mat4& model);
    void end(Framebuffer& target);

private:
    Shader m_shader;
};
