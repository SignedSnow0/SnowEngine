#pragma once

#include "Core/Types.h"

namespace SnowEngine {
struct ScriptManagerApi {
    u32 (*CreateInstance)(const wchar_t *typeName){nullptr};
    void (*OnCreate)(u32 handle){nullptr};
    void (*OnUpdate)(u32 handle, f32 deltaTime){nullptr};
    void (*OnDestroy)(u32 handle){nullptr};
    void (*DestroyInstance)(u32 handle){nullptr};
    void (*UpdateAll)(f32 deltaTime){nullptr};
};

struct CppApi {
    void (*SetLogTraceFunction)(void (*logFunc)(const char *)){nullptr};
    void (*SetLogInfoFunction)(void (*logFunc)(const char *)){nullptr};
    void (*SetLogWarningFunction)(void (*logFunc)(const char *)){nullptr};
    void (*SetLogErrorFunction)(void (*logFunc)(const char *)){nullptr};
};

class Scripting {
public:
    static b8 Initialize();
    static b8 Shutdown();

    static Scripting *Get();

    const ScriptManagerApi &GetScriptApi() const { return mScriptApi; }

private:
    Scripting() = default;
    static Scripting *sInstance;

    b8 LoadScriptFunctions(void *loader);
    b8 LoadCppFunctions(void *loader);

    ScriptManagerApi mScriptApi;
    CppApi mCppApi;
};
} // namespace SnowEngine