#include "Roguelike/AscendBuildComponent.h"
#include "Roguelike/AscendBuildDefinition.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Roguelike/Elements/AscendElementResourceComponent.h"
#include "Combat/AscendMeleeCombatComponent.h"

UAscendBuildComponent::UAscendBuildComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    PrimaryComponentTick.TickInterval = .05f;
}

bool UAscendBuildComponent::StartBuild(UAscendBuildDefinition* Definition, int32 Seed)
{
    const AAscendCharacterBase* Character = Cast<AAscendCharacterBase>(GetOwner());
    if (bResetting || !Character || !Character->HasAuthority() || Character->IsDead() ||
        !Definition || !Definition->IsValidDefinition() || !Definition->IsEligibleFor(GetOwner()))
    {
        return false;
    }

    ResetBuild();
    ActiveDefinition = Definition;
    RunSeed = Seed;
    OfferRandom.Initialize(Seed);
    Runtime = NewObject<UAscendBuildRuntime>(this, Definition->RuntimeClass);
    if (!Runtime)
    {
        ResetBuild();
        return false;
    }
    if (auto* Resources = GetOwner()->FindComponentByClass<UAscendElementResourceComponent>())
    {
        Resources->Configure(Definition->SceneResourceProfile, Definition->Element);
    }
    Runtime->Initialize(this);
    SetComponentTickEnabled(true);
    OnBuildChanged.Broadcast();
    return true;
}

void UAscendBuildComponent::ResetBuild()
{
    if (bResetting) { return; }
    bResetting = true;
    SetComponentTickEnabled(false);
    bSceneEnvironmentAuthorized = false;
    LastDeliveredWindow = MAX_uint64;
    UAscendBuildRuntime* PreviousRuntime = Runtime;
    Runtime = nullptr;
    if (PreviousRuntime) { PreviousRuntime->Shutdown(); }
    if (GetOwner())
        if (auto* Resources = GetOwner()->FindComponentByClass<UAscendElementResourceComponent>()) { Resources->ResetResources(); }
    ActiveDefinition = nullptr;
    CurrentOffers.Reset();
    OwnedRanks.Reset();
    RunSeed = 0;
    OfferRandom.Initialize(0);
    bResetting = false;
    OnOffersChanged.Broadcast();
    OnBuildChanged.Broadcast();
}

int32 UAscendBuildComponent::GetRank(FName UpgradeId) const
{
    const int32* Rank = OwnedRanks.Find(UpgradeId);
    return Rank ? *Rank : 0;
}

int32 UAscendBuildComponent::GetBranchProgress(FName Branch) const
{
    if (!ActiveDefinition || Branch.IsNone()) { return 0; }
    int32 Result = 0;
    for (const UAscendBuildUpgrade* Upgrade : ActiveDefinition->Upgrades)
    {
        if (Upgrade && !Upgrade->bCapstone && Upgrade->Branch == Branch) { Result += GetRank(Upgrade->UpgradeId); }
    }
    return Result;
}

float UAscendBuildComponent::GetUpgradeValue(FName Parameter) const
{
    if (!ActiveDefinition || Parameter.IsNone()) { return 0.f; }
    float Result = 0.f;
    for (const UAscendBuildUpgrade* Upgrade : ActiveDefinition->Upgrades)
    {
        if (Upgrade) { Result += Upgrade->GetParamValue(Parameter, GetRank(Upgrade->UpgradeId)); }
    }
    return FMath::IsFinite(Result) ? Result : 0.f;
}

bool UAscendBuildComponent::CanReceiveGameplayEvents() const
{
    const AAscendCharacterBase* Character = Cast<AAscendCharacterBase>(GetOwner());
    return !bResetting && IsValid(Runtime) && IsValid(ActiveDefinition) && Character && Character->HasAuthority() &&
        !Character->IsDead() && ActiveDefinition->IsEligibleFor(GetOwner());
}

bool UAscendBuildComponent::CanChoose(const UAscendBuildUpgrade* Upgrade) const
{
    if (!Upgrade || !ActiveDefinition || ActiveDefinition->FindUpgrade(Upgrade->UpgradeId) != Upgrade ||
        GetRank(Upgrade->UpgradeId) >= Upgrade->GetEffectiveMaxRank() || Upgrade->GetEffectiveMaxRank() < 1)
    {
        return false;
    }
    if (GetBranchProgress(Upgrade->Branch) < Upgrade->RequiredBranchRanks) { return false; }
    for (const FAscendBuildPrerequisite& Requirement : Upgrade->Prerequisites)
    {
        if (GetRank(Requirement.UpgradeId) < Requirement.Rank) { return false; }
    }
    return true;
}

TArray<UAscendBuildUpgrade*> UAscendBuildComponent::GenerateOffers(bool bElite)
{
    if (!CanReceiveGameplayEvents()) { return {}; }
    // Refreshing the UI or delivering a room-clear callback twice cannot reroll the reward.
    if (!CurrentOffers.IsEmpty()) { return GetCurrentOffers(); }

    TArray<UAscendBuildUpgrade*> Candidates;
    TArray<UAscendBuildUpgrade*> Capstones;
    for (UAscendBuildUpgrade* Upgrade : ActiveDefinition->Upgrades)
    {
        if (CanChoose(Upgrade))
        {
            Candidates.Add(Upgrade);
            if (Upgrade->bCapstone) { Capstones.Add(Upgrade); }
        }
    }
    if (bElite && !Capstones.IsEmpty())
    {
        UAscendBuildUpgrade* Guaranteed = Capstones[OfferRandom.RandRange(0, Capstones.Num() - 1)];
        CurrentOffers.Add(Guaranteed);
        Candidates.RemoveSingle(Guaranteed);
    }
    while (CurrentOffers.Num() < 3 && !Candidates.IsEmpty())
    {
        const int32 Index = OfferRandom.RandRange(0, Candidates.Num() - 1);
        CurrentOffers.Add(Candidates[Index]);
        Candidates.RemoveAtSwap(Index, 1, EAllowShrinking::No);
    }
    OnOffersChanged.Broadcast();
    return GetCurrentOffers();
}

