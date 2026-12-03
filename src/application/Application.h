#pragma once

struct GLFWwindow;

class Application
{
public:
    Application() = default;
    ~Application();

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    bool initialize(int width = 1280, int height = 720,
        const char* title = "Smart City Traffic Simulation");
    void shutdown();

    GLFWwindow* window() const;
    bool shouldClose() const;
    double time() const;
    void framebufferSize(int& width, int& height) const;
    void setTitle(const char* title) const;
    void swapBuffers() const;
    void pollEvents() const;

private:
    GLFWwindow* m_window = nullptr;
    bool m_glfwInitialized = false;
};
