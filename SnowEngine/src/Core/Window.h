#pragma once

#include <cstdint>
#include <string>

typedef struct GLFWwindow GLFWwindow;

namespace SnowEngine {
class Window {
public:
    Window() = default;
    Window(const std::string &title, uint32_t width, uint32_t height,
           bool resizable = false);
    ~Window();

    uint32_t Width() const;
    uint32_t Height() const;
    bool ShouldClose() const;
    GLFWwindow *NativeWindow() const { return mWindow; }

    static void PollEvents();
    static void Init();
    static void Shutdown();

private:
    GLFWwindow *mWindow{nullptr};
};
} // namespace SnowEngine