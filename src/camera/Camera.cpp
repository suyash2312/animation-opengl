#include "Camera.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

void Camera::attach(GLFWwindow* window)
{
    if (!window)
        return;

    glfwSetWindowUserPointer(window, this);
    glfwSetScrollCallback(window, scrollCallback);
    glfwSetMouseButtonCallback(window, mouseButtonCallback);
    glfwSetCursorPosCallback(window, cursorPositionCallback);
}

void Camera::setInitialView(const glm::vec3& eyeOffset)
{
    distance_ = glm::length(eyeOffset);
    if (distance_ <= 0.0f)
        return;

    yaw_ = std::atan2(eyeOffset.x, eyeOffset.z);
    pitch_ = std::asin(std::clamp(eyeOffset.y / distance_, -1.0f, 1.0f));
    pitch_ = std::clamp(pitch_, MIN_PITCH, MAX_PITCH);
}

glm::vec3 Camera::position() const
{
    const glm::vec3 direction(
        std::cos(pitch_) * std::sin(yaw_),
        std::sin(pitch_),
        std::cos(pitch_) * std::cos(yaw_));
    return target_ + direction * distance_;
}

glm::mat4 Camera::viewMatrix() const
{
    return glm::lookAt(position(), target_, glm::vec3(0.0f, 1.0f, 0.0f));
}

glm::mat4 Camera::projectionMatrix(int width, int height) const
{
    const float aspect = static_cast<float>(width) / static_cast<float>(height);
    return glm::perspective(glm::radians(45.0f), aspect, 0.1f, 100.0f);
}

Camera* Camera::fromWindow(GLFWwindow* window)
{
    return static_cast<Camera*>(glfwGetWindowUserPointer(window));
}

void Camera::scrollCallback(GLFWwindow* window, double, double yOffset)
{
    if (Camera* camera = fromWindow(window))
        camera->onScroll(yOffset);
}

void Camera::mouseButtonCallback(GLFWwindow* window, int button, int action, int)
{
    if (Camera* camera = fromWindow(window))
        camera->onMouseButton(window, button, action);
}

void Camera::cursorPositionCallback(GLFWwindow* window, double x, double y)
{
    if (Camera* camera = fromWindow(window))
        camera->onCursorPosition(x, y);
}

void Camera::onScroll(double yOffset)
{
    distance_ = std::clamp(distance_ - static_cast<float>(yOffset) * 1.8f,
        MIN_DISTANCE, MAX_DISTANCE);
}

void Camera::onMouseButton(GLFWwindow* window, int button, int action)
{
    if (button == GLFW_MOUSE_BUTTON_LEFT)
        rotating_ = (action == GLFW_PRESS);
    if (button == GLFW_MOUSE_BUTTON_RIGHT)
        panning_ = (action == GLFW_PRESS);
    if (action == GLFW_PRESS)
        glfwGetCursorPos(window, &lastMouseX_, &lastMouseY_);
}

void Camera::onCursorPosition(double x, double y)
{
    const double dx = x - lastMouseX_;
    const double dy = y - lastMouseY_;
    lastMouseX_ = x;
    lastMouseY_ = y;

    if (rotating_)
    {
        yaw_ -= static_cast<float>(dx) * 0.005f;
        pitch_ = std::clamp(pitch_ + static_cast<float>(dy) * 0.005f,
            MIN_PITCH, MAX_PITCH);
    }
    else if (panning_)
    {
        const float panSpeed = distance_ * 0.0015f;
        const glm::vec3 horizontalRight(std::cos(yaw_), 0.0f, -std::sin(yaw_));
        const glm::vec3 horizontalForward(-std::sin(yaw_), 0.0f, -std::cos(yaw_));
        target_ += horizontalRight * static_cast<float>(-dx) * panSpeed;
        target_ += horizontalForward * static_cast<float>(dy) * panSpeed;
    }
}
