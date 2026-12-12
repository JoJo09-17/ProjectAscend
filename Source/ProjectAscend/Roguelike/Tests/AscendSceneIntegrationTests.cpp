#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Roguelike/Tests/AscendBuildTestRuntime.h"
#include "Roguelike/AscendBuildComponent.h"
#include "Roguelike/AscendEmberBuild.h"
#include "Roguelike/Elements/AscendElementResourceComponent.h"
#include "Roguelike/Elements/AscendElementResourceProfile.h"
#include "Roguelike/Elements/AscendSceneElementSubsystem.h"
#include "Roguelike/Elements/AscendSceneElementSource.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "Character/Player/AscendPlayerCharacter.h"
#include "Character/Player/AscendPlayerState.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Combat/Elements/AscendElementProfile.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendEmberSceneResourceTest,
    "Ascend.Roguelike.SceneElements.EmberRequiresFireAndResetRetiresResources",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendEmberSceneResourceTest::RunTest(const FString&)
{
    FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game,false,
        MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("EmberResourceIntegration")),GetTransientPackage());
    Context.SetCurrentWorld(World);
    World->InitializeActorsForPlay(FURL());
    FActorSpawnParameters Spawn; Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Hero = World->SpawnActor<AAscendPlayerCharacter>(FVector(0,0,300),FRotator::ZeroRotator,Spawn);
    Hero->SetPlayerState(World->SpawnActor<AAscendPlayerState>());
    auto* ASC = Hero->GetAbilitySystemComponent();
    ASC->InitAbilityActorInfo(Hero,Hero);
    if (!ASC->HasAttributeSetForAttribute(UAscendAttributeSet::GetHealthAttribute())) { ASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Hero)); }
    ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(),100.f);
    ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(),100.f);
    ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxManaAttribute(),100.f);
    ASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(),0.f);
    Hero->MeleeCombat->Profile = NewObject<UAscendMeleeProfile>(Hero);
    Hero->MeleeCombat->Profile->CombatStyle = EAscendCombatProfileStyle::Saber;
    Hero->Elements->Profile = NewObject<UAscendElementProfile>(Hero);
    Hero->Elements->InitializeAbilitySystem(ASC);
    Hero->Elements->SetElement(EAscendElement::Fire);
    auto* Target = World->SpawnActor<AAscendBuildTestEnemy>(FVector(140,0,300),FRotator::ZeroRotator,Spawn);
    auto* TargetASC = Target->GetAbilitySystemComponent();
    TargetASC->InitAbilityActorInfo(Target,Target);
    if (!TargetASC->HasAttributeSetForAttribute(UAscendAttributeSet::GetHealthAttribute())) { TargetASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Target)); }
    TargetASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(),10000.f);
    TargetASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(),10000.f);
    Target->GetCapsuleComponent()->SetCollisionObjectType(ECC_Pawn);
    Target->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Target->GetCapsuleComponent()->SetCollisionResponseToAllChannels(ECR_Overlap);
    Target->GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    auto* Definition = NewObject<UAscendEmberBuildDefinition>(Hero);
    Definition->BuildId = TEXT("QA.Fire.SceneIntegration");
    Definition->SceneResourceProfile = NewObject<UAscendElementResourceProfile>(Definition);
    TestTrue(TEXT("Opt-in build starts"),Hero->Build->StartBuild(Definition,17));
    auto* Runtime = Cast<UAscendEmberBuildRuntime>(Hero->Build->GetRuntime());
    TestNotNull(TEXT("Real Ember runtime"),Runtime);
    if (Runtime)
    {
        FAscendBuildHit Hit; Hit.Target=Target; Hit.Point=Target->GetActorLocation();
        Hit.HealthBefore=10000.f; Hit.HealthAfter=9990.f; Hit.WindowId=1; Hit.AttackId=1;
        Hero->Build->NotifyDirectHit(Hit);
        TestEqual(TEXT("Physical hit without fire cannot brand"),Runtime->GetEmberStacks(Target),0);
        Hero->SceneElements->Add(1.f);
        Hero->Build->NotifyAttackWindow(false,false,0,99,99);
        Hero->Build->NotifyAttackWindow(false,false,0,99,99);
        TestEqual(TEXT("Duplicate window event pays environment exposure once"),Hero->SceneElements->GetStock(),.75f);
        Hero->SceneElements->Consume(.75f);
        Hero->SceneElements->Add(3.f);
        for (uint64 Window=2;Window<=4;++Window)
        {
            Hit.WindowId=Hit.AttackId=Window;
            Hero->Build->NotifyDirectHit(Hit);
            Hero->Build->NotifyDirectHit(Hit);
            TestEqual(TEXT("Duplicate delivery never adds another stack"),Runtime->GetEmberStacks(Target),int32(Window-1));
        }
        TestEqual(TEXT("Three windows spend exactly three units"),Hero->SceneElements->GetStock(),0.f);
        Hit.bHeavy=true; Hit.WindowId=Hit.AttackId=5;
        Hero->Build->NotifyDirectHit(Hit);
        TestEqual(TEXT("Fire already on target can be detonated without fresh stock"),Runtime->GetDetonationCount(),1);
        TestEqual(TEXT("Detonation consumes target embers"),Runtime->GetEmberStacks(Target),0);
        TestTrue(TEXT("Explosion reaches actual GAS health"),TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute())<10000.f);
        auto* Scene = World->GetSubsystem<UAscendSceneElementSubsystem>();
        auto* Source = Scene ? Scene->SpawnSource(EAscendElement::Fire,FVector(200,0,300),3.f,80.f,10.f,Hero) : nullptr;
        TestNotNull(TEXT("Live manufactured-type scene source"),Source);
        Hero->SceneElements->Add(2.f);
        Hero->Build->ResetBuild();
        TestFalse(TEXT("Reset disables resource layer"),Hero->SceneElements->IsEnabled());
        TestEqual(TEXT("Reset discards carried stock"),Hero->SceneElements->GetStock(),0.f);
        TestTrue(TEXT("Reset retires owned sources"),!IsValid(Source)||Source->IsActorBeingDestroyed());
    }
    World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
    return true;
}
#endif
