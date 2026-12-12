#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Components/StaticMeshComponent.h"
#include "FluidNinjaCppComponent.h"
#include "Engine/World.h"

void UAscendMeleeCombatComponent::BindWeaponNinjaCanvas()
{
    if (!Profile || !Profile->bFireWeaponNinjaTrace || Profile->CombatStyle != EAscendCombatProfileStyle::Saber) return;
    if (auto* Canvas = GetOwner()->FindComponentByClass<UFluidNinjaCppComponent>())
    {
        WeaponNinjaCanvas = Canvas;
        Canvas->OnCollectExternalInputs.AddUObject(this, &ThisClass::GatherWeaponNinjaInputs);
        // Collect after the final animated hand/weapon pose, once per Ninja simulation
        // step, rather than queuing duplicate brushes at the gameplay tick rate.
        Canvas->AddTickPrerequisiteComponent(this);
    }
}

void UAscendMeleeCombatComponent::GatherWeaponNinjaInputs(float DeltaTime)
{
    auto* Canvas = WeaponNinjaCanvas.Get();
    const auto* Elements = GetOwner()->FindComponentByClass<UAscendElementComponent>();
    if (!Character.IsValid() || Character->IsDead() || Character->IsStaggered() ||
        (!IsAttacking() && !IsPrimaryMeleeSkillActive()) || !Profile || !Profile->bFireWeaponNinjaTrace ||
        Profile->CombatStyle != EAscendCombatProfileStyle::Saber || !IsValid(WeaponVisual) ||
        !WeaponVisual->IsVisible() || !Elements || Elements->GetElement() != EAscendElement::Fire ||
        !Canvas || !Canvas->InitDone || !Canvas->TraceMeshComponent ||
        Canvas->SimulationMode != EFluidNinjaSimulationMode::SmokeFire || DeltaTime <= 0.f)
    {
        WeaponNinjaPoints.Reset();
        WeaponNinjaLastSampleTime = -1.;
        return;
    }
    TArray<FName> Sockets;
    for (FName Name : Profile->WeaponNinjaSockets)
    {
        if (Name.IsNone() || Sockets.Contains(Name)) continue;
        if (!WeaponVisual->DoesSocketExist(Name))
        {
            if (!WeaponNinjaMissingSockets.Contains(Name))
                UE_LOG(LogTemp, Warning, TEXT("Weapon Ninja: socket '%s' missing on %s; skipping trace point"), *Name.ToString(), *GetNameSafe(WeaponVisual));
            WeaponNinjaMissingSockets.Add(Name);
            continue;
        }
        WeaponNinjaMissingSockets.Remove(Name);
        Sockets.Add(Name);
        if (Sockets.Num() == 24) break;
    }
    const int32 Count = Sockets.Num();
    if (!Count)
    {
        WeaponNinjaPoints.Reset();
        WeaponNinjaLastSampleTime = -1.;
        return;
    }
    const double Now = GetWorld()->GetTimeSeconds();
    const FVector OwnerLocation = GetOwner()->GetActorLocation();
    const bool Continuous = WeaponNinjaPreviousWeapon == WeaponVisual && WeaponNinjaPreviousSockets == Sockets &&
        WeaponNinjaPoints.Num() == Count && WeaponNinjaLastSampleTime >= 0. &&
        Now - WeaponNinjaLastSampleTime <= .15 && FVector::DistSquared(OwnerLocation, WeaponNinjaPreviousOwnerLocation) < FMath::Square(300.);
    if (!Continuous) WeaponNinjaGeneration = (WeaponNinjaGeneration + 1) % 100000;
    const TArray<FVector> Previous = MoveTemp(WeaponNinjaPoints);
    // Match Ninja's owner-input brush conversion. Read the active canvas each
    // step so preset switches and live DA tuning also apply to the blade.
    const double RadiusUV = Canvas->BrushSize * Canvas->TraceMeshSizeCoeff * .5;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const FVector Point = WeaponVisual->GetSocketLocation(Sockets[Index]);
        WeaponNinjaPoints.Add(Point);
        const FVector Velocity = Continuous ? (Point - Previous[Index]) / FMath::Max(DeltaTime, .001f) : FVector::ZeroVector;
        // Negative IDs keep blade tracks separate from the canvas' body/actor IDs.
        Canvas->InjectTrackedWorldPoint(Point, Velocity, RadiusUV, Canvas->BrushStrength,
            -1 - WeaponNinjaGeneration * 32 - Index, true, true);
    }
    WeaponNinjaPreviousOwnerLocation = OwnerLocation;
    WeaponNinjaPreviousSockets = MoveTemp(Sockets);
    WeaponNinjaPreviousWeapon = WeaponVisual;
    WeaponNinjaLastSampleTime = Now;
}
