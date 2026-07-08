#pragma once

#include <string>

// Headless entry points. These share logic with the editor so the same asset
// rules can run in CI (see README). W1 ships stubs; W5 fills them in.
namespace cli {
// Validate a scene .json or glTF asset. Returns a process exit code
// (0 = ok, non-zero = validation failed) so it is CI-friendly.
int validate(const std::string& path);

// Convert/export a scene file to another format/output.
int exportScene(const std::string& input, const std::string& output);
}
