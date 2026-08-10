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
    int32_t PosX() const;
    int32_t PosY() const;
    bool IsMaximized() const;
    std::string Title() const;
    bool ShouldClose() const;
    GLFWwindow *NativeWindow() const { return mWindow; }

    void SetMaximized(bool maximized);
    void SetShouldClose(bool shouldClose);
    void SetPos(int32_t x, int32_t y);

    void Minimize();

    static void PollEvents();
    static void Init();
    static void Shutdown();

private:
    GLFWwindow *mWindow{nullptr};
};
} // namespace SnowEngine