#include "Window.h"

#include <glfw/glfw3.h>
#include <iostream>

namespace SnowEngine {
Window::Window(const std::string &title, uint32_t width, uint32_t height,
               bool resizable) {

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

bool Window::ShouldClose() const { return glfwWindowShouldClose(mWindow); }

void Window::PollEvents() { glfwPollEvents(); }

void Window::Init() { glfwInit(); }

void Window::Shutdown() { glfwTerminate(); }
} // namespace SnowEngine