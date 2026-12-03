#include "TrafficSimulation.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace TrafficSimulation
{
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
        float turnRadius)
    {
        for (std::size_t i = 0; i < vehicles.size(); ++i)
        {
            const float currentPosition = vehicles[i].position;
            float desiredPosition = currentPosition + direction * speed * deltaTime;

            const bool hasNotCrossedStopLine = direction > 0.0f
                ? currentPosition <= stopLine
                : currentPosition >= stopLine;

            if (!green && hasNotCrossedStopLine)
            {
                if (direction > 0.0f)
                    desiredPosition = std::min(desiredPosition, stopLine);
                else
                    desiredPosition = std::max(desiredPosition, stopLine);
            }

            if (i > 0)
            {
                const float carAhead = vehicles[i - 1].position;
                if (direction > 0.0f)
                    desiredPosition = std::min(desiredPosition, carAhead - minimumGap);
                else
                    desiredPosition = std::max(desiredPosition, carAhead + minimumGap);
            }

            const float intendedMovement = speed * deltaTime;
            const float actualMovement = std::abs(desiredPosition - currentPosition);

            if (actualMovement + 0.0001f < intendedMovement)
                vehicles[i].waitingTime += deltaTime;

            vehicles[i].position = desiredPosition;
        }

        // Start the U-turn before the road edge. The semicircle fits between
        // the two lane centerlines and stays within the existing road boundary.
        const float turnStart = direction > 0.0f
            ? roadLimit - turnRadius
            : -roadLimit + turnRadius;

        while (!vehicles.empty())
        {
            const bool reachedTurn = direction > 0.0f
                ? vehicles.front().position >= turnStart
                : vehicles.front().position <= turnStart;

            if (!reachedTurn)
                break;

            TrafficVehicle vehicle = vehicles.front();
            vehicles.erase(vehicles.begin());

            const float startAngle = axis == 0
                ? (direction > 0.0f ? -1.57079632679f : 1.57079632679f)
                : (direction > 0.0f ? 0.0f : 3.14159265359f);

            turningVehicles.push_back({
                vehicle,
                axis,
                turnStart,
                startAngle,
                startAngle,
                targetLane
                });
        }
    }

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
        float& totalCompletedWaitTime)
    {
        std::vector<TrafficVehicle>* lanes[] = {
            &eastboundVehicles,
            &westboundVehicles,
            &northboundVehicles,
            &southboundVehicles
        };

        for (std::size_t i = 0; i < turningVehicles.size();)
        {
            TurningVehicle& turning = turningVehicles[i];
            const float endAngle = turning.startAngle + 3.14159265359f;
            turning.angle = std::min(
                turning.angle + (speed / turnRadius) * deltaTime,
                endAngle);

            if (turning.angle < endAngle - 0.0001f)
            {
                ++i;
                continue;
            }

            std::vector<TrafficVehicle>& target = *lanes[turning.targetLane];
            const float targetDirection =
                (turning.targetLane == 0 || turning.targetLane == 2) ? 1.0f : -1.0f;
            const float exitPosition = turning.center;

            bool enoughSpace = target.empty();
            if (!target.empty())
            {
                const float lastPosition = target.back().position;
                enoughSpace = targetDirection > 0.0f
                    ? (lastPosition - exitPosition >= minimumGap)
                    : (exitPosition - lastPosition >= minimumGap);
            }

            // Wait at the end of the turn until the opposing lane has room.
            if (!enoughSpace)
            {
                ++i;
                continue;
            }

            TrafficVehicle vehicle = turning.vehicle;
            vehicle.position = exitPosition;

            // Count a completed intersection traversal and retain its accumulated delay.
            ++completedVehicles;
            totalCompletedWaitTime += vehicle.waitingTime;
            vehicle.waitingTime = 0.0f;

            target.push_back(vehicle);
            turningVehicles.erase(turningVehicles.begin() + static_cast<std::ptrdiff_t>(i));
        }
    }

    bool axisIntersectionIsClear(
        const std::vector<TrafficVehicle>& positiveDirectionVehicles,
        const std::vector<TrafficVehicle>& negativeDirectionVehicles,
        float conflictHalfLength)
    {
        auto queueIsClear = [&](const std::vector<TrafficVehicle>& vehicles)
            {
                for (const TrafficVehicle& vehicle : vehicles)
                {
                    if (std::abs(vehicle.position) <= conflictHalfLength)
                        return false;
                }

                return true;
            };

        return queueIsClear(positiveDirectionVehicles) &&
            queueIsClear(negativeDirectionVehicles);
    }

    int countWaitingCars(
        const std::vector<TrafficVehicle>& vehicles,
        float direction,
        float stopLine,
        float detectionDistance)
    {
        int count = 0;

        for (const TrafficVehicle& vehicle : vehicles)
        {
            const float position = vehicle.position;

            const bool inApproachZone = direction > 0.0f
                ? (position <= stopLine &&
                    position >= stopLine - detectionDistance)
                : (position >= stopLine &&
                    position <= stopLine + detectionDistance);

            if (inApproachZone)
                ++count;
        }

        return count;
    }


} // namespace TrafficSimulation
