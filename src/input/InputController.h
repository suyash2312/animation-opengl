#pragma once

struct GLFWwindow;

namespace InputController
{
    struct State
    {
        bool nightMode = false;
        float vehicleSpeed = 2.6f;
        int trafficDensity = 1;
        bool densityControlEnabled = false;
    };

    // Reads keyboard input and updates user-adjustable simulation settings.
    // Edge-triggered keys change values once per press, not once per frame.
    class Controller
    {
    public:
        const State& update(GLFWwindow* window);

        const State& state() const;

    private:
        State currentState;

        bool nightKeyWasDown = false;
        bool increaseKeyWasDown = false;
        bool decreaseKeyWasDown = false;
        bool densityKeyWasDown[5] = {};
    };
}
