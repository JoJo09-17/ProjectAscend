#pragma once

#include "Animation/AnimNotifies/AnimNotify.h"
#include "FluidNinjaCppActor.h"
#include "Effects/AscendNinjaParameterNotify.h"
#include "AscendBowChargeFire.generated.h"

class AAscendCharacterBase;
class UFluidNinjaPresetAsset;

UENUM(BlueprintType)
enum class EAscendChargeMaskMode : uint8
{
    CharacterOnly,
    WeaponOnly,
    CharacterAndWeaponMerged,
    CharacterAndWeaponSeparate
};

/** Place once in the opening draw section. Timing follows the player's charge clock. */
UCLASS(meta=(DisplayName="Archer Charge Fire"))
class PROJECTASCEND_API UAscendBowChargeFireNotify : public UAnimNotify
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Charge Fire", meta=(ClampMin="0", Units="s")) float LeadBeforeFull = .2f;
    UPROPERTY(EditAnywhere, Category="Charge Fire", meta=(ClampMin="0", Units="s")) float HoldAfterShot = .5f;
    UPROPERTY(EditAnywhere, Category="Charge Fire", meta=(ClampMin="0", Units="s")) float FadeDuration = .6f;
    UPROPERTY(EditAnywhere, Category="Charge Fire") TObjectPtr<UFluidNinjaPresetAsset> Preset;
    UPROPERTY(EditAnywhere, Category="Charge Fire") TObjectPtr<UMaterialInterface> FireMaterial;
    UPROPERTY(EditAnywhere, Category="Charge Fire", meta=(ClampMin="0")) float DensityPerSecond = 7.f;
    /** Curve X runs from emission start (0) to full draw (1), then holds through release and fade. */
    UPROPERTY(EditAnywhere, Category="Charge Fire|Solver Overrides", meta=(TitleProperty="Parameter")) TArray<FAscendNinjaParameterCurve> Parameters;
    UPROPERTY(EditAnywhere, Category="Screen Space") bool bScreenSpaceFire = true;
    UPROPERTY(EditAnywhere, Category="Screen Space", meta=(EditCondition="bScreenSpaceFire", ClampMin="0.25", ClampMax="1")) float ScreenFireResolutionScale = 1.f;
    UPROPERTY(EditAnywhere, Category="Screen Space|Mask") EAscendChargeMaskMode MaskMode = EAscendChargeMaskMode::CharacterOnly;
    /** Optional overrides for the independent weapon layer. Empty fields inherit the charge effect. */
    UPROPERTY(EditAnywhere, Category="Screen Space|Mask", meta=(EditCondition="MaskMode == EAscendChargeMaskMode::CharacterAndWeaponSeparate", EditConditionHides)) TObjectPtr<UFluidNinjaPresetAsset> WeaponPreset;
    UPROPERTY(EditAnywhere, Category="Screen Space|Mask", meta=(EditCondition="MaskMode == EAscendChargeMaskMode::CharacterAndWeaponSeparate", EditConditionHides)) TObjectPtr<UMaterialInterface> WeaponMaterial;
    virtual void Notify(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& Reference) override;
};

UCLASS(Transient, NotPlaceable)
class PROJECTASCEND_API AAscendBowChargeFire : public AFluidNinjaCppActor
{
    GENERATED_BODY()
public:
    AAscendBowChargeFire();
    void Configure(UAscendBowChargeFireNotify* Settings, double InStartTime);
    void ShotReleased();
    bool HasReleased() const { return FadeStart >= 0.; }
    virtual void Tick(float DeltaTime) override;
protected:
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    void UpdateCanvas();
    UPROPERTY(Transient) TObjectPtr<UAscendBowChargeFireNotify> Config;
    struct FStencilState
    {
        TWeakObjectPtr<UPrimitiveComponent> Mesh;
        bool Depth;
        int32 Value;
        ERendererStencilMask WriteMask;
    };
    void BindMask(UPrimitiveComponent* Mesh);
    TArray<FStencilState, TInlineAllocator<2>> Sources;
    TWeakObjectPtr<AAscendBowChargeFire> WeaponLayer;
    bool bIndependentWeapon = false;
    uint8 MaskID = 39;
    int32 SolverOverrideHandle = INDEX_NONE;
    float LastSolverAlpha = -1.f;
    float BaseOpacity = 1.f;
    double StartTime = 0.;
    double FadeStart = -1.;
    bool bEmitting = false;
};
