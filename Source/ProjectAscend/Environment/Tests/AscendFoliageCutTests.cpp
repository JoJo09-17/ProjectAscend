#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Environment/AscendFoliageCutSubsystem.h"
#include "Environment/AscendFoliageCutProfile.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendMeleeAbility.h"
#include "Combat/AscendMeleeWindow.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "World/SkyCity/AscendSkyCityDungeon.h"

namespace
{
struct FFoliageCutWorld
{
 UWorld* World;
 UAscendFoliageCutSubsystem* Cut;
 AAscendCharacterBase* Hero;
 UAscendMeleeCombatComponent* Combat;
 FFoliageCutWorld()
 {
  World=UWorld::CreateWorld(EWorldType::Game,false,MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("FoliageCutTest")),GetTransientPackage());
  GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
  Hero=World->SpawnActor<AAscendCharacterBase>(); Combat=Hero->MeleeCombat;
  Hero->SetActorLocation(FVector(0,0,Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
  Combat->Profile=NewObject<UAscendMeleeProfile>(Hero);
  Cut=World->GetSubsystem<UAscendFoliageCutSubsystem>(); Cut->Profile=NewObject<UAscendFoliageCutProfile>(World);
  Box(FVector(0,0,-20),FVector(2000,2000,20));
 }
 ~FFoliageCutWorld() { World->DestroyWorld(false);GEngine->DestroyWorldContext(World); }
 UBoxComponent* Box(FVector Position,FVector Extent)
 {
  auto* Actor=World->SpawnActor<AActor>(); auto* Component=NewObject<UBoxComponent>(Actor);
  Actor->SetRootComponent(Component);Actor->AddInstanceComponent(Component);Component->SetBoxExtent(Extent);
  Component->SetCollisionProfileName(TEXT("BlockAll"));Component->SetCollisionObjectType(ECC_WorldStatic);
  Component->RegisterComponent();Component->SetWorldLocation(Position);return Component;
 }
 UInstancedStaticMeshComponent* Plants(FName Tag,AActor* Owner=nullptr)
 {
  if(!Owner) Owner=World->SpawnActor<AActor>();
  auto* C=NewObject<UInstancedStaticMeshComponent>(Owner);Owner->AddInstanceComponent(C);
  if(Owner->GetRootComponent()) C->SetupAttachment(Owner->GetRootComponent());else Owner->SetRootComponent(C);
  C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
  C->ComponentTags.Add(Tag);C->SetCollisionProfileName(TEXT("NoCollision"));C->RegisterComponent();return C;
 }
 void Plant(UInstancedStaticMeshComponent* C,FVector Root,float Height=40)
 { C->AddInstance(FTransform(FQuat::Identity,Root+FVector(0,0,Height*.5),FVector(.2,.2,Height/100.f)),true); }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendFoliageCutTest,"Ascend.Environment.FoliageCut.ContactAndState",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendFoliageCutTest::RunTest(const FString&)
{
 FFoliageCutWorld F;
 F.Combat->Character=F.Hero;F.Combat->ActiveAbility=NewObject<UAscendMeleeAbility>(F.Hero);
 auto* Window=NewObject<UAscendMeleeWindow>(F.Hero); F.Combat->WindowToken=Window;
 auto* Blade=NewObject<UStaticMeshComponent>(F.Hero);F.Hero->AddInstanceComponent(Blade);Blade->RegisterComponent();F.Combat->WeaponVisual=Blade;
 auto* Grass=F.Plants(TEXT("SkyCityGrass"));F.Plant(Grass,FVector(120,0,0));F.Plant(Grass,FVector(160,0,0));
 // A second floor shares XY but is outside this blade's ground layer.
 F.Plant(Grass,FVector(120,0,1000));
 for(int32 I=0;I<10000;++I) F.Plant(Grass,FVector(5000+I*40,5000,0));
 auto* Reeds=F.Plants(TEXT("SkyCityReeds"));F.Plant(Reeds,FVector(145,10,0),100);
 auto* Shrubs=F.Plants(TEXT("SkyCityShrubs"));F.Plant(Shrubs,FVector(150,0,0),100);
 Grass->SetNumCustomDataFloats(8);Grass->SetCustomDataValue(0,6,.6f,false);Grass->SetCustomDataValue(0,7,.3f,false);
 FTransform Before;Grass->GetInstanceTransform(0,Before,true);const int32 BeforeCount=Grass->GetInstanceCount();
 F.Cut->RefreshFoliage();
 TestEqual(TEXT("Cut registration preserves char"),Grass->PerInstanceSMCustomData[6],.6f);
 TestEqual(TEXT("Cut registration preserves glow"),Grass->PerInstanceSMCustomData[7],.3f);
 const FTransform From(FVector(100,-50,110)),To(FVector(170,50,110));const FVector Extent(28,8,8);
 auto Swing=[&](){return F.Cut->CutBladeSweep(F.Hero,From,To,Extent);};
 TestEqual(TEXT("No DA opt-in means no cutting"),Swing(),0);
 F.Combat->Profile->bCanCutFoliage=true;F.Combat->Profile->CombatStyle=EAscendCombatProfileStyle::Fighter;
 TestEqual(TEXT("Fists cannot cut even with a mistakenly enabled DA"),Swing(),0);
 F.Combat->Profile->CombatStyle=EAscendCombatProfileStyle::Archer;
 TestEqual(TEXT("Arrows cannot cut even with a mistakenly enabled DA"),Swing(),0);
 F.Combat->Profile->CombatStyle=EAscendCombatProfileStyle::Saber;F.Combat->WindowToken.Reset();
 TestEqual(TEXT("Recovery and cancelled windows cannot cut"),Swing(),0);F.Combat->WindowToken=Window;
 Blade->SetVisibility(false);TestEqual(TEXT("No visible physical blade cannot cut"),Swing(),0);Blade->SetVisibility(true);
 const FVector OriginalLocation=F.Hero->GetActorLocation();F.Hero->SetActorLocation(OriginalLocation+FVector(0,0,150));
 TestEqual(TEXT("An airborne actor cannot project a cut onto ground"),Swing(),0);F.Hero->SetActorLocation(OriginalLocation);
 TestEqual(TEXT("An overhead blade above the configured near-ground band cannot cut"),F.Cut->CutBladeSweep(F.Hero,FTransform(FVector(100,-50,400)),FTransform(FVector(170,50,400)),Extent),0);
 int32 Bursts=0;FAscendFoliageCutBurst Last;
 F.Cut->OnFoliageCut.AddLambda([&](const FAscendFoliageCutBurst& B){++Bursts;Last=B;});
 TestEqual(TEXT("A continuous projected blade cuts grass and reeds only"),Swing(),3);
 TestEqual(TEXT("One sweep aggregates its newly cut stems into one visual burst"),Bursts,1);
 TestEqual(TEXT("Debris carries the mean existing char state"),Last.CharAmount,.2f);
 TestEqual(TEXT("Cut leaves 25 percent stubble"),Grass->PerInstanceSMCustomData[8],.75f);
 TestEqual(TEXT("Reeds share the cut contract"),Reeds->PerInstanceSMCustomData[8],.75f);
 TestEqual(TEXT("Other floors remain uncut"),Grass->PerInstanceSMCustomData[2*9+8],0.f);
 TestEqual(TEXT("Bushes are not registered as cuttable"),Shrubs->NumCustomDataFloats,0);
 TestTrue(TEXT("The local query does not scan the distant ten thousand stems"),F.Cut->GetLastCandidateCount()<20);
 TestEqual(TEXT("Instance indices stay stable"),Grass->GetInstanceCount(),BeforeCount);
 FTransform After;Grass->GetInstanceTransform(0,After,true);TestTrue(TEXT("Root transforms stay identical for burn state and wind"),Before.Equals(After));
 TestEqual(TEXT("Cutting preserves existing char"),Grass->PerInstanceSMCustomData[6],.6f);
 TestEqual(TEXT("Cutting preserves existing glow"),Grass->PerInstanceSMCustomData[7],.3f);
 TestEqual(TEXT("Repeated contact does not cut or emit again"),Swing(),0);
 F.Cut->RefreshFoliage();TestEqual(TEXT("Leaving and rediscovering foliage preserves cut state"),Swing(),0);
 TestEqual(TEXT("No repeated burst"),Bursts,1);
 F.Cut->OnFoliageCut.Clear();F.Combat->ActiveAbility.Reset();F.Combat->WindowToken.Reset();
 return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendFoliageCutIsolationTest,"Ascend.Environment.FoliageCut.OcclusionAndPrimaryBlade",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendFoliageCutIsolationTest::RunTest(const FString&)
{
 FFoliageCutWorld F;
 F.Combat->Character=F.Hero;F.Combat->ActiveAbility=NewObject<UAscendMeleeAbility>(F.Hero);
 F.Combat->WindowToken=NewObject<UAscendMeleeWindow>(F.Hero);F.Combat->Profile->bCanCutFoliage=true;
 auto* Blade=NewObject<UStaticMeshComponent>(F.Hero);F.Hero->AddInstanceComponent(Blade);Blade->RegisterComponent();F.Combat->WeaponVisual=Blade;
 auto* Grass=F.Plants(TEXT("SkyCityGrass"));F.Plant(Grass,FVector(150,0,0));F.Cut->RefreshFoliage();
 auto* Rock=F.Box(FVector(75,0,50),FVector(20,35,50));
 const FTransform Strike(FVector(150,0,100));const FVector Extent(35,10,10);
 TestEqual(TEXT("Rock collision blocks projected cuts behind it"),F.Cut->CutBladeSweep(F.Hero,Strike,Strike,Extent),0);
 Rock->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 UAscendMeleeCombatComponent::FAscendDamageBoxTransforms From,To;From.Add(FTransform(FVector(0,250,100)));From.Add(Strike);To=From;
 F.Combat->TraceDamageBoxes(From,To);
 TestEqual(TEXT("The offhand fist box never cuts"),Grass->PerInstanceSMCustomData[8],0.f);
 From[0]=Strike;To[0]=Strike;F.Combat->TraceDamageBoxes(From,To);
 TestEqual(TEXT("The primary physical blade cuts"),Grass->PerInstanceSMCustomData[8],.75f);

 auto* Dungeon=F.World->SpawnActor<AAscendSkyCityDungeon>();
 for(int32 I=0;I<2;++I)
 {
  FAscendSkyRoom& R=Dungeon->Rooms.AddDefaulted_GetRef();R.Id=I;R.PlanarCenter=FVector2D(I*180,0);
  R.Footprint={{-80,-120},{80,-120},{80,120},{-80,120}};
 }
 auto* OtherIsland=F.Plants(TEXT("SkyCityGrass"),Dungeon);F.Plant(OtherIsland,FVector(180,0,0));F.Cut->RefreshFoliage();
 const FTransform AcrossGap(FVector(180,0,100));
 TestEqual(TEXT("Nearby islands remain separate even if the projected blade overlaps them"),F.Cut->CutBladeSweep(F.Hero,AcrossGap,AcrossGap,Extent),0);
 TestEqual(TEXT("Other island stem remains tall"),OtherIsland->PerInstanceSMCustomData[8],0.f);
 F.Combat->ActiveAbility.Reset();F.Combat->WindowToken.Reset();return true;
}
#endif
