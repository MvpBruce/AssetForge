#pragma once

#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

// One placeable object: a transform plus a reference to a GPU mesh (by index
// into the app's mesh list). Rotation is stored as Euler degrees for a friendly
// Inspector; it is converted to a matrix on demand.
struct Node {
    std::string name;
    glm::vec3 position{0.0f};
    glm::vec3 rotationEuler{0.0f}; // degrees
    glm::vec3 scale{1.0f};
    int meshIndex = -1;

    glm::mat4 modelMatrix() const {
        glm::mat4 m = glm::translate(glm::mat4(1.0f), position);
        m *= glm::mat4_cast(glm::quat(glm::radians(rotationEuler)));
        m = glm::scale(m, scale);
        return m;
    }
};

struct Scene {
    std::vector<Node> nodes;
    int selected = -1; // index into nodes, or -1

    Node* selectedNode() {
        return (selected >= 0 && selected < static_cast<int>(nodes.size()))
                   ? &nodes[selected]
                   : nullptr;
    }
};
