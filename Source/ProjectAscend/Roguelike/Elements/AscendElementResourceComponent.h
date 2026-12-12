#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Combat/Elements/AscendElementTypes.h"
#include "AscendElementResourceComponent.generated.h"

class UAscendElementResourceProfile;

UCLASS(ClassGroup=(Roguelike), meta=(BlueprintSpawnableComponent))
class PROJECTASCEND_API UAscendElementResourceComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UAscendElementResourceComponent();
    virtual void TickComponent(float DeltaTime, ELevelTick Type, FActorComponentTickFunction* Tick) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    UFUNCTION(BlueprintCallable, Category="Resources") void Configure(UAscendElementResourceProfile* InProfile, EAscendElement InElement);
    UFUNCTION(BlueprintCallable, Category="Resources") void ResetResources();
    UFUNCTION(BlueprintPure, Category="Resources") bool IsEnabled() const;
    UFUNCTION(BlueprintPure, Category="Resources") EAscendElement GetElement() const { return Element; }
    UFUNCTION(BlueprintPure, Category="Resources") float GetStock() const { return Stock; }
    UFUNCTION(BlueprintPure, Category="Resources") float GetCapacity() const;
    UFUNCTION(BlueprintCallable, Category="Resources") bool Consume(float Amount);
    /** Returns units accepted, after capacity clamping. */
    UFUNCTION(BlueprintCallable, Category="Resources") float Add(float Amount);
    UFUNCTION(BlueprintCallable, Category="Resources") void SetGathering(bool bInGathering);
    UFUNCTION(BlueprintPure, Category="Resources") bool IsGathering() const { return bGathering; }
    UFUNCTION(BlueprintCallable, Category="Resources") bool TryManufactureForSkill(int32 SkillSlot);
    UFUNCTION(BlueprintPure, Category="Resources") bool HasManufactureRecipe(int32 SkillSlot) const;
    UFUNCTION(BlueprintPure, Category="Resources") float GetManufactureManaCost(int32 SkillSlot) const;
    UFUNCTION(BlueprintPure, Category="Resources") float GetEnvironmentUnitsPerWindow() const;
    UFUNCTION(BlueprintPure, Category="Resources") FText GetSummaryText() const;
    UFUNCTION(BlueprintCallable, Category="Resources") void SetCapacityBonus(float Bonus);
    UFUNCTION(BlueprintPure, Category="Resources") bool CanApplyElementToEnvironment() const;
    UFUNCTION(BlueprintPure, Category="Resources") UAscendElementResourceProfile* GetProfile() const { return Profile; }
    UFUNCTION(BlueprintPure, Category="Resources") int32 GetManufactureCount() const { return ManufactureCount; }
    UFUNCTION(BlueprintPure, Category="Resources") float GetGatheredTotal() const { return GatheredTotal; }
    UFUNCTION(BlueprintCallable, Category="Resources") bool TryPayEnvironmentContact();
private:
    void GatherOnce(float Step);
    UPROPERTY(Transient) TObjectPtr<UAscendElementResourceProfile> Profile;
    UPROPERTY(VisibleInstanceOnly, Transient) EAscendElement Element = EAscendElement::None;
    UPROPERTY(VisibleInstanceOnly, Transient) float Stock = 0.f;
    float CapacityBonus = 0.f;
    float GatheredTotal = 0.f;
    float GatherElapsed = 0.f;
    double NextEnvironmentContactAt = 0.;
    int32 ManufactureCount = 0;
    bool bGathering = false;
};
