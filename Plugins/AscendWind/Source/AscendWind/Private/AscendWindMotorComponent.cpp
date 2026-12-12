#include "AscendWindMotorComponent.h"
#include "AscendWindWorldSubsystem.h"
#include "AscendWindMotorProfile.h"
#include "Curves/CurveFloat.h"
#include "Engine/World.h"

UAscendWindMotorComponent::UAscendWindMotorComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = true;
    PrimaryComponentTick.TickGroup = TG_PrePhysics;
    bTickInEditor = true;
    StrengthOverLife.EditorCurveData.AddKey(0.f,1.f);
    StrengthOverLife.EditorCurveData.AddKey(1.f,1.f);
}

void UAscendWindMotorComponent::OnRegister()
{
    Super::OnRegister();
    PredictedPath.Init();
    bHasLastPosition = false;
    bHasActivationTime = false;
    LastAttachmentVelocity = FVector::ZeroVector;
    if (UWorld* World = GetWorld(); World && World->GetNetMode() != NM_DedicatedServer)
    {
        if (UAscendWindWorldSubsystem* Registry = World->GetSubsystem<UAscendWindWorldSubsystem>()) { Registry->RegisterMotor(this); }
    }
}

void UAscendWindMotorComponent::OnUnregister()
{
    if (UWorld* World = GetWorld())
    {
        if (UAscendWindWorldSubsystem* Registry = World->GetSubsystem<UAscendWindWorldSubsystem>()) { Registry->UnregisterMotor(this); }
    }
    Super::OnUnregister();
}

bool UAscendWindMotorComponent::BuildGPUData(FAscendWindMotorGPU& Out, float TimeSeconds, float DeltaSeconds)
{
    if (!UpdatePlayback(TimeSeconds)) return false;
    const float CurveMultiplier = SampleStrengthCurve();
    const FVector Position = GetComponentLocation();
    // The field and several Ninja canvases may all ask for this motor in one world
    // frame. Sample attachment motion once, then reuse it for every consumer.
    if (!bHasLastPosition || TimeSeconds != LastVelocitySampleTimeSeconds)
    {
        LastAttachmentVelocity = bHasLastPosition && DeltaSeconds > SMALL_NUMBER
            ? (Position - LastPosition) / DeltaSeconds : FVector::ZeroVector;
        LastPosition = Position;
        LastVelocitySampleTimeSeconds = TimeSeconds;
        bHasLastPosition = true;
    }
    const FQuat Rotation = GetComponentQuat();
    const float BaseStrength = Profile ? Profile->Strength : Strength;
    const bool bUseVelocity = Profile ? Profile->bAddAttachmentVelocity : bAddAttachmentVelocity;
    const float VelocityScale = Profile ? Profile->AttachmentVelocityScale : AttachmentVelocityScale;
    const float EffectiveStrength = BaseStrength * FMath::Max(0.f, StrengthScale)
        * CurveMultiplier;
    const FVector Direction = Rotation.GetAxisX() * EffectiveStrength;
    const FVector AttachmentVelocity = bUseVelocity ? LastAttachmentVelocity * VelocityScale * CurveMultiplier : FVector::ZeroVector;
    Out.PositionRadius = FVector4f(FVector3f(Position), FMath::Max(Profile ? Profile->Radius : Radius, 1.f));
    Out.DirectionStrength = FVector4f(FVector3f(Direction), EffectiveStrength);
    Out.BoxExtentType = FVector4f(FVector3f(Profile ? Profile->BoxExtent.GetAbs() : BoxExtent.GetAbs()), static_cast<float>(GetEffectiveType()));
    Out.AxisX = FVector4f(FVector3f(Rotation.GetAxisX()), static_cast<float>(AttachmentVelocity.X));
    Out.AxisY = FVector4f(FVector3f(Rotation.GetAxisY()), static_cast<float>(AttachmentVelocity.Y));
    Out.AxisZ = FVector4f(FVector3f(Rotation.GetAxisZ()), static_cast<float>(AttachmentVelocity.Z));
    Out.ShapeAndFalloff = FVector4f(static_cast<float>(Profile ? Profile->Shape : Shape), FMath::Clamp(Profile ? Profile->EdgeFalloff : EdgeFalloff, 0.f, 1.f), 0.f, CurveMultiplier - 1.f);
    if (GetEffectiveType() == EAscendWindMotorType::Wave)
    {
        // Wave uses otherwise-unused static-source lanes. No GPU ABI change.
        // Axis XYZ still describe the shape; W carries two lengths and world phase.
        Out.AxisX.W = FMath::Max(50.f, Profile ? Profile->WaveLength : WaveLength);
        Out.AxisY.W = FMath::Max(50.f, Profile ? Profile->WaveDetailLength : WaveDetailLength);
        Out.AxisZ.W = TimeSeconds * (Profile ? Profile->WaveSpeed : WaveSpeed);
        Out.DirectionStrength.W = FMath::Max(0.f, Profile ? Profile->WaveResponse : WaveResponse);
        Out.ShapeAndFalloff.W = FMath::Clamp(Profile ? Profile->WaveDetailWeight : WaveDetailWeight, 0.f, 2.f);
    }
    else if (bMotionDriven)
    {
        // Keep the ABI unchanged: Z selects motion injection, W holds coupling
        // rate, and axis W lanes hold the beginning of the swept path.
        const FVector Velocity = MotionVelocity * FMath::Max(0.f, StrengthScale)
            * (Profile ? FMath::Max(0.f, Profile->MotionVelocityScale) : 1.f)
            * CurveMultiplier;
        const float Response = (Profile ? FMath::Max(0.f, Profile->MotionResponse) : 8.f) * FMath::Clamp(MotionResponseScale, 0.f, 1.f);
        if (Velocity.IsNearlyZero() || Response <= 0.f) return false;
        Out.PositionRadius.W *= MotionRadiusScale;
        Out.BoxExtentType.X *= MotionRadiusScale;
        Out.BoxExtentType.Y *= MotionRadiusScale;
        Out.BoxExtentType.Z *= MotionRadiusScale;
        Out.DirectionStrength = FVector4f(FVector3f(Velocity), static_cast<float>(Velocity.Size()));
        Out.AxisX.W = static_cast<float>(MotionPreviousPosition.X);
        Out.AxisY.W = static_cast<float>(MotionPreviousPosition.Y);
        Out.AxisZ.W = static_cast<float>(MotionPreviousPosition.Z);
        Out.ShapeAndFalloff.Z = 1.f;
        Out.ShapeAndFalloff.W = Response;
    }
    return true;
}

