#include "Window.h"

#include <glfw/glfw3.h>
#include <iostream>

namespace SnowEngine {
Window::Window(const std::string &title, u32 width, u32 height, b8 resizable,
               b8 fullscreen, b8 decorated) {

    glfwWindowHint(GLFW_DECORATED, decorated ? GLFW_TRUE : GLFW_FALSE);
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, resizable ? GLFW_TRUE : GLFW_FALSE);

    mWindow = glfwCreateWindow(width, height, title.c_str(), nullptr, nullptr);

    glfwSetWindowUserPointer(mWindow, this);

    glfwSetCursorPosCallback(mWindow, OnMouseMove);
    glfwSetMouseButtonCallback(mWindow, OnMouseButton);
    glfwSetScrollCallback(mWindow, OnMouseScroll);
    glfwSetDropCallback(mWindow, OnFileDrop);

    if (fullscreen) {
        glfwMaximizeWindow(mWindow);
    }

    mLastMousePos =
        vec2(static_cast<f32>(width) / 2.0f, static_cast<f32>(height) / 2.0f);
}

Window::~Window() {
    if (mWindow) {
        glfwDestroyWindow(mWindow);
    }
}

uvec2 Window::GetSize() const {
    i32 width, height;
    glfwGetFramebufferSize(mWindow, &width, &height);
    return uvec2(static_cast<u32>(width), static_cast<u32>(height));
}

ivec2 Window::GetPos() const {
    i32 x, y;
    glfwGetWindowPos(mWindow, &x, &y);
    return ivec2(x, y);
}

b8 Window::IsMaximized() const {
    return glfwGetWindowAttrib(mWindow, GLFW_MAXIMIZED) == GLFW_TRUE;
}

std::string Window::GetTitle() const {
    const char *title = glfwGetWindowTitle(mWindow);
    return title ? std::string(title) : std::string();
}

b8 Window::ShouldClose() const { return glfwWindowShouldClose(mWindow); }

b8 Window::IsKeyPressed(i32 key) const {
    return glfwGetKey(mWindow, key) == GLFW_PRESS;
}

b8 Window::IsMouseButtonPressed(i32 button) const {
    if (button >= 0 && button < 16) {
        return mMouseButtons[button];
    }
    return false;
}

vec2 Window::GetMouseDelta() { return mMouseDelta; }

vec2 Window::GetMouseScroll() { return mMouseScroll; }

std::vector<std::filesystem::path> Window::TakeDroppedFiles() {
    std::vector<std::filesystem::path> files = std::move(mDroppedFiles);
    mDroppedFiles.clear();
    return files;
}

void Window::SetMaximized(b8 maximized) {
    if (maximized) {
        glfwMaximizeWindow(mWindow);
    } else {
        glfwRestoreWindow(mWindow);
    }
}

void Window::SetShouldClose(b8 shouldClose) {
    glfwSetWindowShouldClose(mWindow, shouldClose ? GLFW_TRUE : GLFW_FALSE);
}

void Window::SetPos(i32 x, i32 y) { glfwSetWindowPos(mWindow, x, y); }

void Window::SetTitle(const std::string &title) {
    glfwSetWindowTitle(mWindow, title.c_str());
}

void Window::Minimize() { glfwIconifyWindow(mWindow); }

void Window::PollEvents() {
    mMouseScroll = vec2(0.0f, 0.0f);
    mMouseDelta = vec2(0.0f, 0.0f);

    glfwPollEvents();
}

void Window::Init() { glfwInit(); }

void Window::Shutdown() { glfwTerminate(); }

void Window::OnMouseMove(GLFWwindow *window, f64 xpos, f64 ypos) {
    Window *win =
        static_cast<SnowEngine::Window *>(glfwGetWindowUserPointer(window));

    f32 deltaX = static_cast<f32>(xpos) - win->mLastMousePos.x;
    f32 deltaY = win->mLastMousePos.y - static_cast<f32>(ypos);

    win->mLastMousePos.x = static_cast<f32>(xpos);
    win->mLastMousePos.y = static_cast<f32>(ypos);

    win->mMouseDelta.x = deltaX;
    win->mMouseDelta.y = deltaY;
}

void Window::OnMouseButton(GLFWwindow *window, i32 button, i32 action,
                           i32 mods) {
    Window *win =
        static_cast<SnowEngine::Window *>(glfwGetWindowUserPointer(window));

    if (button >= 0 && button < 16) {
        win->mMouseButtons[button] = (action == GLFW_PRESS);
    }
}

void Window::OnMouseScroll(GLFWwindow *window, f64 xoffset, f64 yoffset) {
    Window *win =
        static_cast<SnowEngine::Window *>(glfwGetWindowUserPointer(window));

    win->mMouseScroll.x = static_cast<f32>(xoffset);
    win->mMouseScroll.y = static_cast<f32>(yoffset);
}

void Window::OnFileDrop(GLFWwindow *window, i32 count, const char **paths) {
    Window *win =
        static_cast<SnowEngine::Window *>(glfwGetWindowUserPointer(window));
    if (!win) {
        return;
    }

    for (i32 i = 0; i < count; ++i) {
        if (paths[i]) {
            win->mDroppedFiles.emplace_back(paths[i]);
        }
    }
}
} // namespace SnowEngine