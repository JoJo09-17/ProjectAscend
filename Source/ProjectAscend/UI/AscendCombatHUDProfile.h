#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AscendCombatHUDProfile.generated.h"

class UAscendElementUIProfile;
class UTexture2D;
class UMaterialInterface;

USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendHUDSkillArt
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Skill") TSoftObjectPtr<UObject> SkillAsset;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Skill") FText DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Skill") TObjectPtr<UTexture2D> Icon;
};

/** Presentation only: skill costs, routes and cooldowns always come from gameplay. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendCombatHUDProfile : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Style") TObjectPtr<UAscendElementUIProfile> ElementStyle;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Style") TObjectPtr<UTexture2D> SealFrame;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Style") TObjectPtr<UTexture2D> EmptySkillIcon;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Style") TObjectPtr<UMaterialInterface> GlyphMaterial;
    /** UI material parameters: Progress [0..1 remaining], RingColor, Opacity. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Style") TObjectPtr<UMaterialInterface> CooldownMaterial;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Skills") TArray<FAscendHUDSkillArt> Skills;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Style") FLinearColor Ink = FLinearColor(.012f,.022f,.028f,.90f);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Style") FLinearColor Parchment = FLinearColor(.85f,.80f,.66f,1.f);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Style") FLinearColor Gold = FLinearColor(.62f,.43f,.20f,1.f);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Style") FLinearColor HealthColor = FLinearColor(.80f,.22f,.16f,1.f);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Style") FLinearColor EnergyColor = FLinearColor(.16f,.56f,.65f,1.f);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Layout", meta=(ClampMin="8",ClampMax="100")) float EdgePadding = 36.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Layout", meta=(ClampMin=".5",ClampMax="1.5")) float HUDScale = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Layout", meta=(ClampMin=".1",ClampMax="1")) float ReadyFlashDuration = .45f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combo", meta=(ClampMin="0")) float ComboHideDelay = 5.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combo", meta=(ClampMin="0.01")) float ComboFadeDuration = .35f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Progression") bool bShowExperienceBar = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Progression") FLinearColor ExperienceColor = FLinearColor(1.f,.77f,.12f,1.f);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Progression") FLinearColor ExperienceTrackColor = FLinearColor(.055f,.050f,.022f,.95f);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Progression") FLinearColor ExperienceTextColor = FLinearColor(1.f,.91f,.60f,1.f);
    /** A separate bottom strip is reserved, including the level label, so corner panels never overlap it. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Progression|Layout", meta=(ClampMin="2",ClampMax="24")) float ExperienceBarHeight = 6.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Progression|Layout", meta=(ClampMin="0",ClampMax="100")) float ExperienceBottomPadding = 4.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Progression|Layout", meta=(ClampMin="0",ClampMax="200")) float ExperienceHorizontalPadding = 18.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Progression|Layout", meta=(ClampMin="8",ClampMax="24")) int32 ExperienceFontSize = 12;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Progression|Messages") FLinearColor RewardMessageColor = FLinearColor(1.f,.91f,.60f,1.f);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Progression|Messages") FLinearColor SaveErrorColor = FLinearColor(1.f,.43f,.30f,1.f);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Progression|Messages", meta=(ClampMin="0",ClampMax="30")) float RewardMessageDuration = 4.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Progression|Messages", meta=(ClampMin=".01",ClampMax="10")) float RewardMessageFadeDuration = .75f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Progression|Messages", meta=(ClampMin="10",ClampMax="24")) int32 RewardMessageFontSize = 16;
    const FAscendHUDSkillArt* FindSkillArt(const UObject* Source) const;
    UFUNCTION(BlueprintPure, Category="HUD") static UAscendCombatHUDProfile* GetDefaultProfile();
};
