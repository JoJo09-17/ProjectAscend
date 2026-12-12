#include "FluidNinjaWaterGrid.h"

namespace
{
void ScatterFace(TArray<float>& Momentum, TArray<float>& Weight, int32 W, int32 H,
    float X, float Y, float Mass, float Speed)
{
    X = FMath::Clamp(X, 0.f, float(W - 1));
    Y = FMath::Clamp(Y, 0.f, float(H - 1));
    const int32 I = int32(X), J = int32(Y);
    for (int32 B = 0; B < 2; ++B)
    {
        for (int32 A = 0; A < 2; ++A)
        {
            const float Contribution = Mass * (A ? X-I : 1-(X-I)) * (B ? Y-J : 1-(Y-J));
            const int32 K = FMath::Min(J+B,H-1)*W + FMath::Min(I+A,W-1);
            Momentum[K] += Contribution * Speed;
            Weight[K] += Contribution;
        }
    }
}
}

void FFluidNinjaWaterGrid::StepFlip(float Dt, float Gravity, float Damping, int32 Iterations, float Blend, float Lifetime)
{
    if (!Width || !(Dt > 0) || !FMath::IsFinite(Dt)) return;
    const float Rate = Dt / CellSize, Limit = .45f / Rate;
    const float Decay = FMath::Exp(-FMath::Max(0.f,Damping)*Dt);
    Blend = FMath::Clamp(Blend,0.f,1.f);
    Lifetime = FMath::Max(.05f,Lifetime);
    auto Cell = [&](FVector2f P){ return int32(P.Y)*Width + int32(P.X); };
    // Convert brush additions/removals into marker mass. Reuse existing markers in
    // occupied cells to keep a stationary source bounded.
    for (FMarker& P : Markers)
    {
        const int32 K = Cell(P.Position);
        if (Mass[K] > ReferenceMass[K]) P.Age = 0;
        if (ReferenceMass[K] > 0) P.Weight *= Mass[K]/ReferenceMass[K];
    }
    for (int32 K=0; K<Mass.Num(); ++K)
    {
        if (ReferenceMass[K] > 0 || Mass[K] <= 0 || Solid[K]) continue;
        for (int32 N=0; N<4; ++N)
        {
            const FVector2f Pos(K%Width+.25f+.5f*(N%2), K/Width+.25f+.5f*(N/2));
            Markers.Add({Pos,FVector2f::ZeroVector,Mass[K]*.25f,0.f});
        }
    }
    Markers.RemoveAll([&](const FMarker& P){return P.Weight<=0 || P.Age>=Lifetime;});
    // Preserve impulses written by Inject and the world wind bridge since last step.
    for (int32 K=0; K<U.Num(); ++K) U[K]-=NextU[K];
    for (int32 K=0; K<V.Num(); ++K) V[K]-=NextV[K];
    NextU.Init(0,U.Num()); NextV.Init(0,V.Num());
    WeightU.Init(0,U.Num()); WeightV.Init(0,V.Num());
    for (FMarker& P : Markers)
    {
        P.Velocity *= Decay;
        ScatterFace(NextU,WeightU,Width+1,Height,P.Position.X,P.Position.Y-.5f,P.Weight,P.Velocity.X);
        ScatterFace(NextV,WeightV,Width,Height+1,P.Position.X-.5f,P.Position.Y,P.Weight,P.Velocity.Y);
    }
    for (int32 K=0; K<U.Num(); ++K)
    {
        const int32 X=K%(Width+1), Y=K/(Width+1);
        NextU[K]=WeightU[K]>0 ? NextU[K]/WeightU[K] : 0;
        U[K]=IsSolid(X-1,Y)||IsSolid(X,Y)||WeightU[K]<=0 ? 0 : FMath::Clamp(NextU[K]+U[K],-Limit,Limit);
    }
    for (int32 K=0; K<V.Num(); ++K)
    {
        const int32 X=K%Width, Y=K/Width;
        NextV[K]=WeightV[K]>0 ? NextV[K]/WeightV[K] : 0;
        V[K]=IsSolid(X,Y-1)||IsSolid(X,Y)||WeightV[K]<=0 ? 0 : FMath::Clamp(NextV[K]+V[K]+Gravity*Dt,-Limit,Limit);
    }
    Project(Rate,Limit,Iterations);
    Mass.Init(0,Width*Height);
    for (FMarker& P : Markers)
    {
        const float X=P.Position.X,Y=P.Position.Y;
        const FVector2f Flow(Sample(U,Width+1,Height,X,Y-.5f),Sample(V,Width,Height+1,X-.5f,Y));
        const FVector2f Before(Sample(NextU,Width+1,Height,X,Y-.5f),Sample(NextV,Width,Height+1,X-.5f,Y));
        P.Velocity=Flow+Blend*(P.Velocity-Before);
        P.Velocity.X=FMath::Clamp(P.Velocity.X,-Limit,Limit);
        P.Velocity.Y=FMath::Clamp(P.Velocity.Y,-Limit,Limit);
        const FVector2f Target=P.Position+Flow*Rate;
        if (!IsSolid(FMath::FloorToInt(Target.X),int32(Y))) P.Position.X=Target.X;
        else P.Velocity.X=0;
        if (!IsSolid(int32(P.Position.X),FMath::FloorToInt(Target.Y))) P.Position.Y=Target.Y;
        else P.Velocity.Y=0;
        const float Remaining=Lifetime-P.Age;
        if (Remaining < Lifetime*.4f+Dt)
            P.Weight*=FMath::Clamp((Remaining-Dt)/FMath::Min(Remaining,Lifetime*.4f),0.f,1.f);
        P.Age+=Dt;
        Mass[Cell(P.Position)]+=P.Weight;
    }
    ReferenceMass=Mass;
    NextU=U; NextV=V;
}
