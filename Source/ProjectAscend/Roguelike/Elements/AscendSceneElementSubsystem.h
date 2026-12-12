#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Combat/Elements/AscendElementTypes.h"
#include "AscendSceneElementSubsystem.generated.h"

class AAscendSceneElementSource;
class UAscendElementResourceProfile;
class UNiagaraComponent;

USTRUCT()
struct FAscendGatherTransit
{
    GENERATED_BODY()
    UPROPERTY() TObjectPtr<UNiagaraComponent> FX;
    TWeakObjectPtr<AActor> Target;
    FVector Start=FVector::ZeroVector;
    float Age=0.f,Duration=.55f;
};

UCLASS()
class PROJECTASCEND_API UAscendSceneElementSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UAscendSceneElementSubsystem, STATGROUP_Tickables); }
    virtual void Deinitialize() override;
    UFUNCTION(BlueprintCallable, Category="Scene Elements") AAscendSceneElementSource* SpawnSource(EAscendElement Element, FVector Position, float Quantity,
        float Radius, float Lifetime, AActor* Owner);
    UFUNCTION(BlueprintPure, Category="Scene Elements") TArray<AAscendSceneElementSource*> QuerySources(EAscendElement Element, FVector Position,
        float Radius, AActor* Requestor, bool bRequireLineOfSight = true) const;
    UFUNCTION(BlueprintCallable, Category="Scene Elements") void RemoveSourcesForOwner(AActor* Owner);
    UFUNCTION(BlueprintPure, Category="Scene Elements") int32 GetSourceCount() const;
    UFUNCTION(BlueprintPure, Category="Scene Elements") int32 GetOwnedSourceCount(AActor* Owner) const;
    UFUNCTION(BlueprintCallable, Category="Scene Elements") void ApplyWeaponSweep(AActor* Attacker, FTransform From, FTransform To, FVector Extent, float Damage);
    UFUNCTION(BlueprintPure, Category="Scene Elements") bool HasLineOfSight(FVector From, AAscendSceneElementSource* Source, AActor* Requestor) const;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Budget", meta=(ClampMin="1", ClampMax="256")) int32 MaxSources = 96;
    void RegisterSource(AAscendSceneElementSource* Source);
    void UnregisterSource(AAscendSceneElementSource* Source);
    void PlayGatherEffect(FVector From,AActor* Target,UAscendElementResourceProfile* Profile);
private:
    TArray<TWeakObjectPtr<AAscendSceneElementSource>> Sources;
    float EnvironmentElapsed = 0.f;
    int32 WaterSourceCursor = 0;
    UPROPERTY(Transient) TArray<FAscendGatherTransit> GatherTransits;
};