void UAscendWindMotorComponent::SetMotionSample(const FVector& PreviousWorldPosition, const FVector& WorldVelocity)
{
    bMotionDriven = true;
    MotionPreviousPosition = PreviousWorldPosition;
    MotionVelocity = WorldVelocity;
}

EAscendWindMotorType UAscendWindMotorComponent::GetEffectiveType() const
{
    return Profile ? Profile->MotorType : MotorType;
}

FBox UAscendWindMotorComponent::GetManagedFieldBounds()
{
    const FVector Position = GetComponentLocation();
    FBox Path(Position, Position);
    if (BoundsPredictionSeconds > 0.f && GetOwner())
    {
        if (!PredictedPath.IsValid)
        {
            const FVector Velocity = GetOwner()->GetVelocity();
            if (!Velocity.IsNearlyZero())
            {
                PredictedPath = Path;
                PredictedPath += Position + Velocity * BoundsPredictionSeconds;
            }
        }
        if (PredictedPath.IsValid) Path += PredictedPath;
    }
    return Path.ExpandBy(GetConservativeRadius() + 800.f);
}

float UAscendWindMotorComponent::GetConservativeRadius() const
{
    const EAscendWindMotorShape EffectiveShape = Profile ? Profile->Shape : Shape;
    const float BaseRadius = EffectiveShape == EAscendWindMotorShape::Sphere
        ? (Profile ? Profile->Radius : Radius) : (Profile ? Profile->BoxExtent.Size() : BoxExtent.Size());
    return bMotionDriven ? BaseRadius * MotionRadiusScale + FVector::Distance(GetComponentLocation(), MotionPreviousPosition) : BaseRadius;
}

#if WITH_EDITOR
void UAscendWindMotorComponent::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
    Super::PostEditChangeProperty(Event);
    bHasActivationTime = false;
    bPlaybackFinished = false;
    Duration = FMath::Max(0.f, Duration);
    Radius = FMath::Max(1.f, Radius);
    BoxExtent = BoxExtent.GetAbs();
}
#endif

void UAscendWindMotorComponent::PostLoad()
{
    Super::PostLoad();
    if (StrengthCurve_DEPRECATED)
    {
        StrengthOverLife.EditorCurveData = StrengthCurve_DEPRECATED->FloatCurve;
        StrengthOverLife.ExternalCurve = nullptr;
        StrengthCurve_DEPRECATED = nullptr;
    }
}

void UAscendWindMotorComponent::RestartMotor()
{
    bEnabled = true;
    bHasActivationTime = false;
    bPlaybackFinished = false;
    PlaybackTime = 0.f;
    bHasLastPosition = false;
}

void UAscendWindMotorComponent::SetMotorEnabled(bool bNewEnabled)
{
    if (bNewEnabled && !bEnabled) RestartMotor();
    bEnabled = bNewEnabled;
    if (!bEnabled)
    {
        bHasActivationTime = false;
        bPlaybackFinished = false;
        PlaybackTime = 0.f;
        bHasLastPosition = false;
    }
}

bool UAscendWindMotorComponent::UpdatePlayback(float TimeSeconds)
{
    if (!bEnabled)
    {
        SetMotorEnabled(false);
        return false;
    }
    if (!bHasActivationTime || TimeSeconds < ActivationTimeSeconds)
    {
        ActivationTimeSeconds = TimeSeconds;
        bHasActivationTime = true;
        bPlaybackFinished = false;
    }
    const bool bFromProfile = Profile && !bOverrideProfilePlayback;
    const float Lifetime = FMath::Max(0.f, bFromProfile ? Profile->Duration : Duration);
    const EAscendWindPlayback Mode = bFromProfile ? Profile->Playback : Playback;
    const float Age = FMath::Max(0.f, TimeSeconds - ActivationTimeSeconds);
    bPlaybackFinished = Lifetime > 0.f && Mode == EAscendWindPlayback::Once && Age >= Lifetime;
    PlaybackTime = Lifetime > 0.f ? (Mode == EAscendWindPlayback::Loop ? FMath::Fmod(Age,Lifetime) : FMath::Min(Age,Lifetime)) : Age;
    return !bPlaybackFinished;
}

float UAscendWindMotorComponent::SampleStrengthCurve() const
{
    const FRuntimeFloatCurve& Curve = Profile && !bOverrideProfilePlayback ? Profile->StrengthOverLife : StrengthOverLife;
    const FRichCurve* Rich = Curve.GetRichCurveConst();
    return Rich && !Rich->IsEmpty() ? FMath::Max(0.f,Rich->Eval(PlaybackTime,1.f)) : 1.f;
}

void UAscendWindMotorComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime,TickType,ThisTickFunction);
    if (GetWorld()) UpdatePlayback(GetWorld()->GetTimeSeconds());
}
