#include "Combat/Magic/AscendMagicProjectile.h"
#include "Combat/Magic/AscendMagicField.h"
#include "Combat/Magic/AscendMagicScrollComponent.h"
#include "Combat/Magic/AscendFireArrowField.h"
#include "Combat/Magic/AscendWaterMirage.h"
#include "Combat/Magic/AscendWaterArrowField.h"
#include "Combat/Magic/AscendMagicScrollDefinition.h"
#include "Combat/Magic/AscendMagicEffects.h"
#include "Combat/AscendProjectileProfile.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Combat/AscendCrowdControlComponent.h"
#include "Effects/AscendNinjaCanvasBindingComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "UObject/ConstructorHelpers.h"

AAscendMagicProjectile::AAscendMagicProjectile()
{
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("SpellRoot"));
    Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SpellVisual"));
    Visual->SetupAttachment(RootComponent);
    Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Visual->SetCanEverAffectNavigation(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    Visual->SetStaticMesh(Sphere.Object);
}

void AAscendMagicProjectile::InitializeSpell(UAscendMagicScrollDefinition* InScroll, const FVector& InDirection, int32 InRank)
{
    Rank = InRank;
    Scroll = InScroll;
    Direction = InDirection.GetSafeNormal();
    LaunchLocation = GetActorLocation();
}

void AAscendMagicProjectile::BeginPlay()
{
    Super::BeginPlay();
    if (!Scroll || !Scroll->IsValidDefinition() || Direction.IsNearlyZero()) { Destroy(); return; }
    Visual->SetRelativeScale3D(FVector(Scroll->Radius / 50.f));
    if (Scroll->SpellMaterial) { Visual->SetMaterial(0, Scroll->SpellMaterial); }
    if (auto* Profile = Scroll->ProjectileProfile.Get())
    {
        if (Profile->Mesh) { Visual->SetStaticMesh(Profile->Mesh); }
        if (Profile->MaterialOverride) { Visual->SetMaterial(0, Profile->MaterialOverride); }
        Visual->SetRelativeTransform(Profile->MeshTransform);
        auto* Trail = Profile->FlightNiagara.Get();
        if (Scroll->Element == EAscendElement::Water || Scroll->Element == EAscendElement::Fire)
            if (auto* ElementTrail = Profile->WorldTrailByElement.Find(Scroll->Element)) Trail = ElementTrail->Get();
        if (Trail)
        {
            FlightFX = UNiagaraFunctionLibrary::SpawnSystemAttached(Trail, RootComponent, NAME_None,
                Profile->FlightFXTransform.GetLocation(), Profile->FlightFXTransform.Rotator(), EAttachLocation::KeepRelativeOffset, true, false);
            if (FlightFX)
            {
                FlightFX->SetRelativeScale3D(Profile->FlightFXTransform.GetScale3D());
                const FVector FXDirection = Profile->bDirectionInLocalSpace
                    ? FlightFX->GetComponentTransform().InverseTransformVectorNoScale(Direction).GetSafeNormal() : Direction;
                if (!Profile->DirectionParameter.IsNone()) { FlightFX->SetVariableVec3(Profile->DirectionParameter, FXDirection); }
                if (Scroll->Element == EAscendElement::Water || Scroll->Element == EAscendElement::Fire)
                {
                    auto* Binding = NewObject<UAscendNinjaCanvasBindingComponent>(this);
                    Binding->RegisterComponent();
                    Binding->BindNiagara(FlightFX);
                }
                FlightFX->Activate();
            }
        }
    }
    if (auto* Material = Visual->CreateAndSetMaterialInstanceDynamic(0))
    {
        Material->SetVectorParameterValue(TEXT("Color"), Scroll->Tint);
        Material->SetVectorParameterValue(TEXT("BaseColor"), Scroll->Tint);
        Material->SetScalarParameterValue(TEXT("Opacity"), .95f);
    }
    LaunchLocation = GetActorLocation();
    TurnLocation = LaunchLocation + Direction * Scroll->Range;
    SetLifeSpan(Scroll->Range / Scroll->ProjectileSpeed * (Scroll->bReturnsToCaster ? 2.f : 1.f) + .25f);
}

