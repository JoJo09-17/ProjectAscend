#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "AscendExpedition.generated.h"

USTRUCT()
struct FExpeditionItem
{
    GENERATED_BODY()
    UPROPERTY() FName Id;
    UPROPERTY() int32 Count = 0;
};

UCLASS()
class PROJECTASCEND_API UAscendExpeditionTravelState : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    FString DestinationName;
    float MaxHealthBase = 0;
    float MaxManaBase = 0;
    float DamageBase = 0;
    float AttackSpeedBase = 0;
    float Health = 0;
    float Mana = 0;
    bool bRescued = false;
};

UCLASS()
class PROJECTASCEND_API UAscendExpeditionSave : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY() TArray<FExpeditionItem> Bag;
    UPROPERTY() int32 Wallet = 12;
    UPROPERTY() int32 Bank = 0;
    UPROPERTY() float Food = 90;
    UPROPERTY() FName MealBonus;
    UPROPERTY() float BonusSeconds = 0;
    UPROPERTY() bool bContract = false;
    UPROPERTY() bool bLocated = false;
    UPROPERTY() bool bReported = false;
    UPROPERTY() bool bReturnedBadge = false;
    UPROPERTY() bool bDeepReport = false;
    UPROPERTY() bool bFoundSurvey = false;
    UPROPERTY() TSet<int32> ReturnedTeams;
    UPROPERTY() int32 CarriedTeam = -1;
    UPROPERTY() bool bShortcut = false;
    UPROPERTY() bool bSeenSlime = false;
    UPROPERTY() TSet<FName> Recipes;
};

UCLASS()
class PROJECTASCEND_API AAscendExpedition : public AActor
{
    GENERATED_BODY()
public:
    AAscendExpedition();
    UPROPERTY(EditAnywhere) bool bDungeon = false;
    UPROPERTY(EditAnywhere) TSoftObjectPtr<UWorld> Destination;
    UPROPERTY(EditAnywhere) TSubclassOf<class AAscendEnemyCharacter> EnemyClass;
    UPROPERTY(EditAnywhere) float HungerPerMinute = 2;
    UPROPERTY(EditAnywhere) float CombatHungerMultiplier = 2;
    UFUNCTION(BlueprintCallable) bool Perform(FString Action);
    bool HandleStationConfirm();
    int32 ItemCount(FName Id) const;
    float GetFood() const {return State ? State->Food : 100.f;}
    UFUNCTION(BlueprintPure) FString GetDisplay() const;
    virtual void BeginPlay() override;
    virtual void Tick(float Delta) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    UPROPERTY() TObjectPtr<UAscendExpeditionSave> State;
    friend class SExpeditionRoomMap;
    TArray<FBox> RoomBounds;
    TArray<FIntPoint> RoomLinks;
    TMap<int32,TArray<TWeakObjectPtr<class AStaticMeshActor>>> RoomDoors;
    TSet<int32> SafeRooms, ClearedRooms;
    int32 EncounterRoom = INDEX_NONE;
    void UpdateEncounter(const FVector& Pos);
    void SetDoors(int32 Room,bool bClosed);

    friend class SAscendCookbook;
    UPROPERTY() TObjectPtr<class UMaterialInterface> CookpotMaterial;
    UPROPERTY() TObjectPtr<class UMaterialInterface> CookpotCel;
    UPROPERTY() TObjectPtr<class UStaticMesh> SaltedMeatMesh;
    void OpenService();
    void CloseService();
    TSharedPtr<SWidget> ServicePanel;
    float BagMenuUntil=0;
    UPROPERTY() TArray<TObjectPtr<class UWidgetComponent>> ServicePrompts;
    TSet<int32> VisitedRooms;
    TSharedPtr<class SWidget> MiniMap;

    int32 RoomAt(const FVector& Position) const;
    int32 VisibleRoom = INDEX_NONE;
    TMap<FName,FVector> Points;
    FName Near;
    int32 Choice = 0;
    FString Message;
    TArray<FString> Actions() const;
    bool Add(FName Id);
    bool Take(FName Id);
    bool Store();
    bool Travel();
    bool bCheckedArrival = false;
    void RefreshMenu();
    TSet<FName> Used;
    TArray<TWeakObjectPtr<AAscendEnemyCharacter>> Enemies;
    int32 Team = -1;
    bool bInCombat = false, bHadEncounter = false, bRescue = false;
    int32 RescuePrice() const;
    bool bDescending = false;
    float PotionPressTime = -1;
    float LiftTime = 0;
    TArray<FVector> LiftStartLocations;
    TArray<TWeakObjectPtr<AActor>> LiftParts;
    TArray<FName> Ingredients;
    TSharedPtr<class SWidget> Overlay;
};
