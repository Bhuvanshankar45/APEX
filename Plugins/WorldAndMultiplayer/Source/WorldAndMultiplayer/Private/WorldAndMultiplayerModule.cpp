#include "WorldAndMultiplayerModule.h"

DEFINE_LOG_CATEGORY(LogWorldAndMultiplayer);

void FWorldAndMultiplayerModule::StartupModule()
{
    UE_LOG(LogWorldAndMultiplayer, Log, TEXT("WorldAndMultiplayer module initialized."));
}

void FWorldAndMultiplayerModule::ShutdownModule()
{
    UE_LOG(LogWorldAndMultiplayer, Log, TEXT("WorldAndMultiplayer module shut down."));
}

IMPLEMENT_MODULE(FWorldAndMultiplayerModule, WorldAndMultiplayer)
