#pragma once

#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

// Owns the interactive orbit camera used to inspect the traffic simulation.
// Left mouse: rotate | Right mouse: pan | Scroll wheel: zoom.
class Camera
{
public:
    Camera() = default;

    // Stores this camera on the GLFW window and registers its input callbacks.
    void attach(GLFWwindow* window);

    // Recreates the original project starting view from an eye-offset vector.
    void setInitialView(const glm::vec3& eyeOffset);

    glm::vec3 position() const;
    glm::mat4 viewMatrix() const;
    glm::mat4 projectionMatrix(int width, int height) const;

private:
    static Camera* fromWindow(GLFWwindow* window);
    static void scrollCallback(GLFWwindow* window, double xOffset, double yOffset);
    static void mouseButtonCallback(GLFWwindow* window, int button, int action, int mods);
    static void cursorPositionCallback(GLFWwindow* window, double x, double y);

    void onScroll(double yOffset);
    void onMouseButton(GLFWwindow* window, int button, int action);
    void onCursorPosition(double x, double y);

    float distance_ = 33.7f;
    float yaw_ = 0.713f;
    float pitch_ = 0.397f;
    glm::vec3 target_{ 0.0f };
    bool rotating_ = false;
    bool panning_ = false;
    double lastMouseX_ = 0.0;
    double lastMouseY_ = 0.0;

    static constexpr float MIN_DISTANCE = 12.0f;
    static constexpr float MAX_DISTANCE = 55.0f;
    static constexpr float MIN_PITCH = 0.12f;
    static constexpr float MAX_PITCH = 1.20f;
};