void AAscendMagicProjectile::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const auto* Caster = Cast<AAscendCharacterBase>(GetOwner());
    if (!HasAuthority() || !Scroll || !IsValid(Caster) || Caster->IsDead()) { Destroy(); return; }
    if (Scroll->UsesGroundArrow())
    {
        FlightTime += DeltaSeconds;
        const float T = FMath::Min(1.f, float(FlightTime * Scroll->ProjectileSpeed / FMath::Max(1., FVector::Distance(LaunchLocation, MirageGround))));
        FVector Point = FMath::Lerp(LaunchLocation, MirageGround, T);
        Point.Z += Scroll->ArcWidth * 4.f*T*(1.f-T);
        SetActorRotation((Point-GetActorLocation()).Rotation());
        SetActorLocation(Point);
        if (T >= 1.f)
        {
            if (Scroll->Execution == EAscendScrollExecution::BlastStep)
            {
                if (auto* Magic = GetOwner()->FindComponentByClass<UAscendMagicScrollComponent>())
                    Magic->ResolveBlastStep(this, Scroll, MirageGround, Direction, Rank);
            }
            else if (Scroll->Execution == EAscendScrollExecution::FireThread)
            {
                if (auto* Magic = GetOwner()->FindComponentByClass<UAscendMagicScrollComponent>())
                    Magic->ResolveThread(this, Scroll, MirageGround);
            }
            else if (Scroll->Execution != EAscendScrollExecution::WaterMirage)
                AAscendWaterArrowField::Place(GetOwner(), Scroll, MirageGround, Direction, Rank);
            else AAscendWaterMirage::Place(CastChecked<AAscendCharacterBase>(GetOwner()), Scroll, MirageGround, Rank);
            Destroy();
        }
        return;
    }
    if (HopDuration > 0.f)
    {
        const auto* Target = Cast<AAscendCharacterBase>(HopTarget.Get());
        if (!IsValid(Target) || Target->IsDead()) { Destroy(); return; }
        float Remaining = DeltaSeconds;
        while (Remaining > KINDA_SMALL_NUMBER)
        {
            const float Step = FMath::Min(Remaining, 1.f/60.f);
            Remaining -= Step;
            FlightTime += Step;
            const float T = FMath::Min(FlightTime / HopDuration, 1.f);
            FVector End = FMath::Lerp(LaunchLocation, Target->GetActorLocation(), T);
            End.Z += Scroll->ArcWidth * 4.f*T*(1.f-T);
            if (!SweepTo(End)) return;
            if (T >= 1.f) { Destroy(); return; }
        }
        return;
    }
    const float LegDuration = Scroll->Range / Scroll->ProjectileSpeed;
    const float TotalDuration = LegDuration * (Scroll->bReturnsToCaster ? 2.f : 1.f);
    const FVector Side = FVector::CrossProduct(FVector::UpVector, Direction);
    float Remaining = FMath::Min(FMath::Max(DeltaSeconds, 0.f), TotalDuration - FlightTime);
    while (Remaining > KINDA_SMALL_NUMBER)
    {
        // Small curved segments preserve collision along the arc even during a long frame.
        float Step = FMath::Min(Remaining, 1.f / 60.f);
        if (!bReturning) { Step = FMath::Min(Step, LegDuration - FlightTime); }
        FlightTime += Step;
        Remaining -= Step;
        FVector End;
        if (!bReturning)
        {
            const float Alpha = FMath::Clamp(FlightTime / LegDuration, 0.f, 1.f);
            End = FMath::Lerp(LaunchLocation, TurnLocation, Alpha);
            if (Scroll->bReturnsToCaster) { End += Side * Scroll->ArcWidth * FMath::Sin(Alpha * PI); }
        }
        else
        {
            const float Alpha = FMath::Clamp((FlightTime - LegDuration) / LegDuration, 0.f, 1.f);
            const FVector CatchLocation = Caster->GetActorLocation() + FVector(0, 0, 35.f);
            End = FMath::Lerp(TurnLocation, CatchLocation, Alpha) - Side * Scroll->ArcWidth * FMath::Sin(Alpha * PI);
        }
        if (!SweepTo(End)) { return; }
        if (!bReturning && FlightTime >= LegDuration)
        {
            if (!Scroll->bReturnsToCaster) { Destroy(); return; }
            bReturning = true;
            HitActors.Reset(); // A returning blade may hit each enemy once on each leg.
        }
    }
    if (FlightTime >= TotalDuration - KINDA_SMALL_NUMBER) { Destroy(); }
}

