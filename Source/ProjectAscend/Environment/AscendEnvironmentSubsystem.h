#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Combat/Elements/AscendElementTypes.h"
#include "Environment/AscendBurnState.h"
#include "Environment/AscendBurnFootprint.h"
#include "AscendEnvironmentSubsystem.generated.h"
class AAscendSceneFluidActor;
class UInstancedStaticMeshComponent;
class UTextureRenderTarget2D;
class UMaterialInstanceDynamic;
class AAscendSceneElementSource;
struct FAscendWindMotorGPU;

UENUM(BlueprintType)
enum class EAscendSceneEffect : uint8 { Fire, Smoke, Dust };

/** World state outlives presentation canvases; scene sources have explicit expiry and budgets. */
UCLASS()
class PROJECTASCEND_API UAscendEnvironmentSubsystem : public UTickableWorldSubsystem
{
 GENERATED_BODY()
public:
 virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
 virtual void OnWorldBeginPlay(UWorld& World) override;
 virtual void Tick(float DeltaTime) override;
 virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UAscendEnvironmentSubsystem, STATGROUP_Tickables); }
 virtual void Deinitialize() override;
 UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Environment") TObjectPtr<UAscendEnvironmentProfile> Profile;
 /** Call before registering fuel. Changing the grid while cells exist is rejected. */
 UFUNCTION(BlueprintCallable, Category="Environment") bool SetProfile(UAscendEnvironmentProfile* NewProfile);
 UFUNCTION(BlueprintCallable, Category="Environment") void RegisterFuelAt(FVector Position);
 UFUNCTION(BlueprintCallable, Category="Environment") void UnregisterFuelAt(FVector Position);
 UFUNCTION(BlueprintCallable, Category="Environment") void ApplyElement(FVector Position, float Radius, EAscendElement Element, float ExposureSeconds = .35f);
 /** Uses the weapon/skill oriented box, including motion between poses. Scale is ignored; extent is in world cm. */
 UFUNCTION(BlueprintCallable, Category="Environment") void ApplyElementBoxSweep(FTransform From, FTransform To, FVector HalfExtent, EAscendElement Element, float ExposureSeconds = .35f);
 /** Union of the character's current wind sources; overlapping sources heat each stalk once. */
 void ApplyElementWind(const TArray<FAscendWindMotorGPU>& Motors, EAscendElement Element, float ExposureSeconds);
 /** Shared entry point for future Chaos break events. Returns 0 when rejected; seconds are bounded. */
 UFUNCTION(BlueprintCallable, Category="Environment|Scene FX") int32 EmitSceneEffect(FVector Position, EAscendSceneEffect Type, float Radius = 80.f, float Density = 1.f, float Duration = 1.f, FVector Velocity = FVector(0,0,120));
 UFUNCTION(BlueprintCallable, Category="Environment|Scene FX") bool UpdateSceneEffect(int32 Handle, FVector Position);
 UFUNCTION(BlueprintCallable, Category="Environment|Scene FX") void StopSceneEffect(int32 Handle);
 UFUNCTION(BlueprintPure, Category="Environment") FAscendBurnState GetBurnState(FVector Position) const;
 /** Transfers real burning fuel into carried Fire. Each full fuel cell yields at most three units over its life. */
 UFUNCTION(BlueprintCallable, Category="Environment|Resources") float HarvestFire(FVector Position, float Radius, float MaxUnits, AActor* Collector, bool bRequireLineOfSight = true, int32 MaxCells = 8);
 FVector GetLastFireHarvestPosition() const { return LastFireHarvestPosition; }
 /** Wind transfers existing fire to at most eight adjacent registered fuel cells; it requires a burning origin. */
 UFUNCTION(BlueprintCallable, Category="Environment|Resources") int32 FeedFire(FVector Position, float Radius, float ExposureSeconds = .35f);
 /** Debits finite water only for burning, physically intersecting fuel that this source actually extinguishes. */
 UFUNCTION(BlueprintCallable, Category="Environment|Resources") int32 ReactWaterSource(AAscendSceneElementSource* Source, int32 MaxContacts = 8);
 UFUNCTION(BlueprintPure, Category="Environment") int32 GetBurningCellCount() const;
 UFUNCTION(BlueprintPure, Category="Environment") int32 GetSceneCanvasCount() const;
 UFUNCTION(BlueprintCallable, Category="Environment") void RefreshFoliage();
 /** R = char, G = active rim. Sample with (world XY - XY) / ZW; outside is zero. */
 UPROPERTY(Transient, VisibleAnywhere, BlueprintReadOnly, Category="Environment") TObjectPtr<UTextureRenderTarget2D> BurnMask;
 UPROPERTY(Transient, VisibleAnywhere, BlueprintReadOnly, Category="Environment") FLinearColor BurnWorldRect = FLinearColor(0,0,1,1);
private:
 FVector LastFireHarvestPosition=FVector::ZeroVector;
 UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> BurnMaterials;
 void UpdateBurnMask();
 bool bBurnMaskDirty = true;
 float BurnMaskElapsed = 0.f;
 struct FCell { FAscendBurnState State; FVector Position = FVector::ZeroVector; int32 ManualOwners = 0; int32 FoliageOwners = 0; bool HasFuel() const { return ManualOwners > 0 || FoliageOwners > 0; } };
 struct FFoliageBinding
 {
  TWeakObjectPtr<UInstancedStaticMeshComponent> Component;
  int32 Count = 0;
  TArray<FIntVector> Keys;
  TArray<FVector> Positions;
  TArray<float> Heights;
  TArray<FAscendBurnState> States;
  TArray<FAscendBurnFootprint> Footprints;
  // Index whole vertical stems by XY so tall plants remain hittable above their root cell.
  TMap<FIntPoint,TArray<int32>> Columns;
  FBox Bounds = FBox(ForceInit);
 };
 struct FSource { FVector Position; FVector Velocity; EAscendSceneEffect Type; float Radius; float Density; double Expires; };
 struct FCanvas { TWeakObjectPtr<AAscendSceneFluidActor> Actor; FIntVector Key; bool Smoke = false; double LastInput = 0; };
 TMap<FIntVector, FCell> Cells;
 TSet<FIntVector> ManualCells;
 TSet<FIntVector> ActiveCells;
 TArray<FFoliageBinding> Foliage;
 TMap<int32, FSource> Sources;
 TArray<FCanvas> Canvases;
 int32 NextHandle = 0;
 float Accumulator = 0.f;
 float DiscoveryTime = 0.f;
 float GridSize = 100.f;
 bool Started = false;
 double NextCanvasRetry = 0;
 FIntVector KeyAt(FVector Position) const;
 void ApplyElementShape(const FBox& Bounds, TFunctionRef<bool(FVector,float)> Contains, EAscendElement Element, float Exposure, const TArray<FAscendBurnFootprint::FPolygon>& Footprints, bool bWind = false);
 void Step(float Dt);
 void UpdatePresentation();
 void UpdateFoliage();
};
