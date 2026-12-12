#include "FluidNinjaWaterGrid.h"

bool FFluidNinjaWaterGrid::IsSolid(int32 X, int32 Y) const
{
    return X < 0 || Y < 0 || X >= Width || Y >= Height || Solid[Y * Width + X] != 0;
}

void FFluidNinjaWaterGrid::Initialize(int32 X, int32 Y, float DomainWidth, FVector4 WaterRect, const TArray<FVector4>& Obstacles)
{
    Width = FMath::Clamp(X, 16, 256); Height = FMath::Clamp(Y, 16, 256);
    CellSize = FMath::Max(0.1f, DomainWidth) / Width;
    const int32 Count = Width * Height;
    Mass.Init(0, Count); Solid.Init(0, Count); Pressure.Init(0, Count); NextPressure.Init(0, Count);
    U.Init(0, (Width + 1) * Height); V.Init(0, Width * (Height + 1));
    NextU = U; NextV = V; NextMass = Mass; Outgoing = Mass; Incoming = Mass;
    Markers.Reset(); ReferenceMass.Init(0, Count);
    Transfers.Reset(); Transfers.Reserve(2 * Count);
    auto Inside = [](FVector2D P, FVector4 R) { return P.X >= R.X && P.Y >= R.Y && P.X < R.Z && P.Y < R.W; };
    for (int32 J = 0; J < Height; ++J) for (int32 I = 0; I < Width; ++I)
    {
        const int32 K = J * Width + I;
        const FVector2D UV((I + 0.5) / Width, (J + 0.5) / Height);
        for (const FVector4& R : Obstacles) if (Inside(UV, R)) { Solid[K] = 1; break; }
        Mass[K] = !Solid[K] && Inside(UV, WaterRect) ? 1.0f : 0.0f;
    }
}

float FFluidNinjaWaterGrid::Sample(const TArray<float>& Field, int32 W, int32 H, float X, float Y) const
{
    X = FMath::Clamp(X, 0.f, float(W - 1)); Y = FMath::Clamp(Y, 0.f, float(H - 1));
    const int32 I = FMath::FloorToInt(X), J = FMath::FloorToInt(Y);
    const int32 R = FMath::Min(I + 1, W - 1), B = FMath::Min(J + 1, H - 1);
    return FMath::Lerp(FMath::Lerp(Field[J * W + I], Field[J * W + R], X - I), FMath::Lerp(Field[B * W + I], Field[B * W + R], X - I), Y - J);
}

void FFluidNinjaWaterGrid::Step(float Dt, float Gravity, float Damping, int32 Iterations)
{
    if (Width == 0 || Dt <= 0 || !FMath::IsFinite(Dt)) return;
    const float Rate = Dt / CellSize, MaxSpeed = 0.45f / Rate;
    const float Decay = FMath::Exp(-FMath::Max(0.f, Damping) * Dt);
    auto Wet = [&](int32 I, int32 J) { return !IsSolid(I, J) && Mass[J * Width + I] > 0.001f; };
    for (int32 J = 0; J < Height; ++J) for (int32 I = 0; I <= Width; ++I)
    {
        const int32 K = J * (Width + 1) + I;
        if (IsSolid(I - 1, J) || IsSolid(I, J) || (!Wet(I - 1, J) && !Wet(I, J))) { NextU[K] = 0; continue; }
        const float Vy = Sample(V, Width, Height + 1, I - 0.5f, J + 0.5f);
        NextU[K] = FMath::Clamp(Sample(U, Width + 1, Height, I - U[K] * Rate, J - Vy * Rate) * Decay, -MaxSpeed, MaxSpeed);
    }
    for (int32 J = 0; J <= Height; ++J) for (int32 I = 0; I < Width; ++I)
    {
        const int32 K = J * Width + I;
        if (IsSolid(I, J - 1) || IsSolid(I, J) || (!Wet(I, J - 1) && !Wet(I, J))) { NextV[K] = 0; continue; }
        const float Vx = Sample(U, Width + 1, Height, I + 0.5f, J - 0.5f);
        NextV[K] = FMath::Clamp((Sample(V, Width, Height + 1, I - Vx * Rate, J - V[K] * Rate) + Gravity * Dt) * Decay, -MaxSpeed, MaxSpeed);
    }
    Swap(U, NextU); Swap(V, NextV);
    Project(Rate, MaxSpeed, Iterations);
    // Each face transfer is applied with exactly equal loss/gain. Limit donors
    // and receivers, rather than clamping away excess mass after transport.
    Transfers.Reset(); Outgoing.Init(0, Mass.Num()); Incoming.Init(0, Mass.Num());
    auto Face = [&](int32 A, int32 B, float Velocity)
    {
        if (Solid[A] || Solid[B]) return;
        const int32 From = Velocity >= 0 ? A : B, To = Velocity >= 0 ? B : A;
        const float Amount = FMath::Abs(Velocity) * Rate * Mass[From];
        if (Amount > 0) { Transfers.Add({From, To, Amount}); Outgoing[From] += Amount; }
    };
    for (int32 J = 0; J < Height; ++J) for (int32 I = 0; I < Width; ++I)
    {
        const int32 K = J * Width + I;
        if (I + 1 < Width) Face(K, K + 1, U[J * (Width + 1) + I + 1]);
        if (J + 1 < Height) Face(K, K + Width, V[(J + 1) * Width + I]);
    }
    for (FTransfer& F : Transfers)
    {
        F.Amount *= FMath::Min(1.f, Mass[F.From] / FMath::Max(Outgoing[F.From], 1.e-12f));
        Incoming[F.To] += F.Amount;
    }
    NextMass = Mass;
    for (const FTransfer& F : Transfers)
    {
        const float Amount = F.Amount * FMath::Min(1.f, FMath::Max(0.f, 1.f - Mass[F.To]) / FMath::Max(Incoming[F.To], 1.e-12f));
        NextMass[F.From] -= Amount; NextMass[F.To] += Amount;
    }
    Swap(Mass, NextMass);
}

