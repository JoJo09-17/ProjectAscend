#include "Effects/AscendBowChargeWater.h"
#include "SceneView.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Effects/AscendChargeTrackInterface.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendMeleeProfile.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "FluidNinjaCppComponent.h"
#include "FluidNinjaWaterPreset.h"
#include "Camera/PlayerCameraManager.h"
#include "Materials/MaterialInterface.h"
#include "Components/StaticMeshComponent.h"

namespace
{
    const FName Grip(TEXT("Weapon_Bow_R"));

}

AAscendBowChargeWater::AAscendBowChargeWater()
{
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> WaterSheet(TEXT("/Game/ArtAsset/VFX/Niagara/Archer/Water/Materials/M_Archer_WaterCharge"));
    ChargeMaterial = WaterSheet.Object;
    static ConstructorHelpers::FObjectFinder<UNiagaraSystem> ChargeParticles(TEXT("/Game/ArtAsset/VFX/Niagara/Archer/Water/NS_Archer_WaterCharge"));
    Particles = CreateDefaultSubobject<UNiagaraComponent>(TEXT("ChargeParticles"));
    Particles->SetupAttachment(RootComponent);
    Particles->SetAutoActivate(false);
    Particles->SetAsset(ChargeParticles.Object);
#if WITH_EDITORONLY_DATA
    Particles->bWaitForCompilationOnActivate = true;
#endif
    Particles->SetRenderingEnabled(false);
    Particles->SetForceSolo(true);
    Particles->SetTickGroup(TG_PostUpdateWork);
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostUpdateWork;
    SimActivatedByPawnProximity = false;
    OverlapBasedInteraction = false;
    UserInputBasedInteraction = EFluidNinjaUserInput_Enum::NewEnumerator0;
    TraceMesh->SetVisibleInSceneCaptureOnly(true);
    NinjaLiveComponent->SimulationMode = EFluidNinjaSimulationMode::CanvasFLIP;
    NinjaLiveComponent->PauseSimWhenNotVisible = false;
    NinjaLiveComponent->UseUnrealNativeEventTick = true;
    NinjaLiveComponent->bTraceMeshReadyAtSpawn = true;
    NinjaLiveComponent->TraceMeshInvisible = false;
    NinjaLiveComponent->SimplePainterMode = false;
    NinjaLiveComponent->bScreenSpaceFire = true;
    NinjaLiveComponent->bSimulateInViewportUV = true;
    NinjaLiveComponent->PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
    NinjaLiveComponent->PlayerStencilID = 0;
    NinjaLiveComponent->bReceiveWindMotors = false;
    NinjaLiveComponent->TraceMeshMovingInWorldSpace = EFluidNinjaQuantizerMode::NewEnumerator0;
    NinjaLiveComponent->MovementIsLockedOnThisAxis = EFluidNinjaQuantizerAxisIgnore::NewEnumerator5;
}

