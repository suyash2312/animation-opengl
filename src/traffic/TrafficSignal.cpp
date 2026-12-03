#include "TrafficSignal.h"

#include <algorithm>

namespace TrafficSignal
{
    float State::remainingTime() const
    {
        return std::max(0.0f, currentPhaseDuration - phaseElapsed);
    }

    float Controller::calculateGreenDuration(int waitingVehicles)
    {
        const float duration = baseGreenDuration +
            secondsPerWaitingVehicle * static_cast<float>(waitingVehicles);

        return std::clamp(
            duration, minimumGreenDuration, maximumGreenDuration);
    }

    void Controller::initialize(int initialHorizontalDemand)
    {
        currentState = State{};
        activeGreenDuration = calculateGreenDuration(initialHorizontalDemand);
    }

    const State& Controller::update(
        float deltaTime,
        int horizontalDemand,
        int verticalDemand,
        bool horizontalIntersectionClear,
        bool verticalIntersectionClear)
    {
        currentState.phaseElapsed += deltaTime;

        if (currentState.phase == 0 || currentState.phase == 3)
            currentState.currentPhaseDuration = activeGreenDuration;
        else if (currentState.phase == 1 || currentState.phase == 4)
            currentState.currentPhaseDuration = yellowDuration;
        else if (currentState.phase == 2 || currentState.phase == 5)
            currentState.currentPhaseDuration = allRedDuration;
        else if (currentState.phase == 6)
            currentState.currentPhaseDuration = pedestrianWalkDuration;
        else
            currentState.currentPhaseDuration = pedestrianClearanceDuration;

        bool mayAdvancePhase =
            currentState.phaseElapsed >= currentState.currentPhaseDuration;

        if (currentState.phase == 2 && !horizontalIntersectionClear)
            mayAdvancePhase = false;

        if (currentState.phase == 5 && !verticalIntersectionClear)
            mayAdvancePhase = false;

        if (currentState.phase == 6 &&
            (!horizontalIntersectionClear || !verticalIntersectionClear))
        {
            mayAdvancePhase = false;
        }

        if (mayAdvancePhase)
        {
            currentState.phaseElapsed = 0.0f;
            currentState.phase = (currentState.phase + 1) % 8;

            if (currentState.phase == 6)
                currentState.pedestrianProgress = 0.0f;

            if (currentState.phase == 0)
                activeGreenDuration = calculateGreenDuration(horizontalDemand);
            else if (currentState.phase == 3)
                activeGreenDuration = calculateGreenDuration(verticalDemand);
        }

        currentState.horizontalSignal = 0;
        currentState.verticalSignal = 0;

        if (currentState.phase == 0)
            currentState.horizontalSignal = 2;
        else if (currentState.phase == 1)
            currentState.horizontalSignal = 1;
        else if (currentState.phase == 3)
            currentState.verticalSignal = 2;
        else if (currentState.phase == 4)
            currentState.verticalSignal = 1;

        currentState.pedestrianWalk = (currentState.phase == 6);

        if (currentState.pedestrianWalk)
        {
            currentState.pedestrianProgress = std::min(
                1.0f, currentState.pedestrianProgress + deltaTime / 5.0f);
        }

        return currentState;
    }

    const State& Controller::state() const
    {
        return currentState;
    }
}
