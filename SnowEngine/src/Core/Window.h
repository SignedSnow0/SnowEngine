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

    uint32_t GetWidth() const;
    uint32_t GetHeight() const;
    int32_t GetPosX() const;
    int32_t GetPosY() const;
    bool IsMaximized() const;
    std::string GetTitle() const;
    bool ShouldClose() const;
    GLFWwindow *NativeWindow() const { return mWindow; }

    bool IsKeyPressed(int32_t key) const;
    bool IsMouseButtonPressed(int32_t button) const;
    float MouseDeltaX() const { return mouseDeltaX; }
    float MouseDeltaY() const { return mouseDeltaY; }
    float MouseScrollX() const { return mMouseScrollX; }
    float MouseScrollY() const { return mMouseScrollY; }

    void SetMaximized(bool maximized);
    void SetShouldClose(bool shouldClose);
    void SetPos(int32_t x, int32_t y);
    void SetTitle(const std::string &title);

    void Minimize();
    void PollEvents();

    static void Init();
    static void Shutdown();

private:
    static void OnMouseMove(GLFWwindow *window, double xpos, double ypos);
    static void OnMouseButton(GLFWwindow *window, int button, int action,
                              int mods);
    static void OnMouseScroll(GLFWwindow *window, double xoffset,
                              double yoffset);

    GLFWwindow *mWindow{nullptr};

    float lastMouseX{0.0f};
    float lastMouseY{0.0f};
    float mouseDeltaX{0.0f};
    float mouseDeltaY{0.0f};

    float mMouseScrollX{0.0f};
    float mMouseScrollY{0.0f};

    bool mMouseButtons[16]{false};
};
} // namespace SnowEngine