#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Materials/AscendMaterialController.h"
#include "Materials/AscendMaterialControllerComponent.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/Actor.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendMaterialControllerTest, "Ascend.Materials.ControllerLifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendMaterialControllerTest::RunTest(const FString& Parameters)
{
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (!TestNotNull(TEXT("Test mesh"), Sphere)) { return false; }
	UMaterialInterface* Original = UMaterial::GetDefaultMaterial(MD_Surface);
	const FName WorldName = MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("MaterialControllerWorld"), EUniqueObjectNameOptions::GloballyUnique);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, WorldName, GetTransientPackage());
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	AActor* OwnerA = World->SpawnActor<AActor>();
	AActor* OwnerB = World->SpawnActor<AActor>();
	UStaticMeshComponent* MeshA = NewObject<UStaticMeshComponent>();
	UStaticMeshComponent* MeshB = NewObject<UStaticMeshComponent>();
	MeshA->SetStaticMesh(Sphere);
	MeshB->SetStaticMesh(Sphere);
	MeshA->SetMaterial(0, Original);
	MeshB->SetMaterial(0, Original);
	UAscendMaterialControllerComponent* A = NewObject<UAscendMaterialControllerComponent>(OwnerA);
	UAscendMaterialControllerComponent* B = NewObject<UAscendMaterialControllerComponent>(OwnerB);
	A->RegisterComponent();
	B->RegisterComponent();
	TestTrue(TEXT("Initialize A"), A->InitializeMaterials(MeshA));
	TestTrue(TEXT("Initialize B"), B->InitializeMaterials(MeshB));
	TestTrue(TEXT("Actors have independent MIDs"), A->GetDynamicMaterial(0) != B->GetDynamicMaterial(0));
	UAscendMaterialController* Timed = NewObject<UAscendMaterialController>();
	Timed->Duration = 0.2f;
	UAscendMaterialController* Persistent = NewObject<UAscendMaterialController>();
	Persistent->Duration = 0.0f;
	const int32 TimedHandle = A->ApplyController(Timed);
	const int32 PersistentHandle = A->ApplyController(Persistent);
	TestTrue(TEXT("Unique valid handles"), TimedHandle > 0 && PersistentHandle > 0 && TimedHandle != PersistentHandle);
	A->TickComponent(0.3f, LEVELTICK_All, nullptr);
	TestEqual(TEXT("Only persistent effect remains"), A->GetActiveControllerCount(), 1);
	TestEqual(TEXT("Other actor is unaffected"), B->GetActiveControllerCount(), 0);
	TestFalse(TEXT("Expired handle cannot be removed"), A->RemoveController(TimedHandle));
	TestTrue(TEXT("Persistent effect can be removed"), A->RemoveController(PersistentHandle));
	TestEqual(TEXT("DA configuration is unchanged"), Timed->Duration, 0.2f);
	A->RestoreOriginalMaterials();
	TestTrue(TEXT("Original material is restored"), MeshA->GetMaterial(0) == Original);
	UMaterialInstanceDynamic* Existing = UMaterialInstanceDynamic::Create(Original, MeshA);
	MeshA->SetMaterial(0, Existing);
	TestTrue(TEXT("Can wrap an existing MID"), A->InitializeMaterials(MeshA));
	TestTrue(TEXT("Existing MID is not used as parent"), A->GetDynamicMaterial(0)->Parent == Original);
	A->RestoreOriginalMaterials();
	TestTrue(TEXT("Existing MID is restored"), MeshA->GetMaterial(0) == Existing);
	B->RestoreOriginalMaterials();
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendMaterialDedicatedParameterTest, "Ascend.Materials.DedicatedParameters",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendMaterialDedicatedParameterTest::RunTest(const FString& Parameters)
{
	// Rim is its own first-class set: no map entry is needed to drive RimColor,
	// RimExponentIn or RimIntensity, and the custom maps stay empty.
	UAscendMaterialController* Rim = NewObject<UAscendMaterialController>();
	TestTrue(TEXT("Rim is on by default"), Rim->Rim.bEnabled);
	TestEqual(TEXT("No custom scalars required"), Rim->ScalarParameters.Num(), 0);
	TestEqual(TEXT("No custom vectors required"), Rim->VectorParameters.Num(), 0);
	TestEqual(TEXT("RimExponentIn default"), Rim->EvaluateScalarParameter(TEXT("RimExponentIn"), 0.0f), 2.0f);
	TestEqual(TEXT("RimIntensity default"), Rim->EvaluateScalarParameter(TEXT("RimIntensity"), 0.0f), 1.0f);
	TestEqual(TEXT("RimColor default"), Rim->EvaluateVectorParameter(TEXT("RimColor"), 0.0f), FLinearColor(0.55f, 0.8f, 1.0f, 1.0f));
	TestFalse(TEXT("No curve switch is on by default"), Rim->UsesCurves());
	TestFalse(TEXT("Neither scalar uses a curve"), Rim->Rim.RimIntensity.bUseCurve || Rim->Rim.RimExponentIn.bUseCurve);
	TestEqual(TEXT("Constant evaluation is flat"), Rim->EvaluateScalarParameter(TEXT("RimIntensity"), 1.0f), 1.0f);
	TestEqual(TEXT("Once is the default playback"), Rim->Playback, EAscendMaterialPlayback::Once);
	TestFalse(TEXT("Once does not loop"), Rim->IsLooping());

	Rim->Rim.RimColor.Value = FLinearColor(1.0f, 0.5f, 0.25f, 1.0f);
	Rim->Rim.RimExponentIn.Value = 4.0f;
	Rim->Rim.RimIntensity.Value = 8.0f;
	TestEqual(TEXT("Authored exponent is read back"), Rim->EvaluateScalarParameter(TEXT("RimExponentIn"), 0.0f), 4.0f);
	TestEqual(TEXT("Authored intensity is read back"), Rim->EvaluateScalarParameter(TEXT("RimIntensity"), 0.0f), 8.0f);
	TestEqual(TEXT("Authored color is read back"), Rim->EvaluateVectorParameter(TEXT("RimColor"), 0.0f), FLinearColor(1.0f, 0.5f, 0.25f, 1.0f));
	Rim->Rim.bEnabled = false;
	TestEqual(TEXT("Disabled rim drops out"), Rim->EvaluateScalarParameter(TEXT("RimIntensity"), 0.0f), 0.0f);
	Rim->Rim.bEnabled = true;

	// The custom maps keep working alongside the dedicated set, always as constants.
	Rim->ScalarParameters.Add(TEXT("DissolveAmount"), 0.25f);
	Rim->VectorParameters.Add(TEXT("BaseColor"), FLinearColor::Red);
	TestEqual(TEXT("Custom scalar is read back"), Rim->EvaluateScalarParameter(TEXT("DissolveAmount"), 0.5f), 0.25f);
	TestEqual(TEXT("Custom vector is read back"), Rim->EvaluateVectorParameter(TEXT("BaseColor"), 0.5f), FLinearColor::Red);

	// Each parameter owns its curve and its own switch. Intensity gets a fade-out curve, so in
	// curve mode the curve's value is what reaches the material.
	Rim->Rim.RimIntensity.bUseCurve = true;
	Rim->Rim.RimIntensity.LifeCurve.GetRichCurve()->AddKey(0.0f, 8.0f);
	Rim->Rim.RimIntensity.LifeCurve.GetRichCurve()->AddKey(1.0f, 0.0f);
	TestTrue(TEXT("Intensity curve is detected"), Rim->UsesCurves());
	TestTrue(TEXT("Intensity reports its curve"), Rim->Rim.RimIntensity.HasCurve());
	TestFalse(TEXT("Exponent is still constant"), Rim->Rim.RimExponentIn.HasCurve());
	TestFalse(TEXT("Color is still constant"), Rim->Rim.RimColor.HasCurve());
	TestEqual(TEXT("Curved intensity starts at its curve"), Rim->EvaluateScalarParameter(TEXT("RimIntensity"), 0.0f), 8.0f);
	TestEqual(TEXT("Curved intensity halfway"), Rim->EvaluateScalarParameter(TEXT("RimIntensity"), 0.5f), 4.0f);
	TestEqual(TEXT("Curved intensity ends at zero"), Rim->EvaluateScalarParameter(TEXT("RimIntensity"), 1.0f), 0.0f);
	TestEqual(TEXT("Uncurved exponent ignores the playhead"), Rim->EvaluateScalarParameter(TEXT("RimExponentIn"), 0.5f), 4.0f);
	TestEqual(TEXT("Uncurved color ignores the playhead"), Rim->EvaluateVectorParameter(TEXT("RimColor"), 0.5f), FLinearColor(1.0f, 0.5f, 0.25f, 1.0f));
	TestEqual(TEXT("Custom parameters are never curved"), Rim->EvaluateScalarParameter(TEXT("DissolveAmount"), 0.5f), 0.25f);

	// The switch decides, so a keyed curve does nothing while UseCurve is off.
	Rim->Rim.RimIntensity.bUseCurve = false;
	TestFalse(TEXT("Switch off is not a curve"), Rim->Rim.RimIntensity.HasCurve());
	TestFalse(TEXT("No active curve left"), Rim->UsesCurves());
	TestTrue(TEXT("Switch off shows the constant in the UI"), Rim->Rim.RimIntensity.ShowsConstantValue());
	TestEqual(TEXT("Switch off uses the constant, not the curve"), Rim->EvaluateScalarParameter(TEXT("RimIntensity"), 0.5f), 8.0f);
	Rim->Rim.RimIntensity.bUseCurve = true;
	TestTrue(TEXT("Switch on shows the curve instead"), !Rim->Rim.RimIntensity.ShowsConstantValue());

	// The color has its own independent curve, and the curve is the value, not a multiplier.
	Rim->Rim.RimColor.bUseCurve = true;
	Rim->Rim.RimColor.LifeCurve.GetRichCurve()->AddKey(0.0f, 0.0f);
	Rim->Rim.RimColor.LifeCurve.GetRichCurve()->AddKey(1.0f, 1.0f);
	TestEqual(TEXT("Color curve drives rgb"), Rim->EvaluateVectorParameter(TEXT("RimColor"), 0.5f), FLinearColor(0.5f, 0.5f, 0.5f, 1.0f));
	TestEqual(TEXT("Alpha stays authored"), Rim->EvaluateVectorParameter(TEXT("RimColor"), 0.5f).A, 1.0f);
	TestEqual(TEXT("Intensity still uses its own curve"), Rim->EvaluateScalarParameter(TEXT("RimIntensity"), 0.5f), 4.0f);
	TestTrue(TEXT("Curve mode hides the constant"), !Rim->Rim.RimColor.ShowsConstantValue());
	TestTrue(TEXT("Constant mode shows the constant"), Rim->Rim.RimExponentIn.ShowsConstantValue());

	// An empty curve reads as 1, so switching a curve on without authoring keys is safe.
	Rim->Rim.RimExponentIn.bUseCurve = true;
	TestFalse(TEXT("An empty curve is not active"), Rim->Rim.RimExponentIn.HasCurve());
	TestEqual(TEXT("Empty curve falls back to flat"), Rim->EvaluateScalarParameter(TEXT("RimExponentIn"), 0.5f), 1.0f);
	Rim->Rim.RimExponentIn.bUseCurve = false;
	TestEqual(TEXT("Switching back restores the constant"), Rim->EvaluateScalarParameter(TEXT("RimExponentIn"), 0.5f), 4.0f);

	UAscendMaterialController* Looping = NewObject<UAscendMaterialController>();
	Looping->Playback = EAscendMaterialPlayback::Loop;
	TestTrue(TEXT("Loop playback reports looping"), Looping->IsLooping());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendMaterialLifeCurvePlaybackTest, "Ascend.Materials.LifeCurvePlayback",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendMaterialLifeCurvePlaybackTest::RunTest(const FString& Parameters)
{
	// A curved effect has to resample over its own Duration while it plays.
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (!TestNotNull(TEXT("Test mesh"), Sphere)) { return false; }
	const FName WorldName = MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("MaterialCurveWorld"), EUniqueObjectNameOptions::GloballyUnique);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, WorldName, GetTransientPackage());
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	AActor* Owner = World->SpawnActor<AActor>();
	UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>();
	Mesh->SetStaticMesh(Sphere);
	Mesh->SetMaterial(0, UMaterial::GetDefaultMaterial(MD_Surface));
	UAscendMaterialControllerComponent* Component = NewObject<UAscendMaterialControllerComponent>(Owner);
	Component->RegisterComponent();
	TestTrue(TEXT("Component initializes"), Component->InitializeMaterials(Mesh));

	// Keyframes authored on one parameter. In curve mode the curve IS the value, and its keys
	// are seconds since the layer started, so a 1.0s layer sweeps 4 down to 0 across 0..1.
	UAscendMaterialController* Fade = NewObject<UAscendMaterialController>();
	Fade->Duration = 1.0f;
	Fade->Rim.RimIntensity.Value = 99.0f;  // deliberately ignored while the curve is on
	Fade->Rim.RimIntensity.bUseCurve = true;
	Fade->Rim.RimIntensity.LifeCurve.GetRichCurve()->AddKey(0.0f, 4.0f);
	Fade->Rim.RimIntensity.LifeCurve.GetRichCurve()->AddKey(1.0f, 0.0f);
	TestTrue(TEXT("Keyed curve drives the effect"), Fade->UsesCurves());
	const int32 Handle = Component->ApplyController(Fade);
	TestTrue(TEXT("Curved layer is applied"), Handle > 0);
	UMaterialInstanceDynamic* Dynamic = Component->GetDynamicMaterial(0);
	if (!TestNotNull(TEXT("Private MID"), Dynamic)) { return false; }
	TestEqual(TEXT("Starts at the curve's first value"), Dynamic->K2_GetScalarParameterValue(TEXT("RimIntensity")), 4.0f);

	Component->TickComponent(0.5f, LEVELTICK_All, nullptr);
	TestEqual(TEXT("Halfway through the lifetime"), Dynamic->K2_GetScalarParameterValue(TEXT("RimIntensity")), 2.0f);

	Component->TickComponent(0.25f, LEVELTICK_All, nullptr);
	TestEqual(TEXT("Three quarters through the lifetime"), Dynamic->K2_GetScalarParameterValue(TEXT("RimIntensity")), 1.0f);

	// The effect expires at the end of its duration, leaving the baseline behind.
	Component->TickComponent(0.25f, LEVELTICK_All, nullptr);
	TestEqual(TEXT("Expired at the end of the duration"), Component->GetActiveControllerCount(), 0);
	TestEqual(TEXT("Parameters are dropped with the effect"), Dynamic->K2_GetScalarParameterValue(TEXT("RimIntensity")), 0.0f);

	// A looping layer restarts instead of expiring, and keeps sweeping its curve.
	UAscendMaterialController* Loop = NewObject<UAscendMaterialController>();
	Loop->Duration = 1.0f;
	Loop->Playback = EAscendMaterialPlayback::Loop;
	Loop->Rim.RimIntensity.bUseCurve = true;
	Loop->Rim.RimIntensity.LifeCurve.GetRichCurve()->AddKey(0.0f, 4.0f);
	Loop->Rim.RimIntensity.LifeCurve.GetRichCurve()->AddKey(1.0f, 0.0f);
	TestTrue(TEXT("Looping layer is applied"), Component->ApplyController(Loop, -1.0f, Loop->IsLooping()) > 0);
	Component->TickComponent(0.75f, LEVELTICK_All, nullptr);
	TestEqual(TEXT("Looping layer is at three quarters"), Dynamic->K2_GetScalarParameterValue(TEXT("RimIntensity")), 1.0f);
	Component->TickComponent(0.5f, LEVELTICK_All, nullptr);
	TestEqual(TEXT("Looping layer survived its first cycle"), Component->GetActiveControllerCount(), 1);
	TestEqual(TEXT("Looping layer wrapped to a quarter"), Dynamic->K2_GetScalarParameterValue(TEXT("RimIntensity")), 3.0f);
	Component->TickComponent(1.0f, LEVELTICK_All, nullptr);
	TestEqual(TEXT("Looping layer keeps running"), Component->GetActiveControllerCount(), 1);
	TestEqual(TEXT("Looping layer is a quarter in again"), Dynamic->K2_GetScalarParameterValue(TEXT("RimIntensity")), 3.0f);

	// A once layer over the same asset still ends on schedule.
	TestTrue(TEXT("Once layer is applied"), Component->ApplyController(Fade) > 0);
	Component->TickComponent(1.5f, LEVELTICK_All, nullptr);
	TestEqual(TEXT("Once layer expired while the loop kept playing"), Component->GetActiveControllerCount(), 1);

	Component->ClearControllers();

	// A persistent effect holds the curve's value at time zero instead of animating.
	UAscendMaterialController* Held = NewObject<UAscendMaterialController>();
	Held->Duration = 0.0f;
	Held->Rim.RimIntensity.bUseCurve = true;
	Held->Rim.RimIntensity.LifeCurve.GetRichCurve()->AddKey(0.0f, 3.0f);
	Held->Rim.RimIntensity.LifeCurve.GetRichCurve()->AddKey(0.5f, 0.0f);
	TestTrue(TEXT("Persistent curved layer is applied"), Component->ApplyController(Held) > 0);
	Component->TickComponent(0.5f, LEVELTICK_All, nullptr);
	// The persistent layer is the only one left, so this also proves it does not expire.
	TestEqual(TEXT("Persistent effect holds its value"), Dynamic->K2_GetScalarParameterValue(TEXT("RimIntensity")), 3.0f);

	Component->ClearControllers();

	// The editor preview applies its layer with a duration override so tuning cannot be cut
	// short by the asset's own Duration. The curve is authored on the parameter it drives.
	UAscendMaterialController* Previewed = NewObject<UAscendMaterialController>();
	Previewed->Duration = 0.2f;
	Previewed->Rim.RimIntensity.bUseCurve = true;
	Previewed->Rim.RimIntensity.LifeCurve.GetRichCurve()->AddKey(0.0f, 2.0f);
	Previewed->Rim.RimIntensity.LifeCurve.GetRichCurve()->AddKey(0.2f, 0.0f);
	Component->ClearControllers();
	TestTrue(TEXT("Preview layer is applied"), Component->ApplyController(Previewed, 0.0f) > 0);
	TestEqual(TEXT("Preview layer shows the curve at time zero"), Dynamic->K2_GetScalarParameterValue(TEXT("RimIntensity")), 2.0f);
	Component->TickComponent(0.5f, LEVELTICK_All, nullptr);
	TestEqual(TEXT("Preview layer outlives the authored duration"), Component->GetActiveControllerCount(), 1);
	TestEqual(TEXT("Preview layer keeps holding time zero"), Dynamic->K2_GetScalarParameterValue(TEXT("RimIntensity")), 2.0f);

	Component->RestoreOriginalMaterials();
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendMaterialPreviewStackTest, "Ascend.Materials.EditorPreviewStack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendMaterialPreviewStackTest::RunTest(const FString& Parameters)
{
	// The editor preview drives the same component the game does; this covers the MID stack
	// it builds on a level mesh, including a live parameter re-apply.
	UMaterial* Parent = UMaterial::GetDefaultMaterial(MD_Surface);
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (!TestNotNull(TEXT("Parameterised material"), Parent) || !TestNotNull(TEXT("Test mesh"), Sphere)) { return false; }
	UMaterialInstanceDynamic* LevelMID = UMaterialInstanceDynamic::Create(Parent, nullptr);
	if (!TestNotNull(TEXT("Level MID"), LevelMID)) { return false; }
	LevelMID->SetScalarParameterValue(TEXT("LevelOnly"), 3.0f);

	const FName WorldName = MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("MaterialPreviewWorld"), EUniqueObjectNameOptions::GloballyUnique);
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, WorldName, GetTransientPackage());
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	AActor* LevelActor = World->SpawnActor<AActor>();
	UStaticMeshComponent* LevelMesh = NewObject<UStaticMeshComponent>();
	LevelMesh->SetStaticMesh(Sphere);
	LevelMesh->SetMaterial(0, LevelMID);

	// Same setup the subsystem builds: a private component owning MIDs over the level MID.
	UAscendMaterialControllerComponent* Preview = NewObject<UAscendMaterialControllerComponent>(LevelActor);
	Preview->RegisterComponent();
	TestTrue(TEXT("Preview initializes on the level mesh"), Preview->InitializeMaterials(LevelMesh));
	UMaterialInstanceDynamic* PreviewMID = Preview->GetDynamicMaterial(0);
	TestTrue(TEXT("Preview binds its own MID"), PreviewMID != nullptr && PreviewMID != LevelMID);
	TestTrue(TEXT("Level MID is not used as parent"), PreviewMID->Parent == Parent);
	TestEqual(TEXT("Level MID parameters are inherited"), PreviewMID->K2_GetScalarParameterValue(TEXT("LevelOnly")), 3.0f);

	UAscendMaterialController* Rim = NewObject<UAscendMaterialController>();
	Rim->MaterialSlots = { 0 };
	const int32 Handle = Preview->ApplyController(Rim);
	TestTrue(TEXT("Preview layer is applied"), Handle > 0);
	TestEqual(TEXT("RimExponentIn is driven"), PreviewMID->K2_GetScalarParameterValue(TEXT("RimExponentIn")), 2.0f);
	TestEqual(TEXT("RimIntensity is driven"), PreviewMID->K2_GetScalarParameterValue(TEXT("RimIntensity")), 1.0f);
	TestTrue(TEXT("RimColor is driven"), PreviewMID->K2_GetVectorParameterValue(TEXT("RimColor")).Equals(FLinearColor(0.55f, 0.8f, 1.0f, 1.0f)));
	TestEqual(TEXT("Level parameter is untouched in the preview"), PreviewMID->K2_GetScalarParameterValue(TEXT("LevelOnly")), 3.0f);
	TestEqual(TEXT("The level MID itself is never written"), LevelMID->K2_GetScalarParameterValue(TEXT("RimIntensity")), 0.0f);

	// Editing the asset and re-applying is what the preview's live refresh does.
	Rim->Rim.RimIntensity.Value = 5.0f;
	Preview->RemoveController(Handle);
	const int32 EditedHandle = Preview->ApplyController(Rim);
	TestTrue(TEXT("Edited layer is applied"), EditedHandle > 0);
	TestEqual(TEXT("Edited value reaches the MID"), PreviewMID->K2_GetScalarParameterValue(TEXT("RimIntensity")), 5.0f);
	TestEqual(TEXT("No duplicate layer"), Preview->GetActiveControllerCount(), 1);

	Preview->RestoreOriginalMaterials();
	TestTrue(TEXT("Level MID is put back"), LevelMesh->GetMaterial(0) == LevelMID);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}
#endif
