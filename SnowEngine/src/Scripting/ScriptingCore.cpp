#include "ScriptingCore.h"

#include <coreclr_delegates.h>
#include <hostfxr.h>
#include <nethost.h>

#include "Core/Logger.h"

#if defined(_WIN32)
#include <Windows.h>
#define STR(s) L##s
#define CH(c) L##c
#define DIR_SEPARATOR '\\'
#else
#include <dlfcn.h>
#include <limits.h>
#define STR(s) s
#define CH(c) c
#define DIR_SEPARATOR '/'
#define MAX_PATH PATH_MAX
#endif

namespace SnowEngine {
struct CsFunctionSpec {
    const char_t *AssemblyPath;
    const char_t *TypeName;
    const char_t *MethodName;
};

static load_assembly_and_get_function_pointer_fn sLoadPfn{nullptr};
static hostfxr_initialize_for_runtime_config_fn sInitPfn{nullptr};
static hostfxr_get_runtime_delegate_fn sGetDelegatePfn{nullptr};
static hostfxr_close_fn sClosePfn{nullptr};

void *LoadLibraryDynamically(const char_t *path) {
#if defined(_WIN32)
    return (void *)LoadLibraryW(path);
#else
    return dlopen(path, RTLD_LAZY | RTLD_LOCAL);
#endif
}

void *GetExport(void *library, const char *name) {
#if defined(_WIN32)
    return (void *)GetProcAddress((HMODULE)library, name);
#else
    return dlsym(library, name);
#endif
}

b8 LoadHostFxr() {
    char_t buffer[MAX_PATH];
    size_t bufferSize = sizeof(buffer) / sizeof(char_t);

    int rc = get_hostfxr_path(buffer, &bufferSize, nullptr);
    if (rc != 0) {
        LOG_ERROR("Failed to get hostfxr path. Is .NET installed?");
        return false;
    }

    void *lib = LoadLibraryDynamically(buffer);
    if (!lib) {
        LOG_ERROR("Failed to load hostfxr library.");
        return false;
    }

    sLoadPfn = (load_assembly_and_get_function_pointer_fn)GetExport(
        lib, "load_assembly_and_get_function_pointer");
    sInitPfn = (hostfxr_initialize_for_runtime_config_fn)GetExport(
        lib, "hostfxr_initialize_for_runtime_config");
    sGetDelegatePfn = (hostfxr_get_runtime_delegate_fn)GetExport(
        lib, "hostfxr_get_runtime_delegate");
    sClosePfn = (hostfxr_close_fn)GetExport(lib, "hostfxr_close");

    return (sInitPfn && sGetDelegatePfn && sClosePfn);
}

b8 LoadCsFunction(const CsFunctionSpec &spec,
                  load_assembly_and_get_function_pointer_fn loader,
                  void **outFunction) {
    i32 rc = loader(spec.AssemblyPath, spec.TypeName, spec.MethodName,
                    UNMANAGEDCALLERSONLY_METHOD, nullptr, outFunction);
    if (rc != 0 || *outFunction == nullptr) {
        LOG_ERROR("Could not find C# assembly or method. Error: {}", rc);
        return false;
    }
    return true;
}

Scripting *Scripting::sInstance{nullptr};

b8 Scripting::Initialize() {
    if (sInstance) {
        return true;
    }
    sInstance = new Scripting();
    LoadHostFxr();

    hostfxr_handle cxt = nullptr;
    i32 rc =
        sInitPfn(STR("SnowEngineScripts.runtimeconfig.json"), nullptr, &cxt);
    if (rc != 0 || cxt == nullptr) {
        LOG_ERROR("Failed to load runtimeconfig.json. Error: {}", rc);
        return false;
    }

    void *loadDelegate = nullptr;
    rc = sGetDelegatePfn(cxt, hdt_load_assembly_and_get_function_pointer,
                         &loadDelegate);
    if (rc != 0 || loadDelegate == nullptr) {
        LOG_ERROR("Failed to get runtime delegate. Error: {}", rc);
        return false;
    }

    sInstance->LoadScriptFunctions(loadDelegate);
    sInstance->LoadCppFunctions(loadDelegate);

    sClosePfn(cxt);

    return true;
}

b8 Scripting::Shutdown() {
    if (!sInstance) {
        return true;
    }

    delete sInstance;
    sInstance = nullptr;

    return true;
}

Scripting *Scripting::Get() { return sInstance; }

b8 Scripting::LoadScriptFunctions(void *loader) {
    auto loaderPfn = (load_assembly_and_get_function_pointer_fn)loader;

    if (!LoadCsFunction(
            {
                .AssemblyPath = STR("SnowEngineScripts.dll"),
                .TypeName = STR(
                    "SnowEngine.Scripting.ScriptManager, SnowEngineScripts"),
                .MethodName = STR("CreateInstance"),
            },
            loaderPfn, (void **)&mScriptApi.CreateInstance)) {
        return false;
    }

    if (!LoadCsFunction(
            {
                .AssemblyPath = STR("SnowEngineScripts.dll"),
                .TypeName = STR(
                    "SnowEngine.Scripting.ScriptManager, SnowEngineScripts"),
                .MethodName = STR("OnCreate"),
            },
            loaderPfn, (void **)&mScriptApi.OnCreate)) {
        return false;
    }

    if (!LoadCsFunction(
            {
                .AssemblyPath = STR("SnowEngineScripts.dll"),
                .TypeName = STR(
                    "SnowEngine.Scripting.ScriptManager, SnowEngineScripts"),
                .MethodName = STR("OnDestroy"),
            },
            loaderPfn, (void **)&mScriptApi.OnDestroy)) {
        return false;
    }

    if (!LoadCsFunction(
            {
                .AssemblyPath = STR("SnowEngineScripts.dll"),
                .TypeName = STR(
                    "SnowEngine.Scripting.ScriptManager, SnowEngineScripts"),
                .MethodName = STR("OnUpdate"),
            },
            loaderPfn, (void **)&mScriptApi.OnUpdate)) {
        return false;
    }

    if (!LoadCsFunction(
            {
                .AssemblyPath = STR("SnowEngineScripts.dll"),
                .TypeName = STR(
                    "SnowEngine.Scripting.ScriptManager, SnowEngineScripts"),
                .MethodName = STR("DestroyInstance"),
            },
            loaderPfn, (void **)&mScriptApi.DestroyInstance)) {
        return false;
    }

    if (!LoadCsFunction(
            {
                .AssemblyPath = STR("SnowEngineScripts.dll"),
                .TypeName = STR(
                    "SnowEngine.Scripting.ScriptManager, SnowEngineScripts"),
                .MethodName = STR("UpdateAll"),
            },
            loaderPfn, (void **)&mScriptApi.UpdateAll)) {
        return false;
    }

    return true;
}

b8 Scripting::LoadCppFunctions(void *loader) {
    auto loaderPfn = (load_assembly_and_get_function_pointer_fn)loader;

    if (!LoadCsFunction(
            {
                .AssemblyPath = STR("SnowEngineScripts.dll"),
                .TypeName = STR("SnowEngine.Core.Logger, SnowEngineScripts"),
                .MethodName = STR("SetLogTraceFunction"),
            },
            loaderPfn, (void **)&mCppApi.SetLogTraceFunction)) {
        return false;
    }

    mCppApi.SetLogTraceFunction(
        [](const char *message) { Logger::LogTrace(message); });

    if (!LoadCsFunction(
            {
                .AssemblyPath = STR("SnowEngineScripts.dll"),
                .TypeName = STR("SnowEngine.Core.Logger, SnowEngineScripts"),
                .MethodName = STR("SetLogInfoFunction"),
            },
            loaderPfn, (void **)&mCppApi.SetLogInfoFunction)) {
        return false;
    }

    mCppApi.SetLogInfoFunction(
        [](const char *message) { Logger::LogInfo(message); });

    if (!LoadCsFunction(
            {
                .AssemblyPath = STR("SnowEngineScripts.dll"),
                .TypeName = STR("SnowEngine.Core.Logger, SnowEngineScripts"),
                .MethodName = STR("SetLogWarningFunction"),
            },
            loaderPfn, (void **)&mCppApi.SetLogWarningFunction)) {
        return false;
    }

    mCppApi.SetLogWarningFunction(
        [](const char *message) { Logger::LogWarning(message); });

    if (!LoadCsFunction(
            {
                .AssemblyPath = STR("SnowEngineScripts.dll"),
                .TypeName = STR("SnowEngine.Core.Logger, SnowEngineScripts"),
                .MethodName = STR("SetLogErrorFunction"),
            },
            loaderPfn, (void **)&mCppApi.SetLogErrorFunction)) {
        return false;
    }

    mCppApi.SetLogErrorFunction(
        [](const char *message) { Logger::LogError(message); });

    return true;
}
} // namespace SnowEngine