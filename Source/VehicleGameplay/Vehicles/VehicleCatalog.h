#pragma once

/**
 * VehicleCatalog.h
 * Registry of all 6+ playable AAA vehicles covering Supercar, Hypercar, SportsCar,
 * MuscleCar, DriftCar, and RacingCar classes, plus dynamic performance stat calculation.
 */

#include "VehicleDefinition.h"

namespace ApexVehicle
{

class VEH_API FVehicleCatalog
{
public:
    static const std::vector<FVehicleDefinition>& GetAllVehicles();
    static const FVehicleDefinition* FindById(const std::string& VehicleId);
    static std::vector<const FVehicleDefinition*> GetByClass(EVehicleClass ClassFilter);
    static std::string GetClassDisplayName(EVehicleClass VehicleClass);
    static FVehiclePerformanceStats ComputeBaseStats(const FVehicleDefinition& Def);
};

} // namespace ApexVehicle
