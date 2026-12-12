#include "AscendWindNinjaBridge.h"
#include "AscendWindMotorComponent.h"
#include "AscendWindWorldSubsystem.h"
#include "AscendWindRenderer.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarWindNinja(TEXT("r.Wind.Ninja"), 1,
    TEXT("Enable registered wind motors in FluidNinjaCpp canvases."), ECVF_Default);

void GatherAscendWindMotorsForCanvas(UWorld* World, const FBox& CanvasBounds, float DeltaSeconds,
    TArray<FAscendWindMotorGPU>& OutMotors)
{
    OutMotors.Reset();
    const IConsoleVariable* Enabled = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Wind.Enabled"));
    const IConsoleVariable* Injection = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Wind.Injection"));
    if (!World || World->GetNetMode() == NM_DedicatedServer || !CVarWindNinja.GetValueOnGameThread() ||
        (Enabled && !Enabled->GetInt()) || (Injection && !Injection->GetInt())) { return; }
    const UAscendWindWorldSubsystem* Registry = World->GetSubsystem<UAscendWindWorldSubsystem>();
    if (!Registry) { return; }
    TArray<FAscendWindMotorGPU> Blockers;
    for (const TWeakObjectPtr<UAscendWindMotorComponent>& Weak : Registry->GetMotors())
    {
        UAscendWindMotorComponent* Motor = Weak.Get();
        if (!IsValid(Motor) || !CanvasBounds.ExpandBy(Motor->GetConservativeRadius()).IsInsideOrOn(Motor->GetComponentLocation()))
        {
            continue;
        }
        FAscendWindMotorGPU Data;
        if (!Motor->BuildGPUData(Data, World->GetTimeSeconds(), DeltaSeconds)) { continue; }
        if (Motor->GetEffectiveType() == EAscendWindMotorType::Blocker) { Blockers.Add(Data); }
        else { OutMotors.Add(Data); }
    }
    OutMotors.Append(Blockers);
}

float GetAscendWindMotorWeight(const FAscendWindMotorGPU& Motor, const FVector& P)
{
    const FVector Current(Motor.PositionRadius.X, Motor.PositionRadius.Y, Motor.PositionRadius.Z);
    FVector D = P - Current;
    if (Motor.ShapeAndFalloff.Z > .5f)
    {
        const FVector Previous(Motor.AxisX.W, Motor.AxisY.W, Motor.AxisZ.W);
        const FVector Segment = Current - Previous;
        const double T = FMath::Clamp(FVector::DotProduct(P - Previous, Segment) / FMath::Max(Segment.SizeSquared(), 1.e-5), 0., 1.);
        D = P - (Previous + Segment * T);
    }
    double Edge = 0;
    if (Motor.ShapeAndFalloff.X < .5f)
    {
        Edge = D.Size() / FMath::Max(double(Motor.PositionRadius.W), 1.0);
    }
    else
    {
        const double X = FMath::Abs(FVector::DotProduct(D, FVector(Motor.AxisX.X, Motor.AxisX.Y, Motor.AxisX.Z))) / FMath::Max(double(Motor.BoxExtentType.X), 1.0);
        const double Y = FMath::Abs(FVector::DotProduct(D, FVector(Motor.AxisY.X, Motor.AxisY.Y, Motor.AxisY.Z))) / FMath::Max(double(Motor.BoxExtentType.Y), 1.0);
        const double Z = FMath::Abs(FVector::DotProduct(D, FVector(Motor.AxisZ.X, Motor.AxisZ.Y, Motor.AxisZ.Z))) / FMath::Max(double(Motor.BoxExtentType.Z), 1.0);
        Edge = FMath::Max3(X, Y, Z);
    }
    return FMath::Clamp(float((1.0 - Edge) / FMath::Max(double(Motor.ShapeAndFalloff.Y), .001)), 0.f, 1.f)
        * (FMath::RoundToInt(Motor.BoxExtentType.W) == 3 ? FMath::Clamp(1.f + Motor.ShapeAndFalloff.W,0.f,1.f) : 1.f);
}

