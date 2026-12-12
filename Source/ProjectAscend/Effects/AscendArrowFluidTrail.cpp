#include "Effects/AscendArrowFluidTrail.h"
#include "Combat/AscendProjectileProfile.h"
#include "FluidNinjaCppComponent.h"
#include "FluidNinjaPresetAsset.h"
#include "Components/StaticMeshComponent.h"
#include "PhysicsEngine/BodySetup.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"

AAscendArrowFluidTrail::AAscendArrowFluidTrail()
{
    // The solver starts after spawning. Keep the uninitialized plane out of the main view.
    TraceMesh->SetVisibleInSceneCaptureOnly(true);
    TraceMeshSize = FVector(10.);
    SimActivatedByPawnProximity = false;
    OverlapBasedInteraction = false;
    UserInputBasedInteraction = EFluidNinjaUserInput_Enum::NewEnumerator0;
    NinjaLiveComponent->PauseSimWhenNotVisible = false;
    NinjaLiveComponent->bScreenSpaceFire = true;
    NinjaLiveComponent->bReceiveWindMotors = true;
    NinjaLiveComponent->ScreenFireResolutionScale = .5f;
    NinjaLiveComponent->TraceMeshMovingInWorldSpace = EFluidNinjaQuantizerMode::NewEnumerator5;
    NinjaLiveComponent->MovementIsLockedOnThisAxis = EFluidNinjaQuantizerAxisIgnore::NewEnumerator4;
}

AAscendArrowFluidTrail* AAscendArrowFluidTrail::Start(AActor* Arrow, UAscendProjectileProfile* Profile, UFluidNinjaPresetAsset* Preset, UMaterialInterface* Material)
{
    if (!IsValid(Arrow) || !Profile || Arrow->GetNetMode() == NM_DedicatedServer) return nullptr;
    auto* Camera = UGameplayStatics::GetPlayerCameraManager(Arrow, 0);
    if (!Camera || (!Preset || !Material)) return nullptr;
    const FRotator View = Camera->GetCameraRotation();
    const FTransform Pose(FRotationMatrix::MakeFromXZ(View.RotateVector(FVector::UpVector), -View.Vector()).ToQuat(), Arrow->GetActorLocation());
    auto* Trail = Arrow->GetWorld()->SpawnActorDeferred<AAscendArrowFluidTrail>(StaticClass(), Pose);
    if (!Trail) return nullptr;
    Trail->Source = Arrow;
    Trail->Previous = Trail->Last = Pose.GetLocation();
    Trail->Settings = Profile;
    Trail->LaunchTime = Arrow->GetWorld()->GetTimeSeconds();
    auto* Sim = Trail->NinjaLiveComponent;
    Sim->bFollowCanvasMovement = true;
    Sim->bTraceMeshReadyAtSpawn = true;
    Sim->UseUnrealNativeEventTick = true;
    Sim->PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
    Sim->SetComponentTickInterval(0.f);
    Sim->DefaultPresetAsset = Preset;
    Sim->OutputMaterials = {Material};
    Sim->OutputMaterialSelected = 0;
    Sim->OnCollectExternalInputs.AddUObject(Trail, &ThisClass::Paint);
    Trail->FinishSpawning(Pose);
    Trail->Root->SetUsingAbsoluteRotation(true);
    Trail->AttachToActor(Arrow, FAttachmentTransformRules::KeepWorldTransform);
    if (auto* Movement = Arrow->FindComponentByClass<UProjectileMovementComponent>())
        Sim->AddTickPrerequisiteComponent(Movement);
    Trail->SetActorEnableCollision(false);
    return Trail;
}

void AAscendArrowFluidTrail::Stop(FVector End)
{
    DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
    SetActorLocation(End);
    Source.Reset();
    Last = End;
    PendingEnd = true;
    StopTime = GetWorld()->GetTimeSeconds();
    SetLifeSpan(Settings->TrailDissipationTime);
}

void AAscendArrowFluidTrail::UpdateCurves(double Now)
{
    const float FlightAge = (StopTime >= 0. ? StopTime : Now) - LaunchTime;
    TArray<FFluidNinjaScalarOverride> Values;
    for (const auto& Track : Settings->TrailSolverCurves)
    {
        auto& Entry = Values.AddDefaulted_GetRef();
        Entry.Parameter = Track.Parameter;
        Entry.Mode = Track.Mode;
        Entry.Value = Track.Flight.GetRichCurveConst()->Eval(FlightAge, Track.Mode == EFluidNinjaScalarMode::Multiply ? 1.f : 0.f);
        if (StopTime >= 0.)
        {
            const float Alpha = FMath::Clamp(float(Now - StopTime) / FMath::Max(.1f, Settings->TrailDissipationTime), 0.f, 1.f);
            const FRichCurve* Curve = Track.DissipationDelta.GetRichCurveConst();
            Entry.Value += Curve->Eval(Alpha) - Curve->Eval(0.f);
        }
    }
    if (!Values.IsEmpty())
    {
        if (CurveHandle == INDEX_NONE) CurveHandle = NinjaLiveComponent->AddScalarOverride(Values);
        else NinjaLiveComponent->UpdateScalarOverride(CurveHandle, Values);
    }
    else if (CurveHandle != INDEX_NONE)
    {
        NinjaLiveComponent->RemoveScalarOverride(CurveHandle);
        CurveHandle = INDEX_NONE;
    }
}

void AAscendArrowFluidTrail::Paint(float DeltaTime)
{
    UpdateCurves(GetWorld()->GetTimeSeconds());
    if (auto* Arrow = Source.Get()) Last = Arrow->GetActorLocation();
    else if (!PendingEnd) return;
    const auto* Body = TraceMesh->GetBodySetup();
    if (!Body || Body->UVInfo.IndexBuffer.Num() < 3 || Body->UVInfo.VertUVs.IsEmpty()) return;
    // Project both world endpoints onto the current canvas using its authored UV basis.
    const auto& Mesh = Body->UVInfo;
    const auto& UV = Mesh.VertUVs[0];
    const int32 A = Mesh.IndexBuffer[0], B = Mesh.IndexBuffer[1], C = Mesh.IndexBuffer[2];
    const FVector Origin = Mesh.VertPositions[A];
    const FVector AB = Mesh.VertPositions[B] - Origin, AC = Mesh.VertPositions[C] - Origin;
    const FVector Normal = AB.Cross(AC);
    const double Area = Normal.SizeSquared();
    if (Area <= UE_SMALL_NUMBER) return;
    auto Project = [&](FVector World)
    {
        const FVector P = TraceMesh->GetComponentTransform().InverseTransformPosition(World) - Origin;
        return UV[A] + (UV[B]-UV[A]) * (P.Cross(AC).Dot(Normal)/Area)
                     + (UV[C]-UV[A]) * (AB.Cross(P).Dot(Normal)/Area);
    };
    const FVector2D Tip = Project(Last);
    const float Radius = Settings->TrailRadius / (TraceMeshSize.X * 100.f);
    const FVector2D From = Project(Previous);
    NinjaLiveComponent->InjectTrackedLineUV(From, Tip, Radius, NinjaLiveComponent->BrushStrength, 0);
    NinjaLiveComponent->QueueTrailDensity(From, Tip, Radius, 1.f);
    Previous = Last;
    PendingEnd = false;
}
