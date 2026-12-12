#include "Combat/Magic/AscendMagicField.h"
#include "Environment/AscendBakedVolumeSmoke.h"
#include "Components/ChildActorComponent.h"
#include "Effects/AscendNinjaCanvasBindingComponent.h"
#include "AscendWindWorldSubsystem.h"
#include "AscendWindActors.h"
#include "AscendWindFieldComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "NiagaraFunctionLibrary.h"
#include "Combat/Magic/AscendMagicScrollDefinition.h"
#include "Combat/Magic/AscendMagicEffects.h"
#include "Combat/Magic/AscendMagicPulseVisual.h"
#include "Combat/AscendCombatOcclusion.h"
#include "Combat/AscendCrowdControlComponent.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Character/Base/AscendCharacterBase.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AscendGameplayTags.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
bool Visible(AActor* Source, AActor* Target, FVector Origin)
{
    FCollisionObjectQueryParams Walls;
    Walls.AddObjectTypesToQuery(ECC_WorldStatic); Walls.AddObjectTypesToQuery(ECC_WorldDynamic);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(AscendMagicFieldCover), false, Source);
    Query.AddIgnoredActor(Target);
    return !FAscendCombatOcclusion::IsBlocked(Source->GetWorld(), Origin, Target->GetActorLocation(), Walls, Query);
}
TArray<FHitResult> Nearby(AActor* Source, FVector Center, float Radius)
{
    TArray<FHitResult> Hits;
    FCollisionObjectQueryParams Objects; Objects.AddObjectTypesToQuery(ECC_Pawn);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(AscendMagicFieldTargets), false, Source);
    Source->GetWorld()->SweepMultiByObjectType(Hits, Center, Center, FQuat::Identity,
        Objects, FCollisionShape::MakeSphere(Radius), Query);
    return Hits;
}
bool AliveEnemy(AActor* Source, AActor* Target)
{
    const auto* Victim = Cast<AAscendCharacterBase>(Target);
    return IsValid(Victim) && !Victim->IsDead() && UAscendMeleeCombatComponent::AreHostile(Source, Target);
}
}

