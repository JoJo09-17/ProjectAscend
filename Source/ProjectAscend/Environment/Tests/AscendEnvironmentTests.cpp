#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Environment/AscendBurnState.h"
#include "Environment/AscendEnvironmentSubsystem.h"
#include "Environment/AscendSceneFluidActor.h"
#include "FluidNinjaCppComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "NiagaraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "NiagaraSystem.h"
#include "NiagaraEmitter.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendCombustionTest,"Ascend.Environment.Combustion",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendCombustionTest::RunTest(const FString&)
{
 auto* P=NewObject<UAscendEnvironmentProfile>();
 FAscendBurnState S;
 S.AddHeat(.5f); S.Advance(.1f,*P); TestFalse(TEXT("Subthreshold heat does not ignite"),S.Burning);
 S.AddHeat(2); S.Advance(.1f,*P); TestTrue(TEXT("Fire consumes fuel"),S.Burning && S.Fuel<1);
 const float Fuel=S.Fuel;
 S.AddWater(1); S.Advance(.1f,*P); TestFalse(TEXT("Water extinguishes"),S.Burning);
 TestEqual(TEXT("Water preserves consumed fuel"),S.Fuel,Fuel);
 S.AddHeat(3); S.Advance(.1f,*P); TestFalse(TEXT("Wet fuel resists ignition"),S.Burning);
 S.Wetness=0; S.AddHeat(2); S.Advance(.1f,*P); TestTrue(TEXT("Dry remaining fuel reignites"),S.Burning);
 for(int32 I=0;I<200;++I) S.Advance(.1f,*P);
 TestEqual(TEXT("Fuel burns out"),S.Fuel,0.f);
 S.AddHeat(10); S.Advance(.1f,*P); TestFalse(TEXT("Exhausted fuel cannot reignite"),S.Burning);
 FAscendBurnState A,B; A.AddHeat(2); B.AddHeat(2);
 for(int32 I=0;I<40;++I) A.Advance(.05f,*P);
 for(int32 I=0;I<20;++I) B.Advance(.1f,*P);
 TestTrue(TEXT("Fuel consumption independent of step rate"),FMath::IsNearlyEqual(A.Fuel,B.Fuel,.0001f));
 return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSceneIsolationTest,"Ascend.Environment.SceneIsolation",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendSceneIsolationTest::RunTest(const FString&)
{
 FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
 UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("EnvironmentTest")),GetTransientPackage());
 Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
 auto* P=NewObject<UAscendEnvironmentProfile>(World);
 auto* A=World->SpawnActor<AAscendSceneFluidActor>();
 auto* B=World->SpawnActor<AAscendSceneFluidActor>();
 TestTrue(TEXT("Separate Ninja ownership"),A->Ninja!=B->Ninja && A->Ninja->GetOwner()==A && B->Ninja->GetOwner()==B);
 TestFalse(TEXT("Scene canvas has no character input"),A->Ninja->ContinuousInteractionWithOwnerActor);
 TestFalse(TEXT("World canvas never faces camera"),A->Ninja->CameraFacingTraceMesh);
 TestTrue(TEXT("World canvas normal is Z-up"),A->TraceMesh->GetUpVector().Equals(FVector::UpVector));
 TestTrue(TEXT("Scene canvas uses explicit signed input"),A->Ninja->UseRenderTargetAsInput && A->Ninja->SignedVelocityRenderTargetInput);
 TestTrue(TEXT("Fire config resolves"),A->Configure(P,false));
 TestTrue(TEXT("Smoke config resolves"),B->Configure(P,true));
 int32 RendererCount=0;
 if (auto* System=A->Particles->GetAsset())
  for (const auto& Handle : System->GetEmitterHandles())
   if (const auto* Data=Handle.GetEmitterData()) Data->ForEachRenderer([&](UNiagaraRendererProperties*){ ++RendererCount; });
 TestEqual(TEXT("Source particles have no visible renderer; Ninja owns the visuals"),RendererCount,0);
 TestTrue(TEXT("Scene-owned Niagara emitter"),A->Particles && A->Particles->GetOwner()==A && A->Particles!=B->Particles);
 TArray<FBasicParticleData> Payload;
 FBasicParticleData Particle; Particle.Position=FVector(20,30,40); Particle.Velocity=FVector(0,0,120); Particle.Size=12;
 Payload.Init(Particle,100);
 A->ReceiveParticleData_Implementation(Payload,A->Particles->GetAsset(),FVector(1000,0,0));
 TestEqual(TEXT("Exported particle input is bounded"),A->GetParticleInputCount(),P->MaxParticlesPerCanvas);
 if (A->GetParticleInputCount()>0) TestTrue(TEXT("Export preserves world offset"),A->GetParticleInputPositions()[0].Equals(Particle.Position+FVector(1000,0,0)));
 Particle.Size=-1; Payload={Particle};
 A->ReceiveParticleData_Implementation(Payload,A->Particles->GetAsset(),FVector::ZeroVector);
 TestEqual(TEXT("Invalid particle input is discarded"),A->GetParticleInputCount(),0);
 TestTrue(TEXT("Input textures are owned and independent"),A->Input && B->Input && A->Input!=B->Input);
 TestEqual(TEXT("Identity input mapping must not repeat sources"),A->Ninja->DensityTxtScale,0.0);
 TestFalse(TEXT("A configured canvas cannot be rebound to another style"),A->Configure(P,true));
 TestTrue(TEXT("Fire and smoke presets independent"),A->Ninja->DefaultPresetAsset!=B->Ninja->DefaultPresetAsset);
 auto* Deferred=World->SpawnActorDeferred<AAscendSceneFluidActor>(AAscendSceneFluidActor::StaticClass(),FTransform(FVector(200,300,0)));
 TestTrue(TEXT("Deferred scene config resolves"),Deferred->Configure(P,false));
 Deferred->FinishSpawning(FTransform(FVector(200,300,0)));
 TestTrue(TEXT("FinishSpawning preserves canvas dimensions"),Deferred->TraceMesh->GetComponentScale().X>10.f);
 TestTrue(TEXT("Camera rotation does not own the actor root"),Deferred->GetRootComponent()!=Deferred->TraceMesh);
 auto* FireClass=P->FireActorClass.LoadSynchronous();
 TestTrue(TEXT("Fire is authored as a Blueprint asset"),FireClass && FireClass->ClassGeneratedBy);
 if (FireClass)
 {
  auto* Authored=World->SpawnActorDeferred<AAscendSceneFluidActor>(FireClass,FTransform(FVector(200,300,0)));
  TestFalse(TEXT("Blueprint owns presentation settings"),Authored->bUseProfilePresentationSettings);
  auto* AuthoredPreset=Authored->Ninja->DefaultPresetAsset.Get();
  auto* AuthoredMaterial=Authored->Ninja->OutputMaterials[Authored->Ninja->OutputMaterialSelected];
  Authored->Ninja->ResolutionX=192; Authored->Ninja->ResolutionY=128;
  Authored->Ninja->LimitUnrealNativeEventTick=17;
  Authored->TraceMesh->SetRelativeLocation(FVector(0,0,175));
  Authored->TraceMesh->SetRelativeScale3D(FVector(9.5f));
  TestTrue(TEXT("Blueprint config resolves"),Authored->Configure(P,false));
  Authored->FinishSpawning(FTransform(FVector(200,300,0)));
  TestEqual(TEXT("Configure retains BP preset"),Authored->Ninja->DefaultPresetAsset.Get(),AuthoredPreset);
  TestEqual(TEXT("Configure retains BP output material"),Authored->Ninja->OutputMaterials[Authored->Ninja->OutputMaterialSelected],AuthoredMaterial);
  TestEqual(TEXT("Input follows BP resolution"),Authored->Input->SizeX,192);
  TestEqual(TEXT("Configure retains BP tick rate"),Authored->Ninja->LimitUnrealNativeEventTick,17.0);
  TestTrue(TEXT("FinishSpawning retains authored mesh scale and height"),
    Authored->TraceMesh->GetRelativeScale3D().Equals(FVector(9.5f)) && Authored->TraceMesh->GetRelativeLocation().Equals(FVector(0,0,175)));
 }
 auto* E=World->GetSubsystem<UAscendEnvironmentSubsystem>();
 TestTrue(TEXT("Profile can be assigned before fuel registration"),E->SetProfile(P));
 E->RegisterFuelAt(FVector(10,10,10));
 E->ApplyElement(FVector(10,10,10),100,EAscendElement::Fire,1);
 TestTrue(TEXT("Registered fuel receives heat"),E->GetBurnState(FVector(10,10,10)).Heat>0);
 TestEqual(TEXT("Bare ground not made combustible"),E->GetBurnState(FVector(500,0,0)).Heat,0.f);
 TestFalse(TEXT("Grid cannot be reconfigured with live cells"),E->SetProfile(P));
 E->UnregisterFuelAt(FVector(10,10,10));
 const float OldHeat=E->GetBurnState(FVector(10,10,10)).Heat;
 E->ApplyElement(FVector(10,10,10),100,EAscendElement::Fire,1);
 TestEqual(TEXT("Removed fuel no longer accepts heat"),E->GetBurnState(FVector(10,10,10)).Heat,OldHeat);
 // Thin blade must not ignite a neighboring instance, even within the same fuel cell.
 auto* GrassActor=World->SpawnActor<AActor>();
 auto* Grass=NewObject<UInstancedStaticMeshComponent>(GrassActor);
 GrassActor->AddInstanceComponent(Grass); Grass->ComponentTags.Add(TEXT("AscendCombustible"));
 Grass->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"))); Grass->RegisterComponent();
 Grass->AddInstance(FTransform(FVector(1201,1,0)),true);
 Grass->AddInstance(FTransform(FVector(1201,41,0)),true);
 E->OnWorldBeginPlay(*World);
 E->ApplyElementBoxSweep(FTransform(FVector(1180,1,0)),FTransform(FVector(1220,1,0)),FVector(10,4,4),EAscendElement::Fire,1);
 E->Tick(.2f);
 TestTrue(TEXT("Blade ignites contacted instance"),Grass->PerInstanceSMCustomData[6]>0);
 TestEqual(TEXT("Uncontacted grass in same cell stays green"),Grass->PerInstanceSMCustomData[14],0.f);
 for (int32 I=0;I<30;++I) E->Tick(.1f);
 TestEqual(TEXT("Default fire stays within attack footprint"),Grass->PerInstanceSMCustomData[14],0.f);
 E->ApplyElement(FVector(1201,1,0),10,EAscendElement::Water,2); E->Tick(.1f);
 TestEqual(TEXT("Water extinguishes the individual grass"),Grass->PerInstanceSMCustomData[7],0.f);
 E->RegisterFuelAt(FVector(2000,100,0)); E->RegisterFuelAt(FVector(2100,0,0));
 const FTransform Rotated(FRotator(0,90,0),FVector(2000,0,0));
 E->ApplyElementBoxSweep(Rotated,Rotated,FVector(110,5,5),EAscendElement::Fire,1);
 TestTrue(TEXT("Skill box respects rotation"),E->GetBurnState(FVector(2000,100,0)).Heat>0);
 TestEqual(TEXT("Outside rotated skill box stays cold"),E->GetBurnState(FVector(2100,0,0)).Heat,0.f);
 P->MaxSources=1;
 const int32 Id=E->EmitSceneEffect(FVector::ZeroVector,EAscendSceneEffect::Dust);
 TestTrue(TEXT("Break dust gets valid handle"),Id>0);
 TestEqual(TEXT("Source budget rejects overflow"),E->EmitSceneEffect(FVector::ZeroVector,EAscendSceneEffect::Smoke),0);
 E->StopSceneEffect(Id);
 TestFalse(TEXT("Stopped source cannot be updated"),E->UpdateSceneEffect(Id,FVector::ZeroVector));
 TestTrue(TEXT("Budget returns after stopping"),E->EmitSceneEffect(FVector::ZeroVector,EAscendSceneEffect::Smoke)>0);
 World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
 return true;
}
#endif
