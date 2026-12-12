#include "Combat/Magic/AscendMagicPulseVisual.h"
#include "Combat/Magic/AscendMagicScrollDefinition.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AAscendMagicPulseVisual::AAscendMagicPulseVisual()
{
    PrimaryActorTick.bCanEverTick = true;
    SetReplicates(false);
    Disc = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PulseDisc"));
    SetRootComponent(Disc);
    Disc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Disc->SetGenerateOverlapEvents(false);
    Disc->SetCanEverAffectNavigation(false);
    Disc->CastShadow = false;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (Sphere.Succeeded()) { Disc->SetStaticMesh(Sphere.Object); }
    SetActorEnableCollision(false);
}

AAscendMagicPulseVisual* AAscendMagicPulseVisual::Spawn(UWorld* World, const UAscendMagicScrollDefinition* Spell, const FVector& GroundLocation)
{
    if (!World || !Spell || !Spell->SpellMaterial || !FMath::IsFinite(Spell->Radius) || Spell->Radius <= 0.f || World->GetNetMode() == NM_DedicatedServer) { return nullptr; }
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Pulse = World->SpawnActor<AAscendMagicPulseVisual>(GroundLocation + FVector(0, 0, 5), FRotator::ZeroRotator, Params);
    if (!Pulse) { return nullptr; }
    Pulse->Radius = Spell->Radius;
    Pulse->Material = UMaterialInstanceDynamic::Create(Spell->SpellMaterial, Pulse);
    if (Pulse->Material)
    {
        Pulse->Material->SetVectorParameterValue(TEXT("Color"), Spell->Tint);
        Pulse->Disc->SetMaterial(0, Pulse->Material);
    }
    Pulse->UpdateAppearance();
    Pulse->SetLifeSpan(Duration);
    return Pulse;
}

void AAscendMagicPulseVisual::SpawnLink(UWorld* World, const UAscendMagicScrollDefinition* Spell, FVector Start, FVector End)
{
    if (auto* Link = Spawn(World, Spell, (Start + End) * .5f))
    {
        Link->bLink = true;
        Link->SetActorLocation((Start + End) * .5f);
        Link->SetActorRotation((End - Start).Rotation());
        Link->SetActorScale3D(FVector(FVector::Distance(Start, End) / 100.f, .045f, .045f));
    }
}

void AAscendMagicPulseVisual::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Age += FMath::Max(0.f, DeltaSeconds);
    UpdateAppearance();
}

void AAscendMagicPulseVisual::UpdateAppearance()
{
    const float Alpha = FMath::Clamp(Age / Duration, 0.f, 1.f);
    // Engine sphere has radius 50 cm. The effect expands to the same radius used by damage.
    const float XYScale = Radius / 50.f * FMath::Lerp(.12f, 1.f, Alpha);
    if (!bLink) { SetActorScale3D(FVector(XYScale, XYScale, .045f)); }
    if (Material) { Material->SetScalarParameterValue(TEXT("Opacity"), .65f * (1.f - Alpha)); }
}
