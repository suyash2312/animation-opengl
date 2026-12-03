#pragma once

namespace TrafficSignal
{
    struct State
    {
        int phase = 0;
        float phaseElapsed = 0.0f;
        float currentPhaseDuration = 0.0f;
        int horizontalSignal = 0;
        int verticalSignal = 0;
        bool pedestrianWalk = false;
        float pedestrianProgress = 0.0f;

        float remainingTime() const;
    };

    class Controller
    {
    public:
        void initialize(int initialHorizontalDemand);

        const State& update(
            float deltaTime,
            int horizontalDemand,
            int verticalDemand,
            bool horizontalIntersectionClear,
            bool verticalIntersectionClear);

        const State& state() const;

    private:
        static constexpr float minimumGreenDuration = 5.0f;
        static constexpr float maximumGreenDuration = 14.0f;
        static constexpr float baseGreenDuration = 5.0f;
        static constexpr float secondsPerWaitingVehicle = 1.5f;
        static constexpr float yellowDuration = 2.0f;
        static constexpr float allRedDuration = 1.0f;
        static constexpr float pedestrianWalkDuration = 6.0f;
        static constexpr float pedestrianClearanceDuration = 2.0f;

        static float calculateGreenDuration(int waitingVehicles);

        State currentState;
        float activeGreenDuration = minimumGreenDuration;
    };
}
