#include "Roguelike/Elements/AscendElementResourceComponent.h"
#include "Roguelike/Elements/AscendElementResourceProfile.h"
#include "Roguelike/Elements/AscendSceneElementSource.h"
#include "Roguelike/Elements/AscendSceneElementSubsystem.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Environment/AscendEnvironmentSubsystem.h"
#include "Engine/World.h"
#include "AscendWindActors.h"
#include "AscendWindMotorComponent.h"
#include "AscendWindMotorProfile.h"

namespace
{
bool CanUseResources(const AActor* Owner)
{
    if (!IsValid(Owner) || !Owner->HasAuthority()) return false;
    const AAscendCharacterBase* Character = Cast<AAscendCharacterBase>(Owner);
    return !Character || !Character->IsDead();
}
FString ResourceName(EAscendElement Element)
{
    switch (Element)
    {
    case EAscendElement::Wind: return TEXT("风");
    case EAscendElement::Thunder: return TEXT("雷");
    case EAscendElement::Water: return TEXT("水");
    case EAscendElement::Fire: return TEXT("火");
    case EAscendElement::Earth: return TEXT("土片");
    default: return TEXT("无");
    }
}
}

UAscendElementResourceComponent::UAscendElementResourceComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UAscendElementResourceComponent::Configure(UAscendElementResourceProfile* InProfile, EAscendElement InElement)
{
    ResetResources();
    if (!IsValid(InProfile) || !CanUseResources(GetOwner()) || InElement == EAscendElement::None || InProfile->GetCapacity(InElement) <= 0.f) return;
    Profile = InProfile;
    Element = InElement;
    SetComponentTickEnabled(true);
}

void UAscendElementResourceComponent::ResetResources()
{
    if (UWorld* World = GetWorld())
        if (auto* Scene = World->GetSubsystem<UAscendSceneElementSubsystem>()) Scene->RemoveSourcesForOwner(GetOwner());
    Profile = nullptr;
    Element = EAscendElement::None;
    Stock = CapacityBonus = GatheredTotal = GatherElapsed = 0.f;
    ManufactureCount = 0;
    NextEnvironmentContactAt = 0.;
    bGathering = false;
    SetComponentTickEnabled(false);
}

void UAscendElementResourceComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    ResetResources();
    Super::EndPlay(Reason);
}

bool UAscendElementResourceComponent::IsEnabled() const
{
    return IsValid(Profile) && Element != EAscendElement::None && CanUseResources(GetOwner());
}

float UAscendElementResourceComponent::GetCapacity() const
{
    const float Capacity=Profile ? FMath::Clamp(Profile->GetCapacity(Element) + CapacityBonus, 0.f, 1000.f) : 0.f;
    return Element==EAscendElement::Earth ? FMath::Clamp(FMath::FloorToFloat(Capacity),0.f,6.f) : Capacity;
}

bool UAscendElementResourceComponent::Consume(float Amount)
{
    if (!IsEnabled() || !FMath::IsFinite(Amount) || Amount <= 0.f || Stock + KINDA_SMALL_NUMBER < Amount) return false;
    Stock = FMath::Max(0.f, Stock - Amount);
    return true;
}

float UAscendElementResourceComponent::Add(float Amount)
{
    if (!IsEnabled() || !FMath::IsFinite(Amount) || Amount <= 0.f) return 0.f;
    if (Element==EAscendElement::Earth) Amount=FMath::FloorToFloat(Amount);
    const float Accepted = FMath::Min(Amount, FMath::Max(0.f, GetCapacity() - Stock));
    Stock += Accepted;
    return Accepted;
}

void UAscendElementResourceComponent::SetCapacityBonus(float Bonus)
{
    CapacityBonus = FMath::IsFinite(Bonus) ? FMath::Clamp(Bonus, 0.f, 1000.f) : 0.f;
    Stock = FMath::Min(Stock, GetCapacity());
}

void UAscendElementResourceComponent::SetGathering(bool bInGathering)
{
    bGathering = bInGathering && IsEnabled();
    if (!bGathering) GatherElapsed = 0.f;
}

void UAscendElementResourceComponent::TickComponent(float DeltaTime, ELevelTick Type, FActorComponentTickFunction* Tick)
{
    Super::TickComponent(DeltaTime, Type, Tick);
    if (!IsEnabled())
    {
        if (Profile) ResetResources();
        return;
    }
    if (!bGathering || !FMath::IsFinite(DeltaTime) || DeltaTime <= 0.f) return;
    const float Interval = FMath::IsFinite(Profile->GatherInterval) ? FMath::Clamp(Profile->GatherInterval, .05f, 1.f) : .15f;
    GatherElapsed = FMath::Min(GatherElapsed + DeltaTime, Interval * 2.f);
    if (GatherElapsed >= Interval)
    {
        GatherElapsed = 0.f; // No unbounded catch-up after a hitch.
        GatherOnce(Interval);
    }
}

