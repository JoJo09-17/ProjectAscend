#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AscendFoliageFXSubsystem.generated.h"

class AAscendSkyCityDungeon;
class UAscendFoliageFXProfile;
class UAscendWindFieldComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class UTexture2D;
struct FAscendFoliageCutBurst;

/** Near-view GPU presentation. Cutting remains persistent when presentation is culled. */
UCLASS()
class PROJECTASCEND_API UAscendFoliageFXSubsystem : public UTickableWorldSubsystem
{
 GENERATED_BODY()
public:
 virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
 virtual void OnWorldBeginPlay(UWorld& World) override;
 virtual void Deinitialize() override;
 virtual void Tick(float DeltaTime) override;
 virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UAscendFoliageFXSubsystem, STATGROUP_Tickables); }
 UPROPERTY(Transient, VisibleAnywhere, BlueprintReadOnly, Category="Foliage FX") TObjectPtr<UAscendFoliageFXProfile> Profile;
 UFUNCTION(BlueprintPure, Category="Foliage FX") int32 GetLeafEmitterCount() const { return TreeEmitters.Num(); }
 UFUNCTION(BlueprintPure, Category="Foliage FX") int32 GetClippingBurstCount() const;
 UFUNCTION(BlueprintPure, Category="Foliage FX") int32 GetTotalClippingBursts() const { return TotalBursts; }
 /** Debug-only presentation probe; never changes grass or fuel. */
 UFUNCTION(BlueprintCallable, Category="Foliage FX|Debug") bool DebugEmitClippings(FVector Position, FVector Direction, float CharAmount = 0.f);
private:
 struct FTreeSource { FVector Position; FVector Extent; int32 RoomId; int32 Id; };
 struct FTreeEmitter { int32 SourceId; int32 RoomId; TWeakObjectPtr<UNiagaraComponent> Component; };
 struct FBurst { TWeakObjectPtr<UNiagaraComponent> Component; double Expires; int32 CreationOrder = 0; };
 TArray<FTreeSource> Trees;
 TArray<FTreeEmitter> TreeEmitters;
 TArray<FBurst> Bursts;
 UPROPERTY(Transient) TArray<TObjectPtr<UNiagaraComponent>> OwnedComponents;
 TWeakObjectPtr<AAscendSkyCityDungeon> Dungeon;
 TWeakObjectPtr<UTexture2D> KnownSurfaceTexture;
 TWeakObjectPtr<UAscendWindFieldComponent> Wind;
 FDelegateHandle CutHandle;
 int32 KnownSeed = 0;
 int32 TotalBursts = 0;
 float DiscoveryElapsed = 1.f;
 void Discover();
 void UpdateTreeEmitters();
 void ReleaseAll();
 int32 RoomAt(const FVector& Position) const;
 UNiagaraComponent* CreateEmitter(UNiagaraSystem* System, int32 RoomId, FVector Position, bool bClipping);
 void BindClippingMaterial(UNiagaraComponent* Component, int32 RoomId, FVector SourcePosition, float CharAmount);
 void HandleCut(const FAscendFoliageCutBurst& Cut);
 bool EmitClippings(FVector Position, FVector Direction, float CharAmount, int32 Count);
};
