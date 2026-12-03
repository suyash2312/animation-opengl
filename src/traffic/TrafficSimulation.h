#pragma once

#include <vector>

#include <glm/glm.hpp>

class VehicleModel;

namespace TrafficSimulation
{
    // A vehicle travelling along one of the four straight approaches.
    struct TrafficVehicle
    {
        float position;
        VehicleModel* model;
        glm::vec3 tint;
        float waitingTime = 0.0f;
    };

    // A vehicle physically following a semicircular U-turn.
    // axis == 0: east/west road ends (X-Z plane).
    // axis == 1: north/south road ends (Z-X plane).
    struct TurningVehicle
    {
        TrafficVehicle vehicle;
        int axis;
        float center;
        float angle;
        float startAngle;
        int targetLane; // 0 east, 1 west, 2 north, 3 south
    };

    void updateQueue(
        std::vector<TrafficVehicle>& vehicles,
        std::vector<TurningVehicle>& turningVehicles,
        int axis,
        int targetLane,
        float direction,
        bool green,
        float stopLine,
        float deltaTime,
        float speed,
        float minimumGap,
        float roadLimit,
        float turnRadius);

    void updateTurningVehicles(
        std::vector<TurningVehicle>& turningVehicles,
        std::vector<TrafficVehicle>& eastboundVehicles,
        std::vector<TrafficVehicle>& westboundVehicles,
        std::vector<TrafficVehicle>& northboundVehicles,
        std::vector<TrafficVehicle>& southboundVehicles,
        float deltaTime,
        float speed,
        float turnRadius,
        float minimumGap,
        int& completedVehicles,
        float& totalCompletedWaitTime);

    bool axisIntersectionIsClear(
        const std::vector<TrafficVehicle>& positiveDirectionVehicles,
        const std::vector<TrafficVehicle>& negativeDirectionVehicles,
        float conflictHalfLength);

    int countWaitingCars(
        const std::vector<TrafficVehicle>& vehicles,
        float direction,
        float stopLine,
        float detectionDistance);
}
