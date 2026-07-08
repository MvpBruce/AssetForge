# AssetForge

<!-- Replace <you> with your GitHub username once pushed. -->
[![CI](https://github.com/<you>/AssetForge/actions/workflows/ci.yml/badge.svg)](https://github.com/<you>/AssetForge/actions/workflows/ci.yml)

A glTF **asset-pipeline & scene editor** built in modern C++.

One codebase, two entry points:

- **GUI for artists** — a Dear ImGui docking editor: load glTF models, compose a
  scene, edit transforms with gizmos, save/load scenes.
- **CLI for the pipeline** — the same logic runs headless (`validate`, `export`)
  so it can drop into CI and catch bad assets before they merge.

> Tech: C++20 · OpenGL · Dear ImGui + ImGuizmo · GLFW · glm · cgltf · CMake

<!-- Record with ScreenToGif: drag a glTF in -> orbit -> move with gizmo ->
     run `AssetForge validate scene.json` in a terminal. 5-12s, <5MB, ~800px.
     Uncomment once docs/demo.gif exists:
![AssetForge demo](docs/demo.gif)
-->

## Build (Windows / MSVC)

Requires CMake ≥ 3.24, Visual Studio 2022 (Desktop C++ workload), and git.
All third-party libraries are fetched automatically via CMake `FetchContent`.

```sh
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Debug
./build/Debug/AssetForge.exe
```

## Usage

```sh
# Interactive editor (drag a .gltf/.glb onto the window to load it)
AssetForge

# Headless pipeline commands — same glTF loader, CI-friendly exit codes
AssetForge validate assets/Box.glb                 # rules + triangle budget
AssetForge validate scene.json --max-tris 500000   # fails (exit 1) if over budget
AssetForge export scene.json -o scene.obj          # bake scene to Wavefront .obj
```

## Roadmap

| Milestone | Scope |
|-----------|-------|
| **W1** ✅ | CMake + deps, GLFW + ImGui docking shell, menu + panels, CLI dispatch |
| **W2** ✅ | glad (GL 4.5), offscreen FBO in the Viewport panel, orbit camera, cgltf mesh loading + diffuse shader, drag-drop to load |
| **W3** ✅ | Scene hierarchy tree, Inspector, ImGuizmo transform editing |
| **W4** ✅ | Scene save/load (JSON), metallic-roughness materials + PBR shader |
| **W5** ✅ | Headless `validate` (rules + triangle budget) / `export` (bake to .obj) |
| **W6**    | README GIF, GitHub Actions (CLI validates assets on push), polish |

## Architecture

- `src/main.cpp` — entry point; dispatches to GUI or a headless CLI command.
- `src/App.*`    — the editor window (GLFW + ImGui) and frame loop.
- `src/Cli.*`    — headless commands, shared with the editor logic.
- `src/Renderer.*` — compiles the shader, draws the mesh into a framebuffer.
- `src/Mesh.*` — `CpuMesh` (loader output) and `GpuMesh` (VAO/VBO/EBO).
- `src/GltfLoader.*` — cgltf → `CpuMesh` (positions/normals/indices + bounds).
- `src/Framebuffer.*` — offscreen color+depth target for the Viewport panel.
- `src/Shader.*`, `src/Camera.h` — GLSL program wrapper and orbit camera.
