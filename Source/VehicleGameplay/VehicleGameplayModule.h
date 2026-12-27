#pragma once

#include "Modules/ModuleManager.h"

class FVehicleGameplayModule : public IModuleInterface
{
public:
    virtual void StartupModule() override;
    virtual void ShutdownModule() override;
};
