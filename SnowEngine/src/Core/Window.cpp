#include "Window.h"

#include <glfw/glfw3.h>
#include <iostream>

namespace SnowEngine {
Window::Window(const std::string &title, uint32_t width, uint32_t height,
               bool resizable, bool decorated) {

    glfwWindowHint(GLFW_DECORATED, decorated ? GLFW_TRUE : GLFW_FALSE);
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, resizable ? GLFW_TRUE : GLFW_FALSE);

    mWindow = glfwCreateWindow(width, height, title.c_str(), nullptr, nullptr);

    glfwSetWindowUserPointer(mWindow, this);

    glfwSetCursorPosCallback(mWindow, OnMouseMove);
    glfwSetMouseButtonCallback(mWindow, OnMouseButton);
    glfwSetScrollCallback(mWindow, OnMouseScroll);

    lastMouseX = static_cast<float>(width) / 2.0f;
    lastMouseY = static_cast<float>(height) / 2.0f;
}

Window::~Window() {
    if (mWindow) {
        glfwDestroyWindow(mWindow);
    }
}

uint32_t Window::GetWidth() const {
    int32_t width, height;
    glfwGetFramebufferSize(mWindow, &width, &height);
    return static_cast<uint32_t>(width);
}

uint32_t Window::GetHeight() const {
    int32_t width, height;
    glfwGetFramebufferSize(mWindow, &width, &height);
    return static_cast<uint32_t>(height);
}

int32_t Window::GetPosX() const {
    int32_t x, y;
    glfwGetWindowPos(mWindow, &x, &y);
    return x;
}

int32_t Window::GetPosY() const {
    int32_t x, y;
    glfwGetWindowPos(mWindow, &x, &y);
    return y;
}

bool Window::IsMaximized() const {
    return glfwGetWindowAttrib(mWindow, GLFW_MAXIMIZED) == GLFW_TRUE;
}

std::string Window::GetTitle() const {
    const char *title = glfwGetWindowTitle(mWindow);
    return title ? std::string(title) : std::string();
}

bool Window::ShouldClose() const { return glfwWindowShouldClose(mWindow); }

bool Window::IsKeyPressed(int32_t key) const {
    return glfwGetKey(mWindow, key) == GLFW_PRESS;
}

bool Window::IsMouseButtonPressed(int32_t button) const {
    if (button >= 0 && button < 16) {
        return mMouseButtons[button];
    }
    return false;
}

void Window::SetMaximized(bool maximized) {
    if (maximized) {
        glfwMaximizeWindow(mWindow);
    } else {
        glfwRestoreWindow(mWindow);
    }
}

void Window::SetShouldClose(bool shouldClose) {
    glfwSetWindowShouldClose(mWindow, shouldClose ? GLFW_TRUE : GLFW_FALSE);
}

void Window::SetPos(int32_t x, int32_t y) { glfwSetWindowPos(mWindow, x, y); }

void Window::SetTitle(const std::string &title) {
    glfwSetWindowTitle(mWindow, title.c_str());
}

void Window::Minimize() { glfwIconifyWindow(mWindow); }

void Window::PollEvents() {
    mMouseScrollX = 0.0f;
    mMouseScrollY = 0.0f;
    mouseDeltaX = 0.0f;
    mouseDeltaY = 0.0f;

    glfwPollEvents();
}

void Window::Init() { glfwInit(); }

void Window::Shutdown() { glfwTerminate(); }

void Window::OnMouseMove(GLFWwindow *window, double xpos, double ypos) {
    Window *win =
        static_cast<SnowEngine::Window *>(glfwGetWindowUserPointer(window));

    float deltaX = static_cast<float>(xpos) - win->lastMouseX;
    float deltaY = win->lastMouseY - static_cast<float>(ypos);

    win->lastMouseX = static_cast<float>(xpos);
    win->lastMouseY = static_cast<float>(ypos);

    win->mouseDeltaX = deltaX;
    win->mouseDeltaY = deltaY;
}

void Window::OnMouseButton(GLFWwindow *window, int button, int action,
                           int mods) {
    Window *win =
        static_cast<SnowEngine::Window *>(glfwGetWindowUserPointer(window));

    if (button >= 0 && button < 16) {
        win->mMouseButtons[button] = (action == GLFW_PRESS);
    }
}

void Window::OnMouseScroll(GLFWwindow *window, double xoffset, double yoffset) {
    Window *win =
        static_cast<SnowEngine::Window *>(glfwGetWindowUserPointer(window));

    win->mMouseScrollX = static_cast<float>(xoffset);
    win->mMouseScrollY = static_cast<float>(yoffset);
}
} // namespace SnowEngine