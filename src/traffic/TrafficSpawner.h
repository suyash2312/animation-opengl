#pragma once

#include <array>
#include <vector>

class VehicleModel;

namespace TrafficSimulation
{
    struct TrafficVehicle;
}

class TrafficSpawner
{
public:
    void update(
        float deltaTime,
        bool densityControlEnabled,
        int trafficDensity,
        const std::array<VehicleModel*, 4>& models,
        const std::array<std::vector<TrafficSimulation::TrafficVehicle>*, 4>& lanes,
        float roadLimit,
        float minimumGap);

private:
    float spawnElapsed = 0.0f;
};
