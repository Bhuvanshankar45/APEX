#include "TrafficSystem/TrafficAndPedestrianSubsystem.h"

void UTrafficAndPedestrianSubsystem::SetTrafficDensity(float Density01)
{
    TrafficDensity = FMath::Clamp(Density01, 0.0f, 1.0f);
    const int32 TargetCount = FMath::RoundToInt(TrafficDensity * 64.0f);
    while (Agents.Num() > TargetCount)
    {
        Agents.Pop();
    }
    while (Agents.Num() < TargetCount)
    {
        FTrafficAgentState Agent;
        Agent.AgentId = Agents.Num() + 1;
        Agent.bIsPedestrian = (Agent.AgentId % 4 == 0);
        Agent.SpeedKmh = Agent.bIsPedestrian ? 5.0f : 65.0f;
        Agents.Add(Agent);
    }
}

void UTrafficAndPedestrianSubsystem::SetRaceCorridorSuppression(bool bSuppressInRaceCorridor, const FBox& CorridorBounds)
{
    bSuppressCorridor = bSuppressInRaceCorridor;
    ActiveCorridorBounds = CorridorBounds;
}

void UTrafficAndPedestrianSubsystem::StepSimulation(float DeltaSeconds, const FVector& FocusPlayerLocation)
{
    for (FTrafficAgentState& Agent : Agents)
    {
        const FVector Forward = Agent.Rotation.Vector();
        Agent.Location += Forward * (Agent.SpeedKmh / 3.6f) * 100.0f * DeltaSeconds;

        if (bSuppressCorridor && ActiveCorridorBounds.IsInside(Agent.Location))
        {
            // Relocate outside race corridor
            Agent.Location = FocusPlayerLocation + FVector(35000.0f, 35000.0f, 0.0f);
        }
    }
}
