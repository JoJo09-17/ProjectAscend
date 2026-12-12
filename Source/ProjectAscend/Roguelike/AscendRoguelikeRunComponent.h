#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "World/SkyCity/AscendSkyCityConfig.h"
#include "AscendRoguelikeRunComponent.generated.h"

class APawn;
class APlayerController;
class AAscendCharacterBase;
class AAscendSkyCityDungeon;
class UAscendBuildCatalog;
class UAscendBuildDefinition;
class UAscendBuildUpgrade;
class UAscendBuildComponent;
class UAscendBuildWidget;
class SWidget;

UENUM(BlueprintType)
enum class EAscendBuildScreen : uint8 { None, BuildSelection, Reward, BuildView, Result };

/** Sky City's run flow; the player component owns combat effects, this component owns progression. */
UCLASS(ClassGroup=(Roguelike), meta=(BlueprintSpawnableComponent))
class PROJECTASCEND_API UAscendRoguelikeRunComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UAscendRoguelikeRunComponent();
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Build") TObjectPtr<UAscendBuildCatalog> Catalog;

    UFUNCTION(BlueprintCallable, Category="Build|Run") void TryInitializeForPawn(APawn* Pawn);
    UFUNCTION(BlueprintCallable, Category="Build|Run") void ResetRun();
    void HandleRoomCleared(int32 RoomId, EAscendSkyRoomKind Kind);
    UFUNCTION(BlueprintCallable, Category="Build|Run") bool HandlePlayerDeath();
    UFUNCTION(BlueprintPure, Category="Build|Run") bool IsHandlingRun() const { return bHandlingRun; }
    UFUNCTION(BlueprintPure, Category="Build|Run") bool IsBlockingProgress() const { return bHandlingRun && (Screen != EAscendBuildScreen::None || bSettled); }
    UFUNCTION(BlueprintPure, Category="Build|UI") EAscendBuildScreen GetScreen() const { return Screen; }
    UFUNCTION(BlueprintCallable, Category="Build|UI") void ToggleBuildView();
    UFUNCTION(BlueprintCallable, Category="Build|UI") bool ChooseEntry(int32 Index);
    UFUNCTION(BlueprintCallable, Category="Build|UI") void CloseBuildView();
    UFUNCTION(BlueprintCallable, Category="Build|Run") void RestartRun();
    UFUNCTION(BlueprintCallable, Category="Build|Run") void ReturnToCity();

    UFUNCTION(BlueprintPure, Category="Build|UI") int32 GetEntryCount() const;
    UFUNCTION(BlueprintPure, Category="Build|UI") FText GetTitle() const;
    UFUNCTION(BlueprintPure, Category="Build|UI") FText GetDescription() const;
    UFUNCTION(BlueprintPure, Category="Build|UI") FText GetEntryTitle(int32 Index) const;
    UFUNCTION(BlueprintPure, Category="Build|UI") FText GetEntryDescription(int32 Index) const;
    UFUNCTION(BlueprintPure, Category="Build|UI") FText GetRunSummary() const;
    UFUNCTION(BlueprintPure, Category="Build|Run") int32 GetRewardCount() const { return RewardedRooms.Num(); }
    UFUNCTION(BlueprintPure, Category="Build|Run") bool WasRoomRewarded(int32 RoomId) const;
    UFUNCTION(BlueprintPure, Category="Build|Run") UAscendBuildComponent* GetPlayerBuild() const;

private:
    AAscendSkyCityDungeon* GetDungeon() const;
    bool StartDefinition(UAscendBuildDefinition* Definition);
    void ShowScreen(EAscendBuildScreen NewScreen);
    void CloseScreen();
    void CapturePresentation();
    void RestorePresentation();
    void ClearCombatInput(APlayerController* PC);
    void SettleRun(bool bVictory);
    void RefreshSnapshot();
    FText DescribeBuild(bool bIncludeLocked) const;
    uint64 RoomRewardKey(int32 RoomId) const;
    UFUNCTION() void HandleCharacterDied(AAscendCharacterBase* Character);

    UPROPERTY(Transient) TObjectPtr<UAscendBuildWidget> Dialog;
    UPROPERTY(Transient) TArray<TObjectPtr<UAscendBuildDefinition>> EligibleBuilds;
    UPROPERTY(Transient) TArray<TObjectPtr<UAscendBuildUpgrade>> RewardOffers;
    UPROPERTY(Transient) TWeakObjectPtr<APawn> RunPawn;
    UPROPERTY(Transient) TWeakObjectPtr<UAscendBuildComponent> PlayerBuild;
    UPROPERTY(Transient) TWeakObjectPtr<UAscendBuildCatalog> AttemptedCatalog;
    UPROPERTY(Transient) TWeakObjectPtr<APlayerController> ModalController;
    TWeakPtr<SWidget> PreviousFocus;
    TSet<uint64> RewardedRooms;
    FText Snapshot;
    FText LastLiveBuild;
    FText LastLiveStats;
    EAscendBuildScreen Screen = EAscendBuildScreen::None;
    int32 RunSeed = 0;
    int32 PreviousMouseCapture = 0;
    int32 PreviousMouseLock = 0;
    int32 PendingRewardRoom = INDEX_NONE;
    float NextSnapshotAt = 0.f;
    bool bHandlingRun = false;
    bool bSettled = false;
    bool bVictory = false;
    bool bPresentationCaptured = false;
    bool bPreviousPaused = false;
    bool bPreviousCursor = false;
    bool bPreviousClickEvents = false;
    bool bPreviousMouseOverEvents = false;
    bool bPreviousHideCursorDuringCapture = false;
    bool bChoosing = false;
};
