#include "App.h"

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <nlohmann/json.hpp>

// glad must be included before GLFW; GLFW_INCLUDE_NONE stops GLFW pulling in an
// OpenGL header of its own.
#include <glad/glad.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <imgui.h>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>
#include <ImGuizmo.h>

#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "Camera.h"
#include "Command.h"
#include "Framebuffer.h"
#include "GltfLoader.h"
#include "Mesh.h"
#include "Renderer.h"
#include "Scene.h"

namespace {

// A GPU mesh plus the bounds used to frame the camera on load. `source` is the
// file it came from ("" = the procedural cube) so scenes can be re-loaded.
struct MeshAsset {
    std::unique_ptr<GpuMesh> gpu;
    glm::vec3 center{0.0f};
    float radius = 1.0f;
    std::string source;
};

// Shared state reachable from GLFW callbacks via the window user pointer.
struct AppState {
    std::string pendingLoad; // a path dropped on the window, consumed next frame
    std::string status = "Drag a .gltf / .glb file onto the window";
};

void GlfwErrorCallback(int error, const char* description) {
    std::fprintf(stderr, "GLFW error %d: %s\n", error, description);
}

void DropCallback(GLFWwindow* window, int count, const char** paths) {
    auto* state = static_cast<AppState*>(glfwGetWindowUserPointer(window));
    if (state && count > 0)
        state->pendingLoad = paths[0];
}

CpuMesh makeCube() {
    const glm::vec3 n[6] = {{1, 0, 0},  {-1, 0, 0}, {0, 1, 0},
                            {0, -1, 0}, {0, 0, 1},  {0, 0, -1}};
    const glm::vec3 faces[6][4] = {
        {{0.5f, -0.5f, -0.5f}, {0.5f, 0.5f, -0.5f}, {0.5f, 0.5f, 0.5f}, {0.5f, -0.5f, 0.5f}},
        {{-0.5f, -0.5f, 0.5f}, {-0.5f, 0.5f, 0.5f}, {-0.5f, 0.5f, -0.5f}, {-0.5f, -0.5f, -0.5f}},
        {{-0.5f, 0.5f, -0.5f}, {-0.5f, 0.5f, 0.5f}, {0.5f, 0.5f, 0.5f}, {0.5f, 0.5f, -0.5f}},
        {{-0.5f, -0.5f, 0.5f}, {-0.5f, -0.5f, -0.5f}, {0.5f, -0.5f, -0.5f}, {0.5f, -0.5f, 0.5f}},
        {{-0.5f, -0.5f, 0.5f}, {0.5f, -0.5f, 0.5f}, {0.5f, 0.5f, 0.5f}, {-0.5f, 0.5f, 0.5f}},
        {{0.5f, -0.5f, -0.5f}, {-0.5f, -0.5f, -0.5f}, {-0.5f, 0.5f, -0.5f}, {0.5f, 0.5f, -0.5f}},
    };
    CpuMesh mesh;
    for (int f = 0; f < 6; ++f) {
        const uint32_t base = static_cast<uint32_t>(mesh.vertices.size());
        for (int v = 0; v < 4; ++v)
            mesh.vertices.push_back({faces[f][v], n[f]});
        for (uint32_t idx : {0u, 1u, 2u, 0u, 2u, 3u})
            mesh.indices.push_back(base + idx);
    }
    mesh.boundsMin = glm::vec3(-0.5f);
    mesh.boundsMax = glm::vec3(0.5f);
    return mesh;
}

// Uploads a CPU mesh and appends it to the asset list; returns its index.
int addMesh(std::vector<MeshAsset>& meshes, const CpuMesh& cpu) {
    MeshAsset asset;
    asset.gpu = std::make_unique<GpuMesh>();
    asset.gpu->upload(cpu);
    asset.center = cpu.center();
    asset.radius = cpu.radius();
    meshes.push_back(std::move(asset));
    return static_cast<int>(meshes.size()) - 1;
}

void DrawDockSpace(bool& wantClose, bool& doSave, bool& doLoad, bool canUndo,
                   bool canRedo, bool& doUndo, bool& doRedo) {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::SetNextWindowViewport(vp->ID);

    const ImGuiWindowFlags flags =
        ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus |
        ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_MenuBar;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("DockSpaceRoot", nullptr, flags);
    ImGui::PopStyleVar(3);

    ImGui::DockSpace(ImGui::GetID("MainDockSpace"), ImVec2(0.0f, 0.0f));

    if (ImGui::BeginMenuBar()) {
        if (ImGui::BeginMenu("File")) {
            ImGui::MenuItem("Open glTF: drag onto window", nullptr, false, false);
            if (ImGui::MenuItem("Save Scene (scene.json)"))
                doSave = true;
            if (ImGui::MenuItem("Load Scene (scene.json)"))
                doLoad = true;
            ImGui::Separator();
            if (ImGui::MenuItem("Exit"))
                wantClose = true;
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Edit")) {
            if (ImGui::MenuItem("Undo", "Ctrl+Z", false, canUndo))
                doUndo = true;
            if (ImGui::MenuItem("Redo", "Ctrl+Y", false, canRedo))
                doRedo = true;
            ImGui::EndMenu();
        }
        ImGui::EndMenuBar();
    }
    ImGui::End();
}

void DrawHierarchy(Scene& scene) {
    ImGui::Begin("Scene Hierarchy");
    for (int i = 0; i < static_cast<int>(scene.nodes.size()); ++i) {
        const bool selected = (scene.selected == i);
        if (ImGui::Selectable(scene.nodes[i].name.c_str(), selected))
            scene.selected = i;
    }
    ImGui::End();
}

void DrawInspector(Scene& scene, const AppState& state,
                   ImGuizmo::OPERATION& op) {
    ImGui::Begin("Inspector");
    ImGui::TextWrapped("%s", state.status.c_str());
    ImGui::Separator();

    Node* node = scene.selectedNode();
    if (!node) {
        ImGui::TextDisabled("Select a node in the hierarchy.");
        ImGui::End();
        return;
    }

    ImGui::Text("Node: %s", node->name.c_str());
    ImGui::DragFloat3("Position", glm::value_ptr(node->position), 0.01f);
    // Show Euler degrees derived from the quaternion; convert back only on edit.
    glm::vec3 euler = glm::degrees(glm::eulerAngles(node->rotation));
    if (ImGui::DragFloat3("Rotation", glm::value_ptr(euler), 0.5f))
        node->rotation = glm::quat(glm::radians(euler));
    ImGui::DragFloat3("Scale", glm::value_ptr(node->scale), 0.01f, 0.001f, 1000.0f);

    ImGui::Separator();
    ImGui::TextUnformatted("Gizmo (W/E/R):");
    if (ImGui::RadioButton("Move", op == ImGuizmo::TRANSLATE))
        op = ImGuizmo::TRANSLATE;
    ImGui::SameLine();
    if (ImGui::RadioButton("Rotate", op == ImGuizmo::ROTATE))
        op = ImGuizmo::ROTATE;
    ImGui::SameLine();
    if (ImGui::RadioButton("Scale", op == ImGuizmo::SCALE))
        op = ImGuizmo::SCALE;

    ImGui::Separator();
    ImGui::TextUnformatted("Material");
    ImGui::ColorEdit3("Base Color", glm::value_ptr(node->material.baseColor));
    ImGui::SliderFloat("Metallic", &node->material.metallic, 0.0f, 1.0f);
    ImGui::SliderFloat("Roughness", &node->material.roughness, 0.0f, 1.0f);
    ImGui::End();
}

// Offscreen-renders the scene, shows it in the Viewport, and drives the gizmo.
void DrawViewport(Renderer& renderer, Framebuffer& fbo, OrbitCamera& camera,
                  Scene& scene, std::vector<MeshAsset>& meshes,
                  ImGuizmo::OPERATION op) {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("Viewport");

    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const int w = static_cast<int>(avail.x);
    const int h = static_cast<int>(avail.y);
    if (w > 0 && h > 0) {
        fbo.resize(w, h);
        const float aspect = static_cast<float>(w) / static_cast<float>(h);
        const glm::mat4 view = camera.view();
        const glm::mat4 proj = camera.projection(aspect);

        renderer.begin(fbo, view, proj, camera.eye());
        for (const Node& node : scene.nodes) {
            if (node.meshIndex >= 0 &&
                node.meshIndex < static_cast<int>(meshes.size()))
                renderer.draw(*meshes[node.meshIndex].gpu, node.modelMatrix(),
                              node.material);
        }
        renderer.end(fbo);

        // FBO texture is bottom-up, so flip V via uv0/uv1.
        ImGui::Image(static_cast<ImTextureID>(
                         static_cast<intptr_t>(fbo.colorTexture())),
                     avail, ImVec2(0, 1), ImVec2(1, 0));
        const ImVec2 imgMin = ImGui::GetItemRectMin();

        // Gizmo for the selected node, using the same view/proj as the render.
        Node* node = scene.selectedNode();
        if (node) {
            ImGuizmo::SetOrthographic(false);
            ImGuizmo::SetDrawlist();
            ImGuizmo::SetRect(imgMin.x, imgMin.y, avail.x, avail.y);

            glm::mat4 model = node->modelMatrix();
            ImGuizmo::Manipulate(glm::value_ptr(view), glm::value_ptr(proj), op,
                                 ImGuizmo::WORLD, glm::value_ptr(model));
            if (ImGuizmo::IsUsing()) {
                // Decompose the gizmo's matrix directly into T/R(quat)/S — no
                // Euler round-trip, so continuous rotation stays stable.
                const glm::vec3 c0(model[0]);
                const glm::vec3 c1(model[1]);
                const glm::vec3 c2(model[2]);
                const glm::vec3 s(glm::length(c0), glm::length(c1),
                                  glm::length(c2));
                const glm::mat3 rot(c0 / glm::max(s.x, 1e-8f),
                                    c1 / glm::max(s.y, 1e-8f),
                                    c2 / glm::max(s.z, 1e-8f));
                node->position = glm::vec3(model[3]);
                node->rotation = glm::quat_cast(rot);
                node->scale = s;
            }
        }

        // Orbit/zoom only when hovering the image and not interacting with the
        // gizmo.
        if (ImGui::IsItemHovered() && !ImGuizmo::IsOver() &&
            !ImGuizmo::IsUsing()) {
            const ImGuiIO& io = ImGui::GetIO();
            if (ImGui::IsMouseDragging(ImGuiMouseButton_Left))
                camera.orbit(io.MouseDelta.x, -io.MouseDelta.y);
            if (io.MouseWheel != 0.0f)
                camera.zoom(io.MouseWheel);
        }
    }

    ImGui::End();
    ImGui::PopStyleVar();
}

const char* kScenePath = "scene.json";

void saveScene(const Scene& scene, const std::vector<MeshAsset>& meshes,
               AppState& state) {
    nlohmann::json doc;
    doc["nodes"] = nlohmann::json::array();
    for (const Node& n : scene.nodes) {
        const std::string source =
            (n.meshIndex >= 0 && n.meshIndex < static_cast<int>(meshes.size()))
                ? meshes[n.meshIndex].source
                : std::string();
        doc["nodes"].push_back(
            {{"name", n.name},
             {"source", source},
             {"position", {n.position.x, n.position.y, n.position.z}},
             {"rotation",
              {n.rotation.x, n.rotation.y, n.rotation.z, n.rotation.w}},
             {"scale", {n.scale.x, n.scale.y, n.scale.z}},
             {"material",
              {{"color",
                {n.material.baseColor.r, n.material.baseColor.g,
                 n.material.baseColor.b}},
               {"metallic", n.material.metallic},
               {"roughness", n.material.roughness}}}});
    }

    std::ofstream file(kScenePath);
    if (!file) {
        state.status = std::string("Save failed: cannot write ") + kScenePath;
        return;
    }
    file << doc.dump(2);
    state.status = std::string("Saved ") + kScenePath;
}

// Rebuilds the scene (and the meshes it needs) from scene.json.
void loadScene(Scene& scene, std::vector<MeshAsset>& meshes, OrbitCamera& camera,
               AppState& state) {
    std::ifstream file(kScenePath);
    if (!file) {
        state.status = std::string("Load failed: no ") + kScenePath;
        return;
    }
    nlohmann::json doc;
    try {
        file >> doc;
    } catch (const std::exception& e) {
        state.status = std::string("Load failed: ") + e.what();
        return;
    }

    scene.nodes.clear();
    scene.selected = -1;
    meshes.clear();
    std::unordered_map<std::string, int> pathToMesh; // "" (cube) is a valid key

    for (const auto& jn : doc.value("nodes", nlohmann::json::array())) {
        const std::string source = jn.value("source", std::string());

        int meshIndex = -1;
        auto it = pathToMesh.find(source);
        if (it != pathToMesh.end()) {
            meshIndex = it->second;
        } else if (source.empty()) {
            meshIndex = addMesh(meshes, makeCube());
            meshes[meshIndex].source.clear();
            pathToMesh[source] = meshIndex;
        } else {
            CpuMesh cpu;
            std::string err;
            if (loadGltf(source, cpu, &err)) {
                meshIndex = addMesh(meshes, cpu);
                meshes[meshIndex].source = source;
                pathToMesh[source] = meshIndex;
            }
        }

        Node node;
        node.name = jn.value("name", std::string("node"));
        node.meshIndex = meshIndex;
        const auto& p = jn["position"];
        node.position = glm::vec3(p[0].get<float>(), p[1].get<float>(),
                                  p[2].get<float>());
        const auto& r = jn["rotation"]; // stored x, y, z, w
        node.rotation = glm::quat(r[3].get<float>(), r[0].get<float>(),
                                  r[1].get<float>(), r[2].get<float>());
        const auto& s = jn["scale"];
        node.scale =
            glm::vec3(s[0].get<float>(), s[1].get<float>(), s[2].get<float>());
        if (jn.contains("material")) {
            const auto& m = jn["material"];
            const auto& c = m["color"];
            node.material.baseColor = glm::vec3(
                c[0].get<float>(), c[1].get<float>(), c[2].get<float>());
            node.material.metallic = m.value("metallic", 0.0f);
            node.material.roughness = m.value("roughness", 0.5f);
        }
        scene.nodes.push_back(node);
    }

    if (!scene.nodes.empty()) {
        scene.selected = 0;
        const MeshAsset& first = meshes[scene.nodes[0].meshIndex >= 0
                                            ? scene.nodes[0].meshIndex
                                            : 0];
        camera.frame(first.center, first.radius);
    }
    state.status = std::string("Loaded ") + kScenePath;
}

} // namespace

