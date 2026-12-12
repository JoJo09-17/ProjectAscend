#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Effects/AscendNinjaParameterNotify.h"
#include "FluidNinjaCppComponent.h"
#include "FluidNinjaPresetAsset.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Player/AscendPlayerState.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include <limits>

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendNinjaScalarsTest, "Ascend.Combat.NinjaParameters.Scalars",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendNinjaScalarsTest::RunTest(const FString&)
{
    auto* Canvas = NewObject<UFluidNinjaCppComponent>();
    Canvas->MI_Divergence = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/FluidNinjaLive/Core/FluidSim/M_Divergence.M_Divergence")), Canvas);
    Canvas->MI_CompositeAndGradient = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/FluidNinjaLive/Core/FluidSim/M_CompositeAndGradient.M_CompositeAndGradient")), Canvas);
    Canvas->HalfResPressureAndDivergenceBuffers = false;
    Canvas->MaxSamplingFPS = 60; Canvas->SamplingFPS = 60;
    auto* Fire = NewObject<UFluidNinjaPresetAsset>(); Fire->Speed = 2; Fire->Divergence = 3; Fire->VeloStrength = 4;
    auto* Wind = NewObject<UFluidNinjaPresetAsset>(); Wind->Speed = 7; Wind->Divergence = 8; Wind->VeloStrength = 9;
    Canvas->LoadPresetAsset(Fire);
    auto Value = [](FName Name, double V, EFluidNinjaScalarMode Mode = EFluidNinjaScalarMode::Multiply) {
        FFluidNinjaScalarOverride R; R.Parameter = Name; R.Value = V; R.Mode = Mode; return R;
    };
    const int32 First = Canvas->AddScalarOverride({Value("Speed", 3), Value("VeloStrength", 2, EFluidNinjaScalarMode::Add)});
    TestEqual(TEXT("Multiply current DA"), Canvas->Speed, 6.);
    TestEqual(TEXT("Generic third parameter"), Canvas->VeloStrength, 6.);
    TestEqual(TEXT("Speed reaches material immediately"), Canvas->MI_Divergence->K2_GetScalarParameterValue(TEXT("TexelSizeMult")), 6.f);
    const int32 DivergenceHandle = Canvas->AddScalarOverride({Value("Divergence", 7, EFluidNinjaScalarMode::Override)});
    TestEqual(TEXT("Divergence reaches material immediately"), Canvas->MI_Divergence->K2_GetScalarParameterValue(TEXT("Divergence")), 7.f);
    Canvas->RemoveScalarOverride(DivergenceHandle);
    TestEqual(TEXT("Divergence material restores immediately"), Canvas->MI_Divergence->K2_GetScalarParameterValue(TEXT("Divergence")), 3.f);
    const int32 Second = Canvas->AddScalarOverride({Value("Speed", 10, EFluidNinjaScalarMode::Override)});
    Canvas->UpdateScalarOverride(First, {Value("Speed", 4), Value("VeloStrength", 2, EFluidNinjaScalarMode::Add)});
    TestEqual(TEXT("Updating older window cannot steal precedence"), Canvas->Speed, 10.);
    const int32 High = Canvas->AddScalarOverride({Value("Speed", 3)}, 5);
    TestEqual(TEXT("Higher priority wins"), Canvas->Speed, 6.);
    Canvas->LoadPresetAsset(Wind);
    TestEqual(TEXT("Element switch immediately rebases active curves"), Canvas->Speed, 21.);
    Canvas->RemoveScalarOverride(High);
    TestEqual(TEXT("Removing top reveals live lower window"), Canvas->Speed, 10.);
    Canvas->RemoveScalarOverride(First);
    TestEqual(TEXT("Old end cannot cancel new window"), Canvas->Speed, 10.);
    TestEqual(TEXT("Removed third parameter restores current DA"), Canvas->VeloStrength, 9.);
    Wind->Speed = 11;
    Canvas->RemoveScalarOverride(Second);
    TestEqual(TEXT("Restore rereads current DA, not old snapshot"), Canvas->Speed, 11.);
    TestEqual(TEXT("Shared DA never mutated"), Fire->Speed, 2.);
    Canvas->RemoveScalarOverride(Second);
    TestFalse(TEXT("Stale handle cannot recreate override"), Canvas->UpdateScalarOverride(Second, {Value("Speed", 99)}));
    TestFalse(TEXT("Boolean config is not offered as numeric animation"), Canvas->GetRuntimeScalarNames().Contains("DisableComponent"));
    TestTrue(TEXT("Additional DA numeric parameter discoverable"), Canvas->GetRuntimeScalarNames().Contains("BrushHardness"));
    auto* Other = NewObject<UFluidNinjaCppComponent>(); Other->LoadPresetAsset(Fire);
    TestEqual(TEXT("Second actor retains independent values"), Other->Speed, 2.);
    const int32 Invalid = Canvas->AddScalarOverride({Value("Unknown", 99), Value("Speed", std::numeric_limits<double>::infinity())});
    TestEqual(TEXT("Non-finite or unknown values ignored"), Canvas->Speed, 11.);
    Canvas->RemoveScalarOverride(Invalid);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendNinjaNotifyTest, "Ascend.Combat.NinjaParameters.MontageLifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendNinjaNotifyTest::RunTest(const FString&)
{
    auto* Profile = LoadObject<UAscendMeleeProfile>(nullptr, TEXT("/Game/Combat/Melee/Profiles/DA_Saber_Manny.DA_Saber_Manny"));
    auto* Mesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
    if (!Profile || Profile->LightAttacks.IsEmpty() || !Mesh) return false;
    auto* Montage = Profile->LightAttacks[0].Montage.Get();
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    auto& Context = GEngine->CreateNewWorldContext(EWorldType::Game); Context.SetCurrentWorld(World);
    World->InitializeActorsForPlay(FURL());
    auto* Hero = World->SpawnActor<AAscendCharacterBase>();
    Hero->SetPlayerState(World->SpawnActor<AAscendPlayerState>());
    Hero->MeleeCombat->Profile = Profile; Hero->GetMesh()->SetSkeletalMesh(Mesh); Hero->DispatchBeginPlay();
    auto* Canvas = NewObject<UFluidNinjaCppComponent>(Hero); Hero->AddInstanceComponent(Canvas); Canvas->RegisterComponent();
    auto* Preset = NewObject<UFluidNinjaPresetAsset>(); Preset->Speed = 2; Canvas->LoadPresetAsset(Preset);
    auto* Anim = Hero->GetMesh()->GetAnimInstance();
    if (!Anim) { AddError(TEXT("No animation instance")); World->DestroyWorld(false); GEngine->DestroyWorldContext(World); return false; }
    auto* Notify = NewObject<UAscendNinjaParameterNotify>();
    auto& Track = Notify->Parameters.AddDefaulted_GetRef();
    Track.Value = 4.f;
    TestEqual(TEXT("New parameter is static across notify time"), Notify->Evaluate(.75f)[0].Value, 4.);
    Track.bUseCurve = true;
    Track.Parameter = "Speed"; Track.Curve.GetRichCurve()->AddKey(0, 1); Track.Curve.GetRichCurve()->AddKey(1, 3);
    FAnimNotifyEvent Event; Event.NotifyStateClass = Notify; Event.SetDuration(.2f);
    auto Play = [&]() {
        Anim->Montage_Stop(0); Anim->Montage_Play(Montage);
        return Anim->GetActiveInstanceForMontage(Montage);
    };
    auto* Instance = Play();
    if (!Instance) { AddError(TEXT("Montage did not start")); World->DestroyWorld(false); GEngine->DestroyWorldContext(World); return false; }
    FBranchingPointNotifyPayload Payload(Hero->GetMesh(), Montage, &Event, Instance->GetInstanceID());
    Notify->BranchingPointNotifyBegin(Payload);
    auto* Driver = Hero->FindComponentByClass<UAscendNinjaParameterComponent>();
    if (!Driver) { AddError(TEXT("Notify did not create driver")); World->DestroyWorld(false); GEngine->DestroyWorldContext(World); return false; }
    Instance->SetPosition(.1f); Driver->TickComponent(.1f, LEVELTICK_All, nullptr);
    TestTrue(TEXT("Curve follows montage position"), FMath::IsNearlyEqual(Canvas->Speed, 4., .01));
    Payload.bReachedEnd = true; Notify->BranchingPointNotifyEnd(Payload);
    TestEqual(TEXT("Window end holds final value"), Canvas->Speed, 6.);
    auto* NewPreset = NewObject<UFluidNinjaPresetAsset>(); NewPreset->Speed = 5; Canvas->LoadPresetAsset(NewPreset);
    TestEqual(TEXT("Held curve follows element switch"), Canvas->Speed, 15.);
    Anim->Montage_Stop(.2f); Driver->TickComponent(.01f, LEVELTICK_All, nullptr);
    TestEqual(TEXT("Interrupted montage restores current DA at blend-out"), Canvas->Speed, 5.);
    const int32 OldID = Payload.MontageInstanceID;
    Instance = Play(); Payload.MontageInstanceID = Instance->GetInstanceID(); Payload.bReachedEnd = false;
    Notify->BranchingPointNotifyBegin(Payload);
    Instance->SetPosition(.1f); Driver->TickComponent(.01f, LEVELTICK_All, nullptr);
    auto OldPayload = Payload; OldPayload.MontageInstanceID = OldID;
    Notify->BranchingPointNotifyEnd(OldPayload);
    TestTrue(TEXT("Late end from old instance preserves replay"), FMath::IsNearlyEqual(Canvas->Speed, 10., .01));
    Notify->bHoldUntilMontageEnds = false; Payload.bReachedEnd = true; Notify->BranchingPointNotifyEnd(Payload);
    TestEqual(TEXT("Optional window-end release restores base"), Canvas->Speed, 5.);
    Notify->BranchingPointNotifyBegin(Payload);
    Instance->SetPosition(.1f); Driver->TickComponent(.01f, LEVELTICK_All, nullptr);
    Driver->DestroyComponent();
    TestEqual(TEXT("Destroyed driver releases all overrides"), Canvas->Speed, 5.);
    World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
    return true;
}
#endif