void UAscendElementResourceComponent::GatherOnce(float Step)
{
    auto* Scene = GetWorld()->GetSubsystem<UAscendSceneElementSubsystem>();
    if (!Scene || !FMath::IsFinite(Profile->GatherRadius) || !FMath::IsFinite(Profile->GatherUnitsPerSecond)) return;
    const float Radius = FMath::Clamp(Profile->GatherRadius, 20.f, 2000.f);
    float Budget = FMath::Min(FMath::Max(0.f, GetCapacity() - Stock), FMath::Clamp(Profile->GatherUnitsPerSecond, 0.f, 1000.f) * Step);
    if (Element == EAscendElement::Earth) Budget = FMath::FloorToFloat(Budget);
    if (Budget <= KINDA_SMALL_NUMBER) return;
    const FVector Anchor = GetOwner()->GetActorLocation() + FVector(0,0,40);
    const auto Nearby = Scene->QuerySources(Element, Anchor, Radius, GetOwner(), Profile->bRequireLineOfSight);
    const int32 Limit = FMath::Clamp(Profile->MaxGatherSourcesPerStep, 1, 32);
    int32 Visited = 0;
    for (AAscendSceneElementSource* Source : Nearby)
    {
        if (++Visited > Limit || Budget <= KINDA_SMALL_NUMBER) break;
        const FVector GatherPoint=Source->HasSurface() || Source->GetElement()==EAscendElement::Water ? Source->GetClosestPoint(Anchor):Source->GetActorLocation();
        const float Taken = Source->TakeQuantity(Budget);
        const float Accepted = Add(Taken);
        if(Accepted>0.f) Scene->PlayGatherEffect(GatherPoint,GetOwner(),Profile);
        GatheredTotal += Accepted;
        Budget -= Accepted;
    }
    if (Element == EAscendElement::Fire && Budget > KINDA_SMALL_NUMBER)
        if (auto* Environment = GetWorld()->GetSubsystem<UAscendEnvironmentSubsystem>())
        {
            const float Accepted=Add(Environment->HarvestFire(Anchor,Radius,Budget,GetOwner(),Profile->bRequireLineOfSight,Limit));
            GatheredTotal+=Accepted;
            if(Accepted>0.f) Scene->PlayGatherEffect(Environment->GetLastFireHarvestPosition(),GetOwner(),Profile);
        }
}

bool UAscendElementResourceComponent::HasManufactureRecipe(int32 SkillSlot) const
{
    if (!IsEnabled() || SkillSlot < 1 || SkillSlot > 3) return false;
    const auto* Recipe = Profile->FindRecipe(Element, SkillSlot);
    return Recipe && FMath::IsFinite(Recipe->ManaCost) && FMath::IsFinite(Recipe->Units) && Recipe->Units > 0.f &&
        FMath::IsFinite(Recipe->Radius) && Recipe->Radius > 0.f && FMath::IsFinite(Recipe->Lifetime) && Recipe->Lifetime > 0.f &&
        FMath::IsFinite(Recipe->ForwardDistance) && Recipe->ForwardDistance >= 0.f;
}

float UAscendElementResourceComponent::GetManufactureManaCost(int32 SkillSlot) const
{
    return HasManufactureRecipe(SkillSlot) ? FMath::Clamp(Profile->FindRecipe(Element, SkillSlot)->ManaCost, 10.f, 1000.f) : 0.f;
}

