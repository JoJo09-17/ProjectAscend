#include "Effects/AscendBowChargeFire.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "FluidNinjaCppComponent.h"
#include "FluidNinjaPresetAsset.h"
#include "FluidNinjaWaterPreset.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace { constexpr uint8 WeaponStencil = 40; }

void UAscendBowChargeFireNotify::Notify(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Animation, const FAnimNotifyEventReference&)
{
    auto* Hero = Mesh ? Cast<AAscendCharacterBase>(Mesh->GetOwner()) : nullptr;
    if (Hero && Hero->GetMesh() == Mesh && Hero->IsDrawingBow() && Hero->IsLocallyControlled() && Preset && FireMaterial)
        Hero->BeginBowChargeFire(this, Animation);
}

AAscendBowChargeFire::AAscendBowChargeFire()
{
    PrimaryActorTick.TickGroup = TG_PostUpdateWork;
    PrimaryActorTick.TickInterval = 0.f;
    NinjaLiveComponent->bFollowCanvasMovement = true;
    NinjaLiveComponent->bReceiveWindMotors = true;
    TraceMeshSize = FVector(3.4);
    OverlapBasedInteraction = false;
    UserInputBasedInteraction = EFluidNinjaUserInput_Enum::NewEnumerator0;
    SimActivatedByPawnProximity = false;
    NinjaLiveComponent->PauseSimWhenNotVisible = false;
    NinjaLiveComponent->TraceMeshMovingInWorldSpace = EFluidNinjaQuantizerMode::NewEnumerator0;
    NinjaLiveComponent->MovementIsLockedOnThisAxis = EFluidNinjaQuantizerAxisIgnore::NewEnumerator5;
}

