#pragma once

#include <cstddef>
#include <string>

// Headless entry points. These share the glTF loader with the editor so the
// same asset rules can run in CI. Return a process exit code (0 = ok).
namespace cli {
// Validate a scene .json or a .gltf/.glb: parse, check normals/naming, and
// enforce a triangle budget. Non-zero exit code if any error is found.
int validate(const std::string& path, std::size_t maxTriangles);

// Convert a scene .json or .gltf/.glb into a Wavefront .obj (scene node
// transforms are baked in).
int exportScene(const std::string& input, const std::string& output);
}