int App::run() {
    glfwSetErrorCallback(GlfwErrorCallback);
    if (!glfwInit()) {
        std::fprintf(stderr, "Failed to initialize GLFW\n");
        return 1;
    }

    const char* glsl_version = "#version 450";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);

    GLFWwindow* window =
        glfwCreateWindow(1280, 720, "AssetForge", nullptr, nullptr);
    if (!window) {
        std::fprintf(stderr, "Failed to create window\n");
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress))) {
        std::fprintf(stderr, "Failed to load OpenGL functions\n");
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    AppState state;
    glfwSetWindowUserPointer(window, &state);
    glfwSetDropCallback(window, DropCallback);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui::StyleColorsDark();

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init(glsl_version);

    Renderer renderer;
    std::string error;
    if (!renderer.init(&error))
        std::fprintf(stderr, "Shader error: %s\n", error.c_str());

    std::vector<MeshAsset> meshes;
    Scene scene;

    // Start with a cube node so the editor isn't empty.
    const CpuMesh cube = makeCube();
    const int cubeMesh = addMesh(meshes, cube); // source stays "" (procedural)
    Node cubeNode;
    cubeNode.name = "Cube";
    cubeNode.meshIndex = cubeMesh;
    scene.nodes.push_back(cubeNode);
    scene.selected = 0;

    OrbitCamera camera;
    camera.frame(cube.center(), cube.radius());

    Framebuffer fbo;
    ImGuizmo::OPERATION gizmoOp = ImGuizmo::TRANSLATE;

    UndoStack undo;
    bool editing = false;     // an edit interaction is in progress
    int editNode = -1;        // node being edited
    EditState editBefore;     // its state when the interaction began

    bool wantClose = false;
    while (!glfwWindowShouldClose(window) && !wantClose) {
        glfwPollEvents();

        if (!state.pendingLoad.empty()) {
            const std::string path = state.pendingLoad;
            state.pendingLoad.clear();
            CpuMesh loaded;
            std::string err;
            if (loadGltf(path, loaded, &err)) {
                const int idx = addMesh(meshes, loaded);
                meshes[idx].source = path;
                Node node;
                node.name = path.substr(path.find_last_of("/\\") + 1);
                node.meshIndex = idx;
                node.material = loaded.material;
                scene.nodes.push_back(node);
                const int nodeIndex = static_cast<int>(scene.nodes.size()) - 1;
                scene.selected = nodeIndex;
                undo.push(std::make_unique<AddNodeCommand>(nodeIndex, node));
                camera.frame(loaded.center(), loaded.radius());
                state.status = "Loaded " + path;
            } else {
                state.status = "Error: " + err;
                std::fprintf(stderr, "%s\n", err.c_str());
            }
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        ImGuizmo::BeginFrame();

        // Hotkeys (ignored while typing in a field).
        if (!io.WantTextInput) {
            if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z, false)) {
                if (io.KeyShift)
                    undo.redo(scene);
                else
                    undo.undo(scene);
            } else if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y, false)) {
                undo.redo(scene);
            } else if (ImGui::IsKeyPressed(ImGuiKey_W)) {
                gizmoOp = ImGuizmo::TRANSLATE;
            } else if (ImGui::IsKeyPressed(ImGuiKey_E)) {
                gizmoOp = ImGuizmo::ROTATE;
            } else if (ImGui::IsKeyPressed(ImGuiKey_R)) {
                gizmoOp = ImGuizmo::SCALE;
            }
        }

        bool doSave = false;
        bool doLoad = false;
        bool doUndo = false;
        bool doRedo = false;
        DrawDockSpace(wantClose, doSave, doLoad, undo.canUndo(), undo.canRedo(),
                      doUndo, doRedo);
        DrawViewport(renderer, fbo, camera, scene, meshes, gizmoOp);
        DrawHierarchy(scene);
        DrawInspector(scene, state, gizmoOp);

        // Merge a whole drag/edit interaction into one undo entry: snapshot the
        // selected node when interaction starts, push a command when it ends.
        const bool interacting = ImGui::IsAnyItemActive() || ImGuizmo::IsUsing();
        if (interacting && !editing) {
            if (Node* n = scene.selectedNode()) {
                editing = true;
                editNode = scene.selected;
                editBefore = EditState::capture(*n);
            }
        } else if (!interacting && editing) {
            editing = false;
            if (editNode >= 0 && editNode < static_cast<int>(scene.nodes.size())) {
                const EditState after = EditState::capture(scene.nodes[editNode]);
                if (after != editBefore)
                    undo.push(std::make_unique<EditCommand>(editNode, editBefore,
                                                            after));
            }
        }

        if (doUndo)
            undo.undo(scene);
        if (doRedo)
            undo.redo(scene);
        if (doSave)
            saveScene(scene, meshes, state);
        if (doLoad) {
            loadScene(scene, meshes, camera, state);
            undo.clear(); // history doesn't survive a full scene reload
        }

        ImGui::Render();
        int display_w, display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glDisable(GL_DEPTH_TEST);
        glClearColor(0.12f, 0.12f, 0.13f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
