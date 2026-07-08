#pragma once

#include <string>

#include "Mesh.h"

// Loads the first mesh primitive from a .gltf/.glb file into a CpuMesh
// (positions + normals + indices, with computed bounds). Returns false and
// fills *error on failure. Node transforms and materials are ignored for now.
bool loadGltf(const std::string& path, CpuMesh& out, std::string* error);
