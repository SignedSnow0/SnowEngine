#include "Utils.h"

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#endif

namespace SnowEngine {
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
