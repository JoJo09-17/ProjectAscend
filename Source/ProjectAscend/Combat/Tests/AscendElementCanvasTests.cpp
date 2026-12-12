#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Character/Player/AscendPlayerCharacter.h"
#include "Character/Player/AscendPlayerState.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Combat/Elements/AscendElementCrystal.h"
#include "Combat/Elements/AscendElementProfile.h"
#include "FluidNinjaCppComponent.h"
#include "FluidNinjaPresetAsset.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendElementCanvasTest, "Ascend.Combat.Elements.CanvasSwitch",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendElementCanvasTest::RunTest(const FString&)
{
    FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("ElementCanvasWorld")));
    Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
    auto* Player = World->SpawnActor<AAscendPlayerCharacter>();
    Player->SetPlayerState(World->SpawnActor<AAscendPlayerState>());
    auto* ASC = Player->GetAbilitySystemComponent();
    ASC->InitAbilityActorInfo(Player, Player);
    if (!ASC->GetSet<UAscendAttributeSet>()) ASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Player));
    Player->DispatchBeginPlay();
    Player->Elements->InitializeAbilitySystem(ASC);

    auto* Mesh = NewObject<UStaticMeshComponent>(Player, TEXT("TraceMesh"));
    Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
    Mesh->RegisterComponent();
    auto* Canvas = NewObject<UFluidNinjaCppComponent>(Player);
    Canvas->TraceMeshComponent = Mesh;
    Canvas->ResolutionX = Canvas->ResolutionY = 32;
    Canvas->UsePAINTER_V2_ToTrackObjects = false;
    Canvas->DefaultPresetAsset = NewObject<UFluidNinjaPresetAsset>(Player);
    auto* DefaultPreset = Canvas->DefaultPresetAsset.Get();
    auto* DefaultMaterial = UMaterial::GetDefaultMaterial(MD_Surface);
    Canvas->OutputMaterials = {DefaultMaterial}; Canvas->OutputMaterialSelected = 0;
    Canvas->UseRenderTargetAsInput = true; Canvas->SignedVelocityRenderTargetInput = true;
    auto* Input = NewObject<UTextureRenderTarget2D>(Player);
    Input->InitAutoFormat(32, 32); Input->UpdateResourceImmediate(true);
    Canvas->InputRenderTarget = Input;
    Canvas->InitializeSimulation();
    TestTrue(TEXT("Simulation initialized"), Canvas->InitDone);
    auto* Density = Canvas->GetDensityRenderTarget();
    const FTransform Transform = Mesh->GetComponentTransform();
    auto* Profile = NewObject<UAscendElementProfile>(Player);
    auto* FirePreset = NewObject<UFluidNinjaPresetAsset>(Player); FirePreset->VeloOffsetX = 7;
    auto* WaterPreset = NewObject<UFluidNinjaPresetAsset>(Player); WaterPreset->VeloOffsetX = -3;
    auto* FireMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ArtAsset/VFX/Fluids/Character/FluidMaterials/MI_Fluid_Fire_001.MI_Fluid_Fire_001"));
    auto* WaterMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ArtAsset/VFX/Fluids/Character/FluidMaterials/MI_Fluid_Fire_002.MI_Fluid_Fire_002"));
    FAscendElementCanvasStyle Fire; Fire.Preset = FirePreset; Fire.OutputMaterial = FireMaterial;
    FAscendElementCanvasStyle Water; Water.Preset = WaterPreset; Water.OutputMaterial = WaterMaterial; Water.bClearSimulation = false;
    Profile->CanvasStyles.Add(EAscendElement::Fire, Fire); Profile->CanvasStyles.Add(EAscendElement::Water, Water);
    Player->Elements->SetElementProfile(Profile);
    auto* Crystal = World->SpawnActor<AAscendElementCrystal>();
    Crystal->SetActorLocation(Player->GetActorLocation()); Crystal->Element = EAscendElement::Fire;
    TestTrue(TEXT("Crystal selects fire"), Crystal->TryInteract(Player));
    TestEqual(TEXT("Fire DA applied"), Canvas->LoadedPresetAsset.Get(), FirePreset);
    TestEqual(TEXT("Fire scalar applied"), Canvas->VeloOffsetX, 7.0);
    TestEqual(TEXT("Output parent switched"), Canvas->MI_Output->Parent.Get(), static_cast<UMaterialInterface*>(FireMaterial));
    TestEqual(TEXT("Mesh uses refreshed output"), Mesh->GetMaterial(0), static_cast<UMaterialInterface*>(Canvas->MI_Output));
    Crystal->Element = EAscendElement::Water;
    TestTrue(TEXT("Crystal switches to water"), Crystal->TryInteract(Player));
    TestEqual(TEXT("Water scalar applied"), Canvas->VeloOffsetX, -3.0);
    TestEqual(TEXT("Water material applied"), Canvas->MI_Output->Parent.Get(), static_cast<UMaterialInterface*>(WaterMaterial));
    TestEqual(TEXT("Shared input identity preserved"), Canvas->InputRenderTarget, static_cast<UTextureRenderTarget*>(Input));
    TestEqual(TEXT("Simulation RT identity preserved"), Canvas->GetDensityRenderTarget(), Density);
    TestTrue(TEXT("Signed velocity protocol preserved"), Canvas->SignedVelocityRenderTargetInput);
    TestTrue(TEXT("Canvas transform preserved"), Mesh->GetComponentTransform().Equals(Transform));
    TestEqual(TEXT("Composite still reads shared input"), Canvas->MI_CompositeAndGradient->K2_GetTextureParameterValue(TEXT("TextureAdd2")), static_cast<UTexture*>(Input));
    TestEqual(TEXT("Output reads existing density"), Canvas->MI_Output->K2_GetTextureParameterValue(TEXT("DensityBuffer")), static_cast<UTexture*>(Density));
    TestEqual(TEXT("Signed decoder stays enabled"), Canvas->MI_CompositeAndGradient->K2_GetScalarParameterValue(TEXT("SignedVelocityRTInput")), 1.f);
    Crystal->Element = EAscendElement::Earth;
    TestTrue(TEXT("Unconfigured crystal selects earth"), Crystal->TryInteract(Player));
    TestEqual(TEXT("Unconfigured restores default DA"), Canvas->LoadedPresetAsset.Get(), DefaultPreset);
    TestEqual(TEXT("Unconfigured restores default material"), Canvas->MI_Output->Parent.Get(), static_cast<UMaterialInterface*>(DefaultMaterial));
    TestFalse(TEXT("Incomplete API request rejected"), Canvas->ApplyRuntimePreset(FirePreset, nullptr));
    TestEqual(TEXT("Rejected request preserves selection"), Canvas->LoadedPresetAsset.Get(), DefaultPreset);
    Canvas->InitDone = false;
    TestTrue(TEXT("Selection before delayed startup accepted"), Canvas->ApplyRuntimePreset(WaterPreset, WaterMaterial));
    Canvas->InitializeSimulation();
    TestEqual(TEXT("Startup retains selected preset"), Canvas->LoadedPresetAsset.Get(), WaterPreset);
    TestEqual(TEXT("Startup retains output material"), Canvas->MI_Output->Parent.Get(), static_cast<UMaterialInterface*>(WaterMaterial));
    World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendElementCanvasStartupFallbackTest, "Ascend.Combat.Elements.CanvasStartupFallback",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendElementCanvasStartupFallbackTest::RunTest(const FString&)
{
    FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false,
        MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("ElementCanvasStartupWorld")));
    Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
    auto* Player = World->SpawnActor<AAscendPlayerCharacter>();
    Player->SetPlayerState(World->SpawnActor<AAscendPlayerState>());
    auto* ASC = Player->GetAbilitySystemComponent();
    ASC->InitAbilityActorInfo(Player, Player);
    if (!ASC->GetSet<UAscendAttributeSet>()) ASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Player));
    Player->DispatchBeginPlay();
    Player->Elements->InitializeAbilitySystem(ASC);

    auto* Mesh = NewObject<UStaticMeshComponent>(Player, TEXT("StartupTraceMesh"));
    Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
    Mesh->RegisterComponent();
    auto* Canvas = NewObject<UFluidNinjaCppComponent>(Player);
    Canvas->TraceMeshComponent = Mesh;
    Canvas->ResolutionX = Canvas->ResolutionY = 32;
    Canvas->UsePAINTER_V2_ToTrackObjects = false;
    auto* AuthoredDefault = NewObject<UFluidNinjaPresetAsset>(Player);
    AuthoredDefault->VeloOffsetX = 11;
    auto* StaleLoadedPreset = NewObject<UFluidNinjaPresetAsset>(Player);
    StaleLoadedPreset->VeloOffsetX = 29;
    auto* WaterPreset = NewObject<UFluidNinjaPresetAsset>(Player);
    WaterPreset->VeloOffsetX = -3;
    auto* DefaultMaterial = UMaterial::GetDefaultMaterial(MD_Surface);
    auto* WaterMaterial = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/ArtAsset/VFX/Fluids/Character/FluidMaterials/MI_Fluid_Fire_002.MI_Fluid_Fire_002"));
    Canvas->DefaultPresetAsset = AuthoredDefault;
    Canvas->LoadedPresetAsset = StaleLoadedPreset; // Serialized editor preview, not an initialized runtime choice.
    Canvas->OutputMaterials = {DefaultMaterial};
    Canvas->OutputMaterialSelected = 0;
    Canvas->InitDone = true; // This flag is serialized too, as in the actual player Blueprint.
    auto* Profile = NewObject<UAscendElementProfile>(Player);
    FAscendElementCanvasStyle Water;
    Water.Preset = WaterPreset; Water.OutputMaterial = WaterMaterial;
    Profile->CanvasStyles.Add(EAscendElement::Water, Water);
    Player->Elements->Profile = Profile;

    // Cache the fallback while the component still carries its serialized preview state.
    // None has no configured style, so this must not try to use the nonexistent runtime buffers.
    TestEqual(TEXT("The fallback is first cached with a neutral player"), Player->Elements->GetElement(), EAscendElement::None);
    TestTrue(TEXT("Neutral refresh accepts a serialized InitDone flag"), Player->Elements->RefreshCanvasStyle());
    TestEqual(TEXT("Neutral refresh does not apply the stale preview preset"), Canvas->LoadedPresetAsset.Get(), StaleLoadedPreset);
    TestEqual(TEXT("Neutral refresh preserves the authored default"), Canvas->DefaultPresetAsset.Get(), AuthoredDefault);
    Canvas->InitDone = false;

    // Exercise the cached fallback through real element switches. A cache that trusts
    // serialized InitDone/LoadedPresetAsset will incorrectly restore StaleLoadedPreset below.
    TestTrue(TEXT("Water can be selected before canvas startup"), Player->Elements->SetElement(EAscendElement::Water));
    TestFalse(TEXT("Selecting an element does not force canvas startup"), Canvas->InitDone);
    TestEqual(TEXT("Pre-start selection installs the Water preset"), Canvas->LoadedPresetAsset.Get(), WaterPreset);
    TestTrue(TEXT("Water can be cleared before canvas startup"), Player->Elements->SetElement(EAscendElement::None));
    TestEqual(TEXT("Clearing before startup restores the authored default, not the stale preview"), Canvas->LoadedPresetAsset.Get(), AuthoredDefault);
    TestEqual(TEXT("Clearing preserves the real default for delayed startup"), Canvas->DefaultPresetAsset.Get(), AuthoredDefault);
    TestEqual(TEXT("Clearing applies the authored default parameters"), Canvas->VeloOffsetX, 11.0);
    TestEqual(TEXT("Clearing before startup restores the authored output material"),
        Canvas->OutputMaterials[Canvas->OutputMaterialSelected], static_cast<UMaterialInterface*>(DefaultMaterial));

    TestTrue(TEXT("Water can be selected again while startup is pending"), Player->Elements->SetElement(EAscendElement::Water));
    Canvas->InitializeSimulation();
    TestTrue(TEXT("The independent startup fixture initializes"), Canvas->InitDone);
    TestEqual(TEXT("Delayed startup retains the active Water preset"), Canvas->LoadedPresetAsset.Get(), WaterPreset);
    TestTrue(TEXT("The selected element can be cleared after delayed startup"), Player->Elements->SetElement(EAscendElement::None));
    TestEqual(TEXT("Clearing after startup still restores the original authored default"), Canvas->LoadedPresetAsset.Get(), AuthoredDefault);
    TestEqual(TEXT("Clearing after startup restores the authored scalar"), Canvas->VeloOffsetX, 11.0);
    if (TestNotNull(TEXT("The initialized canvas has an output material"), Canvas->MI_Output))
    {
        TestEqual(TEXT("Clearing after startup restores the authored output parent"),
            Canvas->MI_Output->Parent.Get(), static_cast<UMaterialInterface*>(DefaultMaterial));
    }
    World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
    return true;
}
#endif
