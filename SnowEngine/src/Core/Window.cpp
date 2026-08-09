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
}

Window::~Window() {
    if (mWindow) {
        glfwDestroyWindow(mWindow);
    }
}

uint32_t Window::Width() const {
    int width, height;
    glfwGetFramebufferSize(mWindow, &width, &height);
    return static_cast<uint32_t>(width);
}

uint32_t Window::Height() const {
    int width, height;
    glfwGetFramebufferSize(mWindow, &width, &height);
    return static_cast<uint32_t>(height);
}

uint32_t Window::PosX() const {
    int x, y;
    glfwGetWindowPos(mWindow, &x, &y);
    return static_cast<uint32_t>(x);
}

uint32_t Window::PosY() const {
    int x, y;
    glfwGetWindowPos(mWindow, &x, &y);
    return static_cast<uint32_t>(y);
}

void Window::SetPos(uint32_t x, uint32_t y) {
    glfwSetWindowPos(mWindow, static_cast<int>(x), static_cast<int>(y));
}

void Window::Minimize() { glfwIconifyWindow(mWindow); }

bool Window::IsMaximized() const {
    return glfwGetWindowAttrib(mWindow, GLFW_MAXIMIZED) == GLFW_TRUE;
}

std::string Window::Title() const {
    const char *title = glfwGetWindowTitle(mWindow);
    return title ? std::string(title) : std::string();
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

bool Window::ShouldClose() const { return glfwWindowShouldClose(mWindow); }

void Window::PollEvents() { glfwPollEvents(); }

void Window::Init() { glfwInit(); }

void Window::Shutdown() { glfwTerminate(); }
} // namespace SnowEngine