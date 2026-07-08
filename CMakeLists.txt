cmake_minimum_required(VERSION 3.24)
project(AssetForge LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
  add_compile_options(/W3 /permissive- /Zc:__cplusplus)
endif()

include(FetchContent)

# --- GLFW (window + input) ---
FetchContent_Declare(glfw
  GIT_REPOSITORY https://github.com/glfw/glfw.git
  GIT_TAG 3.4)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(glfw)

# --- glm (math) ---
FetchContent_Declare(glm
  GIT_REPOSITORY https://github.com/g-truc/glm.git
  GIT_TAG 1.0.1)
FetchContent_MakeAvailable(glm)

# --- nlohmann/json (scene serialization) ---
FetchContent_Declare(json
  GIT_REPOSITORY https://github.com/nlohmann/json.git
  GIT_TAG v3.11.3)
FetchContent_MakeAvailable(json)

# --- CLI11 (headless command-line mode) ---
FetchContent_Declare(cli11
  GIT_REPOSITORY https://github.com/CLIUtils/CLI11.git
  GIT_TAG v2.4.2)
FetchContent_MakeAvailable(cli11)

# --- cgltf (glTF loader, header-only) ---
FetchContent_Declare(cgltf
  GIT_REPOSITORY https://github.com/jkuhlmann/cgltf.git
  GIT_TAG v1.14)
FetchContent_MakeAvailable(cgltf)

# --- Dear ImGui (docking branch) + backends: built as our own target ---
FetchContent_Declare(imgui
  GIT_REPOSITORY https://github.com/ocornut/imgui.git
  GIT_TAG docking)
FetchContent_MakeAvailable(imgui)

add_library(imgui STATIC
  ${imgui_SOURCE_DIR}/imgui.cpp
  ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/imgui_demo.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp)
target_include_directories(imgui PUBLIC
  ${imgui_SOURCE_DIR}
  ${imgui_SOURCE_DIR}/backends)
target_link_libraries(imgui PUBLIC glfw)

# --- glad (OpenGL 4.5 core loader, generated at configure time) ---
FetchContent_Declare(glad
  GIT_REPOSITORY https://github.com/Dav1dde/glad.git
  GIT_TAG v0.1.36)
set(GLAD_API "gl=4.5" CACHE STRING "" FORCE)
set(GLAD_PROFILE "core" CACHE STRING "" FORCE)
FetchContent_MakeAvailable(glad)

# --- ImGuizmo (in-viewport transform gizmo). Source-only: SOURCE_SUBDIR points
#     at a nonexistent dir so MakeAvailable won't add_subdirectory its CMake. ---
FetchContent_Declare(imguizmo
  GIT_REPOSITORY https://github.com/CedricGuillemet/ImGuizmo.git
  GIT_TAG master
  SOURCE_SUBDIR do-not-configure)
FetchContent_MakeAvailable(imguizmo)

# --- The tool itself: one executable, two entry points (GUI + headless CLI) ---
add_executable(AssetForge
  src/main.cpp
  src/App.cpp
  src/Cli.cpp
  src/Shader.cpp
  src/Mesh.cpp
  src/Framebuffer.cpp
  src/GltfLoader.cpp
  src/Renderer.cpp
  src/cgltf_impl.cpp
  ${imguizmo_SOURCE_DIR}/src/ImGuizmo.cpp)

target_include_directories(AssetForge PRIVATE
  ${cgltf_SOURCE_DIR}
  ${imguizmo_SOURCE_DIR}/src)
target_link_libraries(AssetForge PRIVATE
  imgui
  glad
  glfw
  glm::glm
  nlohmann_json::nlohmann_json
  CLI11::CLI11
  opengl32)
