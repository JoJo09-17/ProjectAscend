#include "Roguelike/AscendEmberBuild.h"
#include "Roguelike/AscendBuildComponent.h"
#include "Roguelike/Elements/AscendElementResourceComponent.h"
#include "Roguelike/AscendBuildBurst.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Enemy/AscendSlimeCharacter.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendMeleeDamageEffect.h"
#include "Combat/AscendCombatOcclusion.h"
#include "Combat/Slime/SlimeSimulationComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AscendGameplayTags.h"
#include "Components/TextRenderComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"

UAscendEmberBuildDefinition::UAscendEmberBuildDefinition()
{
    RuntimeClass = UAscendEmberBuildRuntime::StaticClass();
}

bool UAscendEmberBuildRuntime::SupportsDefinition(const UAscendBuildDefinition* Definition) const
{
    const auto* D = Cast<UAscendEmberBuildDefinition>(Definition);
    return D && D->DetonationStacks >= 1 && D->MaxStacks >= D->DetonationStacks && D->MaxStacks <= 30 &&
        FMath::IsFinite(D->MarkDuration) && D->MarkDuration > 0.f &&
        FMath::IsFinite(D->DamagePerStack) && D->DamagePerStack >= 0.f &&
        FMath::IsFinite(D->BlastRadius) && D->BlastRadius > 0.f && D->BlastRadius <= 1000.f &&
        FMath::IsFinite(D->BlastPushSpeed) && D->BlastPushSpeed >= 0.f &&
        FMath::IsFinite(D->DodgeFollowupDuration) && D->DodgeFollowupDuration > 0.f &&
        FMath::IsFinite(D->SkillCooldownRefund) && D->SkillCooldownRefund >= 0.f &&
        FMath::IsFinite(D->EchoDelay) && D->EchoDelay > 0.f &&
        FMath::IsFinite(D->EchoDamageScale) && D->EchoDamageScale >= 0.f && D->EchoDamageScale <= 1.f;
}

const UAscendEmberBuildDefinition* UAscendEmberBuildRuntime::Rules() const
{
    return GetBuildComponent() ? Cast<UAscendEmberBuildDefinition>(GetBuildComponent()->GetActiveDefinition()) : nullptr;
}
AAscendCharacterBase* UAscendEmberBuildRuntime::OwnerCharacter() const
{
    return GetBuildComponent() ? Cast<AAscendCharacterBase>(GetBuildComponent()->GetOwner()) : nullptr;
}
float UAscendEmberBuildRuntime::Value(FName Parameter) const
{
    return GetBuildComponent() ? GetBuildComponent()->GetUpgradeValue(Parameter) : 0.f;
}
void UAscendEmberBuildRuntime::Initialize(UAscendBuildComponent* InBuildComponent)
{
    Super::Initialize(InBuildComponent);
    DetonationCount = 0; ExplosionDamage = 0.f;
    ResourceWindow = MAX_uint64; bResourceWindowPaid = false;
}
void UAscendEmberBuildRuntime::Shutdown()
{
    for (auto& Pair : Marks) { if (Pair.Value.Label.IsValid()) { Pair.Value.Label->DestroyComponent(); } }
    Marks.Reset(); LastMarkWindow.Reset(); LastDetonationAttack.Reset(); Echoes.Reset();
    DodgeUntil = -1.; SkillFollowupStacks = 0;
    Super::Shutdown();
}
int32 UAscendEmberBuildRuntime::GetMaxStacks() const
{
    return Rules() ? FMath::Clamp(Rules()->MaxStacks + FMath::RoundToInt(Value(TEXT("MaxStacksBonus"))),1,30) : 5;
}
int32 UAscendEmberBuildRuntime::GetEmberStacks(AAscendCharacterBase* Target) const
{
    const FMark* Mark = Marks.Find(Target);
    return Mark && GetWorld() && Mark->Expires > GetWorld()->GetTimeSeconds() ? Mark->Stacks : 0;
}

void UAscendEmberBuildRuntime::RemoveMark(AAscendCharacterBase* Target)
{
    if (FMark* Mark = Marks.Find(Target); Mark && Mark->Label.IsValid()) { Mark->Label->DestroyComponent(); }
    Marks.Remove(Target);
}

