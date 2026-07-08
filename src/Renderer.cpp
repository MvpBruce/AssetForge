#include "Renderer.h"

#include <glad/glad.h>

#include "Framebuffer.h"
#include "Mesh.h"

namespace {
const char* kVertexSrc = R"(#version 450 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProj;
out vec3 vNormal;
void main() {
    vNormal = mat3(uModel) * aNormal;
    gl_Position = uProj * uView * uModel * vec4(aPos, 1.0);
}
)";

const char* kFragmentSrc = R"(#version 450 core
in vec3 vNormal;
out vec4 FragColor;
void main() {
    vec3 N = normalize(vNormal);
    vec3 L = normalize(vec3(0.5, 0.8, 0.6));
    float diff = max(dot(N, L), 0.0);
    vec3 base = vec3(0.80, 0.80, 0.82);
    vec3 color = base * (0.25 + 0.9 * diff); // ambient + diffuse
    FragColor = vec4(color, 1.0);
}
)";
} // namespace

bool Renderer::init(std::string* error) {
    return m_shader.build(kVertexSrc, kFragmentSrc, error);
}

void Renderer::begin(Framebuffer& target, const glm::mat4& view,
                     const glm::mat4& proj) {
    target.bind();
    glEnable(GL_DEPTH_TEST);
    glClearColor(0.10f, 0.11f, 0.13f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    m_shader.use();
    m_shader.setMat4("uView", view);
    m_shader.setMat4("uProj", proj);
}

void Renderer::draw(const GpuMesh& mesh, const glm::mat4& model) {
    m_shader.setMat4("uModel", model);
    mesh.draw();
}

void Renderer::end(Framebuffer& target) {
    target.unbind();
}