AAscendMagicField::AAscendMagicField()
{
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("FieldRoot")));
    SetActorEnableCollision(false);
    GroundDisc = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PersistentFieldBoundary"));
    GroundDisc->SetupAttachment(RootComponent);
    GroundDisc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GroundDisc->SetCanEverAffectNavigation(false); GroundDisc->CastShadow = false;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    if (Sphere.Succeeded()) { GroundDisc->SetStaticMesh(Sphere.Object); }
}
void AAscendMagicField::Initialize(UAscendMagicScrollDefinition* Definition, FVector Center, FVector Ground, FVector VisibilityOrigin, int32 InRank)
{
    Rank = InRank;
    Scroll = Definition; DamageCenter = Center; VisualCenter = Ground; OcclusionOrigin = VisibilityOrigin;
    NextPulse = Scroll->InitialDelay;
}
void AAscendMagicField::BeginPlay()
{
    Super::BeginPlay();
    if (!Scroll || !Scroll->IsValidDefinition()) { Destroy(); return; }
    GroundDisc->SetWorldLocation(VisualCenter + FVector(0, 0, 3.f));
    GroundDisc->SetWorldScale3D(FVector(Scroll->Radius / 50.f, Scroll->Radius / 50.f, .025f));
    if (Scroll->SpellMaterial)
    {
        Material = UMaterialInstanceDynamic::Create(Scroll->SpellMaterial, this);
        GroundDisc->SetMaterial(0, Material);
        Material->SetVectorParameterValue(TEXT("Color"), Scroll->Tint);
        Material->SetScalarParameterValue(TEXT("Opacity"), .16f);
    }
    else { GroundDisc->SetVisibility(false); }
    UNiagaraSystem* FieldFX = Scroll->Execution == EAscendScrollExecution::HeavyImpactField ? Scroll->CastNiagara.Get() : Scroll->FieldNiagara.Get();
    if (Scroll->Execution == EAscendScrollExecution::HeavyImpactField && Scroll->ImpactVolumeClass && GetNetMode() != NM_DedicatedServer)
    {
        auto* Volume = NewObject<UChildActorComponent>(this);
        Volume->SetupAttachment(RootComponent);
        Volume->SetRelativeTransform(FTransform(FRotator::ZeroRotator, VisualCenter + FVector(0, 0, 3),
            Scroll->ImpactVolumeScalePerRadius * Scroll->Radius).GetRelativeTransform(RootComponent->GetComponentTransform()));
        Volume->SetChildActorClass(Scroll->ImpactVolumeClass);
        Volume->RegisterComponent();
    }
    else if (FieldFX && GetNetMode() != NM_DedicatedServer)
    {
        auto* FX = NewObject<UNiagaraComponent>(this);
        FX->SetAutoActivate(false);
        FX->SetupAttachment(RootComponent);
        FX->SetAsset(FieldFX);
        FX->SetVariableFloat(TEXT("User.Radius"), Scroll->Radius);
        FX->SetVariableFloat(TEXT("User.Duration"), Scroll->InitialDelay + (Scroll->PulseCount - 1) * Scroll->PulseInterval);
        FX->RegisterComponent();
        FX->SetWorldLocation(VisualCenter);
        if (AActor* Caster = GetOwner())
        {
            auto* Canvas = Caster->FindComponentByClass<UAscendNinjaCanvasBindingComponent>();
            if (!Canvas)
            {
                Canvas = NewObject<UAscendNinjaCanvasBindingComponent>(Caster);
                Caster->AddInstanceComponent(Canvas);
                Canvas->RegisterComponent();
            }
            Canvas->BindNiagara(FX, false);
        }
        if (auto* Wind = GetWorld()->GetSubsystem<UAscendWindWorldSubsystem>())
            if (auto* Active = Wind->GetActiveField(); Active && Active->Field) Active->Field->BindNiagara(FX);
        FX->Activate(true);
    }
    if (Scroll->Execution == EAscendScrollExecution::Pulse && Scroll->Element == EAscendElement::Fire &&
        Scroll->FireWriter && GetNetMode() != NM_DedicatedServer)
    {
        auto* Binding = NewObject<UAscendNinjaCanvasBindingComponent>(this);
        Binding->DiscoverOwnerComponents = false;
        Binding->RegisterComponent();
        for (int32 i = 0; i < 6; ++i)
        {
            auto* Writer = NewObject<UNiagaraComponent>(this);
            Writer->SetAutoActivate(false);
            Writer->SetAsset(Scroll->FireWriter);
            Writer->SetWorldLocation(VisualCenter);
            Writer->RegisterComponent();
            Binding->BindNiagara(Writer, false);
            GroundWriters.Add(Writer);
        }
    }
    // A warning before delayed impacts, then one expanding ring per real damage/heal pulse.
    if (NextPulse > 0.f) { AAscendMagicPulseVisual::Spawn(GetWorld(), Scroll, VisualCenter); }
    Tick(0.f);
}
void AAscendMagicField::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* Source = Cast<AAscendCharacterBase>(GetOwner());
    if (!IsValid(Source) || Source->IsDead() || !HasAuthority() || !Scroll) { Destroy(); return; }
    Age += FMath::Max(0.f, DeltaSeconds);
    if (Age >= Scroll->InitialDelay)
    {
        for (int32 i = 0; i < GroundWriters.Num(); ++i)
        {
            // Counter-rotating arcs sweep the inner and outer portions of the damage disk.
            const float Phase = (Age - Scroll->InitialDelay) / Scroll->PulseInterval;
            const float Angle = UE_TWO_PI * (i / 6.f + (i % 2 ? -.75f : .65f) * Phase);
            const float Distance = Scroll->Radius * ((i % 2 ? .41f : .78f) + .08f * FMath::Sin(Phase*UE_TWO_PI + i));
            auto* Writer = GroundWriters[i].Get();
            Writer->SetWorldLocation(VisualCenter + FVector(FMath::Cos(Angle)*Distance,FMath::Sin(Angle)*Distance,8));
            if (!Writer->IsActive()) Writer->Activate();
        }
    }
    if (Material) { Material->SetScalarParameterValue(TEXT("Opacity"),
        Age < Scroll->InitialDelay ? FMath::Lerp(.1f, .4f, Age / Scroll->InitialDelay) : .16f); }
    while (Pulses < Scroll->PulseCount && Age + KINDA_SMALL_NUMBER >= NextPulse)
    {
        Pulse(Source, Scroll, DamageCenter, VisualCenter, OcclusionOrigin,
            Rank >= Scroll->PullUnlockRank);
        ++Pulses; NextPulse += Scroll->PulseInterval;
        if (Source->IsDead()) { break; }
    }
    if (Pulses >= Scroll->PulseCount || Source->IsDead())
    {
        if (!Source->IsDead() &&
            Rank >= 3 && Scroll->FinalExplosionPower > 0.f)
        {
            Explode(Source);
        }
        Destroy();
    }
}
void AAscendMagicField::Explode(AAscendCharacterBase* Source)
{
    if (Scroll->FinalExplosionFX && GetNetMode() != NM_DedicatedServer)
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Scroll->FinalExplosionFX, VisualCenter);
    TSet<AActor*> Damaged;
    for (const FHitResult& Result : Nearby(Source, DamageCenter, Scroll->Radius))
    {
        AActor* Target = Result.GetActor();
        if (AliveEnemy(Source, Target) && !Damaged.Contains(Target) && Visible(Source, Target, OcclusionOrigin))
        {
            Damaged.Add(Target);
            FAscendMagicDamage::Apply(Source, Target, Scroll, Scroll->FinalExplosionPower, Result);
        }
    }
}
AActor* AAscendMagicField::FindHopTarget(AActor* Source, FVector Origin, float Radius, const TSet<TWeakObjectPtr<AActor>>& Visited)
{
    AActor* Best = nullptr;
    double Distance = FMath::Square(Radius);
    for (const auto& Hit : Nearby(Source, Origin, Radius))
    {
        AActor* Candidate = Hit.GetActor();
        if (!AliveEnemy(Source,Candidate) || Visited.Contains(Candidate)) continue;
        const double D = FVector::DistSquared(Origin, Candidate->GetActorLocation());
        if (D <= Distance && Visible(Source,Candidate,Origin)) { Distance = D; Best = Candidate; }
    }
    return Best;
}