FVector GetAscendWindMotorAcceleration(const FAscendWindMotorGPU& Motor, const FVector& P)
{
    const FVector Center(Motor.PositionRadius.X, Motor.PositionRadius.Y, Motor.PositionRadius.Z);
    const FVector D = P - Center;
    const int32 Type = FMath::RoundToInt(Motor.BoxExtentType.W);
    FVector Direction = FVector::ZeroVector;
    if (Type == 0) { Direction = FVector(Motor.DirectionStrength.X, Motor.DirectionStrength.Y, Motor.DirectionStrength.Z); }
    else if (Type == 1) { Direction = (D + FVector(1.e-5, 0, 0)).GetSafeNormal() * Motor.DirectionStrength.W; }
    else if (Type == 2)
    {
        const FVector Axis(Motor.AxisX.X, Motor.AxisX.Y, Motor.AxisX.Z);
        Direction = (FVector::CrossProduct(Axis, D) + FVector(1.e-5, 0, 0)).GetSafeNormal() * Motor.DirectionStrength.W;
    }
    if (Type == 4)
    {
        // CPU counterpart of WindWave.ush for canvas consumers and numerical tests.
        auto Triangle=[](double Phase) { const double T=FMath::Abs((Phase+.5-FMath::FloorToDouble(Phase+.5))*2.-1.);return T*T*(3.-2.*T); };
        const FVector Q(FVector::DotProduct(P,FVector(Motor.AxisX.X,Motor.AxisX.Y,Motor.AxisX.Z)),
            FVector::DotProduct(P,FVector(Motor.AxisY.X,Motor.AxisY.Y,Motor.AxisY.Z)),
            FVector::DotProduct(P,FVector(Motor.AxisZ.X,Motor.AxisZ.Y,Motor.AxisZ.Z)));
        const double Phase=Motor.AxisZ.W, L=FMath::Max(50.f,Motor.AxisX.W), S=FMath::Max(50.f,Motor.AxisY.W);
        const double Coarse=Triangle(Q.X/L-Phase);
        const double Detail=FVector(Triangle(-Q.Y/S-Phase),Triangle(Q.X/S-Phase),Triangle(Q.Z/S-Phase)).Size();
        const double W=FMath::Max(0.f,Motor.ShapeAndFalloff.W);
        const double Angle=(Coarse+W*Detail)*2.*PI;
        const FVector Amplitude(Motor.DirectionStrength.X,Motor.DirectionStrength.Y,Motor.DirectionStrength.Z);
        const FVector Up(Motor.AxisZ.X,Motor.AxisZ.Y,Motor.AxisZ.Z);
        return (-Amplitude*FMath::Sin(Angle)+Up*Amplitude.Size()*(FMath::Cos(Angle)-1.))*Motor.DirectionStrength.W;
    }
    if (Type == 3) { return FVector::ZeroVector; }
    return Motor.ShapeAndFalloff.Z > .5f ? Direction * Motor.ShapeAndFalloff.W
        : Direction + FVector(Motor.AxisX.W, Motor.AxisY.W, Motor.AxisZ.W);
}

bool ApplyAscendWindMotorsToNinjaPainter(UStaticMeshComponent* Canvas, UTextureRenderTarget2D* Painter,
    UTextureRenderTarget2D* Scratch, const TArray<FAscendWindMotorGPU>& Motors, float DeltaSeconds, float VelocityScale, bool bCopyBack, const FAscendWindCanvasAxes* ViewportAxes)
{
    if (!IsValid(Canvas) || !Canvas->GetStaticMesh() || !IsValid(Painter) || !IsValid(Scratch) || Motors.IsEmpty() ||
        Painter->SizeX != Scratch->SizeX || Painter->SizeY != Scratch->SizeY || Painter->GetFormat() != Scratch->GetFormat())
    {
        return false;
    }
    const FBox Bounds = Canvas->GetStaticMesh()->GetBoundingBox();
    const FVector Size = Bounds.GetSize();
    if (Size.X <= UE_SMALL_NUMBER || Size.Y <= UE_SMALL_NUMBER) { return false; }
    const FTransform Transform = Canvas->GetComponentTransform();
    FAscendWindNinjaPainterFrame Frame;
    FTextureRenderTargetResource* InputResource = Painter->GameThread_GetRenderTargetResource();
    FTextureRenderTargetResource* ScratchResource = Scratch->GameThread_GetRenderTargetResource();
    Frame.Size = FIntPoint(Painter->SizeX, Painter->SizeY);
    Frame.Origin = FVector3f(Transform.TransformPosition(FVector(Bounds.Min.X, Bounds.Min.Y, Bounds.GetCenter().Z)));
    Frame.AxisU = FVector3f(Transform.TransformVector(FVector(Size.X, 0, 0)));
    Frame.AxisV = FVector3f(Transform.TransformVector(FVector(0, Size.Y, 0)));
    if (ViewportAxes)
    {
        Frame.Origin = FVector3f(ViewportAxes->Origin);
        Frame.AxisU = FVector3f(ViewportAxes->U);
        Frame.AxisV = FVector3f(ViewportAxes->V);
    }
    Frame.DeltaSeconds = FMath::Clamp(DeltaSeconds, 0.f, .05f);
    Frame.VelocityScale = VelocityScale;
    Frame.bCopyBack = bCopyBack;
    Frame.Motors = Motors;
    ENQUEUE_RENDER_COMMAND(AscendWindNinjaPainter)([Frame = MoveTemp(Frame), InputResource, ScratchResource](FRHICommandListImmediate& RHICmdList) mutable
    {
        Frame.Input = InputResource->GetRenderTargetTexture();
        Frame.Scratch = ScratchResource->GetRenderTargetTexture();
        RenderAscendWindNinjaPainter(RHICmdList, MoveTemp(Frame));
    });
    return true;
}
