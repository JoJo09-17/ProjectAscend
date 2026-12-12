#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/Elements/AscendElementTypes.h"
#include "UI/AscendCombatHUDData.h"
#include "Styling/SlateBrush.h"
#include "AscendCombatHUDWidget.generated.h"

class UAscendCombatHUDProfile;
class UMaterialInstanceDynamic;
class UTexture2D;
class UAscendMeleeCombatComponent;
class UAscendSpellbookSubsystem;

/** Local, input-transparent combat display. Polls the current pawn so respawns cannot leave stale bindings. */
UCLASS()
class PROJECTASCEND_API UAscendCombatHUDWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UAscendCombatHUDWidget(const FObjectInitializer& ObjectInitializer);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="HUD") TObjectPtr<UAscendCombatHUDProfile> VisualProfile;
    UFUNCTION(BlueprintPure, Category="HUD") FAscendHUDSkillState GetDisplayedSkill(int32 InputSlot) const;
    UFUNCTION(BlueprintPure, Category="HUD|Combo") FAscendComboHUDState GetDisplayedCombo() const { return ComboHint; }
    UFUNCTION(BlueprintPure, Category="HUD|Combo") float GetComboOpacity() const { return ComboOpacity; }
    UFUNCTION(BlueprintPure, Category="HUD") float GetDisplayedHealth() const { return Health; }
    UFUNCTION(BlueprintPure, Category="HUD") float GetDisplayedEnergy() const { return Energy; }
    UFUNCTION(BlueprintPure, Category="HUD|Progression") int32 GetDisplayedCharacterLevel() const { return CharacterLevel; }
    UFUNCTION(BlueprintPure, Category="HUD|Progression") float GetDisplayedExperienceProgress() const { return ExperienceProgress; }
    UFUNCTION(BlueprintPure, Category="HUD|Progression") int64 GetDisplayedExperienceInLevel() const { return ExperienceInLevel; }
    UFUNCTION(BlueprintPure, Category="HUD|Progression") int64 GetDisplayedExperienceToNextLevel() const { return ExperienceToNextLevel; }
    UFUNCTION(BlueprintPure, Category="HUD") float GetDisplayedCooldownProgress(int32 InputSlot) const;
    UFUNCTION(BlueprintPure, Category="HUD") FLinearColor GetDisplayedGlyphTint(int32 InputSlot) const;
    UFUNCTION(BlueprintPure, Category="HUD") FLinearColor GetDisplayedCooldownTint(int32 InputSlot) const;
    UFUNCTION(BlueprintPure, Category="HUD") static FString FormatCooldown(float Seconds);
    UFUNCTION(BlueprintPure, Category="HUD") static float CooldownFraction(float Remaining, float Duration);
    UFUNCTION(BlueprintCallable, Category="HUD") void RefreshFromGameplay();
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeConstruct() override;
    virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
    virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
        FSlateWindowElementList& Draw, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
private:
    TWeakObjectPtr<class AAscendExpedition> Expedition;
    friend class FAscendCharacterExperienceHUDTest;
    void RefreshMaterials();
    void RefreshComboFromGameplay();
    void RefreshProgressionFromGameplay(APawn* Pawn);
    UPROPERTY(Transient) TArray<FAscendHUDSkillState> Slots;
    UPROPERTY(Transient) FAscendComboHUDState ComboHint;
    UPROPERTY(Transient) TArray<TObjectPtr<UTexture2D>> SlotIcons;
    UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> SlotMaterials;
    UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> CooldownMaterials;
    TArray<FSlateBrush> IconBrushes;
    TArray<FSlateBrush> CooldownBrushes;
    TArray<FText> Names;
    TArray<double> ReadyAt;
    TWeakObjectPtr<APawn> ObservedPawn;
    float RefreshAccumulator = 0.f;
    TWeakObjectPtr<APawn> ComboPawn;
    double LastComboCombatTime = -1000.;
    float ComboOpacity = 0.f;
    TWeakObjectPtr<UAscendSpellbookSubsystem> ObservedSpellbook;
    int32 ObservedRewardRevision = 0;
    int32 CharacterLevel = 1;
    int64 ExperienceInLevel = 0;
    int64 ExperienceToNextLevel = 0;
    float ExperienceProgress = 0.f;
    FText RewardMessage;
    FText ProgressionSaveError;
    double RewardMessageAt = -1000.;
    bool bHasProgression = false;
    bool bAtMaxLevel = false;
    float Health = 0.f, MaxHealth = 0.f, Energy = 0.f, MaxEnergy = 0.f;
    EAscendElement Element = EAscendElement::None;
    float Affinities[5] = {};
    bool bHasPawn = false;
    bool bAbsorbing = false;
};
