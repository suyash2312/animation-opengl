#include "TrafficSpawner.h"

#include "TrafficSimulation.h"
#include "../VehicleModel.h"

#include <cstddef>

void TrafficSpawner::update(
    float deltaTime,
    bool densityControlEnabled,
    int trafficDensity,
    const std::array<VehicleModel*, 4>& models,
    const std::array<std::vector<TrafficSimulation::TrafficVehicle>*, 4>& lanes,
    float roadLimit,
    float minimumGap)
{
    // Keep the timer advancing even before density control is enabled,
    // matching the original main-loop behaviour.
    spawnElapsed += deltaTime;

    if (!densityControlEnabled || spawnElapsed < 1.4f)
        return;

    spawnElapsed = 0.0f;
    const std::size_t targetCount = static_cast<std::size_t>(2 + trafficDensity);

    const bool positiveDirection[4] = { true, false, true, false };

    for (std::size_t laneIndex = 0; laneIndex < lanes.size(); ++laneIndex)
    {
        auto& lane = *lanes[laneIndex];

        if (lane.size() >= targetCount)
            continue;

        float position = positiveDirection[laneIndex]
            ? -roadLimit - minimumGap
            : roadLimit + minimumGap;

        if (!lane.empty())
        {
            position = positiveDirection[laneIndex]
                ? lane.back().position - minimumGap
                : lane.back().position + minimumGap;
        }

        lane.push_back({
            position,
            models[(lane.size() + laneIndex) % models.size()],
            { 1.0f, 1.0f, 1.0f }
            });
    }
}
