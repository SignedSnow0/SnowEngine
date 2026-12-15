#include "Utils.h"

#include <nfd.h>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#endif

namespace SnowEngine {
b8 OpenFileDialog(std::string &outPath, const char *filter,
                  const char *defaultPath) {
    nfdchar_t *out = nullptr;
    nfdresult_t result = NFD_OpenDialog(filter, defaultPath, &out);

    if (result == NFD_OKAY) {
        outPath = out;
        return true;
    }

    return false;
}

b8 OpenFolderDialog(std::string &outPath, const char *filter,
                    const char *defaultPath) {
    nfdchar_t *out = nullptr;
    nfdresult_t result = NFD_PickFolder(defaultPath, &out);

    if (result == NFD_OKAY) {
        outPath = out;
        return true;
    }

    return false;
}

b8 OpenSaveDialog(std::string &outPath, const char *filter,
                  const char *defaultPath) {
    nfdchar_t *out = nullptr;
    nfdresult_t result = NFD_SaveDialog(filter, defaultPath, &out);

    if (result == NFD_OKAY) {
        outPath = out;
        return true;
    }

    return false;
}

b8 RevealInExplorer(const std::filesystem::path &path) {
#ifdef _WIN32
    std::wstring arguments = L"/select,\"" + path.wstring() + L"\"";
    const HINSTANCE result =
        ShellExecuteW(nullptr, L"open", L"explorer.exe", arguments.c_str(),
                      nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<intptr_t>(result) > 32;
#else
    (void)path;
    return false;
#endif
}
} // namespace SnowEngine