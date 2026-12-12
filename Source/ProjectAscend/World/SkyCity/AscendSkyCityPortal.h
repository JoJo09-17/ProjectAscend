#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AscendSkyCityPortal.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;
class UStaticMesh;
class UMaterialInterface;
class AAscendSkyCityDungeon;
class UMaterialInstanceDynamic;
class UInstancedStaticMeshComponent;

UENUM(BlueprintType)
enum class EAscendSkyPortalKind : uint8 { Combat, Elite, Rest, Boss, Start, Return };

UENUM(BlueprintType)
enum class EAscendSkyPortalState : uint8 { Sealed, Unexplored, Visited, Cleared, Unavailable, Travelling };

/** A deliberate E / gamepad A portal. Standing in a trigger never changes maps. */
UCLASS(Blueprintable)
class PROJECTASCEND_API AAscendSkyCityPortal : public AActor
{
	GENERATED_BODY()
public:
	AAscendSkyCityPortal();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Travel") FName DestinationMap = TEXT("/Game/Maps/SkyCity/L_SkyCity");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Travel") FText PortalTitle;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Travel") bool bRememberOrigin = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Travel") bool bEnabled = true;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category="Island") TObjectPtr<AAscendSkyCityDungeon> Dungeon;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category="Island") int32 SourceRoomId = INDEX_NONE;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category="Island") int32 TargetRoomId = INDEX_NONE;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Travel", meta=(ClampMin="150")) float InteractionRadius = 420.f;
	/** Net opening width; the source Sky City gate is authored with a 720 cm opening. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance", meta=(ClampMin="300", ClampMax="1200")) float PortalWidth = 500.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance", meta=(ClampMin="250")) float LabelHeight = 480.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance", meta=(ClampMin="16", ClampMax="80")) float LabelTextSize = 40.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Blockout") bool bUseBlockout = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Blockout") TSoftObjectPtr<UStaticMesh> BlockoutMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Blockout") TSoftObjectPtr<UMaterialInterface> BlockoutMaterial;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<UStaticMeshComponent> PortalMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<UTextRenderComponent> Label;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<UStaticMeshComponent> BlockoutLeft;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<UStaticMeshComponent> BlockoutRight;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<UStaticMeshComponent> BlockoutHeader;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components") TObjectPtr<UStaticMeshComponent> BlockoutBase;
	UFUNCTION(BlueprintCallable, Category="Travel") void Interact();
	UFUNCTION(BlueprintPure, Category="Travel") bool CanInteract() const;
	/** The only available on-screen, forward-facing SkyCity target. Main-city portals retain their existing input. */
	UFUNCTION(BlueprintPure, Category="Travel", meta=(WorldContext="WorldContextObject"))
	static AAscendSkyCityPortal* GetFocusedAvailablePortal(const UObject* WorldContextObject);
	UFUNCTION(BlueprintPure, Category="Travel", meta=(WorldContext="WorldContextObject"))
	static AAscendSkyCityPortal* GetFocusedPortal(const UObject* WorldContextObject, bool bRequireAvailable = false);
	UFUNCTION(BlueprintCallable, Category="Travel", meta=(WorldContext="WorldContextObject"))
	static bool TryInteractFocusedPortal(const UObject* WorldContextObject);
	UFUNCTION(BlueprintPure, Category="Travel") bool IsSkyCityPortal() const;
	UFUNCTION(BlueprintPure, Category="Travel") bool IsInCurrentRoom() const;
	UFUNCTION(BlueprintPure, Category="Travel") bool IsTravelReady() const;
	UFUNCTION(BlueprintPure, Category="Travel") EAscendSkyPortalKind GetDestinationKind() const;
	UFUNCTION(BlueprintPure, Category="Travel") EAscendSkyPortalState GetVisualState() const;
	UFUNCTION(BlueprintPure, Category="Travel") FText GetDestinationText() const;
	UFUNCTION(BlueprintPure, Category="Travel") FText GetBlockedReason() const;
	UFUNCTION(BlueprintPure, Category="Travel") FLinearColor GetPortalColor() const;
	UFUNCTION(BlueprintPure, Category="Travel") bool IsAscending() const;
	UFUNCTION(BlueprintPure, Category="Travel") bool IsDescending() const;
	static FString KindText(EAscendSkyPortalKind Kind);
	/** Shared state glyph used by world geometry and navigation UI; a cleared marker is added separately. */
	static TArray<TArray<FVector2D>> GetKindGlyph(EAscendSkyPortalKind Kind);
private:
	void UpdatePresentation();
	void BuildPlatformPresentation();
	void UpdatePlatformPresentation(float DeltaSeconds);
	AAscendSkyCityDungeon* GetOwningDungeon() const;
	void CompleteSkyCityTravel();
	bool IsAvailableInRange() const;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UStaticMeshComponent> Rune;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UStaticMeshComponent> Beacon;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UStaticMeshComponent> BeaconGlow;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UStaticMeshComponent> Seal;
	UPROPERTY(VisibleAnywhere, Category="Components") TObjectPtr<UInstancedStaticMeshComponent> FlowMotes;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> GlyphParts;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> GlowMaterials;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> RuneMID;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> SealMID;
	FTimerHandle TravelTimer;
	bool bPlatformBuilt = false;
	bool bWasReady = false;
	double LastReadyAt = -100.;
	double LastTravelAt = -100.;
	bool bInputBound = false;
	bool bTravelling = false;
	bool bIgnoredMoveInput = false;
	double EnableAfter = 0.;
};
