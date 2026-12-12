#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Roguelike/AscendSceneBuilds.h"
#include "Roguelike/AscendBuildComponent.h"
#include "Roguelike/Tests/AscendBuildTestRuntime.h"
#include "Roguelike/Elements/AscendElementResourceComponent.h"
#include "Roguelike/Elements/AscendElementResourceProfile.h"
#include "Roguelike/Elements/AscendSceneElementSubsystem.h"
#include "Roguelike/Elements/AscendSceneElementSource.h"
#include "Character/Player/AscendPlayerCharacter.h"
#include "Character/Player/AscendPlayerState.h"
#include "Character/Enemy/AscendSlimeCharacter.h"
#include "Combat/Slime/AscendSlimeProfile.h"
#include "Combat/Slime/SlimeSimulationComponent.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Combat/Elements/AscendElementProfile.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"

namespace AscendSceneBuildTests
{
struct FScope
{
    UWorld* World;
    AAscendPlayerCharacter* Hero;
    UAscendSceneBuildDefinition* Definition;
    explicit FScope(EAscendElement Element,TSubclassOf<UAscendBuildRuntime> Runtime)
    {
        FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
        World=UWorld::CreateWorld(EWorldType::Game,false,MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("SceneBuildRuntime")),GetTransientPackage());
        Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
        FActorSpawnParameters Spawn; Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Hero=World->SpawnActor<AAscendPlayerCharacter>(FVector(100,0,300),FRotator::ZeroRotator,Spawn);
        Hero->SetPlayerState(World->SpawnActor<AAscendPlayerState>());
        auto* ASC=Hero->GetAbilitySystemComponent(); ASC->InitAbilityActorInfo(Hero,Hero);
        if (!ASC->HasAttributeSetForAttribute(UAscendAttributeSet::GetHealthAttribute())) { ASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Hero)); }
        ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(),100.f);
        ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(),100.f);
        ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxManaAttribute(),100.f);
        ASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(),0.f);
        Hero->MeleeCombat->Profile=NewObject<UAscendMeleeProfile>(Hero);
        Hero->MeleeCombat->Profile->CombatStyle=EAscendCombatProfileStyle::Saber;
        Hero->Elements->Profile=NewObject<UAscendElementProfile>(Hero);
        Hero->Elements->InitializeAbilitySystem(ASC); Hero->Elements->SetElement(Element);
        Hero->Elements->SetAffinity(Element,0.f);
        Definition=NewObject<UAscendSceneBuildDefinition>(Hero);
        Definition->BuildId=TEXT("QA.SceneSword"); Definition->Element=Element; Definition->RuntimeClass=Runtime;
        Definition->SceneResourceProfile=NewObject<UAscendElementResourceProfile>(Definition);
        Hero->Build->StartBuild(Definition,1701);
    }
    ~FScope() { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); }
    UAscendSceneSwordRuntime* Runtime() const { return Cast<UAscendSceneSwordRuntime>(Hero->Build->GetRuntime()); }
    AAscendBuildTestEnemy* Enemy(FVector Position)
    {
        FActorSpawnParameters Spawn; Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Target=World->SpawnActor<AAscendBuildTestEnemy>(Position,FRotator::ZeroRotator,Spawn);
        auto* ASC=Target->GetAbilitySystemComponent(); ASC->InitAbilityActorInfo(Target,Target);
        if (!ASC->HasAttributeSetForAttribute(UAscendAttributeSet::GetHealthAttribute())) { ASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Target)); }
        ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(),10000.f);
        ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(),10000.f);
        Target->GetCapsuleComponent()->SetCollisionObjectType(ECC_Pawn);
        Target->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Target->GetCapsuleComponent()->SetCollisionResponseToAllChannels(ECR_Overlap);
        Target->GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        return Target;
    }
    FAscendBuildHit Hit(AAscendCharacterBase* Target,uint64 Serial,bool bHeavy=false)
    {
        FAscendBuildHit Result; Result.Target=Target; Result.Point=Target->GetActorLocation();
        Result.HealthBefore=10000.f; Result.HealthAfter=9990.f; Result.AttackId=Result.WindowId=Serial; Result.bHeavy=bHeavy; return Result;
    }
    void Advance(int32 Steps=60)
    {
        for (int32 Index=0;Index<Steps;++Index) { if (auto* Active=Runtime()) { Active->Tick(.05f); } }
    }
    float Health(AAscendCharacterBase* Target) const { return Target->GetAbilitySystemComponent()->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()); }
    UBoxComponent* Wall(FVector Position)
    {
        auto* Actor=World->SpawnActor<AActor>(); auto* Box=NewObject<UBoxComponent>(Actor);
        Actor->SetRootComponent(Box); Actor->AddInstanceComponent(Box); Box->SetBoxExtent(FVector(15,250,180));
        Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly); Box->SetCollisionObjectType(ECC_WorldStatic);
        Box->SetCollisionResponseToAllChannels(ECR_Block); Box->RegisterComponent(); Box->SetWorldLocation(Position); return Box;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSceneWindRuntimeTest,"Ascend.Roguelike.SceneBuilds.WindMomentumProjectileAndReset",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendSceneWindRuntimeTest::RunTest(const FString&)
{
    using namespace AscendSceneBuildTests;
    FScope S(EAscendElement::Wind,UAscendGaleSwordRuntime::StaticClass());
    auto* Runtime=Cast<UAscendGaleSwordRuntime>(S.Runtime());
    if (!TestNotNull(TEXT("Wind runtime starts"),Runtime)) { return false; }
    auto* Target=S.Enemy(FVector(500,0,300));
    S.Hero->Build->NotifyAttackWindow(true,false,0,1,1); S.Advance();
    TestEqual(TEXT("No wind cannot produce extra damage"),S.Health(Target),10000.f);
    TestEqual(TEXT("No wind attack count remains zero"),Runtime->GetElementAttackCount(),0);
    S.Hero->SceneElements->Add(12.f);
    S.Advance(20); TestEqual(TEXT("Standing still never charges momentum"),Runtime->GetMomentum(),0.f);
    S.Hero->SetActorLocation(S.Hero->GetActorLocation()+FVector(100,0,0)); S.Advance(1);
    TestTrue(TEXT("Actual movement with wind charges momentum"),Runtime->GetMomentum()>0.f);
    S.Hero->Build->NotifyAttackWindow(true,false,0,2,2);
    S.Hero->Build->NotifyAttackWindow(true,false,0,2,3);
    TestEqual(TEXT("One heavy attack launches once even with repeated windows"),Runtime->GetElementAttackCount(),1);
    TestEqual(TEXT("One heavy attack pays once"),S.Hero->SceneElements->GetStock(),10.f);
    S.Advance(15); TestTrue(TEXT("A whiff-triggered wind blade travels and deals real GAS damage"),S.Health(Target)<10000.f);
    S.Hero->Build->NotifyAttackWindow(true,false,0,3,4);
    S.Hero->Build->ResetBuild();
    Runtime->Tick(2.f);
    int32 Live=0; for(TActorIterator<AAscendSceneBuildVisual> It(S.World);It;++It) { if (!It->IsActorBeingDestroyed()) { ++Live; } }
    TestEqual(TEXT("Reset retires labels and all delayed wind blades"),Live,0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSceneWindSkillRangeTest,"Ascend.Roguelike.SceneBuilds.WindSkillRangeWorksWithoutCapstone",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendSceneWindSkillRangeTest::RunTest(const FString&)
{
    using namespace AscendSceneBuildTests;
    FScope S(EAscendElement::Wind,UAscendGaleSwordRuntime::StaticClass());
    auto* Upgrade=NewObject<UAscendBuildUpgrade>(S.Definition);
    Upgrade->UpgradeId=TEXT("QA.WindRange"); Upgrade->Branch=TEXT("Control"); Upgrade->MaxRank=2;
    Upgrade->Parameters.Add(TEXT("GaleSkillRadiusBonus"),FVector2D(.2f,.4f));
    S.Definition->Upgrades.Add(Upgrade);
    if (!TestTrue(TEXT("Range-only definition starts without a capstone"),S.Hero->Build->StartBuild(S.Definition,1701))) { return false; }
    auto* Target=S.Enemy(FVector(500,0,300));
    const float CapsuleRadius=Target->GetCapsuleComponent()->GetScaledCapsuleRadius();
    const float BaseRadius=S.Definition->GetRule(TEXT("BladeRadius"),45.f);
    const float UpgradedRadius=BaseRadius*1.4f;
    // The near capsule surface lies strictly between the two real sweep radii.
    // A fixed center offset would accidentally test two misses if the enemy radius changes.
    const float CenterOffset=CapsuleRadius+(BaseRadius+UpgradedRadius)*.5f;
    Target->SetActorLocation(FVector(500,CenterOffset,300));
    AddInfo(FString::Printf(TEXT("Range fixture: capsule %.2f, center offset %.2f, baseline sweep %.2f, upgraded sweep %.2f"),
        CapsuleRadius,CenterOffset,BaseRadius,UpgradedRadius));
    S.Hero->SceneElements->Add(12.f);
    S.Hero->Build->NotifySkillCommitted(1); S.Advance(20);
    TestEqual(TEXT("Baseline ordinary skill actually launches"),S.Runtime()->GetElementAttackCount(),1);
    TestEqual(TEXT("Unupgraded ordinary skill misses the target outside its blade width"),S.Health(Target),10000.f);
    for (int32 Rank=1;Rank<=2;++Rank)
    {
        S.Hero->Build->GenerateOffers(false);
        if (!TestTrue(TEXT("Range upgrade can be taken immediately"),S.Hero->Build->ChooseUpgrade(Upgrade->UpgradeId))) { return false; }
    }
    S.Hero->Build->NotifySkillCommitted(1); S.Advance(20);
    TestEqual(TEXT("Upgraded ordinary skill actually launches"),S.Runtime()->GetElementAttackCount(),2);
    TestTrue(FString::Printf(TEXT("Two-rank ordinary skill hits outside base width without Wind Eye: health %.2f, stock %.2f, bonus %.2f"),
        S.Health(Target),S.Hero->SceneElements->GetStock(),S.Hero->Build->GetUpgradeValue(TEXT("GaleSkillRadiusBonus"))),S.Health(Target)<10000.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSceneWindSlimePushTest,"Ascend.Roguelike.SceneBuilds.ElementPushUpgradeAffectsSlimeParticles",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendSceneWindSlimePushTest::RunTest(const FString&)
{
    using namespace AscendSceneBuildTests;
    FScope S(EAscendElement::Wind,UAscendGaleSwordRuntime::StaticClass());
    auto* Upgrade=NewObject<UAscendBuildUpgrade>(S.Definition);
    Upgrade->UpgradeId=TEXT("QA.WindPush"); Upgrade->Branch=TEXT("Control");
    Upgrade->Parameters.Add(TEXT("GalePushBonus"),FVector2D(.5f,.5f));
    S.Definition->Upgrades.Add(Upgrade);
    if (!TestTrue(TEXT("Push definition starts"),S.Hero->Build->StartBuild(S.Definition,1701))) { return false; }
    FActorSpawnParameters Spawn; Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Slime=S.World->SpawnActor<AAscendSlimeCharacter>(FVector(500,0,300),FRotator::ZeroRotator,Spawn);
    auto* Profile=NewObject<UAscendSlimeProfile>(Slime);
    Profile->HitImpulseSpeed=0.f; // Isolate the elemental force from the fixed generic hurt impulse.
    Slime->EnemyProfile=Profile;
    auto* ASC=Slime->GetAbilitySystemComponent(); ASC->InitAbilityActorInfo(Slime,Slime);
    if (!ASC->HasAttributeSetForAttribute(UAscendAttributeSet::GetHealthAttribute())) { ASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Slime)); }
    ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(),10000.f);
    ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(),10000.f);
    Slime->SlimeSimulation->InitialParticleCount=128; Slime->SlimeSimulation->bUseGPU=false;
    Slime->SlimeSimulation->ResetSimulationToInitial(); Slime->SlimeSimulation->Activate(true);
    const auto ForwardSpeed=[&]()
    {
        float Weighted=0.f; int32 Count=0;
        for (const auto& Fragment:Slime->SlimeSimulation->GetFragmentStates())
        { Weighted+=Fragment.Velocity.X*Fragment.ParticleCount; Count+=Fragment.ParticleCount; }
        return Count>0 ? Weighted/Count:0.f;
    };
    S.Hero->SceneElements->Add(12.f);
    S.Hero->Build->NotifyAttackWindow(true,false,0,1,1); S.Advance(20);
    const float BasePush=ForwardSpeed();
    TestTrue(TEXT("A real elemental projectile pushes actual slime particles"),BasePush>0.f);
    S.Hero->Build->GenerateOffers(false);
    if (!TestTrue(TEXT("Push upgrade chosen"),S.Hero->Build->ChooseUpgrade(Upgrade->UpgradeId))) { return false; }
    Slime->SlimeSimulation->ResetSimulationToInitial();
    S.Hero->Build->NotifyAttackWindow(true,false,0,2,2); S.Advance(20);
    const float StrongPush=ForwardSpeed();
    TestTrue(FString::Printf(TEXT("Push upgrade increases slime particle motion: %.3f -> %.3f"),BasePush,StrongPush),StrongPush>BasePush*1.2f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSceneThunderRuntimeTest,"Ascend.Roguelike.SceneBuilds.ThunderFiniteChargeWetAndOcclusion",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendSceneThunderRuntimeTest::RunTest(const FString&)
{
    using namespace AscendSceneBuildTests;
    FScope S(EAscendElement::Thunder,UAscendConduitSwordRuntime::StaticClass());
    auto* Runtime=Cast<UAscendConduitSwordRuntime>(S.Runtime());
    if (!TestNotNull(TEXT("Thunder runtime starts"),Runtime)) { return false; }
    auto* First=S.Enemy(FVector(300,0,300)); auto* Second=S.Enemy(FVector(650,0,300));
    auto Hit=S.Hit(First,1); S.Hero->Build->NotifyDirectHit(Hit);
    S.Hero->Build->NotifyAttackWindow(true,false,0,2,2);
    TestEqual(TEXT("No charge cannot mark"),Runtime->GetMarkStacks(First),0);
    TestEqual(TEXT("No charge cannot zap"),S.Health(First),10000.f);
    S.Hero->SceneElements->Add(12.f);
    Hit=S.Hit(First,3); // A fresh attack window; an unpaid old window never becomes a new strike.
    S.Hero->Build->NotifyDirectHit(Hit); S.Hero->Build->NotifyDirectHit(Hit);
    TestEqual(TEXT("Duplicate blade delivery cannot duplicate a mark"),Runtime->GetMarkStacks(First),1);
    TestEqual(TEXT("Mark pays for one finite electric unit"),S.Hero->SceneElements->GetStock(),11.f);
    Hit=S.Hit(Second,4); S.Hero->Build->NotifyDirectHit(Hit);
    auto* Wall=S.Wall(FVector(480,0,300));
    S.Hero->Build->NotifyAttackWindow(true,false,0,5,5);
    TestTrue(TEXT("Visible conductor takes real chain damage"),S.Health(First)<10000.f);
    TestEqual(TEXT("A closed wall stops the next conductive target"),S.Health(Second),10000.f);
    Wall->DestroyComponent();
    auto* Scene=S.World->GetSubsystem<UAscendSceneElementSubsystem>();
    auto* Water=Scene->SpawnSource(EAscendElement::Water,Second->GetActorLocation(),4.f,120.f,10.f,nullptr);
    TestNotNull(TEXT("Real water source"),Water);
    S.Advance(4);
    Second->SetActorLocation(FVector(650,250,300));
    TestTrue(TEXT("Wet persists briefly after leaving the actual water"),Runtime->IsTargetWet(Second));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSceneWaterRuntimeTest,"Ascend.Roguelike.SceneBuilds.WaterWetAndConservedReturn",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendSceneWaterRuntimeTest::RunTest(const FString&)
{
    using namespace AscendSceneBuildTests;
    FScope S(EAscendElement::Water,UAscendTideSwordRuntime::StaticClass());
    auto* Runtime=Cast<UAscendTideSwordRuntime>(S.Runtime());
    if (!TestNotNull(TEXT("Water runtime starts"),Runtime)) { return false; }
    auto* Target=S.Enemy(FVector(450,0,300));
    S.Hero->Build->NotifyDirectHit(S.Hit(Target,1));
    TestEqual(TEXT("Dry sword cannot apply Wet"),Runtime->GetMarkStacks(Target),0);
    S.Hero->SceneElements->Add(12.f);
    S.Hero->Build->NotifyDirectHit(S.Hit(Target,2)); S.Hero->Build->NotifyDirectHit(S.Hit(Target,2));
    TestEqual(TEXT("Real carried water applies Wet"),Runtime->GetMarkStacks(Target),1);
    TestEqual(TEXT("Repeated callback does not duplicate water expenditure"),S.Hero->SceneElements->GetStock(),11.f);
    S.Hero->Build->NotifyAttackWindow(true,false,0,3,3);
    S.Advance(70);
    float WorldWater=0.f;
    auto* Scene=S.World->GetSubsystem<UAscendSceneElementSubsystem>();
    for(auto* Source:Scene->QuerySources(EAscendElement::Water,S.Hero->GetActorLocation(),2000.f,S.Hero,false))
    { if(Source->GetOwner()==S.Hero) { WorldWater+=Source->GetQuantity(); } }
    TestTrue(TEXT("Returning stream cannot duplicate carried plus world water"),S.Hero->SceneElements->GetStock()+WorldWater<=12.001f);
    TestTrue(TEXT("The unused part actually returns to carried inventory after the two-unit stream cost"),S.Hero->SceneElements->GetStock()>8.75f);
    TestTrue(TEXT("Water stream deals real GAS damage"),S.Health(Target)<10000.f);
    S.Hero->Build->ResetBuild();
    TestFalse(TEXT("Reset removes shared Wet status too"),Runtime->IsTargetWet(Target));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSceneStoneRuntimeTest,"Ascend.Roguelike.SceneBuilds.EarthFiniteShieldOverflowAndAmmo",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendSceneStoneRuntimeTest::RunTest(const FString&)
{
    using namespace AscendSceneBuildTests;
    FScope S(EAscendElement::Earth,UAscendStoneSwordRuntime::StaticClass());
    auto* Runtime=Cast<UAscendStoneSwordRuntime>(S.Runtime());
    if (!TestNotNull(TEXT("Earth runtime starts"),Runtime)) { return false; }
    TestEqual(TEXT("No stone means no shield"),Runtime->AbsorbIncomingDamage(25.f),25.f);
    S.Hero->SceneElements->Add(3.f); Runtime->Tick(.05f);
    TestEqual(TEXT("Three real pieces provide sixty durability"),Runtime->GetShieldDurability(),60.f);
    TestEqual(TEXT("Only finite sixty damage is absorbed and overflow passes through"),Runtime->AbsorbIncomingDamage(85.f),25.f);
    TestEqual(TEXT("Broken pieces leave the same ammo inventory"),S.Hero->SceneElements->GetStock(),0.f);
    S.Hero->SceneElements->Add(2.f); Runtime->Tick(.05f);
    TestEqual(TEXT("Partial blocking consumes durability, not permanent reduction"),Runtime->AbsorbIncomingDamage(25.f),0.f);
    TestEqual(TEXT("First piece broken, second retains fifteen"),Runtime->GetShieldDurability(),15.f);
    auto* Target=S.Enemy(FVector(500,0,300));
    S.Hero->Build->NotifyAttackWindow(true,false,0,1,1);
    S.Hero->Build->NotifyAttackWindow(true,false,0,1,2);
    TestEqual(TEXT("Throw uses that last defensive piece exactly once"),S.Hero->SceneElements->GetStock(),0.f);
    TestEqual(TEXT("Throw immediately removes its shield durability"),Runtime->GetShieldDurability(),0.f);
    S.Advance(15); TestTrue(TEXT("The thrown piece is a visible real damaging projectile"),S.Health(Target)<10000.f);
    TestEqual(TEXT("Empty inventory cannot block subsequent attacks"),Runtime->AbsorbIncomingDamage(20.f),20.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSceneWaterBoundaryTest,"Ascend.Roguelike.SceneBuilds.WaterActualSurfaceAndBlockedReturn",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendSceneWaterBoundaryTest::RunTest(const FString&)
{
    using namespace AscendSceneBuildTests;
    FScope S(EAscendElement::Water,UAscendTideSwordRuntime::StaticClass());
    auto* Runtime=Cast<UAscendTideSwordRuntime>(S.Runtime());
    if (!TestNotNull(TEXT("Water runtime starts"),Runtime)) { return false; }
    auto* Scene=S.World->GetSubsystem<UAscendSceneElementSubsystem>();
    auto* Pond=Scene->SpawnSource(EAscendElement::Water,FVector(500,0,300),10.f,400.f,10.f,nullptr);
    if (!TestNotNull(TEXT("Natural pond fixture"),Pond)) { return false; }
    Pond->ConfigureSurface({FVector(400,-200,300),FVector(600,-200,300),FVector(600,200,300),FVector(400,200,300)},{0,1,2,0,2,3});
    auto* Wet=S.Enemy(FVector(500,0,390)); auto* Dry=S.Enemy(FVector(700,0,390));
    TestTrue(TEXT("Standing capsule above an actual pond is wet"),Runtime->IsTargetWet(Wet));
    TestFalse(TEXT("Dry bank one meter outside the actual shoreline is not wet"),Runtime->IsTargetWet(Dry));
    Pond->Destroy(); Wet->Destroy(); Dry->Destroy();
    S.Hero->SceneElements->Add(3.f);
    S.Hero->Build->NotifyAttackWindow(true,false,0,1,1);
    S.Advance(10);
    FVector Outgoing=FVector::ZeroVector;
    for(TActorIterator<AAscendSceneBuildVisual> It(S.World);It;++It)
    { if (!It->IsActorBeingDestroyed() && It->GetVisualRole()==EAscendSceneVisualRole::Projectile) { Outgoing=It->GetActorLocation(); } }
    TestTrue(FString::Printf(TEXT("Outgoing water has already crossed future wall: %s"),*Outgoing.ToString()),Outgoing.X>700.f);
    S.Wall(FVector(450,0,300)); // Close the route after the outgoing water has passed it.
    FCollisionObjectQueryParams Walls; Walls.AddObjectTypesToQuery(ECC_WorldStatic);
    FCollisionQueryParams WallQuery(SCENE_QUERY_STAT(WaterReturnFixture),false,S.Hero);
    FHitResult WallHit;
    TestTrue(TEXT("Fixture wall has real query collision on the returning water path"),
        S.World->SweepSingleByObjectType(WallHit,FVector(600,0,275),FVector(300,0,275),FQuat::Identity,Walls,FCollisionShape::MakeSphere(20.f),WallQuery));
    S.Advance(60);
    float OwnedWater=0.f; FVector Residue=FVector::ZeroVector;
    for(auto* Source:Scene->QuerySources(EAscendElement::Water,S.Hero->GetActorLocation(),2000.f,S.Hero,false))
    {
        if(Source->GetOwner()==S.Hero) { OwnedWater+=Source->GetQuantity(); Residue=Source->GetActorLocation(); }
    }
    TestTrue(FString::Printf(TEXT("Blocked return deposits water at actual wall, not old far turn point: %s; world %.3f, carried %.3f"),
        *Residue.ToString(),OwnedWater,S.Hero->SceneElements->GetStock()),Residue.X>400.f && Residue.X<550.f);
    TestTrue(TEXT("Blocked return does not duplicate its inventory budget"),S.Hero->SceneElements->GetStock()+OwnedWater<=3.001f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSceneWaterPresentationTest,"Ascend.Roguelike.SceneBuilds.WaterCarryStreamAndPresentationCleanup",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendSceneWaterPresentationTest::RunTest(const FString&)
{
    using namespace AscendSceneBuildTests;
    FScope S(EAscendElement::Water,UAscendTideSwordRuntime::StaticClass());
    S.Advance(1);
    int32 EmptyCarry=0;
    for(TActorIterator<AAscendSceneBuildVisual> It(S.World);It;++It)
    { if (!It->IsActorBeingDestroyed() && It->GetVisualRole()==EAscendSceneVisualRole::Carry) { ++EmptyCarry; } }
    TestEqual(TEXT("Empty water inventory has no carried water presentation"),EmptyCarry,0);
    S.Hero->SceneElements->Add(3.f); S.Advance(1);
    AAscendSceneBuildVisual* Carry=nullptr;
    for(TActorIterator<AAscendSceneBuildVisual> It(S.World);It;++It)
    { if (!It->IsActorBeingDestroyed() && It->GetVisualRole()==EAscendSceneVisualRole::Carry) { Carry=*It; } }
    if (TestNotNull(TEXT("Finite carried water has a visible band"),Carry))
    {
        TestFalse(TEXT("Carried water does not substitute a static sphere"),Carry->UsesAuthoredMesh());
        TestTrue(TEXT("Carried water has real ribbon geometry"),Carry->GetRibbonVertexCount()>100);
    }
    S.Hero->Build->NotifyAttackWindow(true,false,0,1,1);
    AAscendSceneBuildVisual* Stream=nullptr;
    for(TActorIterator<AAscendSceneBuildVisual> It(S.World);It;++It)
    { if (!It->IsActorBeingDestroyed() && It->GetVisualRole()==EAscendSceneVisualRole::Projectile) { Stream=*It; } }
    if (TestNotNull(TEXT("Paid heavy releases a visible water stream"),Stream))
    {
        TestFalse(TEXT("Water projectile has no placeholder mesh"),Stream->UsesAuthoredMesh());
        TestTrue(TEXT("Water projectile uses continuous stream geometry"),Stream->GetRibbonVertexCount()>100);
    }
    S.Hero->Build->ResetBuild();
    int32 Remaining=0;
    for(TActorIterator<AAscendSceneBuildVisual> It(S.World);It;++It) { if (!It->IsActorBeingDestroyed()) { ++Remaining; } }
    TestEqual(TEXT("Reset destroys carried ribbons, released streams and their attached FX"),Remaining,0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSceneEarthPresentationTest,"Ascend.Roguelike.SceneBuilds.EarthCarriesAndThrowsAuthoredRock",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendSceneEarthPresentationTest::RunTest(const FString&)
{
    using namespace AscendSceneBuildTests;
    FScope S(EAscendElement::Earth,UAscendStoneSwordRuntime::StaticClass());
    UStaticMesh* Rock=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/ArtAsset/Scene/SkyIsland/Rock/SM_SkyGarden_Pebble.SM_SkyGarden_Pebble"));
    if (!TestNotNull(TEXT("Actual authored SkyCity pebble exists"),Rock)) { return false; }
    S.Definition->SceneResourceProfile->SourceMesh=Rock;
    S.Hero->SceneElements->Add(2.f); S.Advance(1);
    int32 Carried=0;
    for(TActorIterator<AAscendSceneBuildVisual> It(S.World);It;++It)
    {
        if (It->IsActorBeingDestroyed() || It->GetVisualRole()!=EAscendSceneVisualRole::Carry) { continue; }
        ++Carried;
        TestEqual(TEXT("Shield uses the source's authored rock identity"),It->GetAuthoredMesh(),Rock);
        TestEqual(TEXT("Rock shield has no procedural or spherical substitute"),It->GetRibbonVertexCount(),0);
    }
    TestEqual(TEXT("Each finite shield piece has its own rock mesh"),Carried,2);
    S.Hero->Build->NotifyAttackWindow(true,false,0,1,1);
    int32 Thrown=0;
    for(TActorIterator<AAscendSceneBuildVisual> It(S.World);It;++It)
    {
        if (It->IsActorBeingDestroyed() || It->GetVisualRole()!=EAscendSceneVisualRole::Projectile) { continue; }
        ++Thrown;
        TestEqual(TEXT("Thrown ammunition retains the authored rock mesh"),It->GetAuthoredMesh(),Rock);
    }
    TestEqual(TEXT("One heavy throws exactly one visible rock"),Thrown,1);
    TestEqual(TEXT("The visible thrown piece consumes actual shield inventory"),S.Hero->SceneElements->GetStock(),1.f);
    return true;
}
#endif
