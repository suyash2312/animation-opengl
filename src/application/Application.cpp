#include "Application.h"

#include <iostream>

#include <glad/gl.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

namespace
{
    void framebufferSizeCallback(GLFWwindow*, int width, int height)
    {
        glViewport(0, 0, width, height);
    }
}

Application::~Application()
{
    shutdown();
}

bool Application::initialize(int width, int height, const char* title)
{
    if (m_window)
        return true;

    if (!glfwInit())
    {
        std::cerr << "GLFW initialization failed\n";
        return false;
    }
    m_glfwInitialized = true;

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    m_window = glfwCreateWindow(width, height, title, nullptr, nullptr);
    if (!m_window)
    {
        std::cerr << "Window creation failed\n";
        shutdown();
        return false;
    }

    glfwMakeContextCurrent(m_window);
    glfwSetFramebufferSizeCallback(m_window, framebufferSizeCallback);

    if (!gladLoadGL(reinterpret_cast<GLADloadfunc>(glfwGetProcAddress)))
    {
        std::cerr << "GLAD initialization failed\n";
        shutdown();
        return false;
    }

    int framebufferWidth = 0;
    int framebufferHeight = 0;
    glfwGetFramebufferSize(m_window, &framebufferWidth, &framebufferHeight);
    glViewport(0, 0, framebufferWidth, framebufferHeight);
    return true;
}

void Application::shutdown()
{
    if (m_window)
    {
        glfwDestroyWindow(m_window);
        m_window = nullptr;
    }
    if (m_glfwInitialized)
    {
        glfwTerminate();
        m_glfwInitialized = false;
    }
}

GLFWwindow* Application::window() const { return m_window; }

bool Application::shouldClose() const
{
    return !m_window || glfwWindowShouldClose(m_window);
}

double Application::time() const { return glfwGetTime(); }

void Application::framebufferSize(int& width, int& height) const
{
    glfwGetFramebufferSize(m_window, &width, &height);
}

void Application::setTitle(const char* title) const
{
    glfwSetWindowTitle(m_window, title);
}

void Application::swapBuffers() const { glfwSwapBuffers(m_window); }
void Application::pollEvents() const { glfwPollEvents(); }
