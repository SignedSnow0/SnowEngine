#pragma once

#include <cstdint>
#include <string>

typedef struct GLFWwindow GLFWwindow;

namespace SnowEngine {
class Window {
public:
    Window(const std::string &title, uint32_t width, uint32_t height,
           bool resizable = false, bool decorated = false);
    ~Window();

    uint32_t Width() const;
    uint32_t Height() const;
    uint32_t PosX() const;
    uint32_t PosY() const;
    bool IsMaximized() const;
    std::string Title() const;

    void SetPos(uint32_t x, uint32_t y);

    void Minimize();
    void SetMaximized(bool maximized);
    void SetShouldClose(bool shouldClose);

    bool ShouldClose() const;
    GLFWwindow *NativeWindow() const { return mWindow; }

    static void PollEvents();
    static void Init();
    static void Shutdown();

private:
    GLFWwindow *mWindow{nullptr};
};
} // namespace SnowEngine