void UAscendEmberBuildRuntime::AddEmbers(AAscendCharacterBase* Target, int32 Count, const FVector& Point)
{
    if (!Rules() || !GetWorld() || !Target || Target->IsDead() || Count <= 0) { return; }
    const int32 Previous = GetEmberStacks(Target);
    FMark& Mark = Marks.FindOrAdd(Target);
    Mark.Stacks = FMath::Clamp(Previous + Count,0,GetMaxStacks());
    Mark.Expires = GetWorld()->GetTimeSeconds() + FMath::Max(.1f,Rules()->MarkDuration + Value(TEXT("DurationBonus")));
    Mark.Point = Point;
    Mark.Anchor.Reset();
    if (const auto* Slime = Cast<AAscendSlimeCharacter>(Target))
    {
        double Best = TNumericLimits<double>::Max();
        for (UBoxComponent* Proxy : Slime->BodyHitProxies)
        {
            if (IsValid(Proxy) && Proxy->IsCollisionEnabled())
            {
                const double Distance = Proxy->Bounds.GetBox().ComputeSquaredDistanceToPoint(Point);
                if (Distance < Best) { Best = Distance; Mark.Anchor = Proxy; }
            }
        }
    }
    UpdateMarker(Target,Mark);
}

void UAscendEmberBuildRuntime::UpdateMarker(AAscendCharacterBase* Target, FMark& Mark)
{
    if (!Target || !GetWorld() || GetWorld()->GetNetMode() == NM_DedicatedServer) { return; }
    UTextRenderComponent* Label = Mark.Label.Get();
    if (!Label)
    {
        Label = NewObject<UTextRenderComponent>(Target);
        Label->SetHorizontalAlignment(EHTA_Center);
        Label->SetWorldSize(36.f);
        Label->SetTextRenderColor(FColor(255,120,25));
        Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Label->SetCastShadow(false);
        Label->RegisterComponent();
        Mark.Label = Label;
    }
    FVector Position = Mark.Anchor.IsValid() ? Mark.Anchor->Bounds.Origin + FVector(0,0,Mark.Anchor->Bounds.BoxExtent.Z + 55.f)
        : Target->GetActorLocation() + FVector(0,0,Target->GetSimpleCollisionHalfHeight() + 55.f);
    // Keep the count above the attacker too: small slimes' physical surface sits below a saber's hands.
    Position.Z = FMath::Max(Position.Z,Target->GetActorLocation().Z + Target->GetSimpleCollisionHalfHeight() + 80.f);
    Label->SetWorldLocation(Position);
    if (Mark.DisplayedStacks != Mark.Stacks || Mark.DisplayedMax != GetMaxStacks())
    {
        Mark.DisplayedStacks = Mark.Stacks; Mark.DisplayedMax = GetMaxStacks();
        Label->SetText(FText::FromString(FString::Printf(TEXT("%d/%d"),Mark.Stacks,Mark.DisplayedMax)));
    }
    if (const APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(),0))
    {
        FVector Camera; FRotator Rotation;
        PC->GetPlayerViewPoint(Camera,Rotation);
        Label->SetWorldRotation((Camera - Position).Rotation());
    }
}

TArray<TPair<AAscendCharacterBase*, FVector>> UAscendEmberBuildRuntime::FindTargets(const FVector& Point, float Radius) const
{
    TArray<TPair<AAscendCharacterBase*, FVector>> Result;
    if (!GetWorld() || !OwnerCharacter()) { return Result; }
    TArray<FOverlapResult> Overlaps;
    FCollisionObjectQueryParams Objects; Objects.AddObjectTypesToQuery(ECC_Pawn);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(AscendEmberBlast),false,OwnerCharacter());
    GetWorld()->OverlapMultiByObjectType(Overlaps,Point,FQuat::Identity,Objects,FCollisionShape::MakeSphere(FMath::Clamp(Radius,1.f,1500.f)),Query);
    TMap<AAscendCharacterBase*, FVector> Closest;
    for (const auto& Overlap : Overlaps)
    {
        auto* Target = Cast<AAscendCharacterBase>(Overlap.GetActor());
        auto* Primitive = Overlap.GetComponent();
        if (!Target || !Primitive || !UAscendMeleeCombatComponent::AreHostile(OwnerCharacter(),Target)) { continue; }
        const FVector Contact = Primitive->Bounds.GetBox().GetClosestPointTo(Point);
        FCollisionObjectQueryParams Obstacles; Obstacles.AddObjectTypesToQuery(ECC_WorldStatic); Obstacles.AddObjectTypesToQuery(ECC_WorldDynamic);
        FCollisionQueryParams Cover(SCENE_QUERY_STAT(AscendEmberCover),false,OwnerCharacter()); Cover.AddIgnoredActor(Target);
        if (FAscendCombatOcclusion::IsBlocked(GetWorld(),Point,Contact,Obstacles,Cover)) { continue; }
        const FVector* Existing = Closest.Find(Target);
        if (!Existing || FVector::DistSquared(Contact,Point) < FVector::DistSquared(*Existing,Point)) { Closest.Add(Target,Contact); }
    }
    for (const auto& Pair : Closest) { Result.Emplace(Pair.Key,Pair.Value); }
    Result.Sort([&](const auto& A,const auto& B)
    {
        const double DA = FVector::DistSquared(A.Value,Point), DB = FVector::DistSquared(B.Value,Point);
        return FMath::IsNearlyEqual(DA,DB) ? A.Key->GetUniqueID() < B.Key->GetUniqueID() : DA < DB;
    });
    return Result;
}

