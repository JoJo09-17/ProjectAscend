#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "UI/AscendCombatHUDWidget.h"
#include "UI/AscendCombatHUDProfile.h"
#include "Combat/Magic/AscendMagicScrollComponent.h"
#include "Combat/Magic/AscendMagicScrollDefinition.h"
#include "Combat/Magic/AscendSpellbookSubsystem.h"
#include "Combat/Progression/AscendCharacterProgressionDefinition.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
/** No GameInstance::Init, PlayerAdded, BeginPlay, authored assets, or personal save slot. */
struct FCharacterExperienceHUDWorld
{
    const FString SaveSlot = TEXT("AscendExperienceHUD_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    TStrongObjectPtr<UGameInstance> Session{NewObject<UGameInstance>(GEngine)};
    TStrongObjectPtr<UAscendSpellbookSubsystem> Book{NewObject<UAscendSpellbookSubsystem>(Session.Get())};
    TStrongObjectPtr<ULocalPlayer> LocalPlayer{NewObject<ULocalPlayer>(GEngine)};
    TStrongObjectPtr<UAscendCombatHUDWidget> HUD{NewObject<UAscendCombatHUDWidget>(Session.Get())};
    UWorld* World = nullptr;
    APlayerController* Controller = nullptr;
    APawn* Pawn = nullptr;

    FCharacterExperienceHUDWorld()
    {
        World = UWorld::CreateWorld(EWorldType::Game, false,
            MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("CharacterExperienceHUDWorld")));
        GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
        World->InitializeActorsForPlay(FURL());
        Controller = World->SpawnActor<APlayerController>();
        Pawn = World->SpawnActor<APawn>();
        Controller->Player = LocalPlayer.Get();
        LocalPlayer->PlayerController = Controller;
        Controller->SetPawn(Pawn);
        HUD->VisualProfile = NewObject<UAscendCombatHUDProfile>(HUD.Get());
        HUD->SetPlayerContext(FLocalPlayerContext(LocalPlayer.Get(), World));
        // Exercise the public polling path without a viewport or Slate renderer.
        HUD->Initialize();
    }
    ~FCharacterExperienceHUDWorld()
    {
        HUD->SetPlayerContext(FLocalPlayerContext());
        Controller->SetPawn(nullptr);
        Controller->Player = nullptr;
        LocalPlayer->PlayerController = nullptr;
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
        UGameplayStatics::DeleteGameInSlot(SaveSlot, 0);
    }
    FString SavePath() const
    { return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames"), SaveSlot + TEXT(".sav")); }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendCharacterExperienceHUDTest,
    "Ascend.UI.HUD.CharacterExperienceReadOnlyAndPawnLifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendCharacterExperienceHUDTest::RunTest(const FString&)
{
    FCharacterExperienceHUDWorld F;
    auto* Catalog = NewObject<UAscendMagicScrollCatalog>(F.Book.Get());
    auto* Profile = NewObject<UAscendCharacterProgressionDefinition>(Catalog);
    Profile->MaxLevel = 4;
    Profile->BaseExperienceToLevel = 100;
    Profile->ExperiencePerLevel = 50;
    Profile->NormalExperience = 60;
    Profile->EliteExperience = 80;
    Profile->BossExperience = 300;
    Profile->NormalDropChance = Profile->EliteDropChance = Profile->BossDropChance = 0.f;
    Catalog->bUnlockByLevelDrops = true;
    Catalog->ProgressionProfile = Profile;
    auto* Starter = NewObject<UAscendMagicScrollDefinition>(Catalog);
    Starter->SpellId = TEXT("HUD.Starter");
    Starter->DisplayName = FText::FromString(TEXT("HUD starter"));
    auto* Drop = NewObject<UAscendMagicScrollDefinition>(Catalog);
    Drop->SpellId = TEXT("HUD.Drop");
    Drop->DisplayName = FText::FromString(TEXT("HUD level-two drop"));
    Drop->RequiredLevel = 2;
    Catalog->Scrolls = {Starter, Drop};
    Catalog->StarterSpells = {Starter->SpellId};
    if (!TestTrue(TEXT("Transient catalog is valid"), Catalog->IsValidCatalog()) ||
        !TestTrue(TEXT("Book accepts a unique isolated slot"), F.Book->SetSaveSlotName(F.SaveSlot)) ||
        !TestTrue(TEXT("Fresh isolated book initializes"), F.Book->InitializeBook(Catalog)) ||
        !TestTrue(TEXT("Fresh journey identity synchronizes"), F.Book->SynchronizeJourney(FGuid::NewGuid(), 0))) { return false; }

    auto* Magic = NewObject<UAscendMagicScrollComponent>(F.Pawn);
    Magic->Catalog = Catalog;
    Magic->Book = F.Book.Get();
    F.Pawn->AddInstanceComponent(Magic);
    Magic->RegisterComponent();
    if (!TestTrue(TEXT("HUD resolves the test player's actual pawn"), F.HUD->GetOwningPlayerPawn() == F.Pawn)) { return false; }
    TestTrue(TEXT("Combat HUD remains input transparent"), F.HUD->GetVisibility() == ESlateVisibility::HitTestInvisible);

    auto CheckDisplay = [&](const TCHAR* Stage, int32 Level, int64 InLevel, int64 Needed, float Fraction)
    {
        F.HUD->RefreshFromGameplay();
        TestTrue(FString::Printf(TEXT("%s: experience display is available"), Stage), F.HUD->bHasProgression);
        TestEqual(FString::Printf(TEXT("%s: displayed level"), Stage), F.HUD->GetDisplayedCharacterLevel(), Level);
        TestEqual(FString::Printf(TEXT("%s: experience within level"), Stage), F.HUD->GetDisplayedExperienceInLevel(), InLevel);
        TestEqual(FString::Printf(TEXT("%s: full level span"), Stage), F.HUD->GetDisplayedExperienceToNextLevel(), Needed);
        TestTrue(FString::Printf(TEXT("%s: fill uses the same current-level fraction"), Stage),
            FMath::IsNearlyEqual(F.HUD->GetDisplayedExperienceProgress(), Fraction, 1.e-5f));
        TestEqual(TEXT("HUD and book agree on level"), F.HUD->GetDisplayedCharacterLevel(), F.Book->GetCharacterLevel());
        TestEqual(TEXT("HUD and book agree on current-level XP"), F.HUD->GetDisplayedExperienceInLevel(), F.Book->GetExperienceInLevel());
        TestEqual(TEXT("HUD and book agree on XP denominator"), F.HUD->GetDisplayedExperienceToNextLevel(), F.Book->GetExperienceToNextLevel());
        TestEqual(TEXT("HUD and book agree on fill fraction"), F.HUD->GetDisplayedExperienceProgress(), F.Book->GetExperienceFraction());
    };
    auto Reward = [&](EAscendProgressionRewardKind Kind)
    {
        return TestTrue(TEXT("Actual combat receipt is committed to the isolated book"),
            F.Book->QueueCombatReward(FGuid::NewGuid(), Kind, EAscendElement::Wind));
    };
    CheckDisplay(TEXT("Fresh character"), 1, 0, 100, 0.f);
    TestTrue(TEXT("Fresh HUD has no phantom reward"), F.HUD->RewardMessage.IsEmpty());
    if (!Reward(EAscendProgressionRewardKind::Normal)) { return false; }
    CheckDisplay(TEXT("First kill"), 1, 60, 100, .6f);
    TestEqual(TEXT("HUD copies the durable reward message"), F.HUD->RewardMessage.ToString(), F.Book->GetLastRewardMessage().ToString());
    const int32 FirstRevision = F.HUD->ObservedRewardRevision;
    F.HUD->RewardMessageAt = -1000.;
    if (!Reward(EAscendProgressionRewardKind::Normal)) { return false; }
    CheckDisplay(TEXT("Second kill crosses a level"), 2, 20, 150, 20.f / 150.f);
    TestTrue(TEXT("Consecutive awards advance the displayed reward revision"), F.HUD->ObservedRewardRevision > FirstRevision);
    TestTrue(TEXT("A new reward restarts its fade timer"), F.HUD->RewardMessageAt > -1000.);
    if (!Reward(EAscendProgressionRewardKind::Elite)) { return false; }
    CheckDisplay(TEXT("Further experience uses the new span"), 2, 100, 150, 100.f / 150.f);
    if (!Reward(EAscendProgressionRewardKind::Boss)) { return false; }
    CheckDisplay(TEXT("Large award reaches cap"), 4, 0, 0, 1.f);
    TestTrue(TEXT("HUD exposes the full-level presentation state"), F.HUD->bAtMaxLevel);
    if (!Reward(EAscendProgressionRewardKind::Normal)) { return false; }
    CheckDisplay(TEXT("Additional cap reward cannot overflow the bar"), 4, 0, 0, 1.f);
    TestFalse(TEXT("Reaching a drop level never directly acquires its scroll"), F.Book->IsLearned(Drop->SpellId));

    TArray<uint8> BeforeBytes, AfterBytes;
    if (!TestTrue(TEXT("Read isolated saved bytes before UI refresh"), FFileHelper::LoadFileToArray(BeforeBytes, *F.SavePath()))) { return false; }
    // An old timestamp detects even a redundant rewrite that produces identical bytes.
    IFileManager::Get().SetTimeStamp(*F.SavePath(), FDateTime(2001, 1, 1));
    const FDateTime BeforeTime = IFileManager::Get().GetTimeStamp(*F.SavePath());
    const int64 BeforeExperience = F.Book->GetTotalExperience();
    const int32 BeforeRevision = F.Book->GetRewardRevision();
    const int32 BeforeLearned = F.Book->GetLearnedScrolls().Num();
    for (int32 Index = 0; Index < 20; ++Index) { F.HUD->RefreshFromGameplay(); }
    TestTrue(TEXT("Read isolated saved bytes after UI refresh"), FFileHelper::LoadFileToArray(AfterBytes, *F.SavePath()));
    TestTrue(TEXT("UI polling never changes saved bytes"), BeforeBytes == AfterBytes);
    TestTrue(TEXT("UI polling never rewrites the save"), BeforeTime == IFileManager::Get().GetTimeStamp(*F.SavePath()));
    TestEqual(TEXT("UI polling awards no experience"), F.Book->GetTotalExperience(), BeforeExperience);
    TestEqual(TEXT("UI polling emits no reward"), F.Book->GetRewardRevision(), BeforeRevision);
    TestEqual(TEXT("UI polling acquires no scrolls"), F.Book->GetLearnedScrolls().Num(), BeforeLearned);

    TestFalse(TEXT("Invalid reward receipt publishes an error without a transaction"),
        F.Book->QueueCombatReward(FGuid(), EAscendProgressionRewardKind::Normal, EAscendElement::Wind));
    F.HUD->RefreshFromGameplay();
    TestFalse(TEXT("HUD displays the book's current failure"), F.HUD->ProgressionSaveError.IsEmpty());
    TestEqual(TEXT("HUD copies the failure text without changing it"), F.HUD->ProgressionSaveError.ToString(), F.Book->GetLastError().ToString());

    auto CheckCleared = [&](const TCHAR* Stage)
    {
        F.HUD->RefreshFromGameplay();
        TestFalse(FString::Printf(TEXT("%s: XP bar is hidden"), Stage), F.HUD->bHasProgression);
        TestFalse(FString::Printf(TEXT("%s: max-level state is cleared"), Stage), F.HUD->bAtMaxLevel);
        TestEqual(TEXT("Missing progression resets displayed level"), F.HUD->GetDisplayedCharacterLevel(), 1);
        TestEqual(TEXT("Missing progression clears current XP"), F.HUD->GetDisplayedExperienceInLevel(), int64(0));
        TestEqual(TEXT("Missing progression clears required XP"), F.HUD->GetDisplayedExperienceToNextLevel(), int64(0));
        TestEqual(TEXT("Missing progression clears fill"), F.HUD->GetDisplayedExperienceProgress(), 0.f);
        TestTrue(TEXT("Old pawn's reward message is cleared"), F.HUD->RewardMessage.IsEmpty());
        TestTrue(TEXT("Old pawn's save error is cleared"), F.HUD->ProgressionSaveError.IsEmpty());
    };
    Magic->Book = nullptr;
    TestNull(TEXT("World has no initialized GameInstance fallback"), Magic->GetSpellbook());
    CheckCleared(TEXT("Book removed from current pawn"));
    Magic->Book = F.Book.Get();
    CheckDisplay(TEXT("Book restored"), 4, 0, 0, 1.f);
    TestTrue(TEXT("Restoring a book does not replay its stale reward"), F.HUD->RewardMessage.IsEmpty());
    F.Controller->SetPawn(nullptr);
    CheckCleared(TEXT("Player loses pawn"));
    auto* NewPawn = F.World->SpawnActor<APawn>();
    F.Controller->SetPawn(NewPawn);
    CheckCleared(TEXT("Replacement pawn has no magic book"));
    F.Controller->SetPawn(F.Pawn);
    CheckDisplay(TEXT("Original pawn restored"), 4, 0, 0, 1.f);
    return true;
}
#endif
