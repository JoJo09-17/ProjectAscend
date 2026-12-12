#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "World/Journey/AscendJourneyDefinition.h"
#include "World/Journey/AscendJourneySaveGame.h"
#include "World/Journey/AscendJourneySubsystem.h"
#include "World/Journey/Tests/AscendJourneyTestTypes.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Subsystems/SubsystemCollection.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/StrongObjectPtr.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Character/Player/AscendPlayerCharacter.h"
#include "Character/Player/AscendPlayerState.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Combat/Elements/AscendElementProfile.h"
#include "Roguelike/Elements/AscendElementResourceComponent.h"

namespace AscendJourneyTests
{
struct FSaveScope
{
    TStrongObjectPtr<UGameInstance> Session{NewObject<UGameInstance>(GEngine)};
    TStrongObjectPtr<UAscendJourneyDefinition> Definition{NewObject<UAscendJourneyDefinition>()};
    TStrongObjectPtr<UAscendJourneySubsystem> Journey;
    FString Slot=TEXT("AscendJourneyTest_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    FSaveScope():Journey(NewObject<UAscendJourneySubsystem>(Session.Get())) {Journey->SaveSlotName=Slot;}
    FString Path() const {return FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("SaveGames"),Slot+TEXT(".sav"));}
    ~FSaveScope()
    {
        // Only this fixture's GUID slot is touched; never the user's journey slot.
        UGameplayStatics::DeleteGameInSlot(Slot,0);
        IFileManager::Get().DeleteDirectory(*Path(),false,false);
    }
    UAscendJourneySubsystem* NewSession() const
    {
        // As in ElementTravel tests, do not Init/Shutdown GameInstance and disturb
        // the editor's process-wide network delegates.
        auto* Other=NewObject<UAscendJourneySubsystem>(Session.Get());Other->SaveSlotName=Slot;return Other;
    }
};
struct FPlayerWorld
{
    UWorld* World;
    FPlayerWorld()
    {
        auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
        World=UWorld::CreateWorld(EWorldType::Game,false,MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("JourneyPlayerWorld")),GetTransientPackage());
        Context.SetCurrentWorld(World);World->InitializeActorsForPlay(FURL());
    }
    ~FPlayerWorld() {World->DestroyWorld(false);GEngine->DestroyWorldContext(World);}
    AAscendPlayerCharacter* Hero() const
    {
        FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Player=World->SpawnActor<AAscendPlayerCharacter>(FVector(0,0,300),FRotator::ZeroRotator,Spawn);
        Player->SetPlayerState(World->SpawnActor<AAscendPlayerState>());
        auto* ASC=Player->GetAbilitySystemComponent();ASC->InitAbilityActorInfo(Player,Player);
        if(!ASC->HasAttributeSetForAttribute(UAscendAttributeSet::GetHealthAttribute())) ASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Player));
        ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(),100.f);
        ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(),37.f);
        ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxManaAttribute(),100.f);
        ASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(),22.f);
        Player->MeleeCombat->Profile=NewObject<UAscendMeleeProfile>(Player);
        Player->MeleeCombat->Profile->CombatStyle=EAscendCombatProfileStyle::Saber;
        Player->Elements->Profile=NewObject<UAscendElementProfile>(Player);
        Player->Elements->InitializeAbilitySystem(ASC);return Player;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendJourneyConfiguredSlotTest,"Ascend.World.Journey.NativeInitializationUsesConfiguredSlotWithoutIO",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendJourneyConfiguredSlotTest::RunTest(const FString&)
{
    TStrongObjectPtr<UGameInstance> Session(NewObject<UGameInstance>(GEngine));
    auto* Defaults=GetMutableDefault<UAscendJourneySubsystem>();
    const FString OriginalSlot=Defaults->SaveSlotName;
    const FString IsolatedSlot=TEXT("AscendJourneyInitTest_")+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    {
        TGuardValue<FString> Override(Defaults->SaveSlotName,IsolatedSlot);
        TStrongObjectPtr<UAscendJourneySubsystem> Journey(NewObject<UAscendJourneySubsystem>(Session.Get()));
        Journey->SaveSlotName=TEXT("ProjectAscendJourney"); // Reproduce the native initializer resetting the field.
        FSubsystemCollection<UGameInstanceSubsystem> Collection;
        Journey->Initialize(Collection); // Do not initialize GameInstance/all subsystems.
        TestEqual(TEXT("Initialize uses the configured CDO slot before any load"),Journey->SaveSlotName,IsolatedSlot);
        TestFalse(TEXT("Slot initialization does not load or create playable state"),Journey->IsReady());
        TestNull(TEXT("Slot initialization does not create a save object"),Journey->GetState());
        TestNull(TEXT("Slot initialization does not load a chapter definition"),Journey->GetDefinition());
        TestFalse(TEXT("Slot initialization does not create a disk file"),Journey->HasDiskSave());
        TestFalse(TEXT("Slot initialization does not queue world travel"),Journey->HasPendingArrival());
    }
    TestEqual(TEXT("The isolated test restores the original CDO slot"),Defaults->SaveSlotName,OriginalSlot);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendJourneyDefinitionTest,"Ascend.World.Journey.DefinitionStablePointsAndValidation",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendJourneyDefinitionTest::RunTest(const FString&)
{
    using namespace AscendJourneyTests;
    TStrongObjectPtr<UAscendJourneyDefinition> Definition(NewObject<UAscendJourneyDefinition>());FText Error;
    TestTrue(TEXT("The authored first chapter has complete references"),Definition->Validate(Error));
    TestEqual(TEXT("The chapter uses its stable ID"),Definition->ChapterId,FName(TEXT("Tianqiong")));
    TestEqual(TEXT("Nine main and side path points are authored"),Definition->Points.Num(),9);
    TestEqual(TEXT("The initial camp is the real journey starting point"),Definition->DefaultCampId,FName(TEXT("Camp.WindwayStation")));
    TestTrue(TEXT("The chapter descends rather than spawning the old SkyCity"),Definition->WorldMap.ToSoftObjectPath().GetLongPackageName()==TEXT("/Game/Maps/Journey/L_Tianqiong"));
    TestTrue(TEXT("Mirror arrival is separately placed in the other map"),Definition->GetPoint(Definition->DescentArrivalPoint.PointId)==nullptr);
    const FAscendJourneyPoint DuplicatePoint=Definition->Points[0];
    Definition->Points.Add(DuplicatePoint);
    TestFalse(TEXT("Duplicate stable IDs are rejected"),Definition->Validate(Error));Definition->Points.Pop();
    Definition->FallDamageFraction=2.f;
    TestFalse(TEXT("Invalid fall fractions cannot enter gameplay"),Definition->Validate(Error));Definition->FallDamageFraction=.1f;
    Definition->RequiredRepairIds.Add(TEXT("MissingRepair"));
    TestFalse(TEXT("Missing requirements cannot silently lock the chapter"),Definition->Validate(Error));Definition->RequiredRepairIds.Pop();
    Definition->DescentReturnPointId=Definition->DefaultCampId;
    TestFalse(TEXT("The mirror return must point to a descent gate"),Definition->Validate(Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendJourneyProgressTest,"Ascend.World.Journey.PermanentProgressAllCompletionOrders",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendJourneyProgressTest::RunTest(const FString&)
{
    using namespace AscendJourneyTests;FSaveScope S;
    const int32 Orders[6][3]={{0,1,2},{0,2,1},{1,0,2},{1,2,0},{2,0,1},{2,1,0}};
    for(const auto& Order:Orders)
    {
        if(!TestTrue(TEXT("Explicit new journey creates a clean slot"),S.Journey->NewJourney(S.Definition.Get()))) return false;
        TestFalse(TEXT("No chapter goal is bypassed on a new journey"),S.Journey->CanDescend());
        for(int32 Step=0;Step<3;++Step)
        {
            if(Order[Step]<2) TestTrue(TEXT("An authored repair commits"),S.Journey->CompleteRepair(Order[Step]==0 ? FName(TEXT("WindwayWest")):FName(TEXT("LiftEast"))));
            else
            {
                TestTrue(TEXT("Only the journey entrance opens dungeon context"),S.Journey->BeginDungeon(TEXT("SkyCitySideHall"),TEXT("SkyCitySideHall")));
                TestTrue(TEXT("The real dungeon completion records its first clear"),S.Journey->RecordDungeonVictory(TEXT("SkyCitySideHall")));
                TestTrue(TEXT("A win queues the original entrance"),S.Journey->EndDungeon(EAscendJourneyReturnTarget::Entrance));
            }
            TestEqual(TEXT("Unlock waits for all three goals regardless of order"),S.Journey->CanDescend(),Step==2);
        }
        TestTrue(TEXT("The descent gate gets a persistent stable flag"),S.Journey->HasFlag(TEXT("Gate.MirrorTide")));
        TestTrue(TEXT("The chapter completion is permanent"),S.Journey->HasFlag(TEXT("Tianqiong")));
        const int32 Revision=S.Journey->GetState()->Revision;
        TestTrue(TEXT("A repeated repair interaction succeeds idempotently"),S.Journey->CompleteRepair(TEXT("WindwayWest")));
        TestEqual(TEXT("Repeat interactions do not resave or duplicate progress"),S.Journey->GetState()->Revision,Revision);
    }
    TStrongObjectPtr<UAscendJourneySubsystem> Reload(S.NewSession());
    TestTrue(TEXT("Progress loads from disk in a new subsystem"),Reload->LoadOrCreate(S.Definition.Get()));
    TestTrue(TEXT("Loading keeps descent unlocked"),Reload->CanDescend());
    FAscendJourneyArrival Arrival;
    TestTrue(TEXT("A completed chapter queues the next-region outlook"),Reload->QueueDescentArrival());
    TestTrue(TEXT("The descent arrival can be consumed"),Reload->ConsumeArrival(Arrival));
    TestEqual(TEXT("The descent uses its separate authored arrival point"),Arrival.PointId,S.Definition->DescentArrivalPoint.PointId);
    TestTrue(TEXT("The descent uses the actual mirror-entry map"),Arrival.Map==S.Definition->DescentMap);
    TestEqual(TEXT("The outlook does not invent a new chapter progression state"),Arrival.ChapterId,FName(TEXT("Tianqiong")));
    TestTrue(TEXT("Returning from the outlook can queue the original gate"),Reload->QueueWorldArrival(S.Definition->DescentReturnPointId));
    TestTrue(TEXT("The return arrival exists"),Reload->ConsumeArrival(Arrival));
    TestTrue(TEXT("The outlook return uses the actual chapter world map"),Arrival.Map==S.Definition->WorldMap);
    TestEqual(TEXT("The outlook return arrives at the descent gate"),Arrival.PointId,FName(TEXT("Gate.MirrorTide")));
    TestTrue(TEXT("A replay can begin after chapter completion"),Reload->BeginDungeon(TEXT("SkyCitySideHall"),TEXT("SkyCitySideHall")));
    TestTrue(TEXT("Failure in a replay returns to camp"),Reload->EndDungeon(EAscendJourneyReturnTarget::Camp));
    TestTrue(TEXT("An already completed chapter never relocks on failure"),Reload->CanDescend());
    FAscendJourneyPoint LaterRepair;LaterRepair.PointId=TEXT("FutureRepair");LaterRepair.Kind=EAscendJourneyPointKind::Repair;
    S.Definition->Points.Add(LaterRepair);S.Definition->RequiredRepairIds.Add(LaterRepair.PointId);
    TestTrue(TEXT("Later content requirements do not erase an earned unlock"),Reload->CanDescend());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendJourneyContextTest,"Ascend.World.Journey.ContextReturnAndNoDungeonResume",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendJourneyContextTest::RunTest(const FString&)
{
    using namespace AscendJourneyTests;FSaveScope S;
    if(!TestTrue(TEXT("The absent slot creates the initial chapter"),S.Journey->LoadOrCreate(S.Definition.Get()))) return false;
    TestTrue(TEXT("The starting camp is immediately active"),S.Journey->HasFlag(TEXT("Camp.WindwayStation")));
    TestTrue(TEXT("A new camp becomes the failure checkpoint"),S.Journey->ActivateCamp(TEXT("Camp.SuspensionLookout")));
    TestFalse(TEXT("Legacy or unrelated dungeons cannot credit the chapter"),S.Journey->RecordDungeonVictory(TEXT("SkyCitySideHall")));
    TestFalse(TEXT("Wrong entrance IDs cannot start a context"),S.Journey->BeginDungeon(TEXT("SkyCitySideHall"),TEXT("OldLift")));
    TestTrue(TEXT("An authored entrance starts a context"),S.Journey->BeginDungeon(TEXT("SkyCitySideHall"),TEXT("SkyCitySideHall")));
    TestFalse(TEXT("Nested starts cannot replace the origin"),S.Journey->BeginDungeon(TEXT("SkyCitySideHall"),TEXT("SkyCitySideHall")));
    TestTrue(TEXT("The correct dungeon map can consume the bridge"),S.Journey->IsDungeonContextForMap(TEXT("/Game/Maps/Journey/L_SkyCitySideHall")));
    TestFalse(TEXT("The old SkyCity does not match the new journey bridge"),S.Journey->IsDungeonContextForMap(TEXT("/Game/Maps/SkyCity/L_SkyCity")));
    TestTrue(TEXT("Repeated setup after OpenLevel is cached"),S.Journey->LoadOrCreate(S.Definition.Get()));
    TestTrue(TEXT("Cached setup preserves the active context"),S.Journey->HasActiveDungeonContext());
    TestTrue(TEXT("Retreat returns to the entrance"),S.Journey->EndDungeon(EAscendJourneyReturnTarget::Entrance));
    FAscendJourneyArrival Arrival;
    TestTrue(TEXT("The flow can consume its arrival"),S.Journey->ConsumeArrival(Arrival));
    TestEqual(TEXT("Retreat location is the dungeon entrance"),Arrival.PointId,FName(TEXT("SkyCitySideHall")));
    TestFalse(TEXT("The same arrival cannot be applied twice"),S.Journey->ConsumeArrival(Arrival));
    TestTrue(TEXT("A later attempt starts independently"),S.Journey->BeginDungeon(TEXT("SkyCitySideHall"),TEXT("SkyCitySideHall")));
    TestTrue(TEXT("Death queues the active camp"),S.Journey->EndDungeon(EAscendJourneyReturnTarget::Camp));
    TestTrue(TEXT("The camp arrival exists"),S.Journey->ConsumeArrival(Arrival));
    TestEqual(TEXT("Failure uses the most recently activated camp"),Arrival.PointId,FName(TEXT("Camp.SuspensionLookout")));
    TestTrue(TEXT("The flow is asked to restore fresh pawn resources"),Arrival.bResetVitals);
    TestTrue(TEXT("Another attempt can be interrupted by quitting"),S.Journey->BeginDungeon(TEXT("SkyCitySideHall"),TEXT("SkyCitySideHall")));
    TStrongObjectPtr<UAscendJourneySubsystem> Reload(S.NewSession());
    TestTrue(TEXT("A new session reads permanent progress"),Reload->LoadOrCreate(S.Definition.Get()));
    TestFalse(TEXT("In-progress dungeon rooms are never resumed"),Reload->HasActiveDungeonContext());
    TestTrue(TEXT("Continue queues the active camp"),Reload->ConsumeArrival(Arrival));
    TestEqual(TEXT("Continue resumes from camp, not inside the dungeon"),Arrival.PointId,FName(TEXT("Camp.SuspensionLookout")));
    TestFalse(TEXT("An interrupted attempt never creates a victory"),Reload->HasFlag(TEXT("SkyCitySideHall")));
    TestTrue(TEXT("Explicit new journey discards old progress"),Reload->NewJourney(S.Definition.Get()));
    TestEqual(TEXT("New journey returns to its initial camp"),Reload->GetActiveCampId(),FName(TEXT("Camp.WindwayStation")));
    TestFalse(TEXT("New journey clears other activated camps"),Reload->HasFlag(TEXT("Camp.SuspensionLookout")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendJourneyReadProtectionTest,"Ascend.World.Journey.FailedReadNeverOverwritesExistingSlot",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendJourneyReadProtectionTest::RunTest(const FString&)
{
    using namespace AscendJourneyTests;FSaveScope S;
    auto* Future=NewObject<UAscendJourneySaveGame>();Future->SaveVersion=UAscendJourneySaveGame::CurrentVersion+1;
    Future->ActivatedCampIds.Add(Future->ActiveCampId);
    if(!TestTrue(TEXT("The fixture writes a future-version slot"),UGameplayStatics::SaveGameToSlot(Future,S.Slot,0))) return false;
    TArray<uint8> Before,After;FFileHelper::LoadFileToArray(Before,*S.Path());
    TestFalse(TEXT("Unsupported versions do not silently create a new journey"),S.Journey->LoadOrCreate(S.Definition.Get()));
    TestTrue(TEXT("Failed reads block writes"),S.Journey->IsSaveWriteBlocked());
    TestFalse(TEXT("No playable state is exposed after a failed read"),S.Journey->IsReady());
    TestFalse(TEXT("Auto-save refuses to overwrite the unreadable slot"),S.Journey->Save());
    TestFalse(TEXT("Progress actions cannot overwrite the unreadable slot"),S.Journey->CompleteRepair(TEXT("WindwayWest")));
    FFileHelper::LoadFileToArray(After,*S.Path());
    TestTrue(TEXT("The failed load and mutation preserve every original byte"),Before==After);
    TestTrue(TEXT("The UI can show an explicit failure reason"),!S.Journey->GetLastError().IsEmpty());
    TestTrue(TEXT("Only explicit new journey may replace the bad slot"),S.Journey->NewJourney(S.Definition.Get()));
    TestFalse(TEXT("Successful explicit replacement clears the write block"),S.Journey->IsSaveWriteBlocked());
    TestTrue(TEXT("The replacement uses the supported version"),S.Journey->GetState()->SaveVersion==UAscendJourneySaveGame::CurrentVersion);
    auto* WrongType=NewObject<UAscendJourneyForeignSaveFixture>();UGameplayStatics::SaveGameToSlot(WrongType,S.Slot,0);
    TStrongObjectPtr<UAscendJourneySubsystem> Wrong(S.NewSession());
    TestFalse(TEXT("Another save class is not mistaken for a missing slot"),Wrong->LoadOrCreate(S.Definition.Get()));
    TestTrue(TEXT("Wrong-class saves also block writes"),Wrong->IsSaveWriteBlocked());
    auto* Invalid=NewObject<UAscendJourneySaveGame>();Invalid->ActiveCampId=TEXT("NotAnAuthoredCamp");Invalid->ActivatedCampIds.Add(Invalid->ActiveCampId);
    UGameplayStatics::SaveGameToSlot(Invalid,S.Slot,0);
    TStrongObjectPtr<UAscendJourneySubsystem> InvalidCamp(S.NewSession());
    TestFalse(TEXT("An invalid checkpoint is rejected instead of teleporting to an arbitrary point"),InvalidCamp->LoadOrCreate(S.Definition.Get()));
    TestTrue(TEXT("Invalid progression records also block writes"),InvalidCamp->IsSaveWriteBlocked());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendJourneyWriteFailureTest,"Ascend.World.Journey.DiskWriteFailureReportsWithoutCommitting",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendJourneyWriteFailureTest::RunTest(const FString&)
{
    using namespace AscendJourneyTests;FSaveScope S;
    // An empty directory at the save file's exact GUID path forces the real
    // Windows save backend to fail opening a file, without filling the disk.
    if(!TestTrue(TEXT("A local fixture can reserve its own target path"),IFileManager::Get().MakeDirectory(*S.Path(),true))) return false;
    TestFalse(TEXT("The real disk write failure is returned to the menu"),S.Journey->NewJourney(S.Definition.Get()));
    TestFalse(TEXT("A failed initial write never exposes unsaved progress"),S.Journey->IsReady());
    TestTrue(TEXT("A write failure has a readable error"),!S.Journey->GetLastError().IsEmpty());
    TestTrue(TEXT("The fixture removes only its empty directory"),IFileManager::Get().DeleteDirectory(*S.Path(),false,false));
    TestTrue(TEXT("A deliberate retry can create the journey after storage is fixed"),S.Journey->NewJourney(S.Definition.Get()));
    const auto* Before=S.Journey->GetState();
    S.Journey->SaveSlotName=TEXT("../InvalidSlot");
    TestFalse(TEXT("Changing to an invalid slot cannot write outside the save area"),S.Journey->CompleteRepair(TEXT("WindwayWest")));
    TestTrue(TEXT("Rejected persistence never commits a new state object"),S.Journey->GetState()==Before);
    TestFalse(TEXT("Rejected persistence never commits repair progress"),S.Journey->GetState()->CompletedRepairIds.Contains(TEXT("WindwayWest")));
    S.Journey->SaveSlotName=S.Slot;
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendJourneyChoiceTest,"Ascend.World.Journey.SaberElementChoicePersistsWithoutStartingBuild",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendJourneyChoiceTest::RunTest(const FString&)
{
    using namespace AscendJourneyTests;FSaveScope S;FPlayerWorld W;
    if(!TestTrue(TEXT("A new journey is ready"),S.Journey->NewJourney(S.Definition.Get()))) return false;
    auto* Hero=W.Hero();auto* ASC=Hero->GetAbilitySystemComponent();
    TestTrue(TEXT("A player without a selection can save its safe default"),S.Journey->SavePlayerChoice(Hero));
    TestEqual(TEXT("The fallback is Wind"),S.Journey->GetElement(),EAscendElement::Wind);
    TestTrue(TEXT("The new world restores Wind when no choice was made"),S.Journey->RestorePlayerChoice(Hero));
    for(EAscendElement Element:{EAscendElement::Wind,EAscendElement::Thunder,EAscendElement::Water,EAscendElement::Fire,EAscendElement::Earth})
    {
        TestTrue(TEXT("Every authored element can be selected"),Hero->Elements->SetElement(Element));
        TestTrue(TEXT("Every selected element can persist"),S.Journey->SavePlayerChoice(Hero));
        TStrongObjectPtr<UAscendJourneySubsystem> Reload(S.NewSession());
        TestTrue(TEXT("Choice is restored from the disk slot"),Reload->LoadOrCreate(S.Definition.Get()));
        TestEqual(TEXT("Saved element is exact"),Reload->GetElement(),Element);
    }
    TestEqual(TEXT("Profession remains Saber"),S.Journey->GetProfessionId(),FName(TEXT("Saber")));
    TestTrue(TEXT("The persistence layer does not heal the current pawn"),FMath::IsNearlyEqual(ASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()),37.f));
    TestFalse(TEXT("Restoring a world choice does not enable local build resources"),Hero->SceneElements->IsEnabled());
    Hero->MeleeCombat->Profile->CombatStyle=EAscendCombatProfileStyle::Fighter;
    TestFalse(TEXT("Unsupported runtime profession changes do not overwrite the saved Saber"),S.Journey->SavePlayerChoice(Hero));
    TestEqual(TEXT("Rejected profession changes preserve the last element"),S.Journey->GetElement(),EAscendElement::Earth);
    return true;
}
#endif