TArray<UAscendBuildUpgrade*> UAscendBuildComponent::GetCurrentOffers() const
{
    TArray<UAscendBuildUpgrade*> Result;
    Result.Reserve(CurrentOffers.Num());
    for (UAscendBuildUpgrade* Upgrade : CurrentOffers) { Result.Add(Upgrade); }
    return Result;
}

bool UAscendBuildComponent::ChooseUpgrade(FName UpgradeId)
{
    if (!CanReceiveGameplayEvents() || UpgradeId.IsNone()) { return false; }
    UAscendBuildUpgrade* Chosen = nullptr;
    for (UAscendBuildUpgrade* Upgrade : CurrentOffers)
    {
        if (Upgrade && Upgrade->UpgradeId == UpgradeId) { Chosen = Upgrade; break; }
    }
    if (!CanChoose(Chosen)) { return false; }

    const int32 Rank = GetRank(UpgradeId) + 1;
    OwnedRanks.Add(UpgradeId, Rank);
    // Commit before delegates: a double-click or nested handler cannot claim this offer twice.
    CurrentOffers.Reset();
    OnUpgradeChosen.Broadcast(UpgradeId, Rank);
    OnOffersChanged.Broadcast();
    OnBuildChanged.Broadcast();
    return true;
}

void UAscendBuildComponent::NotifyDirectHit(const FAscendBuildHit& Hit)
{
    if (!CanReceiveGameplayEvents() || !Hit.Target.IsValid() || Hit.Target.Get() == GetOwner() ||
        !FMath::IsFinite(Hit.HealthBefore) || !FMath::IsFinite(Hit.HealthAfter) ||
        Hit.HealthBefore <= Hit.HealthAfter || Hit.HealthAfter < 0.f || Hit.Point.ContainsNaN())
    {
        return;
    }
    Runtime->OnDirectHit(Hit);
}

void UAscendBuildComponent::NotifyDodge()
{
    if (CanReceiveGameplayEvents()) { Runtime->OnDodge(); }
}

void UAscendBuildComponent::NotifySkillCommitted(int32 SkillSlot)
{
    if (!CanReceiveGameplayEvents() || SkillSlot < 1 || SkillSlot > 3) { return; }
    UAscendBuildRuntime* CommittedRuntime = Runtime;
    if (auto* Resources = GetOwner()->FindComponentByClass<UAscendElementResourceComponent>(); Resources && UsesSceneElements())
    {
        Resources->TryManufactureForSkill(SkillSlot);
    }
    if (Runtime == CommittedRuntime && CanReceiveGameplayEvents()) { Runtime->OnSkillCommitted(SkillSlot); }
}

bool UAscendBuildComponent::UsesSceneElements() const
{
    return CanReceiveGameplayEvents() && ActiveDefinition->SceneResourceProfile != nullptr;
}

void UAscendBuildComponent::NotifyAttackWindow(bool bHeavy, bool bFinisher, int32 SkillSlot, uint64 AttackId, uint64 WindowId)
{
    if (!CanReceiveGameplayEvents() || LastDeliveredWindow == WindowId) { return; }
    LastDeliveredWindow = WindowId;
    bSceneEnvironmentAuthorized = false;
    if (UsesSceneElements() && (ActiveDefinition->Element == EAscendElement::Fire || ActiveDefinition->Element == EAscendElement::Water))
        if (auto* Resources = GetOwner()->FindComponentByClass<UAscendElementResourceComponent>())
            { bSceneEnvironmentAuthorized = Resources->Consume(Resources->GetEnvironmentUnitsPerWindow()); }
    Runtime->OnAttackWindow(bHeavy,bFinisher,SkillSlot,AttackId,WindowId);
}

bool UAscendBuildComponent::CanApplySceneElementToEnvironment() const
{
    if (!ActiveDefinition || !ActiveDefinition->SceneResourceProfile) { return true; }
    if (!UsesSceneElements()) { return false; }
    const auto* Melee = GetOwner()->FindComponentByClass<UAscendMeleeCombatComponent>();
    return bSceneEnvironmentAuthorized && Melee && Melee->IsDamageWindowOpen();
}

float UAscendBuildComponent::AbsorbIncomingDamage(float Damage)
{
    if (!FMath::IsFinite(Damage) || Damage <= 0.f) { return 0.f; }
    if (!CanReceiveGameplayEvents()) { return Damage; }
    const float Remaining = Runtime->AbsorbIncomingDamage(Damage);
    return FMath::IsFinite(Remaining) ? FMath::Clamp(Remaining,0.f,Damage) : Damage;
}

void UAscendBuildComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    if (Runtime && (!IsValid(Runtime) || !IsValid(ActiveDefinition) || !ActiveDefinition->IsEligibleFor(GetOwner())))
    {
        // An out-of-band profession/element change must retire persistent effects as well as
        // stop new procs. Shutdown owns the runtime's markers, timers and effect cleanup.
        ResetBuild();
        return;
    }
    if (CanReceiveGameplayEvents() && FMath::IsFinite(DeltaTime) && DeltaTime > 0.f) { Runtime->Tick(DeltaTime); }
}

void UAscendBuildComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    ResetBuild();
    Super::EndPlay(EndPlayReason);
}
