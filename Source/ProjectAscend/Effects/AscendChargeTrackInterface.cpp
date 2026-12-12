#include "Effects/AscendChargeTrackInterface.h"
#include "NiagaraDataInterfaceUtilities.h"

#if WITH_EDITORONLY_DATA
void UAscendChargeTrackInterface::GetFunctionsInternal(TArray<FNiagaraFunctionSignature>& Out) const
{
    FNiagaraFunctionSignature& Sig = Out.AddDefaulted_GetRef();
    Sig.Name = TEXT("AdvanceTrack");
    Sig.bMemberFunction = true;
    Sig.bSupportsGPU = false;
    Sig.bWriteFunction = true;
    Sig.bRequiresContext = false;
    Sig.bRequiresExecPin = true;
    Sig.Inputs.Emplace(FNiagaraTypeDefinition(GetClass()), TEXT("Tracks"));
    Sig.Inputs.Emplace(FNiagaraTypeDefinition::GetIntDef(), TEXT("ParticleId"));
    Sig.Outputs.Emplace(FNiagaraTypeDefinition::GetPositionDef(), TEXT("WorldPosition"));
    Sig.Outputs.Emplace(FNiagaraTypeDefinition::GetVec3Def(), TEXT("WorldVelocity"));
}
#endif

void UAscendChargeTrackInterface::GetVMExternalFunction(const FVMExternalFunctionBindingInfo& Info, void*, FVMExternalFunction& Out)
{
    if (Info.Name == TEXT("AdvanceTrack"))
        Out = FVMExternalFunction::CreateUObject(this, &ThisClass::AdvanceTrack);
}

void UAscendChargeTrackInterface::AdvanceTrack(FVectorVMExternalFunctionContext& Context)
{
    FNDIInputParam<int32> Id(Context);
    FNDIOutputParam<FVector3f> Position(Context), Velocity(Context);
    constexpr double PulsesPerSecond = 1.85;
    constexpr double Angles[] = {-32., 59., -169.};
    constexpr double Reach[] = {.96, 1., .88};
    for (int32 Lane = 0; Lane < Context.GetNumInstances(); ++Lane)
    {
        const int32 Index = FMath::Max(0, Id.GetAndAdvance()) % ParticleCount;
        FTrack& Track = Tracks[Index];
        if (!Track.bSampled)
        {
            const int32 Stream = Index % 3;
            const double Offset = double(Stream) / 3 + (Index == 3 ? .055 : 0.);
            const double Phase = FMath::Frac(Age * PulsesPerSecond + Offset);
            const double Last = FMath::Frac(Before * PulsesPerSecond + Offset);
            const bool NewPulse = !Track.bInitialized || Before == 0. || FMath::FloorToDouble(Age*PulsesPerSecond+Offset) != FMath::FloorToDouble(Before*PulsesPerSecond+Offset);
            if (NewPulse) Track.Origin = Tip;
            auto Point = [&](double T)
            {
                const double Ingress = FMath::SmoothStep(0., .52, T);
                const double Turn = FMath::Clamp((T-.52)/.48, 0., 1.);
                const double Angle = FMath::DegreesToRadians(Angles[Stream]) + T * 2.1 + Turn * 2.*UE_PI;
                const FVector Direction = Track.Origin.GetUnitAxis(EAxis::X)*FMath::Cos(Angle) + Track.Origin.GetUnitAxis(EAxis::Y)*FMath::Sin(Angle);
                const double Distance = FMath::Lerp(ReachCm * Reach[Stream], CoreCm * .62, Ingress);
                return FMath::Lerp(Track.Origin.GetLocation(),Tip.GetLocation(),Ingress) + Direction * Distance;
            };
            Track.Previous = NewPulse ? Point(Before == 0. ? Last : 0.) : Track.Head;
            Track.Head = Point(Phase);
            Track.bInitialized = true;
            Track.WidthFactor = 1.f - .34f * FMath::Square(float(Phase)) + .75f * FMath::SmoothStep(.50f,.65f,float(Phase));
            Track.bSampled = true;
        }
        Position.SetAndAdvance(FVector3f(Track.Head));
        Velocity.SetAndAdvance(FVector3f((Track.Head-Track.Previous)/FMath::Max(Age-Before, UE_SMALL_NUMBER)));
    }
}
