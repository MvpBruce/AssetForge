#pragma once

#include <algorithm>
#include <memory>
#include <vector>

#include "Scene.h"

// Undo/redo via the command pattern. Each user action becomes a Command with
// undo()/redo(); an UndoStack keeps the done/undone history.

// Snapshot of a node's editable state (transform + material). Edits are merged
// into a single command per interaction by diffing a before/after snapshot.
struct EditState {
    glm::vec3 position{0.0f};
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 scale{1.0f};
    Material material;

    static EditState capture(const Node& n) {
        return {n.position, n.rotation, n.scale, n.material};
    }
    void applyTo(Node& n) const {
        n.position = position;
        n.rotation = rotation;
        n.scale = scale;
        n.material = material;
    }
    bool operator==(const EditState& o) const {
        return position == o.position && rotation == o.rotation &&
               scale == o.scale && material.baseColor == o.material.baseColor &&
               material.metallic == o.material.metallic &&
               material.roughness == o.material.roughness;
    }
    bool operator!=(const EditState& o) const { return !(*this == o); }
};

class Command {
public:
    virtual ~Command() = default;
    virtual void undo(Scene& scene) = 0;
    virtual void redo(Scene& scene) = 0;
};

// A transform/material edit on one node.
class EditCommand : public Command {
public:
    EditCommand(int node, const EditState& before, const EditState& after)
        : m_node(node), m_before(before), m_after(after) {}

    void undo(Scene& s) override { restore(s, m_before); }
    void redo(Scene& s) override { restore(s, m_after); }

private:
    void restore(Scene& s, const EditState& state) {
        if (m_node >= 0 && m_node < static_cast<int>(s.nodes.size())) {
            state.applyTo(s.nodes[m_node]);
            s.selected = m_node;
        }
    }
    int m_node;
    EditState m_before, m_after;
};

// Adding a node (e.g. after dropping a glTF). Undo removes it; redo re-inserts.
class AddNodeCommand : public Command {
public:
    AddNodeCommand(int index, const Node& node) : m_index(index), m_node(node) {}

    void undo(Scene& s) override {
        if (m_index >= 0 && m_index < static_cast<int>(s.nodes.size()))
            s.nodes.erase(s.nodes.begin() + m_index);
        s.selected =
            s.nodes.empty()
                ? -1
                : std::min(m_index, static_cast<int>(s.nodes.size()) - 1);
    }
    void redo(Scene& s) override {
        const int i = std::min(m_index, static_cast<int>(s.nodes.size()));
        s.nodes.insert(s.nodes.begin() + i, m_node);
        s.selected = i;
    }

private:
    int m_index;
    Node m_node;
};

class UndoStack {
public:
    // The change is already applied live; push() only records how to reverse it.
    void push(std::unique_ptr<Command> command) {
        m_done.push_back(std::move(command));
        m_undone.clear(); // a new action invalidates the redo history
    }
    bool canUndo() const { return !m_done.empty(); }
    bool canRedo() const { return !m_undone.empty(); }

    void undo(Scene& scene) {
        if (m_done.empty())
            return;
        std::unique_ptr<Command> c = std::move(m_done.back());
        m_done.pop_back();
        c->undo(scene);
        m_undone.push_back(std::move(c));
    }
    void redo(Scene& scene) {
        if (m_undone.empty())
            return;
        std::unique_ptr<Command> c = std::move(m_undone.back());
        m_undone.pop_back();
        c->redo(scene);
        m_done.push_back(std::move(c));
    }
    void clear() {
        m_done.clear();
        m_undone.clear();
    }

private:
    std::vector<std::unique_ptr<Command>> m_done;
    std::vector<std::unique_ptr<Command>> m_undone;
};