bool UAscendElementResourceComponent::TryManufactureForSkill(int32 SkillSlot)
{
    if (!HasManufactureRecipe(SkillSlot)) return false;
    auto* Interface = Cast<IAbilitySystemInterface>(GetOwner());
    UAbilitySystemComponent* ASC = Interface ? Interface->GetAbilitySystemComponent() : nullptr;
    auto* Scene = GetWorld()->GetSubsystem<UAscendSceneElementSubsystem>();
    const float Cost = GetManufactureManaCost(SkillSlot);
    if (!ASC || !Scene || ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute()) + KINDA_SMALL_NUMBER < Cost ||
        Scene->GetSourceCount() >= FMath::Clamp(Profile->MaxSceneSources,1,256) ||
        Scene->GetOwnedSourceCount(GetOwner()) >= FMath::Clamp(Profile->MaxOwnedSources,1,32)) return false;
    const auto& Recipe = *Profile->FindRecipe(Element, SkillSlot);
    const FVector Start = GetOwner()->GetActorLocation() + FVector(0,0,35);
    FVector Position = Start + GetOwner()->GetActorForwardVector() * FMath::Clamp(Recipe.ForwardDistance, 0.f, 800.f);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(SceneElementManufacture), false, GetOwner());
    FHitResult Obstacle;
    if (GetWorld()->LineTraceSingleByChannel(Obstacle, Start, Position, ECC_Visibility, Query))
        Position = Obstacle.ImpactPoint + Obstacle.ImpactNormal * 25.f;
    FHitResult Ground;
    if (GetWorld()->LineTraceSingleByChannel(Ground, Position + FVector(0,0,100), Position - FVector(0,0,350), ECC_Visibility, Query))
        Position = Ground.ImpactPoint + FVector(0,0,28);
    AAscendSceneElementSource* Source = Scene->SpawnSource(Element, Position, FMath::Clamp(Recipe.Units,.1f,1000.f),
        FMath::Clamp(Recipe.Radius,20.f,1000.f), FMath::Clamp(Recipe.Lifetime,.1f,120.f), GetOwner());
    if (!Source) return false;
    if(Element==EAscendElement::Wind)
    {
        FActorSpawnParameters Spawn;Spawn.Owner=GetOwner();Spawn.ObjectFlags=RF_Transient|RF_DuplicateTransient;
        auto* Motor=GetWorld()->SpawnActor<AAscendWindMotorActor>(Position,GetOwner()->GetActorRotation(),Spawn);
        if(!Motor) {Source->Destroy();return false;}
        Motor->Motor->Profile=Profile->LocalWindMotorProfile.LoadSynchronous();
        if(!Motor->Motor->Profile) Motor->Motor->Profile=LoadObject<UAscendWindMotorProfile>(nullptr,TEXT("/Game/Combat/Wind/Motors/DA_WindJet.DA_WindJet"));
        Motor->Motor->bOverrideProfilePlayback=true;Motor->Motor->Duration=FMath::Clamp(Recipe.Lifetime,.1f,120.f);Motor->Motor->Playback=EAscendWindPlayback::Once;
        Source->BindWindMotor(Motor->Motor,FMath::Clamp(Recipe.Lifetime,1.f,120.f),true);
        Source->Tick(0.f); // A manufactured gust begins beside its creator immediately.
    }
    ASC->ApplyModToAttribute(UAscendAttributeSet::GetManaAttribute(), EGameplayModOp::Additive, -Cost);
    ++ManufactureCount;
    if (auto* Environment = GetWorld()->GetSubsystem<UAscendEnvironmentSubsystem>())
    {
        if (Element == EAscendElement::Fire)
        {
            Environment->ApplyElement(Position, Source->GetRadius(), Element, .35f);
            // Initial ignition spends real world quantity; remaining units can be gathered.
            Source->TakeQuantity(FMath::Min(.25f, Source->GetQuantity()));
        }
        else if(Element==EAscendElement::Water) Environment->ReactWaterSource(Source,8);
        else if (Element == EAscendElement::Wind) Environment->FeedFire(Position, Source->GetRadius(), .35f);
    }
    return true;
}

float UAscendElementResourceComponent::GetEnvironmentUnitsPerWindow() const
{
    return IsEnabled() && FMath::IsFinite(Profile->EnvironmentUnitsPerWindow) ? FMath::Clamp(Profile->EnvironmentUnitsPerWindow,.01f,100.f) : 0.f;
}

bool UAscendElementResourceComponent::CanApplyElementToEnvironment() const
{
    return !IsEnabled() || Stock + KINDA_SMALL_NUMBER >= GetEnvironmentUnitsPerWindow();
}

bool UAscendElementResourceComponent::TryPayEnvironmentContact()
{
    if (!IsEnabled()) return true;
    const double Now = GetWorld()->GetTimeSeconds();
    if (Now < NextEnvironmentContactAt || !FMath::IsFinite(Profile->EnvironmentContactCost) || !Consume(FMath::Max(.01f,Profile->EnvironmentContactCost))) return false;
    NextEnvironmentContactAt = Now + (FMath::IsFinite(Profile->EnvironmentContactInterval) ? FMath::Clamp(Profile->EnvironmentContactInterval,.05f,10.f) : .2f);
    return true;
}

FText UAscendElementResourceComponent::GetSummaryText() const
{
    if (!IsEnabled()) return FText::GetEmpty();
    return FText::FromString(FString::Printf(TEXT("%s %.1f / %.1f  ·  LT 聚集  ·  已制造 %d 次"), *ResourceName(Element), Stock, GetCapacity(), ManufactureCount));
}
