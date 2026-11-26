// ribosome-check: type-check Luau files against Ribosome's definitions (types/ribosome.d.luau), in strict mode,
// with the same checker editors use (Luau's own). A file named mod.luau is also read as a manifest, with the
// exact checks the game makes when it loads the mod (src/core/manifest.cpp).
// Usage: ribosome-check <ribosome.d.luau> <file.luau>...   Exit code 0 when every file is clean.
#include "Luau/BuiltinDefinitions.h"
#include "Luau/ConfigResolver.h"
#include "Luau/Error.h"
#include "Luau/Frontend.h"
#include "manifest.h"

#include <cstdio>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>

namespace {

const char* kRibosomeVersion = "0.1.0";  // keep in step with src/core/core.h

std::optional<std::string> ReadFile(const std::string& path)
{
    std::ifstream f(path, std::ios::binary);
    if (!f)
        return std::nullopt;
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

struct FileResolver : Luau::FileResolver {
    std::optional<Luau::SourceCode> readSource(const Luau::ModuleName& name) override
    {
        std::optional<std::string> src = ReadFile(name);
        if (!src)
            return std::nullopt;
        return Luau::SourceCode{*src, Luau::SourceCode::Module};
    }
};

}  // namespace

int main(int argc, char** argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: %s <ribosome.d.luau> <file.luau>...\n", argv[0]);
        return 2;
    }
    std::optional<std::string> defs = ReadFile(argv[1]);
    if (!defs) {
        fprintf(stderr, "can't read %s\n", argv[1]);
        return 2;
    }
    FileResolver files;
    Luau::NullConfigResolver config;
    config.defaultConfig.mode = Luau::Mode::Strict;
    Luau::FrontendOptions options;
    options.runLintChecks = true;
    Luau::Frontend frontend(Luau::SolverMode::New, &files, &config, options);
    Luau::registerBuiltinGlobals(frontend, frontend.globals);
    Luau::LoadDefinitionFileResult loaded =
        frontend.loadDefinitionFile(frontend.globals, frontend.globals.globalScope, *defs, "@ribosome", false, false);
    if (!loaded.success) {
        fprintf(stderr, "%s has errors:\n", argv[1]);
        for (const Luau::ParseError& e : loaded.parseResult.errors)
            fprintf(stderr, "  %s:%d: %s\n", argv[1], e.getLocation().begin.line + 1, e.getMessage().c_str());
        if (loaded.module)
            for (const Luau::TypeError& e : loaded.module->errors)
                fprintf(stderr, "  %s:%d: %s\n", argv[1], e.location.begin.line + 1, Luau::toString(e).c_str());
        return 2;
    }
    Luau::freeze(frontend.globals.globalTypes);

    int problems = 0;
    for (int i = 2; i < argc; ++i) {
        std::string path = argv[i];
        if (path.size() >= 8 && path.compare(path.size() - 8, 8, "mod.luau") == 0) {
            // a manifest: the game's own checks, which cover everything the type checker reports for it
            ribosome::Manifest m;
            std::vector<std::string> errors;
            ribosome::ReadManifest(path, ReadFile(path).value_or(""), kRibosomeVersion, m, errors);
            for (const std::string& e : errors)
                printf("%s\n", e.c_str());
            problems += (int)errors.size();
            continue;
        }
        Luau::CheckResult r = frontend.check(argv[i]);
        for (const Luau::TypeError& e : r.errors) {
            printf("%s:%d: %s\n", argv[i], e.location.begin.line + 1, Luau::toString(e).c_str());
            ++problems;
        }
        for (const Luau::LintWarning& w : r.lintResult.errors) {
            printf("%s:%d: %s\n", argv[i], w.location.begin.line + 1, w.text.c_str());
            ++problems;
        }
        for (const Luau::LintWarning& w : r.lintResult.warnings)
            printf("%s:%d: warning: %s\n", argv[i], w.location.begin.line + 1, w.text.c_str());
    }
    if (!problems)
        printf("no problems\n");
    return problems ? 1 : 0;
}
