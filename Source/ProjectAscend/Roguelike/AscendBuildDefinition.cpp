#include "Roguelike/AscendBuildDefinition.h"
#include "Roguelike/AscendBuildComponent.h"
#include "Roguelike/Elements/AscendElementResourceProfile.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/Elements/AscendElementComponent.h"

void UAscendBuildRuntime::Initialize(UAscendBuildComponent* InBuildComponent)
{
    BuildComponent = InBuildComponent;
}

void UAscendBuildRuntime::Shutdown()
{
    BuildComponent.Reset();
}

UAscendBuildComponent* UAscendBuildRuntime::GetBuildComponent() const
{
    return BuildComponent.Get();
}

FText UAscendBuildRuntime::GetSummaryText() const
{
    return FText::GetEmpty();
}

UWorld* UAscendBuildRuntime::GetWorld() const
{
    const UAscendBuildComponent* Component = BuildComponent.Get();
    return Component ? Component->GetWorld() : nullptr;
}

float UAscendBuildUpgrade::GetParamValue(FName Key, int32 Rank) const
{
    const FVector2D* Value = Parameters.Find(Key);
    if (!Value || Rank <= 0 || Rank > GetEffectiveMaxRank()) { return 0.f; }
    const double Result = Rank == 1 ? Value->X : Value->Y;
    return FMath::IsFinite(Result) ? static_cast<float>(Result) : 0.f;
}

FText UAscendBuildUpgrade::GetRankDescription(int32 Rank) const
{
    return Rank > 0 && RankDescriptions.IsValidIndex(Rank - 1) && !RankDescriptions[Rank - 1].IsEmpty()
        ? RankDescriptions[Rank - 1] : Description;
}

UAscendBuildUpgrade* UAscendBuildDefinition::FindUpgrade(FName UpgradeId) const
{
    if (UpgradeId.IsNone()) { return nullptr; }
    for (UAscendBuildUpgrade* Upgrade : Upgrades)
    {
        if (Upgrade && Upgrade->UpgradeId == UpgradeId) { return Upgrade; }
    }
    return nullptr;
}

