#include "Combat/Magic/AscendFireArrowField.h"
#include "Combat/Magic/AscendMagicScrollDefinition.h"
#include "Combat/Magic/AscendMagicEffects.h"
#include "Combat/Magic/AscendMagicField.h"
#include "Combat/AscendCombatOcclusion.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Effects/AscendNinjaCanvasBindingComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Engine/World.h"

namespace
{
bool FireTarget(AActor* Source, AActor* Target)
{
    const auto* Pawn = Cast<AAscendCharacterBase>(Target);
    return IsValid(Pawn) && !Pawn->IsDead() && UAscendMeleeCombatComponent::AreHostile(Source, Target);
}
bool ClearPath(AActor* Source, FVector Start, FVector End, AActor* Ignore = nullptr)
{
    FCollisionObjectQueryParams Walls;
    Walls.AddObjectTypesToQuery(ECC_WorldStatic);
    Walls.AddObjectTypesToQuery(ECC_WorldDynamic);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FireArrowCover), false, Source);
    if (Ignore) Query.AddIgnoredActor(Ignore);
    return !FAscendCombatOcclusion::IsBlocked(Source->GetWorld(), Start, End, Walls, Query);
}
}

AAscendFireArrowField::AAscendFireArrowField()
{
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Anchor"));
    Canvas = CreateDefaultSubobject<UAscendNinjaCanvasBindingComponent>(TEXT("FireCanvas"));
    Canvas->DiscoverOwnerComponents = false;
}

AAscendFireArrowField* AAscendFireArrowField::Place(AActor* Source, UAscendMagicScrollDefinition* Spell, FVector Point, AActor* Seed)
{
    if (!IsValid(Source) || !Source->HasAuthority() || !Spell || Spell->bKindling != IsValid(Seed)) return nullptr;
    FActorSpawnParameters Params;
    Params.Owner = Source;
    auto* Field = Source->GetWorld()->SpawnActor<AAscendFireArrowField>(Point, FRotator::ZeroRotator, Params);
    if (!Field) return nullptr;
    Field->Scroll = Spell;
    Field->NextBurn = Spell->PulseInterval;
    Field->NextHop = Spell->SpreadInterval;
    if (Seed) Field->Mark(Seed);
    else
    {
        const int32 Count = FMath::Clamp(FMath::CeilToInt(Spell->PulseForwardOffset / 95.f), 3, 12);
        for (int32 i = 1; i <= Count; ++i)
            Field->Line.Add(Field->Write(Spell->FireWriter, FMath::Lerp(Source->GetActorLocation(), Point, float(i)/Count)));
    }
    return Field;
}

UNiagaraComponent* AAscendFireArrowField::Write(UNiagaraSystem* System, FVector Point)
{
    if (!System || GetNetMode() == NM_DedicatedServer) return nullptr;
    auto* FX = NewObject<UNiagaraComponent>(this);
    FX->SetAutoActivate(false);
    FX->SetAsset(System);
    FX->SetWorldLocation(Point);
    FX->RegisterComponent();
    Canvas->BindNiagara(FX, false);
    FX->Activate(true);
    return FX;
}

void AAscendFireArrowField::Mark(AActor* Target)
{
    Visited.Add(Target);
    Marks.Add(Target, Write(Scroll->FireWriter, Target->GetActorLocation()));
}

bool AAscendFireArrowField::Matches(const UAscendMagicScrollDefinition* Spell) const
{
    return Spell && Scroll && Scroll->SpellId == Spell->SpellId && RecallTime < 0 && !Scroll->bKindling;
}

void AAscendFireArrowField::Detonate()
{
    if (!Matches(Scroll)) return;
    RecallTime = Age;
    for (auto& Pair : Marks)
    {
        if (Pair.Value.IsValid()) Pair.Value->DeactivateImmediate();
        auto* Target = Pair.Key.Get();
        if (!FireTarget(GetOwner(), Target)) continue;
        Write(Scroll->IgnitionFX, Target->GetActorLocation());
        FAscendMagicDamage::Apply(GetOwner(), Target, Scroll, Scroll->FinalExplosionPower, FHitResult());
        if (IsActorBeingDestroyed()) return;
    }
}

void AAscendFireArrowField::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* Source = Cast<AAscendCharacterBase>(GetOwner());
    Age += DeltaSeconds;
    if (!IsValid(Source) || Source->IsDead() || !Scroll ||
        (RecallTime < 0 ? Age >= Scroll->FireSeconds : Age - RecallTime >= .6f))
    {
        Destroy();
        return;
    }
    if (RecallTime < 0)
        for (auto It = Marks.CreateIterator(); It; ++It)
        {
            auto* Target = It.Key().Get();
            auto* FX = It.Value().Get();
            if (!FireTarget(Source, Target))
            {
                if (FX) FX->DestroyComponent();
                It.RemoveCurrent();
            }
            else if (FX) FX->SetWorldLocation(Target->GetActorLocation());
        }
    if (Scroll->bKindling) TickSeed();
    else TickLine();
}

