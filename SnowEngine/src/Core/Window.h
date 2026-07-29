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

    inline uint32_t Width() const { return mWidth; }
    inline uint32_t Height() const { return mHeight; }
    bool ShouldClose() const;
    GLFWwindow *GetNativeWindow() const { return mWindow; }

    static void PollEvents();
    static void Init();
    static void Shutdown();

private:
    GLFWwindow *mWindow{nullptr};

    uint32_t mWidth{0};
    uint32_t mHeight{0};
};
} // namespace SnowEngine