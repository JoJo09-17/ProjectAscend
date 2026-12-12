#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Combat/Elements/AscendElementTypes.h"
#include "AscendDamageNumberSubsystem.generated.h"

class UAscendDamageNumberWidget;
class UAscendElementUIProfile;
struct FAscendAttributeSetExecutionData;

/** A fixed hit position survives ragdoll, destruction and subsequent target movement. */
struct FAscendDamageNumber
{
	FVector WorldAnchor = FVector::ZeroVector;
	FText Text;
	EAscendElement Element = EAscendElement::None;
	float Damage = 0.f;
	float Age = 0.f;
	float Lifetime = .85f;
	float Rise = 64.f;
	float Drift = 28.f;
	float PopScale = 1.22f;
	float Lane = 0.f;
	float GetProgress() const { return FMath::Clamp(Age / FMath::Max(Lifetime, .1f), 0.f, 1.f); }
	float GetOpacity() const;
	float GetScale() const;
	FVector2D GetOffset() const;
};

/** Local presentation of committed health loss; no gameplay attributes or input are modified. */
UCLASS()
class PROJECTASCEND_API UAscendDamageNumberSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	UAscendDamageNumberSubsystem();
	/** Called by the attribute set after mitigation/clamping and before death callbacks. */
	static void NotifyHealthLoss(const FAscendAttributeSetExecutionData& ExecutionData, float ActualDamage);
	/** Presentation-only injection, also useful for UI preview. This does not deal damage. */
	UFUNCTION(BlueprintCallable, Category="Elements|Damage UI")
	void ReportResolvedDamage(float ActualDamage, EAscendElement Element, FVector WorldAnchor);
	UFUNCTION(BlueprintCallable, Category="Elements|Damage UI") void SetUIProfile(UAscendElementUIProfile* NewProfile);
	UFUNCTION(BlueprintPure, Category="Elements|Damage UI") int32 GetActiveDamageNumberCount() const { return Numbers.Num(); }
	UFUNCTION(BlueprintPure, Category="Elements|Damage UI") float GetLastDisplayedDamage() const { return LastDamage; }
	UFUNCTION(BlueprintPure, Category="Elements|Damage UI") EAscendElement GetLastDisplayedElement() const { return LastElement; }
	UFUNCTION(BlueprintPure, Category="Elements|Damage UI") FVector GetLastDisplayedAnchor() const { return LastAnchor; }
	UFUNCTION(BlueprintPure, Category="Elements|Damage UI") int32 GetPublishedDamageCount() const { return PublishedCount; }
	UFUNCTION(BlueprintPure, Category="Elements|Damage UI") int32 GetDamageOverlayCount() const { return Widgets.Num(); }
	UAscendElementUIProfile* GetUIProfile();
	const TArray<FAscendDamageNumber>& GetNumbers() const { return Numbers; }
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual void Deinitialize() override;
protected:
	virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;
private:
	UPROPERTY() TObjectPtr<UAscendElementUIProfile> Profile;
	UPROPERTY(Transient) TArray<TObjectPtr<UAscendDamageNumberWidget>> Widgets;
	TArray<FAscendDamageNumber> Numbers;
	float LastDamage = 0.f;
	EAscendElement LastElement = EAscendElement::None;
	FVector LastAnchor = FVector::ZeroVector;
	int32 PublishedCount = 0;
	void EnsureLocalWidgets();
};
