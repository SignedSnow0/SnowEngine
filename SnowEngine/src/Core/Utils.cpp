#include "Utils.h"

#include <nfd.h>

namespace SnowEngine {

bool OpenFileDialog(std::string &outPath, const char *filter,
                    const char *defaultPath) {
    nfdchar_t *out = nullptr;
    nfdresult_t result = NFD_OpenDialog(filter, defaultPath, &out);

    if (result == NFD_OKAY) {
        outPath = out;
        return true;
    }

    return false;
}

bool OpenFolderDialog(std::string &outPath, const char *filter,
                      const char *defaultPath) {
    nfdchar_t *out = nullptr;
    nfdresult_t result = NFD_PickFolder(defaultPath, &out);

    if (result == NFD_OKAY) {
        outPath = out;
        return true;
    }

    return false;
}

bool OpenSaveDialog(std::string &outPath, const char *filter,
                    const char *defaultPath) {
    nfdchar_t *out = nullptr;
    nfdresult_t result = NFD_SaveDialog(filter, defaultPath, &out);

    if (result == NFD_OKAY) {
        outPath = out;
        return true;
    }

    return false;
}
} // namespace SnowEngine