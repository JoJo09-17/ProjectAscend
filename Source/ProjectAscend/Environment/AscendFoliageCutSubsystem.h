#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AscendFoliageCutSubsystem.generated.h"

class UAscendFoliageCutProfile;
class UInstancedStaticMeshComponent;

USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendFoliageCutBurst
{
 GENERATED_BODY()
 UPROPERTY(BlueprintReadOnly) FVector Position=FVector::ZeroVector;
 UPROPERTY(BlueprintReadOnly) FVector Direction=FVector::ForwardVector;
 UPROPERTY(BlueprintReadOnly) float CharAmount=0.f;
 UPROPERTY(BlueprintReadOnly) int32 CutCount=0;
 UPROPERTY(BlueprintReadOnly) TObjectPtr<AActor> Source;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FAscendFoliageCutEvent,const FAscendFoliageCutBurst&);

/** Per-run cut state stays on stable foliage instances; only presentation uses Niagara. */
UCLASS()
class PROJECTASCEND_API UAscendFoliageCutSubsystem : public UWorldSubsystem
{
 GENERATED_BODY()
public:
 static constexpr int32 CutDataSlot=8;
 virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
 virtual void OnWorldBeginPlay(UWorld& World) override;
 virtual void Deinitialize() override;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Foliage Cut") TObjectPtr<UAscendFoliageCutProfile> Profile;
 /** Called only with the primary physical blade during an accepted damage window. */
 UFUNCTION(BlueprintCallable, Category="Foliage Cut") int32 CutBladeSweep(AActor* Source,const FTransform& From,const FTransform& To,FVector BladeExtent);
 UFUNCTION(BlueprintCallable, Category="Foliage Cut") void RefreshFoliage();
 UFUNCTION(BlueprintPure, Category="Foliage Cut") int32 GetTotalCutCount() const { return TotalCutCount; }
 UFUNCTION(BlueprintPure, Category="Foliage Cut") int32 GetLastCandidateCount() const { return LastCandidateCount; }
 FAscendFoliageCutEvent OnFoliageCut;
private:
 struct FPlant { FVector Root; float Height=0.f; };
 struct FBinding
 {
  TWeakObjectPtr<UInstancedStaticMeshComponent> Component;
  FTransform ComponentTransform;
  TArray<FPlant> Plants;
 };
 struct FReference { int32 Binding=INDEX_NONE; int32 Instance=INDEX_NONE; };
 TArray<FBinding> Bindings;
 TMap<FIntPoint,TArray<FReference>> Columns;
 float IndexedCellSize=150.f;
 double NextDiscovery=-1.;
 int32 TotalCutCount=0;
 int32 LastCandidateCount=0;
 void EnsureProfile();
 FIntPoint Key(FVector Position) const;
 bool TraceGround(AActor* Source,FVector Position,float Up,float Down,FHitResult& Hit) const;
};
