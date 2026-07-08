#pragma once

#include <glm/glm.hpp>

// Minimal metallic-roughness material (no textures yet). Read from glTF on
// import, editable in the Inspector, and serialized with the scene.
struct Material {
    glm::vec3 baseColor{0.80f, 0.80f, 0.82f};
    float metallic = 0.0f;
    float roughness = 0.5f;
};