void FFluidNinjaWaterGrid::Inject(FVector2D UV, float RadiusUV, float FillDelta, FVector2D Velocity)
{
    if (!Width || !FMath::IsFinite(FillDelta) || UV.ContainsNaN() || Velocity.ContainsNaN()) return;
    const float Radius = FMath::Max(0.5f, RadiusUV * Width);
    const int32 MinX = FMath::Clamp(FMath::FloorToInt(UV.X * Width - Radius), 0, Width - 1);
    const int32 MaxX = FMath::Clamp(FMath::CeilToInt(UV.X * Width + Radius), 0, Width - 1);
    const int32 MinY = FMath::Clamp(FMath::FloorToInt(UV.Y * Height - Radius), 0, Height - 1);
    const int32 MaxY = FMath::Clamp(FMath::CeilToInt(UV.Y * Height + Radius), 0, Height - 1);
    for (int32 J = MinY; J <= MaxY; ++J) for (int32 I = MinX; I <= MaxX; ++I)
    {
        if (IsSolid(I, J)) continue;
        const float Distance = FVector2D(I + 0.5 - UV.X * Width, J + 0.5 - UV.Y * Height).Size();
        const float Weight = FMath::Clamp(1.f - Distance / Radius, 0.f, 1.f);
        if (Weight <= 0) continue;
        Mass[J * Width + I] = FMath::Clamp(Mass[J * Width + I] + FillDelta * Weight, 0.f, 1.f);
        U[J * (Width + 1) + I] += Velocity.X * Weight;
        U[J * (Width + 1) + I + 1] += Velocity.X * Weight;
        V[J * Width + I] += Velocity.Y * Weight;
        V[(J + 1) * Width + I] += Velocity.Y * Weight;
    }
}

double FFluidNinjaWaterGrid::TotalMass() const { double Total = 0; for (float M : Mass) Total += M; return Total; }

void FFluidNinjaWaterGrid::Project(float Rate, float MaxSpeed, int32 Iterations)
{
    auto Wet = [&](int32 I, int32 J) { return !IsSolid(I, J) && Mass[J * Width + I] > 0.001f; };
    // Pressure is zero in air; solid faces use zero normal velocity (Neumann).
    for (int32 K = 0; K < Pressure.Num(); ++K) Pressure[K] = 0;
    for (int32 Pass = 0; Pass < FMath::Clamp(Iterations, 1, 100); ++Pass)
    {
        for (int32 J = 0; J < Height; ++J) for (int32 I = 0; I < Width; ++I)
        {
            const int32 K = J * Width + I;
            if (!Wet(I, J)) { NextPressure[K] = 0; continue; }
            float Sum = 0; int32 Count = 0;
            auto Add = [&](int32 X, int32 Y) { if (!IsSolid(X, Y)) { ++Count; if (Wet(X, Y)) Sum += Pressure[Y * Width + X]; } };
            Add(I - 1, J); Add(I + 1, J); Add(I, J - 1); Add(I, J + 1);
            const float Div = U[J * (Width + 1) + I + 1] - U[J * (Width + 1) + I] + V[(J + 1) * Width + I] - V[J * Width + I];
            NextPressure[K] = Count ? (Sum - Div / Rate) / Count : 0;
        }
        Swap(Pressure, NextPressure);
    }
    for (int32 J = 0; J < Height; ++J) for (int32 I = 1; I < Width; ++I)
        if (!IsSolid(I - 1, J) && !IsSolid(I, J))
            U[J * (Width + 1) + I] = FMath::Clamp(U[J * (Width + 1) + I] - Rate * (Pressure[J * Width + I] - Pressure[J * Width + I - 1]), -MaxSpeed, MaxSpeed);
    for (int32 J = 1; J < Height; ++J) for (int32 I = 0; I < Width; ++I)
        if (!IsSolid(I, J - 1) && !IsSolid(I, J))
            V[J * Width + I] = FMath::Clamp(V[J * Width + I] - Rate * (Pressure[J * Width + I] - Pressure[(J - 1) * Width + I]), -MaxSpeed, MaxSpeed);

}
