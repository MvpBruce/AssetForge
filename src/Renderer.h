#pragma once

#include <string>

#include <glm/glm.hpp>

#include "Material.h"
#include "Shader.h"

class Framebuffer;
class GpuMesh;

// Draws meshes into a framebuffer with a small metallic-roughness shader.
// Usage per frame:
//   begin(fb, view, proj, camPos); draw(mesh, model, material) per node; end(fb);
class Renderer {
public:
    bool init(std::string* error); // compile shaders; needs a live GL context

    void begin(Framebuffer& target, const glm::mat4& view, const glm::mat4& proj,
               const glm::vec3& cameraPos);
    void draw(const GpuMesh& mesh, const glm::mat4& model,
              const Material& material);
    void end(Framebuffer& target);

private:
    Shader m_shader;
};