void UAscendEmberBuildRuntime::TransferOnKill(AAscendCharacterBase* Target, int32 Stacks, const FVector& Point)
{
    const int32 Count = FMath::RoundToInt(Value(TEXT("KillTransferTargets")));
    if (Count <= 0 || Stacks <= 0) { return; }
    int32 Sent = 0;
    for (const auto& Pair : FindTargets(Point,500.f))
    {
        if (Pair.Key == Target) { continue; }
        AddEmbers(Pair.Key,Stacks,Pair.Value);
        if (++Sent >= Count) { break; }
    }
}

void UAscendEmberBuildRuntime::OnDirectHit(const FAscendBuildHit& Hit)
{
    auto* Target = Hit.Target.Get();
    if (bInSecondary || !Rules() || !OwnerCharacter() || !Target || Hit.HealthBefore <= Hit.HealthAfter || Hit.HealthBefore <= 0.f) { return; }
    int32 Stacks = GetEmberStacks(Target);
    const FName SkillKey = Hit.SkillSlot == 1 ? FName(TEXT("SpinStacks")) : Hit.SkillSlot == 2 ? FName(TEXT("IaidoStacks")) : FName(TEXT("UltimateStacks"));
    bool CanBrand = (Hit.SkillSlot == 0 && !Hit.bHeavy) || (Hit.SkillSlot > 0 && Value(SkillKey) > 0.f);
    if (CanBrand && GetBuildComponent()->UsesSceneElements())
    {
        if (ResourceWindow != Hit.WindowId)
        {
            ResourceWindow = Hit.WindowId;
            auto* Resources = OwnerCharacter()->FindComponentByClass<UAscendElementResourceComponent>();
            bResourceWindowPaid = Resources && Resources->Consume(1.f);
        }
        CanBrand = bResourceWindowPaid;
    }
    if (Hit.SkillSlot == 0 && !Hit.bHeavy && CanBrand)
    {
        const uint64* Last = LastMarkWindow.Find(Target);
        if (!Last || *Last != Hit.WindowId)
        {
            LastMarkWindow.Add(Target,Hit.WindowId);
            int32 Added = 1 + (Hit.bFinisher ? FMath::RoundToInt(Value(TEXT("FinisherStacks"))) : 0);
            if (DodgeUntil > GetWorld()->GetTimeSeconds()) { Added += FMath::RoundToInt(Value(TEXT("DodgeStacks"))); DodgeUntil = -1.; }
            Added += SkillFollowupStacks; SkillFollowupStacks = 0;
            if (!Target->IsDead()) { AddEmbers(Target,Added,Hit.Point); }
            if (SpreadWindow != Hit.WindowId && Value(TEXT("SpreadTargets")) > 0.f)
            {
                SpreadWindow = Hit.WindowId;
                int32 Sent = 0;
                for (const auto& Pair : FindTargets(Hit.Point,400.f))
                {
                    if (Pair.Key == Target) { continue; }
                    AddEmbers(Pair.Key,1,Pair.Value);
                    if (++Sent >= FMath::RoundToInt(Value(TEXT("SpreadTargets")))) { break; }
                }
            }
        }
    }
    else if (Hit.SkillSlot > 0 && CanBrand)
    {
        const uint64* Last = LastMarkWindow.Find(Target);
        if (!Last || *Last != Hit.WindowId)
        {
            LastMarkWindow.Add(Target,Hit.WindowId);
            const FName Key = Hit.SkillSlot == 1 ? FName(TEXT("SpinStacks")) : Hit.SkillSlot == 2 ? FName(TEXT("IaidoStacks")) : FName(TEXT("UltimateStacks"));
            const int32 Added = FMath::RoundToInt(Value(Key));
            AddEmbers(Target,Added,Hit.Point);
            Stacks = Target->IsDead() ? FMath::Clamp(Stacks + Added,0,GetMaxStacks()) : GetEmberStacks(Target);
        }
    }
    const bool CanDetonate = (Hit.SkillSlot == 0 && Hit.bHeavy) || (Hit.SkillSlot == 3 && Value(TEXT("UltimateStacks")) > 0.f);
    if (CanDetonate && Stacks >= Rules()->DetonationStacks)
    {
        const uint64* Last = LastDetonationAttack.Find(Target);
        if (!Last || *Last != Hit.AttackId) { LastDetonationAttack.Add(Target,Hit.AttackId); Detonate(Hit,Stacks); }
    }
    if (Hit.HealthAfter <= 0.f)
    {
        TransferOnKill(Target,Stacks,Hit.Point);
        RemoveMark(Target);
    }
}