bool AAscendMagicProjectile::SweepTo(const FVector& End)
{
    const FVector Start = GetActorLocation();
    FCollisionObjectQueryParams Objects;
    Objects.AddObjectTypesToQuery(ECC_Pawn);
    Objects.AddObjectTypesToQuery(ECC_WorldStatic);
    Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(AscendMagicProjectile), false, GetOwner());
    Query.AddIgnoredActor(this);
    TArray<FHitResult> Hits;
    GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, Objects, FCollisionShape::MakeSphere(Scroll->Radius), Query);
    Hits.Sort([](const FHitResult& A, const FHitResult& B) { return A.Time < B.Time; });
    for (const auto& Hit : Hits)
    {
        AActor* Target = Hit.GetActor();
        if (!IsValid(Target) || Target == GetOwner() || Target->IsA<AAscendMagicProjectile>()) { continue; }
        if (auto* Field = Cast<AAscendWaterArrowField>(Target))
        {
            if (Field->Intercept(this)) return false;
            continue;
        }
        if (const auto* Character = Cast<AAscendCharacterBase>(Target))
        {
            if (Character->IsDead() || !UAscendMeleeCombatComponent::AreHostile(GetOwner(), Target) || HitActors.Contains(Target)) { continue; }
            HitActors.Add(Target); // Before damage: death delegates may reenter combat.
            AAscendMagicField::Hit(Cast<AAscendCharacterBase>(GetOwner()), Target, Scroll, Hit, GetActorLocation() - Direction * 50.f);
            if (Scroll->bKindling && IsValid(Target) && !Character->IsDead())
                AAscendFireArrowField::Place(GetOwner(), Scroll, Target->GetActorLocation(), Target);
            if (Scroll->WaveSkips)
            {
                if (Rank >= 2 && IsValid(Target) && !Character->IsDead())
                    if (auto* Control = Target->FindComponentByClass<UAscendCrowdControlComponent>())
                        Control->ApplyWaterBubble(Scroll->BubbleSeconds, Scroll->BubbleLiftCm, Scroll->BubbleMaterial);
                if (HitActors.Num() <= Scroll->WaveSkips)
                {
                    LaunchLocation = Hit.Location;
                    HopTarget = AAscendMagicField::FindHopTarget(GetOwner(), LaunchLocation, Scroll->ChainRadius, HitActors);
                    if (HopTarget.IsValid())
                    {
                        SetActorLocation(LaunchLocation);
                        FlightTime = 0.f;
                        HopDuration = FMath::Max(.12f, float(FVector::Distance(LaunchLocation, HopTarget->GetActorLocation())) / Scroll->ProjectileSpeed);
                        SetLifeSpan(HopDuration + 1.f);
                        return false;
                    }
                }
            }
            if (!Scroll->bPierceEnemies) { Destroy(); return false; }
            continue;
        }
        if (Hit.GetComponent() && Hit.GetComponent()->GetCollisionResponseToChannel(ECC_Visibility) == ECR_Block)
        { Destroy(); return false; }
    }
    const FVector Heading = End - Start;
    if (!Heading.IsNearlyZero()) { SetActorRotation(Heading.Rotation()); }
    SetActorLocation(End);
    return true;
}
