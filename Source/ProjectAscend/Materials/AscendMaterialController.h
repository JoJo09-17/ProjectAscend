#pragma once

#include "CoreMinimal.h"
#include "Curves/CurveFloat.h"
#include "Curves/RichCurve.h"
#include "Engine/DataAsset.h"
#include "AscendMaterialController.generated.h"

class UTexture;

/** How an effect layer behaves over time once it is applied. */
UENUM(BlueprintType)
enum class EAscendMaterialPlayback : uint8
{
	/** Plays for Duration, then the layer is removed. */
	Once UMETA(DisplayName = "Once"),
	/** Restarts every Duration and keeps playing until it is removed. */
	Loop UMETA(DisplayName = "Loop")
};

/**
 * One scalar parameter with its own optional curve. UseCurve is the switch: off means the
 * value is constant, on means the curve is sampled over the effect lifetime. The Details
 * panel shows only the half that is in use.
 */
USTRUCT(BlueprintType)
struct FAscendMaterialScalarParameter
{
	GENERATED_BODY()

	/** Off uses a constant Value, on samples LifeCurve over the lifetime. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Value")
	bool bUseCurve = false;

	/** The constant value. Hidden while this parameter samples a curve. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Value", meta = (EditCondition = "!bUseCurve", EditConditionHides))
	float Value = 0.0f;

	/**
	 * Time axis is seconds since the layer started, so keys should span 0 to Duration and the
	 * layer sweeps the whole curve once, or once per cycle when it loops. The curve's value is
	 * the applied value, so 0 to 1 fades the parameter in. Without keys it reads as 1. This
	 * row only appears while Use Curve is on.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Value", meta = (EditCondition = "bUseCurve", EditConditionHides))
	FRuntimeFloatCurve LifeCurve;

	/** Value at this playhead, in seconds since the layer started. */
	float Evaluate(float Playhead) const;

	/** True when this parameter actually samples a curve. */
	bool HasCurve() const;

	/** True when the Details panel should show the constant instead of the curve. */
	bool ShowsConstantValue() const { return !bUseCurve; }
};

/**
 * One vector parameter with its own optional curve. In curve mode the curve drives RGB
 * together; alpha always comes from Value.
 */
USTRUCT(BlueprintType)
struct FAscendMaterialVectorParameter
{
	GENERATED_BODY()

	/** Off uses a constant Value, on samples LifeCurve over the lifetime. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Value")
	bool bUseCurve = false;

	/** The constant value. Hidden while this parameter samples a curve. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Value", meta = (EditCondition = "!bUseCurve", EditConditionHides))
	FLinearColor Value = FLinearColor::White;

	/**
	 * Time axis is seconds since the layer started, so keys should span 0 to Duration. Its
	 * value drives RGB together; alpha always comes from Value. This row only appears while
	 * Use Curve is on.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Value", meta = (EditCondition = "bUseCurve", EditConditionHides))
	FRuntimeFloatCurve LifeCurve;

	/** Value at this playhead, in seconds since the layer started. */
	FLinearColor Evaluate(float Playhead) const;

	/** True when this parameter actually samples a curve. */
	bool HasCurve() const;

	/** True when the Details panel should show the constant instead of the curve. */
	bool ShowsConstantValue() const { return !bUseCurve; }
};

/**
 * A dedicated rim parameter set. RimColor is a vector parameter, RimExponentIn and
 * RimIntensity are scalar parameters, and each one owns its own curve switch.
 */
USTRUCT(BlueprintType)
struct FAscendRimMaterialParameters
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rim")
	bool bEnabled = true;

	/** Vector parameter RimColor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rim", meta = (EditCondition = "bEnabled"))
	FAscendMaterialVectorParameter RimColor;

	/** Scalar parameter RimExponentIn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rim", meta = (EditCondition = "bEnabled"))
	FAscendMaterialScalarParameter RimExponentIn;

	/** Scalar parameter RimIntensity. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rim", meta = (EditCondition = "bEnabled"))
	FAscendMaterialScalarParameter RimIntensity;

	/** True when any of the three parameters samples a curve. */
	bool HasAnyCurve() const;
};

/** Immutable description of a buff, hit flash, dissolve or other MID effect. */
UCLASS(BlueprintType, meta = (DisplayName = "MaterialController"))
class PROJECTASCEND_API UAscendMaterialController : public UDataAsset
{
	GENERATED_BODY()

public:
	UAscendMaterialController();

	/**
	 * Seconds; zero means persistent until explicitly removed. It is the layer's lifetime, the
	 * loop period, and the time span every curve is authored over, so curve keys go from 0 to
	 * Duration.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lifetime", meta = (ClampMin = "0.0"))
	float Duration = 0.2f;

	/** Once removes the layer at the end of Duration; Loop restarts it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lifetime")
	EAscendMaterialPlayback Playback = EAscendMaterialPlayback::Once;

	/** Higher priority wins for parameters shared by multiple controllers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Composition")
	int32 Priority = 0;

	/** Empty applies to every material slot on the target mesh. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Composition")
	TArray<int32> MaterialSlots;

	/** First-class parameters: applied by name, no map entry required. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Parameters")
	FAscendRimMaterialParameters Rim;

	/** Extra scalar parameters by name, constant values, for anything the sets do not cover. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Parameters|Custom")
	TMap<FName, float> ScalarParameters;

	/** Extra vector parameters by name, constant values. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Parameters|Custom")
	TMap<FName, FLinearColor> VectorParameters;

	/** Extra texture parameters by name. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Parameters|Custom")
	TMap<FName, TObjectPtr<UTexture>> TextureParameters;

	/** Value of a scalar parameter at this playhead, in seconds since the layer started. */
	UFUNCTION(BlueprintPure, Category = "Ascend|Materials")
	float EvaluateScalarParameter(FName Name, float Playhead) const;

	/** Value of a vector parameter at this playhead, in seconds since the layer started. */
	UFUNCTION(BlueprintPure, Category = "Ascend|Materials")
	FLinearColor EvaluateVectorParameter(FName Name, float Playhead) const;

	/** True when this asset needs its layer resampled while it plays. */
	UFUNCTION(BlueprintPure, Category = "Ascend|Materials")
	bool UsesCurves() const;

	/** True when the layer repeats instead of ending with its duration. */
	UFUNCTION(BlueprintPure, Category = "Ascend|Materials")
	bool IsLooping() const { return Playback == EAscendMaterialPlayback::Loop; }

	/**
	 * Effective values of every parameter this asset drives at the given playhead,
	 * dedicated sets and custom maps already merged, with every enabled curve applied. This
	 * is what a MID should be written with.
	 */
	void BuildParameters(float Playhead, TMap<FName, float>& OutScalars, TMap<FName, FLinearColor>& OutVectors) const;

#if WITH_EDITOR
	/**
	 * Arms the preview: the next model clicked in the level viewport is bound and gets the
	 * MID stack, and the asset stays bound so later parameter and curve edits show up live.
	 */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Ascend|Preview")
	void PreviewOnSelectedActor();

	/** Starts playing this asset on the previewed model, once or looping per Playback. */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Ascend|Preview")
	void AddEffectToPreview();

	/** Stops playback and puts the original materials back. */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Ascend|Preview")
	void StopEditorPreview();

	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;

	/**
	 * Curve keyframe edits arrive through the property chain rather than the single property
	 * event, so both hooks forward to the preview.
	 */
	virtual void PostEditChangeChainProperty(FPropertyChangedChainEvent& PropertyChangedEvent) override;
#endif
};
