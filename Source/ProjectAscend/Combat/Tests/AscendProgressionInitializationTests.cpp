#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/Magic/AscendMagicScrollComponent.h"
#include "Combat/Magic/AscendSpellbookSubsystem.h"
#include "World/Journey/AscendJourneyDirector.h"
#include "World/Journey/AscendJourneySubsystem.h"
#include "World/Journey/AscendJourneySaveGame.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Components/SceneComponent.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/StrongObjectPtr.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

/** Uninitialized GI plus direct production helper injection keeps all IO on two GUID profiles. */
struct FAscendProgressionInitializationFixture
{
    FString Token = FGuid::NewGuid().ToString(EGuidFormats::Digits);
    FString BookSlot = TEXT("AscendProgressionInitBook_") + Token;
    FString JourneySlot = TEXT("AscendProgressionInitJourney_") + Token;
    TStrongObjectPtr<UGameInstance> Session{NewObject<UGameInstance>(GEngine)};
    TStrongObjectPtr<UAscendSpellbookSubsystem> Book{NewObject<UAscendSpellbookSubsystem>(Session.Get())};
    TStrongObjectPtr<UAscendJourneySubsystem> Journey{NewObject<UAscendJourneySubsystem>(Session.Get())};
    TStrongObjectPtr<UAscendJourneyDefinition> Definition{NewObject<UAscendJourneyDefinition>()};
    TStrongObjectPtr<UAscendMagicScrollCatalog> Catalog{NewObject<UAscendMagicScrollCatalog>()};
    UWorld* World = nullptr;
    AActor* Owner = nullptr;
    UAscendMagicScrollComponent* Magic = nullptr;
    FAscendProgressionInitializationFixture()
    {
        Book->SetSaveSlotName(BookSlot); Journey->SaveSlotName = JourneySlot;
        Catalog->bUnlockByLevelDrops = true;
        Catalog->ProgressionProfile = NewObject<UAscendCharacterProgressionDefinition>(Catalog.Get());
        Catalog->ProgressionProfile->NormalDropChance = 0.f;
        auto* Scroll = NewObject<UAscendMagicScrollDefinition>(Catalog.Get());
        Scroll->SpellId = TEXT("init-wind"); Scroll->DisplayName = FText::FromString(TEXT("Initial wind"));
        Catalog->Scrolls.Add(Scroll); Catalog->StarterSpells.Add(Scroll->SpellId);
        World = UWorld::CreateWorld(EWorldType::Game, false,
            MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("ProgressionInitializationWorld")));
        if (!World) { return; }
        auto& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
        Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
        Owner = World->SpawnActor<AActor>();
        auto* Root = NewObject<USceneComponent>(Owner);
        Owner->SetRootComponent(Root); Owner->AddInstanceComponent(Root); Root->RegisterComponent();
        Owner->SetActorLocation(FVector(1200, 2300, 3400));
        Magic = NewObject<UAscendMagicScrollComponent>(Owner);
        Magic->Catalog = Catalog.Get(); Magic->Book = Book.Get(); Magic->ProgressionJourneyDefinition = Definition.Get();
        Owner->AddInstanceComponent(Magic); Magic->RegisterComponent();
        // LoadOrCreate broadcasts synchronously. Exercise the production callback while the helper is guarded.
        Journey->OnProgressChanged.AddDynamic(Magic, &UAscendMagicScrollComponent::RefreshDiscoveryRewards);
    }
    void Refresh() { Magic->RefreshCharacterProgressionForJourney(Journey.Get()); }
    void UseReaders(UAscendSpellbookSubsystem* NewBook, UAscendJourneySubsystem* NewJourney)
    {
        Journey->OnProgressChanged.RemoveAll(Magic);
        Book.Reset(NewBook); Journey.Reset(NewJourney); Magic->Book = Book.Get();
        Journey->OnProgressChanged.AddDynamic(Magic, &UAscendMagicScrollComponent::RefreshDiscoveryRewards);
    }
    static FString Path(const FString& Slot)
    { return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames"), Slot + TEXT(".sav")); }
    static void BlockWrites(const FString& Slot)
    {
        UGameplayStatics::DeleteGameInSlot(Slot, 0);
        IFileManager::Get().MakeDirectory(*Path(Slot), true);
    }
    static void RestoreWrites(const FString& Slot) { IFileManager::Get().DeleteDirectory(*Path(Slot), false, false); }
    ~FAscendProgressionInitializationFixture()
    {
        if (Journey.IsValid() && Magic) { Journey->OnProgressChanged.RemoveAll(Magic); }
        if (World) { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); }
        for (const FString& Slot : {BookSlot, JourneySlot})
        {
            IFileManager::Get().DeleteDirectory(*Path(Slot), false, false);
            UGameplayStatics::DeleteGameInSlot(Slot, 0);
        }
    }
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendProgressionStandaloneIdentityTest,
    "Ascend.Magic.CharacterProgression.StandaloneMapReusesDurableJourneyIdentity",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendProgressionStandaloneIdentityTest::RunTest(const FString&)
{
    FAscendProgressionInitializationFixture F;
    if (!TestNotNull(TEXT("Isolated world component exists"), F.Magic)) { return false; }
    TestNull(TEXT("Fixture cannot resolve any default game-instance saves"), F.World->GetGameInstance());
    TestNull(TEXT("No journey director owns this map"), AAscendJourneyDirector::FindDirector(F.Magic));
    const FVector Position = F.Owner->GetActorLocation();
    F.Refresh();
    if (!TestTrue(TEXT("Fallback loads configured journey"), F.Journey->IsReady()) ||
        !TestTrue(TEXT("Fallback initializes book"), F.Book->IsReady())) { return false; }
    const FGuid Identity = F.Journey->GetProgressionId();
    TestTrue(TEXT("Fallback creates durable identity"), Identity.IsValid());
    TestFalse(TEXT("Identity-only load does not leave a camp arrival"), F.Journey->HasPendingArrival());
    TestEqual(TEXT("Identity-only load never moves the actor"), F.Owner->GetActorLocation(), Position);
    TestTrue(TEXT("Standalone kill can now grant XP"), F.Book->QueueCombatReward(FGuid::NewGuid(), EAscendProgressionRewardKind::Normal, EAscendElement::Wind));
    TestEqual(TEXT("Standalone kill XP is published"), F.Book->GetTotalExperience(), int64(20));
    F.Refresh();
    TestEqual(TEXT("Periodic refresh does not regenerate identity"), F.Journey->GetProgressionId(), Identity);
    TestEqual(TEXT("Periodic refresh does not reset XP"), F.Book->GetTotalExperience(), int64(20));
    auto* NewBook = NewObject<UAscendSpellbookSubsystem>(F.Session.Get()); NewBook->SetSaveSlotName(F.BookSlot);
    auto* NewJourney = NewObject<UAscendJourneySubsystem>(F.Session.Get()); NewJourney->SaveSlotName = F.JourneySlot;
    F.UseReaders(NewBook, NewJourney); F.Refresh();
    TestEqual(TEXT("New readers reuse persisted identity"), F.Journey->GetProgressionId(), Identity);
    TestEqual(TEXT("New readers restore XP"), F.Book->GetTotalExperience(), int64(20));
    TestFalse(TEXT("Reload still has no unrelated arrival request"), F.Journey->HasPendingArrival());
    TestTrue(TEXT("Existing flow may queue its own arrival"), F.Journey->QueueCampArrival());
    F.Refresh();
    TestTrue(TEXT("Ready journey refresh preserves existing flow arrival"), F.Journey->HasPendingArrival());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendProgressionInitializationRetryTest,
    "Ascend.Magic.CharacterProgression.InitialWriteFailuresRecoverWithoutReload",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendProgressionInitializationRetryTest::RunTest(const FString&)
{
    FAscendProgressionInitializationFixture F;
    if (!TestNotNull(TEXT("Isolated world component exists"), F.Magic)) { return false; }
    F.BlockWrites(F.BookSlot);
    F.Refresh();
    TestFalse(TEXT("First book write failure stays unready"), F.Book->IsReady());
    TestTrue(TEXT("Storage failure remains eligible for protected retry"), F.Book->CanRetryInitialization());
    TestFalse(TEXT("Initialization failure is visible"), F.Magic->GetLastCastFailure().IsEmpty());
    F.RestoreWrites(F.BookSlot);
    F.BlockWrites(F.JourneySlot);
    F.Refresh();
    TestTrue(TEXT("Book recovers in the same component"), F.Book->IsReady());
    TestFalse(TEXT("Journey initial write failure remains unready"), F.Journey->IsReady());
    TestFalse(TEXT("Journey write failure is not classified as corrupt data"), F.Journey->IsSaveWriteBlocked());
    // Once an attempted identity load chose a definition, later retries must prefer it.
    auto* Alternate = NewObject<UAscendJourneyDefinition>(F.Session.Get());
    Alternate->ChapterId = TEXT("DifferentChapter"); F.Magic->ProgressionJourneyDefinition = Alternate;
    F.RestoreWrites(F.JourneySlot); F.Refresh();
    TestTrue(TEXT("Journey recovers without map reload"), F.Journey->IsReady());
    TestEqual(TEXT("Retry retains its existing journey definition"), F.Journey->GetDefinition(), F.Definition.Get());
    TestTrue(TEXT("Subsequent kill earns XP"), F.Book->QueueCombatReward(FGuid::NewGuid(), EAscendProgressionRewardKind::Normal, EAscendElement::Wind));
    TestEqual(TEXT("Recovered progression receives XP"), F.Book->GetTotalExperience(), int64(20));
    TestFalse(TEXT("Recovery leaves no camp arrival"), F.Journey->HasPendingArrival());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendProgressionMalformedInitializationTest,
    "Ascend.Magic.CharacterProgression.AutomaticInitializationPreservesMalformedSaves",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendProgressionMalformedInitializationTest::RunTest(const FString&)
{
    {
        FAscendProgressionInitializationFixture F;
        if (!TestNotNull(TEXT("Book protection fixture exists"), F.Magic)) { return false; }
        auto* Future = NewObject<UAscendSpellbookSaveGame>(); Future->Version = 999;
        TestTrue(TEXT("Write future-version book fixture"), UGameplayStatics::SaveGameToSlot(Future, F.BookSlot, 0));
        TArray<uint8> Before, After;
        FFileHelper::LoadFileToArray(Before, *F.Path(F.BookSlot));
        F.Refresh(); F.Refresh();
        TestFalse(TEXT("Unsupported book remains protected"), F.Book->IsReady());
        TestFalse(TEXT("Unsupported book is not automatically retried"), F.Book->CanRetryInitialization());
        FFileHelper::LoadFileToArray(After, *F.Path(F.BookSlot));
        TestTrue(TEXT("Unsupported book bytes unchanged"), Before == After);
        TestFalse(TEXT("Book failure does not initialize unrelated journey"), F.Journey->IsReady());
    }
    {
        FAscendProgressionInitializationFixture F;
        if (!TestNotNull(TEXT("Journey protection fixture exists"), F.Magic)) { return false; }
        auto* Future = NewObject<UAscendJourneySaveGame>(); Future->SaveVersion = 999;
        TestTrue(TEXT("Write future-version journey fixture"), UGameplayStatics::SaveGameToSlot(Future, F.JourneySlot, 0));
        TArray<uint8> Before, After;
        FFileHelper::LoadFileToArray(Before, *F.Path(F.JourneySlot));
        F.Refresh(); F.Refresh();
        TestFalse(TEXT("Unsupported journey remains protected"), F.Journey->IsReady());
        TestTrue(TEXT("Unsupported journey blocks automatic retry"), F.Journey->IsSaveWriteBlocked());
        FFileHelper::LoadFileToArray(After, *F.Path(F.JourneySlot));
        TestTrue(TEXT("Unsupported journey bytes unchanged"), Before == After);
        TestFalse(TEXT("Journey failure remains visible"), F.Magic->GetLastCastFailure().IsEmpty());
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendProgressionDirectorOwnershipTest,
    "Ascend.Magic.CharacterProgression.DirectorOwnsJourneyInitializationAndArrival",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendProgressionDirectorOwnershipTest::RunTest(const FString&)
{
    FAscendProgressionInitializationFixture F;
    if (!TestNotNull(TEXT("Director ownership fixture exists"), F.Magic)) { return false; }
    auto* Director = F.World->SpawnActor<AAscendJourneyDirector>();
    if (!TestNotNull(TEXT("Journey director exists"), Director)) { return false; }
    Director->Definition = F.Definition.Get();
    F.Refresh();
    TestFalse(TEXT("Fallback does not initialize over an existing director"), F.Journey->IsReady());
    TestFalse(TEXT("Director still owns first journey disk write"), UGameplayStatics::DoesSaveGameExist(F.JourneySlot, 0));
    TestFalse(TEXT("Waiting for director is reported to the player"), F.Magic->GetLastCastFailure().IsEmpty());
    TestTrue(TEXT("Director flow may load its journey"), F.Journey->LoadOrCreate(F.Definition.Get()));
    TestTrue(TEXT("Director loading queues intended camp arrival"), F.Journey->HasPendingArrival());
    F.Refresh();
    TestTrue(TEXT("Character progression does not consume director arrival"), F.Journey->HasPendingArrival());
    TestTrue(TEXT("Director initialized identity enables rewards"), F.Book->QueueCombatReward(FGuid::NewGuid(), EAscendProgressionRewardKind::Normal, EAscendElement::Wind));
    TestEqual(TEXT("Main-flow reward committed"), F.Book->GetTotalExperience(), int64(20));
    return true;
}
#endif
