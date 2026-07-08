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
out vec3 vWorldPos;
void main() {
    vec4 world = uModel * vec4(aPos, 1.0);
    vWorldPos = world.xyz;
    vNormal = mat3(uModel) * aNormal;
    gl_Position = uProj * uView * world;
}
)";

// Compact Cook-Torrance metallic-roughness shading, one directional light.
const char* kFragmentSrc = R"(#version 450 core
in vec3 vNormal;
in vec3 vWorldPos;
out vec4 FragColor;

uniform vec3 uBaseColor;
uniform float uMetallic;
uniform float uRoughness;
uniform vec3 uCamPos;

const float PI = 3.14159265359;

float distributionGGX(vec3 N, vec3 H, float rough) {
    float a = rough * rough;
    float a2 = a * a;
    float NdotH = max(dot(N, H), 0.0);
    float d = NdotH * NdotH * (a2 - 1.0) + 1.0;
    return a2 / (PI * d * d + 1e-5);
}
float geometrySchlick(float NdotV, float rough) {
    float r = rough + 1.0;
    float k = (r * r) / 8.0;
    return NdotV / (NdotV * (1.0 - k) + k);
}
float geometrySmith(vec3 N, vec3 V, vec3 L, float rough) {
    return geometrySchlick(max(dot(N, V), 0.0), rough) *
           geometrySchlick(max(dot(N, L), 0.0), rough);
}
vec3 fresnel(float cosT, vec3 F0) {
    return F0 + (1.0 - F0) * pow(1.0 - cosT, 5.0);
}

void main() {
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uCamPos - vWorldPos);
    vec3 L = normalize(vec3(0.5, 0.8, 0.6));
    vec3 H = normalize(V + L);
    vec3 radiance = vec3(3.0);

    vec3 F0 = mix(vec3(0.04), uBaseColor, uMetallic);
    float NDF = distributionGGX(N, H, uRoughness);
    float G = geometrySmith(N, V, L, uRoughness);
    vec3 F = fresnel(max(dot(H, V), 0.0), F0);

    vec3 spec = (NDF * G * F) /
                (4.0 * max(dot(N, V), 0.0) * max(dot(N, L), 0.0) + 1e-4);
    vec3 kd = (vec3(1.0) - F) * (1.0 - uMetallic);
    float NdotL = max(dot(N, L), 0.0);

    vec3 color = (kd * uBaseColor / PI + spec) * radiance * NdotL;
    color += uBaseColor * 0.08;              // cheap ambient
    color = color / (color + vec3(1.0));     // Reinhard tonemap
    color = pow(color, vec3(1.0 / 2.2));     // gamma
    FragColor = vec4(color, 1.0);
}
)";
} // namespace

bool Renderer::init(std::string* error) {
    return m_shader.build(kVertexSrc, kFragmentSrc, error);
}

void Renderer::begin(Framebuffer& target, const glm::mat4& view,
                     const glm::mat4& proj, const glm::vec3& cameraPos) {
    target.bind();
    glEnable(GL_DEPTH_TEST);
    glClearColor(0.10f, 0.11f, 0.13f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    m_shader.use();
    m_shader.setMat4("uView", view);
    m_shader.setMat4("uProj", proj);
    m_shader.setVec3("uCamPos", cameraPos);
}

void Renderer::draw(const GpuMesh& mesh, const glm::mat4& model,
                    const Material& material) {
    m_shader.setMat4("uModel", model);
    m_shader.setVec3("uBaseColor", material.baseColor);
    m_shader.setFloat("uMetallic", material.metallic);
    m_shader.setFloat("uRoughness", material.roughness);
    mesh.draw();
}

void Renderer::end(Framebuffer& target) {
    target.unbind();
}
