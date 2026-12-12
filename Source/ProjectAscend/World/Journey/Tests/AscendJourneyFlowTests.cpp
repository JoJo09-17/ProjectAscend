#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "World/Journey/AscendJourneyDirector.h"
#include "Character/Player/AscendPlayerCharacter.h"
#include "Character/Player/AscendPlayerState.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Combat/Elements/AscendElementProfile.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "Roguelike/AscendBuildComponent.h"
#include "Roguelike/AscendBuildDefinition.h"
#include "Roguelike/Elements/AscendElementResourceComponent.h"
#include "Roguelike/Elements/AscendElementResourceProfile.h"
#include "Roguelike/Tests/AscendBuildTestRuntime.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendJourneyTransientBoundaryTest,"Ascend.World.Journey.FlowClearsDungeonStateAndRestoresVitals",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendJourneyTransientBoundaryTest::RunTest(const FString&)
{
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
    auto* World=UWorld::CreateWorld(EWorldType::Game,false,MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("JourneyFlowWorld")),GetTransientPackage());
    Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
    FActorSpawnParameters Spawn; Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Hero=World->SpawnActor<AAscendPlayerCharacter>(FVector(0,0,300),FRotator::ZeroRotator,Spawn);
    Hero->SetPlayerState(World->SpawnActor<AAscendPlayerState>());
    auto* ASC=Hero->GetAbilitySystemComponent(); ASC->InitAbilityActorInfo(Hero,Hero);
    if(!ASC->HasAttributeSetForAttribute(UAscendAttributeSet::GetHealthAttribute())) { ASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Hero)); }
    ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(),150.f);
    ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(),57.f);
    ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxManaAttribute(),100.f);
    ASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(),34.f);
    Hero->MeleeCombat->Profile=NewObject<UAscendMeleeProfile>(Hero); Hero->MeleeCombat->Profile->CombatStyle=EAscendCombatProfileStyle::Saber;
    Hero->Elements->Profile=NewObject<UAscendElementProfile>(Hero); Hero->Elements->InitializeAbilitySystem(ASC); Hero->Elements->SetElement(EAscendElement::Wind);
    auto* Definition=NewObject<UAscendBuildDefinition>(Hero); Definition->BuildId=TEXT("Test.JourneyBoundary"); Definition->Element=EAscendElement::Wind; Definition->RuntimeClass=UAscendBuildTestRuntime::StaticClass();
    auto* Build=Hero->FindComponentByClass<UAscendBuildComponent>();
    TestTrue(TEXT("A real dungeon runtime is active before crossing its boundary"),Build && Build->StartBuild(Definition,19));
    auto* Runtime=Build ? Cast<UAscendBuildTestRuntime>(Build->GetRuntime()):nullptr;
    auto* Resources=Hero->FindComponentByClass<UAscendElementResourceComponent>();
    Resources->Configure(NewObject<UAscendElementResourceProfile>(Hero),EAscendElement::Wind); Resources->Add(7.f); Resources->SetGathering(true);
    TestTrue(TEXT("Boundary fixture carries temporary element units"),Resources->GetStock()>0.f);
    AAscendJourneyDirector::ClearPlayerTransientState(Hero,false);
    TestTrue(TEXT("Leaving/canceling the run shuts down its actual runtime"),Runtime && Runtime->bShutdown);
    TestNull(TEXT("Wild chapter does not retain a dungeon build"),Build->GetActiveDefinition());
    TestEqual(TEXT("Carried element stock is discarded"),Resources->GetStock(),0.f);
    TestFalse(TEXT("Gathering cannot continue after cleanup"),Resources->IsGathering());
    TestEqual(TEXT("Nonlethal fall cleanup cannot heal the player"),ASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()),57.f);
    TestEqual(TEXT("Nonlethal fall cleanup cannot replenish mana"),ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute()),34.f);
    AAscendJourneyDirector::ClearPlayerTransientState(Hero,true);
    TestEqual(TEXT("Arrival restores full current max health"),ASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()),150.f);
    TestEqual(TEXT("Arrival starts from exactly ten mana"),ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute()),10.f);
    TestEqual(TEXT("The permanent chosen element survives temporary cleanup"),Hero->Elements->GetElement(),EAscendElement::Wind);
    TestFalse(TEXT("Legacy world without journey context is never rerouted"),AAscendJourneyDirector::ReturnFromDungeon(World,false));
    TestFalse(TEXT("World without a director never consumes an interaction"),AAscendJourneyDirector::TryInteractFocused(World));
    World->DestroyWorld(false); GEngine->DestroyWorldContext(World); return true;
}
#endif
