#pragma once

#include "Core/Types.h"

namespace SnowEngine {
struct ScriptApi {
    void (*OnCreate)(){nullptr};
    void (*OnDestroy)(){nullptr};
    void (*OnUpdate)(f32){nullptr};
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

    const ScriptApi &GetScriptApi() const { return mScriptApi; }

private:
    Scripting() = default;
    static Scripting *sInstance;

    b8 LoadScriptFunctions(void *loader);
    b8 LoadCppFunctions(void *loader);

    ScriptApi mScriptApi;
    CppApi mCppApi;
};
} // namespace SnowEngine