void AAscendMagicField::Heal(AAscendCharacterBase* Source, UAscendMagicScrollDefinition* Spell, float Amount)
{
    if (!IsValid(Source) || Source->IsDead() || !Source->HasAuthority() || Amount <= 0.f) { return; }
    auto* ASC = Source->GetAbilitySystemComponent();
    if (!ASC) { return; }
    auto Context = ASC->MakeEffectContext(); Context.AddInstigator(Source, Source); Context.AddSourceObject(Spell);
    auto Spec = ASC->MakeOutgoingSpec(UAscendMagicHealingEffect::StaticClass(), 1.f, Context);
    if (Spec.IsValid())
    {
        Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_Damage, Amount);
        ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data);
    }
}
void AAscendMagicField::Hit(AAscendCharacterBase* Source, AActor* Target, UAscendMagicScrollDefinition* Spell,
    const FHitResult& Result, FVector ForceOrigin, bool bApplyControl)
{
    if (!IsValid(Source) || Source->IsDead() || !Source->HasAuthority() || !Spell) { return; }
    TSet<TWeakObjectPtr<AActor>> Visited;
    AActor* Current = Target;
    FHitResult Impact = Result;
    float Power = Spell->Power;
    for (int32 Jump = 0; Jump <= Spell->ChainTargets && AliveEnemy(Source, Current); ++Jump)
    {
        Visited.Add(Current);
        auto* Victim = CastChecked<AAscendCharacterBase>(Current);
        auto* ASC = Victim->GetAbilitySystemComponent();
        if (!ASC) { break; }
        const float Before = ASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
        if (!FAscendMagicDamage::Apply(Source, Current, Spell, Power, Impact)) { break; }
        const float Removed = FMath::Max(0.f, Before - ASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()));
        Heal(Source, Spell, Removed * Spell->DrainFraction);
        if (bApplyControl && !Victim->IsDead() && Removed > 0.f && Spell->StaggerSeconds > 0.f)
            if (auto* Control = Victim->FindComponentByClass<UAscendCrowdControlComponent>())
                Control->ApplyStagger(Spell->StaggerSeconds,
                    (Victim->GetActorLocation() - ForceOrigin).GetSafeNormal2D() * Spell->RadialVelocity);
        if (Jump >= Spell->ChainTargets) { break; }
        const FVector Origin = Current->GetActorLocation();
        AActor* Next = nullptr;
        float Distance = FMath::Square(Spell->ChainRadius);
        for (const auto& Candidate : Nearby(Source, Origin, Spell->ChainRadius))
        {
            auto* Actor = Candidate.GetActor();
            if (!AliveEnemy(Source, Actor) || Visited.Contains(Actor)) { continue; }
            const float D = FVector::DistSquared(Origin, Actor->GetActorLocation());
            if (D < Distance && Visible(Source, Actor, Origin)) { Distance = D; Next = Actor; Impact = Candidate; }
        }
        Current = Next; ForceOrigin = Origin; Power *= Spell->ChainFalloff;
        if (Next) { AAscendMagicPulseVisual::SpawnLink(Source->GetWorld(), Spell, Origin, Next->GetActorLocation()); }
    }
}
void AAscendMagicField::Pulse(AAscendCharacterBase* Source, UAscendMagicScrollDefinition* Spell,
    FVector Center, FVector Ground, FVector VisibilityOrigin, bool bApplyControl)
{
    if (!IsValid(Source) || Source->IsDead() || !Source->HasAuthority() || !Spell) { return; }
    if (Spell->Execution != EAscendScrollExecution::BlastStep || !Spell->BlastImpactFX)
        AAscendMagicPulseVisual::Spawn(Source->GetWorld(), Spell, Ground);
    if (Spell->AreaHealing > 0.f && FVector::DistSquared(Source->GetActorLocation(), Center) <= FMath::Square(Spell->Radius)
        && Visible(Source, Source, VisibilityOrigin)) { Heal(Source, Spell, Spell->AreaHealing); }
    if (!Spell->bAreaDealsDamage) { return; }
    TSet<TWeakObjectPtr<AActor>> Damaged;
    for (const auto& Result : Nearby(Source, Center, Spell->Radius))
    {
        auto* Target = Result.GetActor();
        if (!AliveEnemy(Source, Target) || Damaged.Contains(Target) || !Visible(Source, Target, VisibilityOrigin)) { continue; }
        Damaged.Add(Target);
        Hit(Source, Target, Spell, Result, Center, bApplyControl);
    }
}
