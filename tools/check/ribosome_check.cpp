// ribosome-check: type-check Luau files against Ribosome's definitions (types/ribosome.d.luau), in strict mode,
// with the same checker editors use (Luau's own). A file named mod.luau is also read as a manifest, with the
// exact checks the game makes when it loads the mod (src/core/manifest.cpp). A file named settings.luau gets the
// type checks and the game's settings checks, against the manifests given in the same run.
// Usage: ribosome-check <ribosome.d.luau> <file.luau>...   Exit code 0 when every file is clean.
// ribosome-check --write-settings <mod.luau>... prints the settings.luau the game would write for those mods.
// ribosome-check --order <mod.luau>... prints the order the game would load those mods in, and why any wouldn't load.
#include "Luau/BuiltinDefinitions.h"
#include "Luau/ConfigResolver.h"
#include "Luau/Error.h"
#include "Luau/Frontend.h"
#include "manifest.h"

#include <cstdio>
#include <cstring>
#include <map>
#include <vector>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>

namespace {

const char* kRibosomeVersion = "0.1.3";  // keep in step with src/core/core.h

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

bool EndsWith(const std::string& s, const char* tail)
{
    size_t n = strlen(tail);
    return s.size() >= n && s.compare(s.size() - n, n, tail) == 0;
}

int main(int argc, char** argv)
{
    if (argc >= 2 && std::string(argv[1]) == "--write-settings") {
        std::vector<ribosome::Manifest> ms(argc - 2);
        std::map<std::string, const ribosome::Manifest*> installed;
        for (int i = 2; i < argc; ++i) {
            std::vector<std::string> errors;
            if (ribosome::ReadManifest(argv[i], ReadFile(argv[i]).value_or(""), kRibosomeVersion, ms[i - 2], errors))
                installed[ms[i - 2].id] = &ms[i - 2];
            for (const std::string& e : errors)
                fprintf(stderr, "%s\n", e.c_str());
        }
        fputs(ribosome::WriteSettings({}, installed).c_str(), stdout);
        return 0;
    }
    if (argc >= 2 && std::string(argv[1]) == "--order") {
        // the load order the game would use for these mods (all on), and why any of them wouldn't load
        std::vector<ribosome::Manifest> ms(argc - 2);
        std::vector<const ribosome::Manifest*> mods;
        std::vector<std::string> names;
        int problems = 0;
        for (int i = 2; i < argc; ++i) {
            std::vector<std::string> errors;
            std::string path = argv[i];
            size_t slash = path.find_last_of("/\\");
            std::string dir = slash == std::string::npos ? "." : path.substr(0, slash);
            size_t up = dir.find_last_of("/\\");
            if (ribosome::ReadManifest(path, ReadFile(path).value_or(""), kRibosomeVersion, ms[i - 2], errors)) {
                mods.push_back(&ms[i - 2]);
                names.push_back(up == std::string::npos ? dir : dir.substr(up + 1));
            }
            for (const std::string& e : errors)
                printf("%s\n", e.c_str());
            problems += (int)errors.size();
        }
        std::vector<std::string> messages;
        std::vector<size_t> order = ribosome::PlanLoad(mods, names, std::vector<bool>(mods.size(), false), messages);
        for (const std::string& m : messages)
            printf("%s\n", m.c_str());
        problems += (int)messages.size();
        printf("load order:");
        for (size_t i : order)
            printf(" %s", mods[i]->id.c_str());
        printf("\n");
        return problems ? 1 : 0;
    }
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
    std::vector<ribosome::Manifest> manifests(argc);
    std::map<std::string, const ribosome::Manifest*> installed;
    for (int i = 2; i < argc; ++i) {
        std::string path = argv[i];
        if (EndsWith(path, "mod.luau")) {
            // a manifest: the game's own checks, which cover everything the type checker reports for it
            ribosome::Manifest& m = manifests[i];
            std::vector<std::string> errors;
            if (ribosome::ReadManifest(path, ReadFile(path).value_or(""), kRibosomeVersion, m, errors))
                installed[m.id] = &m;
            for (const std::string& e : errors)
                printf("%s\n", e.c_str());
            problems += (int)errors.size();
            continue;
        }
        if (EndsWith(path, "settings.luau")) {
            std::map<std::string, ribosome::ModSettings> settings;
            std::vector<std::string> errors;
            ribosome::ReadSettings(path, ReadFile(path).value_or(""), installed, settings, errors);
            for (const std::string& e : errors)
                printf("%s\n", e.c_str());
            problems += (int)errors.size();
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
