#include "InputController.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <algorithm>

namespace InputController
{
    const State& Controller::update(GLFWwindow* window)
    {
        const bool nightKeyDown =
            glfwGetKey(window, GLFW_KEY_N) == GLFW_PRESS;

        if (nightKeyDown && !nightKeyWasDown)
            currentState.nightMode = !currentState.nightMode;

        nightKeyWasDown = nightKeyDown;

        const bool increaseKeyDown =
            glfwGetKey(window, GLFW_KEY_EQUAL) == GLFW_PRESS ||
            glfwGetKey(window, GLFW_KEY_KP_ADD) == GLFW_PRESS;

        const bool decreaseKeyDown =
            glfwGetKey(window, GLFW_KEY_MINUS) == GLFW_PRESS ||
            glfwGetKey(window, GLFW_KEY_KP_SUBTRACT) == GLFW_PRESS;

        if (increaseKeyDown && !increaseKeyWasDown)
        {
            currentState.vehicleSpeed =
                std::min(currentState.vehicleSpeed + 0.2f, 5.0f);
        }

        if (decreaseKeyDown && !decreaseKeyWasDown)
        {
            currentState.vehicleSpeed =
                std::max(currentState.vehicleSpeed - 0.2f, 1.0f);
        }

        increaseKeyWasDown = increaseKeyDown;
        decreaseKeyWasDown = decreaseKeyDown;

        for (int level = 1; level <= 5; ++level)
        {
            const int key = GLFW_KEY_1 + (level - 1);
            const bool down = glfwGetKey(window, key) == GLFW_PRESS;

            if (down && !densityKeyWasDown[level - 1])
            {
                currentState.trafficDensity = level;
                currentState.densityControlEnabled = true;
            }

            densityKeyWasDown[level - 1] = down;
        }

        return currentState;
    }

    const State& Controller::state() const
    {
        return currentState;
    }
}
