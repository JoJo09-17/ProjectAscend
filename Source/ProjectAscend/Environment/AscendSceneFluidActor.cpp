#include "Environment/AscendSceneFluidActor.h"
#include "Environment/AscendEnvironmentProfile.h"
#include "FluidNinjaCppComponent.h"
#include "FluidNinjaPresetAsset.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "UObject/ConstructorHelpers.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"

AAscendSceneFluidActor::AAscendSceneFluidActor()
{
 PrimaryActorTick.bCanEverTick = true;
 PrimaryActorTick.TickGroup = TG_PrePhysics;
 RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
 Particles = CreateDefaultSubobject<UNiagaraComponent>(TEXT("SceneSourceParticles"));
 Particles->SetupAttachment(RootComponent);
 Particles->SetAutoActivate(false);
 Particles->SetForceSolo(true);
 // Niagara supplies simulation inputs only, including when a custom asset has renderers.
 Particles->SetRenderingEnabled(false);
 TraceMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TraceMesh"));
 TraceMesh->SetupAttachment(RootComponent);
 TraceMesh->SetUsingAbsoluteRotation(true);
 TraceMesh->SetWorldRotation(FRotator::ZeroRotator);
 static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
 TraceMesh->SetStaticMesh(Plane.Object);
 TraceMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 TraceMesh->SetCanEverAffectNavigation(false);
 TraceMesh->SetCastShadow(false);
 Ninja = CreateDefaultSubobject<UFluidNinjaCppComponent>(TEXT("SceneNinja"));
 Ninja->TraceMeshComponent = TraceMesh;
 Ninja->ComponentActivatedByPawnProximity = false;
 Ninja->ContinuousInteractionWithOwnerActor = false;
 Ninja->UseRenderTargetAsInput = true;
 Ninja->SignedVelocityRenderTargetInput = true;
 Ninja->UseInputMaterials = false;
 Ninja->UsePAINTER_V2_ToTrackObjects = false;
 Ninja->PV2_Connect_TrackpointsWithLines = false;
 Ninja->PV2_GenerateVelocity = false;
 Ninja->UseUnrealNativeEventTick = true;
 Ninja->LimitUnrealNativeEventTick = 30;
 // A transparent empty output may never become "recently rendered". The world manager
 // already budgets and distance-culls canvases; do not deadlock their first emission.
 Ninja->PauseSimWhenNotVisible = false;
 Ninja->CameraFacingTraceMesh = false;
 Ninja->TraceMeshInvisible = false;
 Ninja->ShowTraceMeshOnStandaloneOwner = true;
 Ninja->TraceMeshMovingInWorldSpace = EFluidNinjaQuantizerMode::NewEnumerator0;
}
bool AAscendSceneFluidActor::Configure(const UAscendEnvironmentProfile* P, bool Smoke)
{
 if (!P || Input || GetNetMode() == NM_DedicatedServer) return false;
 auto* Preset = bUseProfilePresentationSettings ?
  (Smoke ? P->SmokePreset.LoadSynchronous() : P->FirePreset.LoadSynchronous()) : Ninja->DefaultPresetAsset.Get();
 auto* Material = bUseProfilePresentationSettings ?
  (Smoke ? P->SmokeMaterial.LoadSynchronous() : P->FireMaterial.LoadSynchronous()) :
  (Ninja->OutputMaterials.IsValidIndex(Ninja->OutputMaterialSelected) ? Ninja->OutputMaterials[Ninja->OutputMaterialSelected] : nullptr);
 auto* SourceMaterial = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Environment/M_SceneFluidSource.M_SceneFluidSource"));
 auto* System = !bUseProfilePresentationSettings && Particles->GetAsset() ? Particles->GetAsset() : P->ParticleSystem.LoadSynchronous();
 if (!Preset || !Material || !SourceMaterial || !System) return false;
 Profile=P;
 Particles->SetAsset(System);
 Particles->SetRenderingEnabled(false);
 Particles->SetVariableObject(TEXT("User.Callback"),this);
 Particles->SetVariableFloat(TEXT("User.SpawnRate"),0.f);
 Particles->SetVariableFloat(TEXT("User.Lifetime"),FMath::Clamp(P->ParticleLifetime,.05f,2.f));
 Particles->SetVariableFloat(TEXT("User.Radius"),FMath::Clamp(P->ParticleRadius,1.f,80.f));
 if (bUseProfilePresentationSettings)
 {
  Ninja->ResolutionX = Ninja->ResolutionY = FMath::Clamp(P->Resolution,64,512);
  Ninja->DefaultPresetAsset = Preset;
  Ninja->OutputMaterials = {Material};
  Ninja->OutputMaterialSelected = 0;
 }
 if (Ninja->ResolutionX < 64 || Ninja->ResolutionX > 2048 || Ninja->ResolutionY < 64 || Ninja->ResolutionY > 2048) return false;
 Input = NewObject<UTextureRenderTarget2D>(this,NAME_None,RF_Transient);
 Input->RenderTargetFormat=RTF_RGBA16f;
 Input->ClearColor=FLinearColor::Transparent;
 Input->InitAutoFormat(Ninja->ResolutionX,Ninja->ResolutionY);
 Input->UpdateResourceImmediate(true);
 Ninja->InputRenderTarget=Input;
 // M_CompositeAndGradient multiplies UV by (1 + DensityTxtScale).
 // Zero is the identity mapping; one repeats the source in four quadrants.
 Ninja->DensityTxtScale=0;
 Ninja->DensityTxtOffsetX=Ninja->DensityTxtOffsetY=0;
 for (int32 I=0;I<FMath::Clamp(P->MaxParticlesPerCanvas,1,64);++I) SourceMaterials.Add(UMaterialInstanceDynamic::Create(SourceMaterial,this));
 if (bUseProfilePresentationSettings)
 {
  const float Size = FMath::Max(100.f, P->PatchSize) * 1.8f;
  TraceMesh->SetWorldScale3D(FVector(Size / 100.f));
  // XY input mapping is independent of this visual lift on the fixed Z-up plane.
  TraceMesh->SetRelativeLocation(FVector(0,0,Smoke ? 0.f : FMath::Clamp(P->FireCanvasHeightOffset,0.f,500.f)));
 }
 return true;
}
void AAscendSceneFluidActor::BeginPlay()
{
 Super::BeginPlay();
 Ninja->OnCollectExternalInputs.AddUObject(this, &ThisClass::Collect);
 Particles->AddTickPrerequisiteActor(this);
 if (Profile) Particles->Activate(true);
}
void AAscendSceneFluidActor::Tick(float Dt)
{
 Super::Tick(Dt);
 if (!Profile || !AcceptParticles) return;
 float Rate=0;
 if (!Samples.IsEmpty())
 {
  // One world-space system per canvas. Existing particles stay in world space
  // while the emitter visits the actual burning roots, never the region centre.
  const auto& S=Samples[SourceCursor++ % Samples.Num()];
  Particles->SetWorldLocation(S.Position);
  Particles->SetVariableVec3(TEXT("User.Velocity"),S.Velocity);
  Particles->SetVariableFloat(TEXT("User.SpawnRadius"),S.Radius*.65f);
  Particles->SetVariableFloat(TEXT("User.Radius"),FMath::Clamp(Profile->ParticleRadius*S.Radius/32.f,4.f,80.f));
  Rate=FMath::Min(Samples.Num()*FMath::Clamp(Profile->ParticleRatePerSource,0.f,120.f)*FMath::Clamp(S.Density/.45f,0.f,4.f),
   SourceMaterials.Num()/FMath::Clamp(Profile->ParticleLifetime,.05f,2.f)*.85f);
 }
 Particles->SetVariableFloat(TEXT("User.SpawnRate"),Rate);
 if (GetWorld()->GetTimeSeconds()-LastParticleTime>.15) ParticleSamples.Reset();
}
void AAscendSceneFluidActor::ReceiveParticleData_Implementation(const TArray<FBasicParticleData>& Data, UNiagaraSystem* System, const FVector& Offset)
{
 if (!AcceptParticles || !Profile || System!=Particles->GetAsset()) return;
 ParticleSamples.Reset();
 for (const auto& P : Data)
 {
  if (ParticleSamples.Num()>=SourceMaterials.Num()) break;
  if (P.Position.ContainsNaN() || P.Velocity.ContainsNaN() || Offset.ContainsNaN() || !FMath::IsFinite(P.Size) || P.Size<=0) continue;
  ParticleSamples.Add({P.Position+Offset,P.Velocity.GetClampedToMaxSize(5000),FMath::Clamp(P.Size,1.f,80.f),FMath::Clamp(Profile->ParticleDensity,0.f,2.f)});
 }
 LastParticleTime=GetWorld()->GetTimeSeconds();
}
TArray<FVector> AAscendSceneFluidActor::GetParticleInputPositions() const
{
 TArray<FVector> Result;
 for (const auto& P : ParticleSamples) Result.Add(P.Position);
 return Result;
}
void AAscendSceneFluidActor::Collect(float Dt)
{
 // Inputs are sampled once per actual simulation step in the fixed world frame.
 // Never queue brushes while the canvas is paused or hidden.
 TraceMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 if (!Input || !TraceMesh->GetStaticMesh()) return;
 UKismetRenderingLibrary::ClearRenderTarget2D(this,Input,FLinearColor::Transparent);
 const FBox Bounds=TraceMesh->GetStaticMesh()->GetBoundingBox();
 const FVector Size=Bounds.GetSize();
 const FTransform Transform=TraceMesh->GetComponentTransform();
 for (int32 I=0;I<FMath::Min(ParticleSamples.Num(),SourceMaterials.Num());++I)
 {
  const auto& S=ParticleSamples[I];
  // Fixed XY world canvas: particle altitude belongs to the visible 3D particles,
  // while its footprint and planar velocity drive the ground simulation.
  const FVector Local=Transform.InverseTransformPosition(S.Position);
  const FVector Velocity=Transform.InverseTransformVector(S.Velocity);
  const float Radius=S.Radius/FMath::Max(1.,Size.X*FMath::Abs(Transform.GetScale3D().X));
  auto* MID=SourceMaterials[I].Get();
  MID->SetVectorParameterValue(TEXT("SourceUVRadius"),FLinearColor((Local.X-Bounds.Min.X)/Size.X,(Local.Y-Bounds.Min.Y)/Size.Y,Radius,0));
  MID->SetVectorParameterValue(TEXT("VelocityDensity"),FLinearColor(Velocity.X/Size.X,Velocity.Y/Size.Y,S.Density*FMath::Clamp(Dt*30.f,0.f,2.f),0));
  UKismetRenderingLibrary::DrawMaterialToRenderTarget(this,Input,MID);
 }
}
void AAscendSceneFluidActor::EndPlay(const EEndPlayReason::Type Reason)
{
 Ninja->OnCollectExternalInputs.RemoveAll(this);
 AcceptParticles=false;
 Particles->SetVariableObject(TEXT("User.Callback"),nullptr);
 Particles->DeactivateImmediate();
 ParticleSamples.Reset();
 Samples.Reset();
 SourceMaterials.Reset();
 Super::EndPlay(Reason);
}
