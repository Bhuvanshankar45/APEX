#include "RaceManager/AIRacingOpponentController.h"

void AAIRacingOpponentController::SetDifficulty(EAIDifficulty InDifficulty)
{
    Difficulty = InDifficulty;
    switch (Difficulty)
    {
    case EAIDifficulty::Rookie:   BaseSkillMultiplier = 0.72f; break;
    case EAIDifficulty::Pro:      BaseSkillMultiplier = 0.88f; break;
    case EAIDifficulty::Expert:   BaseSkillMultiplier = 0.96f; break;
    case EAIDifficulty::Legend:   BaseSkillMultiplier = 1.03f; break;
    case EAIDifficulty::Adaptive: BaseSkillMultiplier = 0.90f; break;
    }
}

void AAIRacingOpponentController::SetRacingLineWaypoints(const TArray<FVector>& InWaypoints)
{
    RacingLine = InWaypoints;
    CurrentWaypointIdx = 0;
}

FVehicleNetworkState AAIRacingOpponentController::ComputeAISteeringAndThrottle(
    const FVector& CurrentPos,
    const FRotator& CurrentRot,
    float CurrentSpeedKmh,
    const TArray<FVector>& NearbyOpponentPositions,
    float PlayerGapMeters)
{
    FVehicleNetworkState Out;
    Out.Position = CurrentPos;
    Out.Rotation = CurrentRot;
    Out.Speed = CurrentSpeedKmh;

    if (RacingLine.Num() == 0) return Out;

    FVector Target = RacingLine[CurrentWaypointIdx];
    if (FVector::Dist2D(CurrentPos, Target) < 1800.0f)
    {
        CurrentWaypointIdx = (CurrentWaypointIdx + 1) % RacingLine.Num();
        Target = RacingLine[CurrentWaypointIdx];
    }

    // Collision avoidance & overtaking lateral offset
    FVector AvoidanceOffset = FVector::ZeroVector;
    const FVector RightVec = CurrentRot.Quaternion().GetRightVector();
    for (const FVector& Other : NearbyOpponentPositions)
    {
        const float D = FVector::Dist(CurrentPos, Other);
        if (D > 10.0f && D < 900.0f)
        {
            const float SideSign = (FVector::DotProduct(Other - CurrentPos, RightVec) >= 0.0f) ? -1.0f : 1.0f;
            AvoidanceOffset += RightVec * SideSign * 450.0f;
        }
    }

    const FVector DesiredDir = ((Target + AvoidanceOffset) - CurrentPos).GetSafeNormal2D();
    const FVector ForwardDir = CurrentRot.Vector().GetSafeNormal2D();
    const float CrossZ = FVector::CrossProduct(ForwardDir, DesiredDir).Z;
    const float Dot = FVector::DotProduct(ForwardDir, DesiredDir);

    Out.Steering = FMath::Clamp(CrossZ * 2.2f, -1.0f, 1.0f);

    // Cornering & braking modulation
    const float CornerFactor = FMath::Clamp((Dot + 1.0f) * 0.5f, 0.25f, 1.0f);
    float Skill = BaseSkillMultiplier;
    if (Difficulty == EAIDifficulty::Adaptive)
    {
        // Rubber-band gently if far behind or ahead
        Skill = FMath::Clamp(0.90f - (PlayerGapMeters * 0.0015f), 0.78f, 1.04f);
    }

    const float TargetSpeedKmh = 290.0f * CornerFactor * Skill;
    if (CurrentSpeedKmh > TargetSpeedKmh + 15.0f)
    {
        Out.Throttle = 0.0f;
        Out.Brake = FMath::Clamp((CurrentSpeedKmh - TargetSpeedKmh) / 80.0f, 0.2f, 1.0f);
    }
    else
    {
        Out.Throttle = FMath::Clamp(0.65f + 0.35f * Skill, 0.0f, 1.0f);
        Out.Brake = 0.0f;
        Out.bNitroActive = (Dot > 0.97f && CurrentSpeedKmh > 140.0f && Skill >= 0.95f);
    }
    return Out;
}
