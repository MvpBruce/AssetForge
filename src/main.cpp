// AssetForge - glTF asset pipeline & scene editor.
//
// One codebase, two entry points:
//   - No subcommand      -> launch the GUI editor (App::run).
//   - `validate`/`export`-> run headless so the same logic can run in CI.
//
// This "GUI for artists, CLI for the pipeline" split is the whole point of the
// project: it demonstrates tools + automation in a single tool.

#include <CLI/CLI.hpp>

#include "App.h"
#include "Cli.h"

int main(int argc, char** argv) {
    CLI::App cli{"AssetForge - glTF asset pipeline & scene editor"};
    cli.require_subcommand(0, 1); // 0 = launch GUI, 1 = run a headless command

    std::string validatePath;
    std::size_t maxTriangles = 1000000;
    auto* validateCmd =
        cli.add_subcommand("validate", "Validate a scene/asset file (headless)");
    validateCmd->add_option("path", validatePath, "Scene .json or glTF file")
        ->required();
    validateCmd->add_option("--max-tris", maxTriangles,
                            "Triangle budget (default 1000000)");

    std::string exportIn, exportOut;
    auto* exportCmd =
        cli.add_subcommand("export", "Export / convert a scene file (headless)");
    exportCmd->add_option("input", exportIn, "Input file")->required();
    exportCmd->add_option("-o,--out", exportOut, "Output file")->required();

    CLI11_PARSE(cli, argc, argv);

    if (validateCmd->parsed())
        return cli::validate(validatePath, maxTriangles);
    if (exportCmd->parsed())
        return cli::exportScene(exportIn, exportOut);

    // No subcommand -> interactive editor.
    return App::run();
}
