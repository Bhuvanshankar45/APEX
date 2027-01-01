#include "World/OpenWorldRegionManager.h"
#include "WorldAndMultiplayerModule.h"

void UOpenWorldRegionManager::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    RegisterDefaultApexHorizonRegions();
}

void UOpenWorldRegionManager::RegisterDefaultApexHorizonRegions()
{
    Regions.Empty();
    auto Add = [this](const FString& Id, const FString& Name, EWorldBiome Biome, const FVector& Min, const FVector& Max, bool bHidden = false)
    {
        FWorldRegionDescriptor Desc;
        Desc.RegionId = Id;
        Desc.DisplayName = FText::FromString(Name);
        Desc.Biome = Biome;
        Desc.Bounds = FBox(Min, Max);
        Desc.bIsHiddenRoute = bHidden;
        Desc.bDiscovered = !bHidden && (Biome == EWorldBiome::ModernCity);
        Regions.Add(Desc);
    };

    Add(TEXT("reg_city"), TEXT("Downtown Horizon"), EWorldBiome::ModernCity, FVector(-200000, -200000, -5000), FVector(200000, 200000, 50000));
    Add(TEXT("reg_skyscrapers"), TEXT("Apex Financial Towers"), EWorldBiome::SkyscraperDistrict, FVector(-100000, 200000, -5000), FVector(150000, 400000, 80000));
    Add(TEXT("reg_highway"), TEXT("Interstate 101 Ring"), EWorldBiome::Highways, FVector(-500000, -500000, -5000), FVector(500000, -200000, 30000));
    Add(TEXT("reg_expressway"), TEXT("Metro Skyway Expressway"), EWorldBiome::Expressways, FVector(200000, -200000, -5000), FVector(500000, 200000, 40000));
    Add(TEXT("reg_mountain"), TEXT("Serpent Peak Touge"), EWorldBiome::MountainRoads, FVector(-600000, 200000, 5000), FVector(-200000, 700000, 120000));
    Add(TEXT("reg_desert"), TEXT("Redstone Mesa"), EWorldBiome::DesertRoads, FVector(500000, -600000, -5000), FVector(1100000, 0, 40000));
    Add(TEXT("reg_beach"), TEXT("Azure Coastline"), EWorldBiome::BeachRoads, FVector(-600000, -800000, -5000), FVector(200000, -500000, 20000));
    Add(TEXT("reg_countryside"), TEXT("Emerald Valley"), EWorldBiome::Countryside, FVector(200000, 200000, -5000), FVector(800000, 800000, 40000));
    Add(TEXT("reg_bridges"), TEXT("Bayfront Suspension & Sub-Harbor Tunnel"), EWorldBiome::BridgesAndTunnels, FVector(-250000, -500000, -15000), FVector(250000, -400000, 35000));
    Add(TEXT("reg_industrial"), TEXT("Port Foundry & Docks"), EWorldBiome::IndustrialAreas, FVector(-500000, -200000, -5000), FVector(-200000, 200000, 35000));
    Add(TEXT("reg_circuit"), TEXT("Apex International GP Circuit"), EWorldBiome::ProfessionalCircuit, FVector(500000, 200000, -5000), FVector(900000, 600000, 30000));
    Add(TEXT("reg_underground"), TEXT("Sub-Level 4 Underground"), EWorldBiome::UndergroundStreetRacing, FVector(-150000, -150000, -30000), FVector(150000, 150000, -5000));
    Add(TEXT("reg_hidden_canyon"), TEXT("Smuggler's Canyon Pass"), EWorldBiome::HiddenRacingRoutes, FVector(550000, -300000, 0), FVector(750000, -100000, 50000), true);

    UE_LOG(LogWorldAndMultiplayer, Log, TEXT("Registered %d open-world regions."), Regions.Num());
}

bool UOpenWorldRegionManager::GetRegionAtLocation(const FVector& WorldLocation, FWorldRegionDescriptor& OutRegion) const
{
    for (const FWorldRegionDescriptor& Region : Regions)
    {
        if (Region.Bounds.IsInside(WorldLocation))
        {
            OutRegion = Region;
            return true;
        }
    }
    return false;
}

bool UOpenWorldRegionManager::MarkRegionDiscovered(const FString& RegionId)
{
    for (FWorldRegionDescriptor& Region : Regions)
    {
        if (Region.RegionId == RegionId && !Region.bDiscovered)
        {
            Region.bDiscovered = true;
            OnRegionDiscovered.Broadcast(RegionId, GetExplorationPercentage());
            return true;
        }
    }
    return false;
}

float UOpenWorldRegionManager::GetExplorationPercentage() const
{
    if (Regions.Num() == 0) return 0.0f;
    int32 DiscoveredCount = 0;
    for (const FWorldRegionDescriptor& R : Regions)
    {
        if (R.bDiscovered) ++DiscoveredCount;
    }
    return (static_cast<float>(DiscoveredCount) / static_cast<float>(Regions.Num())) * 100.0f;
}
