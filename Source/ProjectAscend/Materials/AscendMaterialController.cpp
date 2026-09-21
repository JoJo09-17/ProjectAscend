#include "Materials/AscendMaterialController.h"
#if WITH_EDITOR
#include "Materials/AscendMaterialPreviewSubsystem.h"
#include "Editor.h"
#endif

namespace
{
	const FName RimColorParameter(TEXT("RimColor"));
	const FName RimExponentParameter(TEXT("RimExponentIn"));
	const FName RimIntensityParameter(TEXT("RimIntensity"));

	/** Curve value at this playhead in seconds, or 1 when no keys are authored. */
	float SampleCurve(const FRuntimeFloatCurve& Curve, float Playhead)
	{
		const FRichCurve* Rich = Curve.GetRichCurveConst();
		if (!Rich || Rich->IsEmpty()) { return 1.0f; }
		return Rich->Eval(FMath::Max(Playhead, 0.0f), 1.0f);
	}

	bool CurveHasKeys(const FRuntimeFloatCurve& Curve)
	{
		const FRichCurve* Rich = Curve.GetRichCurveConst();
		return Rich && !Rich->IsEmpty();
	}
}

float FAscendMaterialScalarParameter::Evaluate(float Playhead) const
{
	// A curve with no keys reads as 1, so switching to curve mode without authoring one keeps
	// whatever the parameter was doing rather than silencing it.
	return bUseCurve ? SampleCurve(LifeCurve, Playhead) : Value;
}

bool FAscendMaterialScalarParameter::HasCurve() const
{
	return bUseCurve && CurveHasKeys(LifeCurve);
}

FLinearColor FAscendMaterialVectorParameter::Evaluate(float Playhead) const
{
	if (!bUseCurve) { return Value; }
	// The curve drives RGB; alpha is not something a scalar curve can express.
	return FLinearColor(SampleCurve(LifeCurve, Playhead), SampleCurve(LifeCurve, Playhead), SampleCurve(LifeCurve, Playhead), Value.A);
}

bool FAscendMaterialVectorParameter::HasCurve() const
{
	return bUseCurve && CurveHasKeys(LifeCurve);
}

bool FAscendRimMaterialParameters::HasAnyCurve() const
{
	return RimColor.HasCurve() || RimExponentIn.HasCurve() || RimIntensity.HasCurve();
}

UAscendMaterialController::UAscendMaterialController()
{
	// The rim set is on by default: a new asset previews as soon as a model is picked.
	Rim.bEnabled = true;
	Rim.RimColor.Value = FLinearColor(0.55f, 0.8f, 1.0f, 1.0f);
	Rim.RimExponentIn.Value = 2.0f;
	Rim.RimIntensity.Value = 1.0f;
}

bool UAscendMaterialController::UsesCurves() const
{
	return Rim.bEnabled && Rim.HasAnyCurve();
}

float UAscendMaterialController::EvaluateScalarParameter(FName Name, float Playhead) const
{
	if (Rim.bEnabled)
	{
		if (Name == RimExponentParameter) { return Rim.RimExponentIn.Evaluate(Playhead); }
		if (Name == RimIntensityParameter) { return Rim.RimIntensity.Evaluate(Playhead); }
	}
	if (const float* Custom = ScalarParameters.Find(Name)) { return *Custom; }
	return 0.0f;
}

FLinearColor UAscendMaterialController::EvaluateVectorParameter(FName Name, float Playhead) const
{
	if (Rim.bEnabled && Name == RimColorParameter) { return Rim.RimColor.Evaluate(Playhead); }
	if (const FLinearColor* Custom = VectorParameters.Find(Name)) { return *Custom; }
	return FLinearColor::White;
}

void UAscendMaterialController::BuildParameters(float Playhead, TMap<FName, float>& OutScalars, TMap<FName, FLinearColor>& OutVectors) const
{
	OutScalars.Reset();
	OutVectors.Reset();
	// Custom entries first, so a dedicated set owns its own names if both are present.
	for (const TPair<FName, float>& Scalar : ScalarParameters)
	{
		OutScalars.Add(Scalar.Key, EvaluateScalarParameter(Scalar.Key, Playhead));
	}
	for (const TPair<FName, FLinearColor>& Vector : VectorParameters)
	{
		OutVectors.Add(Vector.Key, EvaluateVectorParameter(Vector.Key, Playhead));
	}
	if (Rim.bEnabled)
	{
		OutVectors.Add(RimColorParameter, Rim.RimColor.Evaluate(Playhead));
		OutScalars.Add(RimExponentParameter, Rim.RimExponentIn.Evaluate(Playhead));
		OutScalars.Add(RimIntensityParameter, Rim.RimIntensity.Evaluate(Playhead));
	}
}

#if WITH_EDITOR
void UAscendMaterialController::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	if (!GEditor || IsTemplate()) { return; }
	// Any edit, a curve keyframe included, shows up on the bound preview right away.
	if (UAscendMaterialPreviewSubsystem* Preview = GEditor->GetEditorSubsystem<UAscendMaterialPreviewSubsystem>())
	{
		Preview->RefreshPreview(this);
	}
}

void UAscendMaterialController::PostEditChangeChainProperty(FPropertyChangedChainEvent& PropertyChangedEvent)
{
	Super::PostEditChangeChainProperty(PropertyChangedEvent);
	if (!GEditor || IsTemplate()) { return; }
	// A keyframe drag inside one of the inline curves lands here, not on the single event.
	if (UAscendMaterialPreviewSubsystem* Preview = GEditor->GetEditorSubsystem<UAscendMaterialPreviewSubsystem>())
	{
		Preview->RefreshPreview(this);
	}
}

void UAscendMaterialController::PreviewOnSelectedActor()
{
	if (!GEditor) { return; }
	UAscendMaterialPreviewSubsystem* Preview = GEditor->GetEditorSubsystem<UAscendMaterialPreviewSubsystem>();
	if (!Preview) { return; }
	Preview->SetPreviewAsset(this);
	// Arm the snap and attach whatever the viewport already has selected, if anything.
	if (Preview->GetPreviewTarget())
	{
		Preview->SnapPreviewToSelection();
		return;
	}
	if (!Preview->SnapPreviewToSelection())
	{
		UE_LOG(LogTemp, Log, TEXT("%s: preview armed. Click a model in the level viewport to bind it, then Add Effect."), *GetName());
	}
}

void UAscendMaterialController::AddEffectToPreview()
{
	if (!GEditor) { return; }
	if (UAscendMaterialPreviewSubsystem* Preview = GEditor->GetEditorSubsystem<UAscendMaterialPreviewSubsystem>())
	{
		Preview->PlayPreviewEffect(this);
	}
}

void UAscendMaterialController::StopEditorPreview()
{
	if (!GEditor) { return; }
	if (UAscendMaterialPreviewSubsystem* Preview = GEditor->GetEditorSubsystem<UAscendMaterialPreviewSubsystem>())
	{
		Preview->ClearPreview();
	}
}
#endif