AAscendBowChargeWater* AAscendBowChargeWater::Start(AAscendCharacterBase& Hero, UFluidNinjaWaterPreset& Preset)
{
    auto* Combat = Hero.MeleeCombat.Get();
    auto* Weapon = Combat ? Combat->GetWeaponVisual() : nullptr;
    if (!Weapon || !Combat->Profile || !Weapon->DoesSocketExist(Grip) || !Preset.CanvasPreset || !Preset.CanvasMaterial) return nullptr;
    auto Pose = Weapon->GetSocketTransform(Grip);
    Pose.SetLocation(Pose.TransformPositionNoScale(Combat->Profile->WaterChargeTipOffset));
    const auto* PC = Cast<APlayerController>(Hero.GetController());
    if (!PC || !PC->PlayerCameraManager) return nullptr;
    const FRotator View = PC->PlayerCameraManager->GetCameraRotation();
    Pose.SetRotation(FRotationMatrix::MakeFromXZ(View.RotateVector(FVector::UpVector),-View.Vector()).ToQuat());
    Pose.SetScale3D(FVector::OneVector);
    auto* Actor = Hero.GetWorld()->SpawnActorDeferred<AAscendBowChargeWater>(StaticClass(),Pose,&Hero,&Hero,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!Actor) return nullptr;
    Actor->Bow = Weapon;
    Actor->TipOffset = Combat->Profile->WaterChargeTipOffset;
    Actor->FullDrawSeconds = FMath::Max(.1f,Combat->Profile->BowFullDrawSeconds);
    Actor->SpawnRadiusCm = Combat->Profile->WaterChargeDiameterCm * .5f;
    auto* Sim = Actor->NinjaLiveComponent;
    // The held streams use a gentler velocity field than the free-flying arrow.
    Sim->CameraFacingTraceMesh = false;
    Sim->bFollowCanvasMovement = false;
    Sim->WaterPreset = DuplicateObject<UFluidNinjaWaterPreset>(&Preset,Actor);
    Sim->WaterPreset->FlipSurface.Flip = .35f;
    Sim->WaterPreset->FlipSurface.Damping = 6.f;
    Sim->WaterPreset->FlipSurface.Life += .45f;
    Sim->AdjustPainter_V2_BrushVeloNoise = 0.f;
    Sim->PV2_Connect_TrackpointsWithLines = false;
    Actor->TrackInterface = NewObject<UAscendChargeTrackInterface>(Actor);
    Actor->TrackInterface->ParticleCount = FMath::Clamp(Combat->Profile->WaterChargeParticleCount, 3, 4);
    Sim->DefaultPresetAsset = Preset.CanvasPreset;
    Sim->OutputMaterials = {Actor->ChargeMaterial ? Actor->ChargeMaterial : Preset.CanvasMaterial};
    Sim->OutputMaterialSelected = 0;
    Sim->OnCollectExternalInputs.AddUObject(Actor,&ThisClass::UpdateParticleInputs);
    Actor->FinishSpawning(Pose);
    Actor->SetActorEnableCollision(false);
    Actor->AddTickPrerequisiteComponent(Weapon);
    Sim->AddTickPrerequisiteActor(Actor);
    return Actor;
}

void AAscendBowChargeWater::EndPlay(const EEndPlayReason::Type Reason)
{
    Particles->DeactivateImmediate();
    NinjaLiveComponent->SetComponentTickEnabled(false);
    NinjaLiveComponent->OnCollectExternalInputs.RemoveAll(this);
    NinjaLiveComponent->StopScreenFireCapture();
    NinjaLiveComponent->ResetSimulation();
    Super::EndPlay(Reason);
}

void AAscendBowChargeWater::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    auto* Hero = Cast<AAscendCharacterBase>(GetOwner());
    auto* PC = Hero ? Cast<APlayerController>(Hero->GetController()) : nullptr;
    if (!Hero || Hero->IsDead() || !PC || !PC->PlayerCameraManager || !Bow.IsValid() ||
        (!Hero->IsDrawingBow() && !Hero->IsChargingBowSkill()) || !Hero->Elements || !Hero->Elements->GetArcherWaterPreset())
    {
        Destroy();
        return;
    }
    // The viewport-history pass uses the owner's depth to reproject existing fluid.
    const FRotator View = PC->PlayerCameraManager->GetCameraRotation();
    SetActorLocationAndRotation(Bow->GetSocketTransform(Grip).TransformPositionNoScale(TipOffset),
        FRotationMatrix::MakeFromXZ(View.RotateVector(FVector::UpVector), -View.Vector()).ToQuat());
}

