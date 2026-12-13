// Language files: the words Ribosome and its plugins show the player, in the game's language, kept out of the code.
//
//   <home>\lang\<locale>\<file>.txt     e.g. ribosome\lang\fr-fr\graphics.txt
//
// UTF-8 text (a byte-order mark is skipped), one `key = text` per line; blank lines and lines starting with # are
// ignored, and spaces around the key and the text are dropped. <file> is "ribosome" for Ribosome's own words, and a
// plugin's name for a plugin's (api->text). The game's language (GameLocale) picks the folder; each key is looked
// up there, then in the folder of the same language without its region (fr-ca -> fr-fr; Chinese: zh-tw for
// zh-tw, zh-hk, zh-mo and zh-hant, zh-cn for the rest), then in en-us, and last the code's own English.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <map>
#include <string>
#include <vector>

#include "core.h"

namespace ribosome {

namespace {

using Strings = std::map<std::string, std::string>;

std::string Trim(const std::string& s)
{
    size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

// Adds a file's keys to `out`, over what is there.
void ReadWords(const std::wstring& path, Strings& out)
{
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return;
    std::string text;
    char buf[4096];
    DWORD n = 0;
    while (ReadFile(h, buf, sizeof buf, &n, nullptr) && n)
        text.append(buf, n);
    CloseHandle(h);
    if (text.compare(0, 3, "\xef\xbb\xbf") == 0)
        text.erase(0, 3);
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        std::string line = text.substr(at, end == std::string::npos ? std::string::npos : end - at);
        at = end == std::string::npos ? text.size() : end + 1;
        line = Trim(line);
        size_t eq = line.find('=');
        if (line.empty() || line[0] == '#' || eq == std::string::npos)
            continue;
        out[Trim(line.substr(0, eq))] = Trim(line.substr(eq + 1));
    }
}

// The folders to read, most general first: en-us, the language's own, the exact language and region.
std::vector<std::string> Folders(const std::string& locale)
{
    std::vector<std::string> folders = {"en-us"};
    std::string language;
    if (locale.rfind("zh", 0) == 0) {
        bool traditional = locale.rfind("zh-tw", 0) == 0 || locale.rfind("zh-hk", 0) == 0 ||
                           locale.rfind("zh-mo", 0) == 0 || locale.rfind("zh-hant", 0) == 0;
        language = traditional ? "zh-tw" : "zh-cn";
    } else if (locale.size() >= 2) {  // the first folder of the same language
        WIN32_FIND_DATAW f;
        HANDLE h = FindFirstFileW((HomeDir() + L"lang\\*").c_str(), &f);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                std::string name = Utf8(f.cFileName);
                if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && name.compare(0, 2, locale, 0, 2) == 0 &&
                    (language.empty() || name < language))
                    language = name;
            } while (FindNextFileW(h, &f));
            FindClose(h);
        }
    }
    for (const std::string& f : {language, locale})
        if (!f.empty() && f != folders.back())
            folders.push_back(f);
    return folders;
}

CRITICAL_SECTION* Lock()
{
    static CRITICAL_SECTION cs;
    static bool made = (InitializeCriticalSection(&cs), true);
    (void)made;
    return &cs;
}

}  // namespace

const char* Word(const std::string& file, const char* key, const char* english)
{
    static std::map<std::string, Strings> files;  // never freed: the texts' pointers stay good
    static const std::string locale = GameLocale();
    EnterCriticalSection(Lock());
    auto it = files.find(file);
    if (it == files.end()) {
        Strings s;
        for (const std::string& folder : Folders(locale))
            ReadWords(HomeDir() + L"lang\\" + std::wstring(folder.begin(), folder.end()) + L"\\" +
                         std::wstring(file.begin(), file.end()) + L".txt",
                     s);
        it = files.emplace(file, std::move(s)).first;
    }
    auto k = it->second.find(key);
    const char* text = k != it->second.end() && !k->second.empty() ? k->second.c_str() : english;
    LeaveCriticalSection(Lock());
    return text;
}

}  // namespace ribosome
