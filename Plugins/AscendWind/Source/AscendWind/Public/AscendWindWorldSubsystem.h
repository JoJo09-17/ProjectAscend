#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AscendWindWorldSubsystem.generated.h"

class UAscendWindMotorComponent;
class AAscendWindFieldActor;

/** One registry per world. Dedicated servers do not create or retain presentation motors. */
UCLASS()
class ASCENDWIND_API UAscendWindWorldSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual void Tick(float DeltaTime) override;
    virtual bool IsTickableInEditor() const override { return true; }
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UAscendWindWorldSubsystem, STATGROUP_Tickables); }
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    void RegisterMotor(UAscendWindMotorComponent* Motor);
    void UnregisterMotor(UAscendWindMotorComponent* Motor);
    void BindPresetNiagara(class AAscendWindMotorActor* MotorActor);
    UFUNCTION(BlueprintPure, Category="Wind") int32 GetRegisteredMotorCount() const { return Motors.Num(); }
    UFUNCTION(BlueprintPure, Category="Wind") AAscendWindFieldActor* GetActiveField() const { return ActiveField; }
    const TArray<TWeakObjectPtr<UAscendWindMotorComponent>>& GetMotors() const { return Motors; }
private:
    void EnsureActiveField();
    void UpdateManagedBounds();
    bool bManagedField = false;
    float DiscoveryElapsed = 1.f;
    UPROPERTY(Transient) TObjectPtr<AAscendWindFieldActor> ActiveField;
    TArray<TWeakObjectPtr<UAscendWindMotorComponent>> Motors;
};