bool UAscendBuildDefinition::IsValidDefinition() const
{
    if (BuildId.IsNone() || !RuntimeClass || RuntimeClass->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists) ||
        static_cast<uint8>(CombatStyle) > static_cast<uint8>(EAscendCombatProfileStyle::Fighter) ||
        Element == EAscendElement::None || static_cast<uint8>(Element) > static_cast<uint8>(EAscendElement::Earth))
    {
        return false;
    }
    const UAscendBuildRuntime* RuntimeDefaults = RuntimeClass.GetDefaultObject();
    if (!RuntimeDefaults || !RuntimeDefaults->SupportsDefinition(this)) { return false; }
    if (SceneResourceProfile)
    {
        if (SceneResourceProfile->GetCapacity(Element) <= 0.f || !FMath::IsFinite(SceneResourceProfile->GatherRadius) ||
            SceneResourceProfile->GatherRadius <= 0.f || !FMath::IsFinite(SceneResourceProfile->GatherInterval) || SceneResourceProfile->GatherInterval <= 0.f ||
            !FMath::IsFinite(SceneResourceProfile->GatherUnitsPerSecond) || SceneResourceProfile->GatherUnitsPerSecond <= 0.f ||
            !FMath::IsFinite(SceneResourceProfile->EnvironmentUnitsPerWindow) || SceneResourceProfile->EnvironmentUnitsPerWindow <= 0.f) { return false; }
        TSet<int32> RecipeSlots;
        for (const auto& Recipe : SceneResourceProfile->Recipes)
        {
            if (Recipe.Element != Element) { continue; }
            if (RecipeSlots.Contains(Recipe.SkillSlot) || Recipe.SkillSlot < 1 || Recipe.SkillSlot > 3 ||
                !FMath::IsFinite(Recipe.ManaCost) || Recipe.ManaCost < 10.f || !FMath::IsFinite(Recipe.Units) || Recipe.Units <= 0.f ||
                !FMath::IsFinite(Recipe.Radius) || Recipe.Radius <= 0.f || !FMath::IsFinite(Recipe.Lifetime) || Recipe.Lifetime <= 0.f ||
                !FMath::IsFinite(Recipe.ForwardDistance) || Recipe.ForwardDistance < 0.f) { return false; }
            RecipeSlots.Add(Recipe.SkillSlot);
        }
    }

    TMap<FName, const UAscendBuildUpgrade*> ById;
    TMap<FName, int32> BranchCapacity;
    for (const UAscendBuildUpgrade* Upgrade : Upgrades)
    {
        if (!Upgrade || Upgrade->UpgradeId.IsNone() || ById.Contains(Upgrade->UpgradeId) ||
            Upgrade->MaxRank < 1 || Upgrade->MaxRank > 2 || Upgrade->RequiredBranchRanks < 0)
        {
            return false;
        }
        for (const auto& Parameter : Upgrade->Parameters)
        {
            if (Parameter.Key.IsNone() || !FMath::IsFinite(Parameter.Value.X) || !FMath::IsFinite(Parameter.Value.Y)) { return false; }
        }
        ById.Add(Upgrade->UpgradeId, Upgrade);
        if (!Upgrade->bCapstone && !Upgrade->Branch.IsNone())
        {
            BranchCapacity.FindOrAdd(Upgrade->Branch) += Upgrade->GetEffectiveMaxRank();
        }
    }

    for (const UAscendBuildUpgrade* Upgrade : Upgrades)
    {
        if (Upgrade->RequiredBranchRanks > 0)
        {
            const int32* Capacity = BranchCapacity.Find(Upgrade->Branch);
            // The unacquired upgrade cannot satisfy its own first-rank offer gate.
            const int32 Available = (Capacity ? *Capacity : 0) - (Upgrade->bCapstone ? 0 : Upgrade->GetEffectiveMaxRank());
            if (Upgrade->Branch.IsNone() || Upgrade->RequiredBranchRanks > Available) { return false; }
        }
        TSet<FName> SeenRequirements;
        for (const FAscendBuildPrerequisite& Requirement : Upgrade->Prerequisites)
        {
            const UAscendBuildUpgrade* const* Required = ById.Find(Requirement.UpgradeId);
            if (!Required || Requirement.UpgradeId == Upgrade->UpgradeId || SeenRequirements.Contains(Requirement.UpgradeId) ||
                Requirement.Rank < 1 || Requirement.Rank > (*Required)->GetEffectiveMaxRank())
            {
                return false;
            }
            SeenRequirements.Add(Requirement.UpgradeId);
        }
    }

    // Detect cycles before they silently turn a whole part of the reward pool unreachable.
    TMap<FName, uint8> VisitState;
    TFunction<bool(const UAscendBuildUpgrade*)> Visit = [&](const UAscendBuildUpgrade* Upgrade)
    {
        uint8& State = VisitState.FindOrAdd(Upgrade->UpgradeId);
        if (State == 1) { return false; }
        if (State == 2) { return true; }
        State = 1;
        for (const FAscendBuildPrerequisite& Requirement : Upgrade->Prerequisites)
        {
            if (!Visit(ById.FindChecked(Requirement.UpgradeId))) { return false; }
        }
        // Recursive inserts may reallocate the map, so do not reuse the earlier reference.
        VisitState.FindChecked(Upgrade->UpgradeId) = 2;
        return true;
    };
    for (const UAscendBuildUpgrade* Upgrade : Upgrades)
    {
        if (!Visit(Upgrade)) { return false; }
    }
    return true;
}

bool UAscendBuildDefinition::IsEligibleFor(AActor* Actor) const
{
    const AAscendCharacterBase* Character = Cast<AAscendCharacterBase>(Actor);
    return Character && Character->MeleeCombat && Character->MeleeCombat->Profile && Character->Elements &&
        Character->MeleeCombat->Profile->CombatStyle == CombatStyle && Character->Elements->GetElement() == Element;
}

TArray<UAscendBuildDefinition*> UAscendBuildCatalog::GetEligibleBuilds(AActor* Actor) const
{
    TArray<UAscendBuildDefinition*> Result;
    TSet<FName> SeenIds;
    for (UAscendBuildDefinition* Build : Builds)
    {
        if (!Build || SeenIds.Contains(Build->BuildId) || !Build->IsValidDefinition() || !Build->IsEligibleFor(Actor)) { continue; }
        SeenIds.Add(Build->BuildId);
        Result.Add(Build);
    }
    return Result;
}