void UAscendEmberBuildRuntime::Detonate(const FAscendBuildHit& Hit, int32 Stacks)
{
    RemoveMark(Hit.Target.Get());
    ++DetonationCount;
    const float Damage = FMath::Max(0.f,Rules()->DamagePerStack) * Stacks;
    const float Radius = FMath::Clamp(Rules()->BlastRadius * (1.f + Value(TEXT("RadiusBonus"))),1.f,1500.f);
    Blast(Hit.Point,Damage,Radius,Value(TEXT("SeedBlast")) > 0.f);
    // GAS delegates may retire this build synchronously. Never continue an old runtime
    // after an extension's damage/death callback reset or replaced its component.
    if (!Rules() || !OwnerCharacter() || !GetWorld()) { return; }
    if (Hit.HealthAfter > 0.f && Hit.Target.IsValid() && Hit.Target->IsDead())
    { TransferOnKill(Hit.Target.Get(),Stacks,Hit.Point); }
    AddEmbers(Hit.Target.Get(),FMath::RoundToInt(Value(TEXT("RetainedStacks"))),Hit.Point);
    if (Value(TEXT("EchoBlast")) > 0.f && Stacks >= GetMaxStacks())
    { Echoes.Add({GetWorld()->GetTimeSeconds() + FMath::Max(.05f,Rules()->EchoDelay),Hit.Point,Damage * Rules()->EchoDamageScale,Radius}); }
    if (RefundAttack != Hit.AttackId)
    {
        RefundAttack = Hit.AttackId;
        if (auto* ASC = OwnerCharacter()->GetAbilitySystemComponent())
        {
            const float Old = ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute());
            const float Max = ASC->GetNumericAttribute(UAscendAttributeSet::GetMaxManaAttribute());
            ASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(),FMath::Min(Max,Old + FMath::Max(0.f,Value(TEXT("EnergyRefund")))));
        }
        if (Value(TEXT("SkillCycle")) > 0.f && OwnerCharacter()->MeleeCombat)
        {
            OwnerCharacter()->MeleeCombat->ReduceSkillCooldown(1,Rules()->SkillCooldownRefund);
            OwnerCharacter()->MeleeCombat->ReduceSkillCooldown(2,Rules()->SkillCooldownRefund);
        }
    }
}

