#include "App.h"

#include <cstdint>
#include <cstdio>
#include <string>

// glad must be included before GLFW; GLFW_INCLUDE_NONE stops GLFW pulling in an
// OpenGL header of its own.
#include <glad/glad.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <imgui.h>
#include <backends/imgui_impl_glfw.h>
#include <backends/imgui_impl_opengl3.h>

#include "Camera.h"
#include "Framebuffer.h"
#include "GltfLoader.h"
#include "Mesh.h"
#include "Renderer.h"

namespace {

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

// A unit cube (24 verts, per-face normals) shown until a model is loaded.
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

// Full-window dockspace + main menu bar. Every panel below docks into this.
void DrawDockSpace(bool& wantClose) {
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
            ImGui::MenuItem("Save Scene", nullptr, false, false); // TODO W4
            ImGui::Separator();
            if (ImGui::MenuItem("Exit"))
                wantClose = true;
            ImGui::EndMenu();
        }
        ImGui::EndMenuBar();
    }
    ImGui::End();
}

// Side panels. Real content arrives in later milestones (see README roadmap).
void DrawSidePanels(const AppState& state, const CpuMesh& current) {
    ImGui::Begin("Scene Hierarchy");
    ImGui::TextUnformatted(current.empty() ? "(cube)" : "(loaded mesh)");
    ImGui::TextDisabled("W3: hierarchy tree + selection");
    ImGui::End();

    ImGui::Begin("Inspector");
    ImGui::TextWrapped("%s", state.status.c_str());
    ImGui::Separator();
    ImGui::Text("Vertices: %zu", current.vertices.size());
    ImGui::Text("Triangles: %zu", current.indices.size() / 3);
    ImGui::TextDisabled("W3: transform + material of the selected node");
    ImGui::End();
}

// Renders the scene into an offscreen target and shows it in the Viewport panel,
// with mouse orbit/zoom while hovered.
void DrawViewport(Renderer& renderer, Framebuffer& fbo, OrbitCamera& camera) {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("Viewport");

    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const int w = static_cast<int>(avail.x);
    const int h = static_cast<int>(avail.y);
    if (w > 0 && h > 0) {
        fbo.resize(w, h);
        renderer.render(fbo, camera);

        // FBO texture is bottom-up, so flip V via uv0/uv1.
        ImGui::Image(static_cast<ImTextureID>(static_cast<intptr_t>(
                         fbo.colorTexture())),
                     avail, ImVec2(0, 1), ImVec2(1, 0));

        if (ImGui::IsItemHovered()) {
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

} // namespace

int App::run() {
    glfwSetErrorCallback(GlfwErrorCallback);
    if (!glfwInit()) {
        std::fprintf(stderr, "Failed to initialize GLFW\n");
        return 1;
    }

    // OpenGL 4.5 core, matching GLSL 450 shaders (glad loads 4.5).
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
    glfwSwapInterval(1); // vsync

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

    CpuMesh current = makeCube();
    renderer.setMesh(current);

    OrbitCamera camera;
    camera.frame(current.center(), current.radius());

    Framebuffer fbo;

    bool wantClose = false;
    while (!glfwWindowShouldClose(window) && !wantClose) {
        glfwPollEvents();

        // Consume a dropped file, if any.
        if (!state.pendingLoad.empty()) {
            const std::string path = state.pendingLoad;
            state.pendingLoad.clear();
            CpuMesh loaded;
            std::string err;
            if (loadGltf(path, loaded, &err)) {
                current = std::move(loaded);
                renderer.setMesh(current);
                camera.frame(current.center(), current.radius());
                state.status = "Loaded " + path;
            } else {
                state.status = "Error: " + err;
                std::fprintf(stderr, "%s\n", err.c_str());
            }
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        DrawDockSpace(wantClose);
        DrawViewport(renderer, fbo, camera);
        DrawSidePanels(state, current);

        ImGui::Render();
        int display_w, display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glDisable(GL_DEPTH_TEST); // ImGui draws 2D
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
