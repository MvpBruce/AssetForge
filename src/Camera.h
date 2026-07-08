#pragma once

#include <algorithm>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

// A simple orbit ("turntable") camera: it looks at `target` from `distance`,
// rotated by yaw/pitch. Driven by mouse drag (orbit) and wheel (zoom).
struct OrbitCamera {
    glm::vec3 target{0.0f};
    float distance = 3.0f;
    float yaw = 0.6f;   // radians, around world up
    float pitch = 0.4f; // radians, clamped to avoid gimbal flip

    void orbit(float dx, float dy) {
        yaw += dx * 0.01f;
        pitch += dy * 0.01f;
        const float limit = 1.55f; // ~89 degrees
        pitch = std::clamp(pitch, -limit, limit);
    }

    void zoom(float dy) {
        distance *= (1.0f - dy * 0.1f);
        distance = std::clamp(distance, 0.05f, 1000.0f);
    }

    // Frame the given bounds so the whole model is visible.
    void frame(const glm::vec3& center, float radius) {
        target = center;
        distance = std::max(radius * 2.5f, 0.1f);
    }

    glm::vec3 eye() const {
        const float cp = std::cos(pitch);
        return target + distance * glm::vec3(cp * std::sin(yaw), std::sin(pitch),
                                             cp * std::cos(yaw));
    }

    glm::mat4 view() const {
        return glm::lookAt(eye(), target, glm::vec3(0.0f, 1.0f, 0.0f));
    }

    glm::mat4 projection(float aspect) const {
        return glm::perspective(glm::radians(45.0f), aspect,
                                std::max(distance * 0.01f, 0.001f),
                                distance * 10.0f + 100.0f);
    }
};
