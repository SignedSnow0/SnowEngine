#include "Window.h"

#include <glfw/glfw3.h>
#include <iostream>

namespace SnowEngine {
static bool sGLFWInitialized = false;

Window::Window(const std::string &title, uint32_t width, uint32_t height,
               bool resizable)
    : mWidth(width), mHeight(height) {

    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, resizable ? GLFW_TRUE : GLFW_FALSE);

    mWindow = glfwCreateWindow(width, height, title.c_str(), nullptr, nullptr);
}

Window::~Window() {
    if (mWindow) {
        glfwDestroyWindow(mWindow);
    }
}

bool Window::ShouldClose() const { return glfwWindowShouldClose(mWindow); }

void Window::PollEvents() { glfwPollEvents(); }

void Window::Init() {
    if (!sGLFWInitialized) {
        if (!glfwInit()) {
            std::cerr << "Failed to initialize GLFW" << std::endl;
            return;
        }
        sGLFWInitialized = true;
    }
}

void Window::Shutdown() {
    if (sGLFWInitialized) {
        glfwTerminate();
        sGLFWInitialized = false;
    }
}
} // namespace SnowEngine