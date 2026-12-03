#include "VehicleAssets.h"

#include <iostream>

bool VehicleAssets::load(const std::string& modelDirectory)
{
    if (!sedanModel.load(modelDirectory + "sedan.glb"))
    {
        std::cerr << "Failed to load sedan\n";
        shutdown();
        return false;
    }

    if (!suvModel.load(modelDirectory + "suv.glb"))
    {
        std::cerr << "Failed to load SUV\n";
        shutdown();
        return false;
    }

    if (!taxiModel.load(modelDirectory + "taxi.glb"))
    {
        std::cerr << "Failed to load taxi\n";
        shutdown();
        return false;
    }

    if (!ambulanceModel.load(modelDirectory + "ambulance.glb"))
    {
        std::cerr << "Failed to load ambulance\n";
        shutdown();
        return false;
    }

    return true;
}

void VehicleAssets::shutdown()
{
    sedanModel.shutdown();
    suvModel.shutdown();
    taxiModel.shutdown();
    ambulanceModel.shutdown();
}

VehicleModel& VehicleAssets::sedan() { return sedanModel; }
VehicleModel& VehicleAssets::suv() { return suvModel; }
VehicleModel& VehicleAssets::taxi() { return taxiModel; }
VehicleModel& VehicleAssets::ambulance() { return ambulanceModel; }

std::array<VehicleModel*, 4> VehicleAssets::models()
{
    return { &sedanModel, &suvModel, &taxiModel, &ambulanceModel };
}
