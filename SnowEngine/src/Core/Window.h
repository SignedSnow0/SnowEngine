#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "Core/Types.h"

typedef struct GLFWwindow GLFWwindow;

namespace SnowEngine {
class Window {
public:
    Window(const std::string &title, u32 width, u32 height,
           b8 resizable = false, b8 fullscreen = false, b8 decorated = false);
    ~Window();

    uvec2 GetSize() const;
    ivec2 GetPos() const;
    b8 IsMaximized() const;
    std::string GetTitle() const;
    b8 ShouldClose() const;
    b8 IsKeyPressed(i32 key) const;
    b8 IsMouseButtonPressed(i32 button) const;
    vec2 GetMouseDelta();
    vec2 GetMouseScroll();
    GLFWwindow *NativeWindow() const { return mWindow; }

    /** Paths dropped from the OS since the last call. The window clears the
     *  list before returning it. */
    std::vector<std::filesystem::path> TakeDroppedFiles();

    void SetMaximized(b8 maximized);
    void SetShouldClose(b8 shouldClose);
    void SetPos(i32 x, i32 y);
    void SetTitle(const std::string &title);

    void Minimize();
    void PollEvents();

    static void Init();
    static void Shutdown();

private:
    static void OnMouseMove(GLFWwindow *window, f64 xpos, f64 ypos);
    static void OnMouseButton(GLFWwindow *window, i32 button, i32 action,
                              i32 mods);
    static void OnMouseScroll(GLFWwindow *window, f64 xoffset, f64 yoffset);
    static void OnFileDrop(GLFWwindow *window, i32 count, const char **paths);

    GLFWwindow *mWindow{nullptr};

    std::vector<std::filesystem::path> mDroppedFiles;

    vec2 mLastMousePos{0.0f, 0.0f};
    vec2 mMouseDelta{0.0f, 0.0f};
    vec2 mMouseScroll{0.0f, 0.0f};

    b8 mMouseButtons[16]{false};
};
} // namespace SnowEngine