void UAscendEmberBuildRuntime::Blast(const FVector& Point, float Damage, float Radius, bool bSeedEmbers, bool bAllowKillTransfer)
{
    auto* Owner = OwnerCharacter();
    if (!Owner || !GetWorld() || Owner->IsDead() || !Owner->HasAuthority()) { return; }
    TGuardValue<bool> Guard(bInSecondary,true);
    auto* SourceASC = Owner->GetAbilitySystemComponent();
    if (!SourceASC) { return; }
    FActorSpawnParameters Spawn; Spawn.Owner = Owner; Spawn.Instigator = Owner; Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Burst = GetWorld()->SpawnActor<AAscendBuildBurst>(Point,FRotator::ZeroRotator,Spawn);
    if (!Burst) { return; }
    Burst->Initialize(Rules()->BurstMaterial,Radius);
    for (const auto& Pair : FindTargets(Point,Radius))
    {
        auto* Target = Pair.Key;
        auto* TargetASC = Target->GetAbilitySystemComponent();
        if (!TargetASC) { continue; }
        const float Before = TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
        const int32 PreviousStacks = GetEmberStacks(Target);
        FVector Direction = (Pair.Value - Point).GetSafeNormal();
        if (Direction.IsNearlyZero()) { Direction = Owner->GetActorForwardVector(); }
        FHitResult Hit(Target,nullptr,Pair.Value,-Direction);
        Hit.TraceStart = Pair.Value - Direction; Hit.TraceEnd = Pair.Value;
        // Separate causer preserves radial impact, including the struck slime fragment,
        // while the instigator/ASC remains the player for damage, ownership and drops.
        auto Context = SourceASC->MakeEffectContext(); Context.AddInstigator(Owner,Burst); Context.AddHitResult(Hit);
        auto Spec = SourceASC->MakeOutgoingSpec(UAscendMeleeDamageEffect::StaticClass(),1.f,Context);
        if (!Spec.IsValid()) { continue; }
        Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_Damage,Damage);
        Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_DamageMultiplier,0.f);
        SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data,TargetASC);
        const float Loss = FMath::Max(0.f,Before - TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()));
        ExplosionDamage += Loss;
        if (!Rules() || !OwnerCharacter() || !GetWorld()) { return; }
        if (Loss > 0.f && !Target->IsDead())
        {
            // Slimes already receive their particle impulse through HandleDamageReaction.
            if (!Cast<AAscendSlimeCharacter>(Target))
            {
                const FVector PushDirection = (Pair.Value - Point).GetSafeNormal2D();
                Target->LaunchCharacter(PushDirection * Rules()->BlastPushSpeed + FVector(0,0,70.f),true,true);
            }
            if (bSeedEmbers) { AddEmbers(Target,FMath::Max(0,Rules()->DetonationStacks - GetEmberStacks(Target)),Pair.Value); }
        }
        if (Loss > 0.f && Target->IsDead())
        {
            if (bAllowKillTransfer) { TransferOnKill(Target,PreviousStacks,Pair.Value); }
            RemoveMark(Target);
        }
    }
}

void UAscendEmberBuildRuntime::OnDodge()
{
    if (Rules() && GetWorld() && Value(TEXT("DodgeStacks")) > 0.f) { DodgeUntil = GetWorld()->GetTimeSeconds() + Rules()->DodgeFollowupDuration; }
}
void UAscendEmberBuildRuntime::OnSkillCommitted(int32 SkillSlot)
{
    if (SkillSlot >= 1 && SkillSlot <= 3 && Value(TEXT("SkillCycle")) > 0.f) { SkillFollowupStacks = 2; }
}
void UAscendEmberBuildRuntime::Tick(float DeltaTime)
{
    if (!GetWorld()) { return; }
    const double Now = GetWorld()->GetTimeSeconds();
    for (auto It = Marks.CreateIterator(); It; ++It)
    {
        auto* Target = It.Key().Get();
        if (!Target || Target->IsDead() || It.Value().Expires <= Now)
        {
            if (It.Value().Label.IsValid()) { It.Value().Label->DestroyComponent(); }
            It.RemoveCurrent();
        }
        else { UpdateMarker(Target,It.Value()); }
    }
    for (auto It = LastMarkWindow.CreateIterator(); It; ++It) { if (!It.Key().IsValid()) { It.RemoveCurrent(); } }
    for (auto It = LastDetonationAttack.CreateIterator(); It; ++It) { if (!It.Key().IsValid()) { It.RemoveCurrent(); } }
    TArray<FEcho> Ready;
    for (int32 I = Echoes.Num() - 1; I >= 0; --I) { if (Echoes[I].At <= Now) { Ready.Add(Echoes[I]); Echoes.RemoveAt(I); } }
    for (const FEcho& Echo : Ready) { Blast(Echo.Point,Echo.Damage,Echo.Radius,false,false); }
}
FText UAscendEmberBuildRuntime::GetSummaryText() const
{
    return FText::FromString(FString::Printf(TEXT("余烬引爆 %d 次 · 爆炸伤害 %.0f"),DetonationCount,ExplosionDamage));
}
