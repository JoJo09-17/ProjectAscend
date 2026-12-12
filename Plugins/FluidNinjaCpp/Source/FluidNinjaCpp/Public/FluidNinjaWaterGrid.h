#pragma once
#include "CoreMinimal.h"

// CPU reference solver: staggered velocities, free-surface pressure and bounded
// conservative face transfers. No per-frame UObject access or physics mutation.
struct FLUIDNINJACPP_API FFluidNinjaWaterGrid
{
    int32 Width = 0, Height = 0;
    float CellSize = 0.02f;
    TArray<float> Mass, U, V, Pressure;
    TArray<uint8> Solid;
    void Initialize(int32 X, int32 Y, float DomainWidth, FVector4 WaterRect, const TArray<FVector4>& Obstacles);
    void Step(float Dt, float Gravity, float Damping, int32 Iterations);
    void StepFlip(float Dt, float Gravity, float Damping, int32 Iterations, float Blend, float Lifetime);
    void Inject(FVector2D UV, float RadiusUV, float FillDelta, FVector2D VelocityMetersPerSecond);
    double TotalMass() const;
    bool IsSolid(int32 X, int32 Y) const;
private:
    struct FMarker { FVector2f Position, Velocity; float Weight, Age; };
    TArray<FMarker> Markers;
    TArray<float> WeightU, WeightV, ReferenceMass;
    void Project(float Rate, float MaxSpeed, int32 Iterations);
    TArray<float> NextPressure, NextU, NextV, Outgoing, Incoming, NextMass;
    struct FTransfer { int32 From, To; float Amount; };
    TArray<FTransfer> Transfers;
    float Sample(const TArray<float>& Field, int32 W, int32 H, float X, float Y) const;
};
