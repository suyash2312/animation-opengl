#pragma once

#include "../VehicleModel.h"

#include <array>
#include <string>

class VehicleAssets
{
public:
    bool load(const std::string& modelDirectory);
    void shutdown();

    VehicleModel& sedan();
    VehicleModel& suv();
    VehicleModel& taxi();
    VehicleModel& ambulance();

    std::array<VehicleModel*, 4> models();

private:
    VehicleModel sedanModel;
    VehicleModel suvModel;
    VehicleModel taxiModel;
    VehicleModel ambulanceModel;
};
