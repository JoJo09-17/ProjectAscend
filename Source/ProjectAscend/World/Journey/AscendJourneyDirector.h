#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "World/Journey/AscendJourneyDefinition.h"
#include "AscendJourneyDirector.generated.h"

class UAscendJourneySubsystem;
class AAscendJourneyTerrain;
class UAscendJourneyHUD;
class UAscendJourneyMenu;
class UStaticMesh;
class UMaterialInterface;
class APlayerController;
class APawn;

USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendJourneyPointAppearance
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UStaticMesh> Mesh;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UMaterialInterface> Material;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector Size = FVector(120,120,160);
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector Offset = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FRotator Rotation = FRotator::ZeroRotator;
};

UENUM(BlueprintType)
enum class EAscendJourneyMenu : uint8 { None, Pause, Camp, ConfirmNew, CharacterSelect };

/** Fixed chapter flow. Random dungeon combat remains owned by the existing dungeon director. */
UCLASS(Blueprintable)
class PROJECTASCEND_API AAscendJourneyDirector : public AActor
{
    GENERATED_BODY()
public:
    AAscendJourneyDirector();
    bool SelectPlayableProfession(FName Id);
    UClass* ResolveProfessionPawn(FName Profession) const;
    UPROPERTY(EditAnywhere, Category="Journey|Characters") TMap<FName,TSoftClassPtr<APawn>> PlayableCharacters;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Journey") TObjectPtr<UAscendJourneyDefinition> Definition;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Journey|Presentation") TMap<EAscendJourneyPointKind,FAscendJourneyPointAppearance> PointAppearances;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Journey|Presentation") TSoftObjectPtr<UMaterialInterface> RuneMaterial;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Journey|Presentation", meta=(ClampMin="0.08",ClampMax="0.5")) float TravelFadeSeconds = .18f;
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    UFUNCTION(BlueprintPure, Category="Journey", meta=(WorldContext="WorldContextObject")) static AAscendJourneyDirector* FindDirector(const UObject* WorldContextObject);
    UFUNCTION(BlueprintCallable, Category="Journey", meta=(WorldContext="WorldContextObject")) static bool TryInteractFocused(const UObject* WorldContextObject);
    UFUNCTION(BlueprintCallable, Category="Journey", meta=(WorldContext="WorldContextObject")) static bool ToggleMapForWorld(const UObject* WorldContextObject);
    UFUNCTION(BlueprintCallable, Category="Journey", meta=(WorldContext="WorldContextObject")) static bool ToggleMenuForWorld(const UObject* WorldContextObject);
    UFUNCTION(BlueprintPure, Category="Journey") FName GetFocusedPointId() const;
    UFUNCTION(BlueprintPure, Category="Journey") FVector GetPointWorldLocation(FName PointId) const;
    UFUNCTION(BlueprintPure, Category="Journey") FText GetObjectivesText() const;
    UFUNCTION(BlueprintPure, Category="Journey") FText GetInteractionText() const;
    UFUNCTION(BlueprintPure, Category="Journey") FText GetStatusText() const { return Status; }
    UFUNCTION(BlueprintPure, Category="Journey") bool IsDungeonMap() const { return bDungeonMap; }
    UFUNCTION(BlueprintPure, Category="Journey") bool IsDescentMap() const { return bDescentMap; }
    UFUNCTION(BlueprintPure, Category="Journey") bool IsExpandedMap() const { return bExpandedMap; }
    UFUNCTION(BlueprintPure, Category="Journey") bool IsTravelling() const { return bTravelling; }
    UFUNCTION(BlueprintPure, Category="Journey") EAscendJourneyMenu GetMenu() const { return Menu; }
    UFUNCTION(BlueprintPure, Category="Journey") int32 GetMenuEntryCount() const;
    UFUNCTION(BlueprintPure, Category="Journey") FText GetMenuTitle() const;
    UFUNCTION(BlueprintPure, Category="Journey") FText GetMenuDescription() const;
    UFUNCTION(BlueprintPure, Category="Journey") FText GetMenuEntryTitle(int32 Index) const;
    UFUNCTION(BlueprintCallable, Category="Journey") bool ChooseMenuEntry(int32 Index);
    UFUNCTION(BlueprintCallable, Category="Journey") void CloseMenu();
    UAscendJourneySubsystem* GetJourney() const;
    TArray<FAscendJourneyPoint> GetVisiblePoints() const;
    TArray<FVector> GetMainPathWorld() const;
    TArray<TArray<FVector>> GetBranchPathsWorld() const;
    /** End context before opening the chapter map. Also used by legacy dungeon result/return UI. */
    static bool ReturnFromDungeon(const UObject* WorldContextObject,bool bDeath);
    static bool IsJourneyDungeon(const UObject* WorldContextObject);
    static void ClearPlayerTransientState(APawn* Pawn,bool bResetVitals);
private:
    bool InitializePawn();
    void BuildPointPresentation();
    bool InteractPoint(FName PointId);
    void ShowMenu(EAscendJourneyMenu InMenu);
    bool TravelTo(FName Map,bool bSaveChoice=true);
    void HandleMenuInput();
    void HandleMapInput();
    void CompleteTravel();
    void RecoverFromFall(APawn* Pawn);
    UPROPERTY(Transient) TObjectPtr<UAscendJourneyHUD> HUD;
    UPROPERTY(Transient) TObjectPtr<UAscendJourneyMenu> Dialog;
    UPROPERTY(Transient) TObjectPtr<AAscendJourneyTerrain> Terrain;
    UPROPERTY(Transient) TWeakObjectPtr<APlayerController> LockedController;
    TWeakPtr<class SWidget> PreviousFocus;
    FTimerHandle TravelTimer;
    FName PendingMap;
    FVector LastSafeLocation=FVector::ZeroVector;
    FText Status;
    double NextChoiceSaveAt=0.;
    TSet<FName> ReadRecords;
    EAscendJourneyMenu Menu=EAscendJourneyMenu::None;
    bool bInitialized=false,bDungeonMap=false,bDescentMap=false,bExpandedMap=false,bTravelling=false;
    bool bHasSafeLocation=false,bMenuCaptured=false,bMoveIgnoredForTravel=false;
    bool bPreviousPaused=false,bPreviousCursor=false;
    bool bInputBound=false;
};