void AAscendBowChargeWater::UpdateParticleInputs(float DeltaTime)
{
    if (!Bow.IsValid() || DeltaTime <= UE_SMALL_NUMBER) return;
    FSceneViewProjectionData View;
    if (!NinjaLiveComponent->GetViewportProjection(View)) return;
    const FMatrix VP = View.ComputeViewProjectionMatrix();
    auto Project = [&](const FVector& World, FVector2D& UV)
    {
        const FVector4 Clip = VP.TransformPosition(World);
        if (Clip.W <= UE_SMALL_NUMBER || Clip.Z < 0. || Clip.Z > Clip.W) return false;
        UV = FVector2D(.5 + .5 * Clip.X / Clip.W, .5 - .5 * Clip.Y / Clip.W);
        return true;
    };
    const FVector Tip = GetActorLocation();
    if (!Project(Tip, GatherTargetUV))
    {
        NinjaLiveComponent->FlipGather = FVector4f(0,0,0,0);
        Age = 0.;
        return;
    }
    // Horizontal world span at the arrowhead, matched to the project's viewport-UV binding.
    const double CanvasCm = 2. * VP.TransformPosition(Tip).W / View.ProjectionMatrix.M[0][0];
    TrackInterface->Before = Age;
    Age += DeltaTime;
    TrackInterface->Age = Age;
    TrackInterface->Tip = GetActorTransform();
    TrackInterface->ReachCm = SpawnRadiusCm;
    const float Charge = FMath::Clamp(float(Age) / FullDrawSeconds,0.f,1.f);
    const float GatherRadiusCm = FMath::Lerp(6.f, 19.f, Charge);
    NinjaLiveComponent->FlipGather = FVector4f(GatherTargetUV.X, GatherTargetUV.Y,
        GatherRadiusCm / CanvasCm, 3.f * GatherRadiusCm / CanvasCm);
    TrackInterface->CoreCm = GatherRadiusCm;
    const float BurstRate = (TrackInterface->ParticleCount + .25f) / DeltaTime;
    const bool bNeedSpawn = !TrackInterface->Tracks[0].bSampled;
    for (auto& Track : TrackInterface->Tracks) Track.bSampled = false;
    const bool bStart = !Particles->IsActive();
    if (bStart)
    {
        FNiagaraVariable Parameter(FNiagaraTypeDefinition(UAscendChargeTrackInterface::StaticClass()), TEXT("User.ChargeTracks"));
        auto& Overrides = Particles->GetOverrideParameters();
        if (Overrides.IndexOf(Parameter) == INDEX_NONE) Overrides.AddParameter(Parameter);
        Overrides.SetDataInterface(TrackInterface, Parameter);
    }
    // Spawn persistent world-space particles once. Their VM step must finish
    // before this frame's grid projection, including the first frame of the draw.
    Particles->SetVariableFloat(TEXT("User.GatherRate"), bNeedSpawn ? BurstRate : 0.f);
    if (bStart)
    {
        Particles->Activate(true);
        Particles->SetComponentTickEnabled(false);
    }
    Particles->AdvanceSimulation(1, DeltaTime);
    // An emitter startup or a skipped update can leave the source VM without
    // a sample. Finish the source step before publishing this grid input.
    if (!TrackInterface->Tracks[0].bSampled)
    {
        Particles->SetVariableFloat(TEXT("User.GatherRate"), BurstRate);
        Particles->AdvanceSimulation(1, DeltaTime);
    }
    const float Density = FMath::Min(DeltaTime,.05f) * FMath::Lerp(24.f,44.f,Charge);
    const float StreamRadius = FMath::Lerp(8.8f,11.2f,Charge) / CanvasCm;
    for (int32 Index = 0; Index < TrackInterface->ParticleCount; ++Index)
    {
        const auto& Track = TrackInterface->Tracks[Index];
        FVector2D From, To;
        if (!Track.bSampled || !Project(Track.Previous,From) || !Project(Track.Head,To)) continue;
        const float Radius = StreamRadius * Track.WidthFactor * (Index == 3 ? .6f : 1.f);
        const float Strength = Density * (Index == 3 ? .45f : 1.f);
        NinjaLiveComponent->InjectTrackedLineUV(FMath::Lerp(To,From,.36),To,Radius,Strength,Index+3);
        NinjaLiveComponent->QueueTrailDensity(From,To,Radius*NinjaLiveComponent->GlobalBrushScale,Strength * 1.2f);
    }
}