void AAscendBowChargeFire::Configure(UAscendBowChargeFireNotify* Settings, double InStartTime)
{
    Config = Settings;
    NinjaLiveComponent->bScreenSpaceFire = Settings->bScreenSpaceFire;
    NinjaLiveComponent->ScreenFireResolutionScale = Settings->ScreenFireResolutionScale;
    StartTime = InStartTime;
    if (Settings->MaskMode == EAscendChargeMaskMode::WeaponOnly || bIndependentWeapon) MaskID = WeaponStencil;
    auto* Material = bIndependentWeapon && Settings->WeaponMaterial ? Settings->WeaponMaterial.Get() : Settings->FireMaterial.Get();
    Material->GetScalarParameterValue(FMaterialParameterInfo(TEXT("AlphaMult")), BaseOpacity);
    NinjaLiveComponent->DefaultPresetAsset = bIndependentWeapon && Settings->WeaponPreset ? Settings->WeaponPreset : Settings->Preset;
    NinjaLiveComponent->OutputMaterials = { Material };
    NinjaLiveComponent->OutputMaterialSelected = 0;
    NinjaLiveComponent->PlayerStencilID = 0;
    SetActorHiddenInGame(true);
    SetActorEnableCollision(false);
    UpdateCanvas();
    if (!bIndependentWeapon && Settings->MaskMode == EAscendChargeMaskMode::CharacterAndWeaponSeparate)
    {
        auto* Combat = GetOwner()->FindComponentByClass<UAscendMeleeCombatComponent>();
        if (!Combat || !Combat->GetWeaponVisual()) return;
        auto* Layer = GetWorld()->SpawnActorDeferred<AAscendBowChargeFire>(StaticClass(), GetActorTransform(),
            GetOwner(), GetInstigator(), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        if (!Layer) return;
        Layer->bIndependentWeapon = true;
        Layer->Configure(Settings, StartTime);
        Layer->FinishSpawning(Layer->GetActorTransform());
        WeaponLayer = Layer;
    }
}

void AAscendBowChargeFire::UpdateCanvas()
{
    auto* Hero = Cast<AAscendCharacterBase>(GetOwner());
    auto* PC = Hero ? Cast<APlayerController>(Hero->GetController()) : nullptr;
    if (!PC || !PC->PlayerCameraManager) return;
    const FRotator View = PC->PlayerCameraManager->GetCameraRotation();
    SetActorLocationAndRotation(Hero->GetActorLocation() + View.Vector() * 100.,
        FRotationMatrix::MakeFromXZ(View.RotateVector(FVector::UpVector), -View.Vector()).ToQuat());
}

void AAscendBowChargeFire::BindMask(UPrimitiveComponent* Mesh)
{
    if (!IsValid(Mesh)) return;
    Sources.Add(FStencilState{Mesh, bool(Mesh->bRenderCustomDepth), Mesh->CustomDepthStencilValue, Mesh->CustomDepthStencilWriteMask});
    Mesh->SetCustomDepthStencilWriteMask(ERendererStencilMask::ERSM_255);
    Mesh->SetCustomDepthStencilValue(MaskID);
    Mesh->SetRenderCustomDepth(true);
}

void AAscendBowChargeFire::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    auto* Hero = Cast<AAscendCharacterBase>(GetOwner());
    if (!Config || !IsValid(Hero) || Hero->IsDead() || !Hero->IsLocallyControlled()) { Destroy(); return; }
    UpdateCanvas();
    const double Now = GetWorld()->GetTimeSeconds();
    if (!bEmitting && Hero->IsDrawingBow() && Now >= StartTime)
    {
        const bool WeaponOnly = bIndependentWeapon || Config->MaskMode == EAscendChargeMaskMode::WeaponOnly;
        if (!WeaponOnly) BindMask(Hero->GetMesh());
        if (WeaponOnly || Config->MaskMode == EAscendChargeMaskMode::CharacterAndWeaponMerged)
            if (auto* Combat = Hero->FindComponentByClass<UAscendMeleeCombatComponent>())
                BindMask(Cast<UPrimitiveComponent>(Combat->GetWeaponVisual()));
        if (Sources.IsEmpty()) { Destroy(); return; }
        NinjaLiveComponent->PlayerStencilID = MaskID;
        NinjaLiveComponent->StencilDensityPerSecond = Config->DensityPerSecond;
        bEmitting = true;
        SetActorHiddenInGame(false);
    }
    if (bEmitting && !Config->Parameters.IsEmpty())
    {
        const float Alpha = Config->LeadBeforeFull > 0.f ? FMath::Clamp(float(Now - StartTime) / Config->LeadBeforeFull, 0.f, 1.f) : 1.f;
        if (Alpha != LastSolverAlpha)
        {
            const auto Values = FAscendNinjaParameterCurve::EvaluateTracks(Config->Parameters, Alpha);
            if (SolverOverrideHandle == INDEX_NONE) SolverOverrideHandle = NinjaLiveComponent->AddScalarOverride(Values);
            else NinjaLiveComponent->UpdateScalarOverride(SolverOverrideHandle, Values);
            LastSolverAlpha = Alpha;
        }
    }
    if (HasReleased() && Now >= FadeStart)
    {
        const float Alpha = Config->FadeDuration > 0 ? FMath::Clamp(1.f - float(Now-FadeStart)/Config->FadeDuration, 0.f, 1.f) : 0.f;
        if (Alpha <= 0.f) { Destroy(); return; }
        NinjaLiveComponent->StencilDensityPerSecond = Config->DensityPerSecond * Alpha;
        if (auto* Output = NinjaLiveComponent->MI_Output)
            Output->SetScalarParameterValue(TEXT("AlphaMult"), BaseOpacity * Alpha);
    }
}

void AAscendBowChargeFire::ShotReleased()
{
    if (auto* Layer = WeaponLayer.Get()) Layer->ShotReleased();
    if (!bEmitting) { Destroy(); return; }
    FadeStart = GetWorld()->GetTimeSeconds() + Config->HoldAfterShot;
}

void AAscendBowChargeFire::EndPlay(const EEndPlayReason::Type Reason)
{
    if (auto* Layer = WeaponLayer.Get()) Layer->Destroy();
    for (const auto& State : Sources)
    {
        auto* Mesh = State.Mesh.Get();
        if (!Mesh || Mesh->CustomDepthStencilValue != MaskID) continue;
        Mesh->SetCustomDepthStencilValue(State.Value);
        Mesh->SetCustomDepthStencilWriteMask(State.WriteMask);
        Mesh->SetRenderCustomDepth(State.Depth);
    }
    Super::EndPlay(Reason);
}