void AAscendFireArrowField::TickLine()
{
    const FVector Start = GetOwner()->GetActorLocation();
    const FVector End = GetActorLocation() + FVector(0,0,35);
    if (RecallTime < 0 && (FVector::DistSquared(Start, End) > FMath::Square(Scroll->Range) || !ClearPath(GetOwner(), Start, End)))
    {
        Destroy();
        return;
    }
    const float Scale = RecallTime < 0 ? 1.f : FMath::Max(0.f, 1.f - (Age - RecallTime)/.22f);
    // Sweep adjacent spans in opposite directions so live density fills their seams.
    const float Sweep = .5f + .5f * FMath::Sin(Age * 36.f);
    for (int32 i = 0; i < Line.Num(); ++i)
        if (auto* FX = Line[i].Get())
        {
            if (Scale <= 0) FX->Deactivate();
            else
            {
                const float Offset = i % 2 ? 1.f - Sweep : Sweep;
                FX->SetWorldLocation(FMath::Lerp(Start, End, Scale * (i + Offset) / Line.Num()));
            }
        }
    if (RecallTime >= 0) return;
    TArray<FHitResult> Hits;
    FCollisionObjectQueryParams Pawns;
    Pawns.AddObjectTypesToQuery(ECC_Pawn);
    GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, Pawns, FCollisionShape::MakeSphere(Scroll->Radius),
        FCollisionQueryParams(SCENE_QUERY_STAT(FireThread), false, GetOwner()));
    for (const auto& Hit : Hits)
    {
        auto* Target = Hit.GetActor();
        if (Visited.Contains(Target) || !FireTarget(GetOwner(), Target)) continue;
        Mark(Target);
        FAscendMagicDamage::Apply(GetOwner(), Target, Scroll, Scroll->Power, Hit);
        if (IsActorBeingDestroyed()) return;
    }
}

void AAscendFireArrowField::TickSeed()
{
    if (Marks.IsEmpty()) { Destroy(); return; }
    while (Age >= NextBurn)
    {
        NextBurn += Scroll->PulseInterval;
        for (const auto& Pair : Marks)
        {
            if (FireTarget(GetOwner(), Pair.Key.Get()))
                FAscendMagicDamage::Apply(GetOwner(), Pair.Key.Get(), Scroll, Scroll->BurnPower, FHitResult());
            if (IsActorBeingDestroyed()) return;
        }
    }
    const float Travel = FMath::Min(.32f, Scroll->SpreadInterval * .5f);
    if (Age + Travel < NextHop || Visited.Num() >= Scroll->SeedLimit) return;
    if (!Sender.IsValid() || !Receiver.IsValid())
    {
        if (Spark.IsValid()) Spark->DestroyComponent();
        for (const auto& Pair : Marks)
        {
            auto* From = Pair.Key.Get();
            if (!FireTarget(GetOwner(), From)) continue;
            auto* To = AAscendMagicField::FindHopTarget(GetOwner(), From->GetActorLocation(), Scroll->ChainRadius, Visited);
            if (!To) continue;
            Sender = From;
            Receiver = To;
            LaunchTime = Age;
            Spark = Write(Scroll->FireWriter, From->GetActorLocation());
            return;
        }
        NextHop = Age + Travel + .1f;
        return;
    }
    auto* From = Sender.Get();
    auto* To = Receiver.Get();
    const FVector A = From->GetActorLocation(), B = To->GetActorLocation();
    const float T = FMath::Clamp((Age - LaunchTime)/Travel, 0.f, 1.f);
    if (Spark.IsValid()) Spark->SetWorldLocation(FMath::Lerp(A,B,T) + FVector(0,0,320*T*(1-T)));
    if (T < 1) return;
    if (Spark.IsValid()) Spark->DestroyComponent();
    Sender.Reset();
    Receiver.Reset();
    NextHop = Age + Scroll->SpreadInterval;
    if (!FireTarget(GetOwner(), From) || !FireTarget(GetOwner(), To) ||
        FVector::DistSquared(A,B) > FMath::Square(Scroll->ChainRadius) || !ClearPath(GetOwner(), A, B, To)) return;
    Mark(To);
    FAscendMagicDamage::Apply(GetOwner(), To, Scroll, Scroll->Power, FHitResult());
}
