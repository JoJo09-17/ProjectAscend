#include "Energy/AscendEnergyComponent.h"
#include "Roguelike/Elements/AscendElementResourceComponent.h"

#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "DrawDebugHelpers.h"
#include "Energy/AscendEnergyOrb.h"
#include "Energy/AscendEnergyProfile.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarEnergyDebug(
	TEXT("ascend.Energy.Debug"), 0,
	TEXT("Draw the elemental energy absorb radius and the orbs it currently reaches."));

static FAutoConsoleCommandWithWorldAndArgs GSpawnEnergyOrbCommand(
	TEXT("ascend.Energy.SpawnOrb"),
	TEXT("Drop energy orbs for inspection instead of waiting for a kill. Usage: ascend.Energy.SpawnOrb [count] [distance]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(
		[](const TArray<FString>& Args, UWorld* World)
		{
			// Debug affordance: waiting for a kill to look at one pickup is a slow loop, and an
			// absorbed orb is gone before it can be inspected.
			if (!World) { return; }
			const int32 Count = Args.Num() > 0 ? FMath::Clamp(FCString::Atoi(*Args[0]), 1, 20) : 1;
			const float Distance = Args.Num() > 1 ? FCString::Atof(*Args[1]) : 200.f;
			for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
			{
				APawn* Pawn = It->Get() ? It->Get()->GetPawn() : nullptr;
				UAscendEnergyComponent* Energy = Pawn ? Pawn->FindComponentByClass<UAscendEnergyComponent>() : nullptr;
				if (!Energy) { continue; }
				Energy->DebugSpawnOrbAhead(Distance, Count);
				break;
			}
		}));

namespace
{
	/** Project default used when a blueprint did not wire a profile of its own. */
	const TCHAR* DefaultEnergyProfilePath = TEXT("/Game/Combat/Energy/DA_EnergyDrop.DA_EnergyDrop");
}

UAscendEnergyComponent::UAscendEnergyComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

const UAscendEnergyProfile* UAscendEnergyComponent::ResolveProfile() const
{
	if (EnergyProfile) { return EnergyProfile.Get(); }
	if (!FallbackProfile)
	{
		FallbackProfile = LoadObject<UAscendEnergyProfile>(nullptr, DefaultEnergyProfilePath);
	}
	return FallbackProfile.Get();
}

float UAscendEnergyComponent::GetAbsorbRadius() const
{
	const UAscendEnergyProfile* Resolved = bCanAbsorbEnergy ? ResolveProfile() : nullptr;
	return Resolved ? FMath::Max(Resolved->AbsorbRadius, 0.f) : 0.f;
}

FVector UAscendEnergyComponent::GetAbsorbAnchor() const
{
	const AActor* Owner = GetOwner();
	if (!Owner) { return FVector::ZeroVector; }
	const UAscendEnergyProfile* Resolved = ResolveProfile();
	return Owner->GetActorLocation() + (Resolved ? Resolved->AbsorbAnchorOffset : FVector(0.f, 0.f, 40.f));
}

void UAscendEnergyComponent::SetAbsorbing(bool bNewAbsorbing)
{
	bAbsorbing = bNewAbsorbing && bCanAbsorbEnergy;
    if (GetOwner())
        if (auto* Resources = GetOwner()->FindComponentByClass<UAscendElementResourceComponent>()) { Resources->SetGathering(bAbsorbing); }
}

void UAscendEnergyComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (bAbsorbing && DeltaTime > 0.f) { PullOrbs(DeltaTime); }
	DrawEnergyDebug();
}

int32 UAscendEnergyComponent::DropEnergy()
{
	const UAscendEnergyProfile* Resolved = ResolveProfile();
	return bDropsEnergyOnDeath && Resolved ? SpawnEnergyPickup(Resolved->OrbsPerKill) : 0;
}

bool UAscendEnergyComponent::DropSingleEnergyOrb()
{
	return SpawnEnergyPickup(1) == 1;
}

int32 UAscendEnergyComponent::SpawnEnergyPickup(int32 OrbCount)
{
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	const UAscendEnergyProfile* Resolved = ResolveProfile();
	if (!Resolved || !World || !Owner || !Owner->HasAuthority()) { return 0; }

	const TSubclassOf<AAscendEnergyOrb> OrbClass = Resolved->OrbClass
		? Resolved->OrbClass
		: TSubclassOf<AAscendEnergyOrb>(AAscendEnergyOrb::StaticClass());
	if (OrbCount <= 0) { return 0; }
	const float OrbRadius = FMath::Max(Resolved->OrbRadius, 1.f);
	// Niagara owns the individual particles; one pickup carries the whole kill's energy.
	FVector Location = Owner->GetActorLocation();
	FHitResult Ground;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(AscendEnergyDrop), false, Owner);
	const FVector TraceStart = Location + FVector(0.f, 0.f, 120.f);
	if (World->LineTraceSingleByChannel(Ground, TraceStart, TraceStart - FVector(0.f, 0.f, 600.f), ECC_Visibility, Params))
	{
		Location.Z = Ground.ImpactPoint.Z + OrbRadius;
	}
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AAscendEnergyOrb* Orb = World->SpawnActor<AAscendEnergyOrb>(OrbClass, Location, FRotator::ZeroRotator, SpawnParams);
	if (!Orb) { return 0; }
	Orb->InitializeOrb(OrbCount * Resolved->EnergyPerOrb, Resolved, OrbCount);
	UE_LOG(LogTemp, Display, TEXT("[AscendEnergy] %s dropped one actor with %d orb particles worth %.1f energy."),
		*Owner->GetName(), OrbCount, Orb->GetEnergy());
	OnEnergyDropped.Broadcast(OrbCount, Orb->GetEnergy());
	return OrbCount;
}

void UAscendEnergyComponent::DebugSpawnOrbAhead(float Distance, int32 Count)
{
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	const UAscendEnergyProfile* Resolved = ResolveProfile();
	if (!Owner || !World || !Resolved) { return; }

	const TSubclassOf<AAscendEnergyOrb> OrbClass = Resolved->OrbClass
		? Resolved->OrbClass
		: TSubclassOf<AAscendEnergyOrb>(AAscendEnergyOrb::StaticClass());
	const FVector Forward = Owner->GetActorForwardVector();
	const FVector Right = Owner->GetActorRightVector();
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	int32 Spawned = 0;
	for (int32 Index = 0; Index < FMath::Max(Count, 1); ++Index)
	{
		// Side by side rather than on top of each other, so several orbs can be compared at once.
		const FVector Offset = Right * (110.f * (Index - (Count - 1) * 0.5f));
		const FVector Location = Owner->GetActorLocation() + Forward * Distance + Offset + FVector(0.f, 0.f, 40.f);
		if (AAscendEnergyOrb* Orb = World->SpawnActor<AAscendEnergyOrb>(OrbClass, Location, FRotator::ZeroRotator, SpawnParams))
		{
			Orb->InitializeOrb(Resolved->EnergyPerOrb, Resolved);
			++Spawned;
		}
	}
	UE_LOG(LogTemp, Display, TEXT("[AscendEnergy] debug spawn: %d orb(s) %.0f cm ahead of %s"),
		Spawned, Distance, *Owner->GetName());
}

bool UAscendEnergyComponent::GrantEnergy(float Amount)
{
	if (Amount <= 0.f) { return false; }
	AActor* Owner = GetOwner();
	if (!Owner) { return false; }
	// The ability system is not always a component on the owner: a player character keeps it on its
	// PlayerState, so ask the interface first and only then fall back to a component lookup.
	UAbilitySystemComponent* ASC = nullptr;
	if (const IAbilitySystemInterface* AbilityOwner = Cast<IAbilitySystemInterface>(Owner))
	{
		ASC = AbilityOwner->GetAbilitySystemComponent();
	}
	if (!ASC) { ASC = Owner->FindComponentByClass<UAbilitySystemComponent>(); }
	if (!ASC) { return false; }
	// The attribute set already clamps Mana into [0, MaxMana], so a full bar simply stops growing.
	ASC->ApplyModToAttribute(UAscendAttributeSet::GetManaAttribute(), EGameplayModOp::Additive, Amount);
	++AbsorbedOrbCount;
	const float ManaAfter = ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute());
	OnEnergyAbsorbed.Broadcast(Amount, ManaAfter);
	UE_LOG(LogTemp, Display, TEXT("[AscendEnergy] %s absorbed %.1f energy; mana=%.1f"), *GetNameSafe(Owner), Amount, ManaAfter);
	return true;
}

void UAscendEnergyComponent::PullOrbs(float DeltaTime)
{
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	const UAscendEnergyProfile* Resolved = ResolveProfile();
	if (!Owner || !World || !Resolved || !Owner->HasAuthority()) { return; }

	const FVector Anchor = GetAbsorbAnchor();
	const float Radius = FMath::Max(Resolved->AbsorbRadius, 0.f);
	const float Step = FMath::Max(Resolved->AbsorbPullSpeed, 1.f) * DeltaTime;
	const float ArriveDistance = FMath::Max(Resolved->AbsorbArriveDistance, 1.f);
	for (TActorIterator<AAscendEnergyOrb> It(World); It; ++It)
	{
		AAscendEnergyOrb* Orb = *It;
		if (!IsValid(Orb) || Orb->IsActorBeingDestroyed() || Orb->IsConsumed()) { continue; }
		// Range is measured from the anchor, so only orbs the player is standing near come along.
		if (FVector::DistSquared(Orb->GetActorLocation(), Anchor) > FMath::Square(Radius)) { continue; }
		if (Orb->PullToward(Anchor, Step) > ArriveDistance) { continue; }
		// Only consume the orb when the energy actually landed; a missing ability system keeps the
		// orb alive instead of silently eating it.
		if (GrantEnergy(Orb->GetEnergy())) { Orb->FinishAbsorb(); }
	}
}

void UAscendEnergyComponent::DrawEnergyDebug() const
{
	if (CVarEnergyDebug.GetValueOnGameThread() == 0) { return; }
	const AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	const APawn* Pawn = Cast<APawn>(Owner);
	if (!Owner || !World || !Pawn || !bCanAbsorbEnergy || !Pawn->IsLocallyControlled()) { return; }
	const float Radius = GetAbsorbRadius();
	if (Radius <= 0.f) { return; }
	const FVector Anchor = GetAbsorbAnchor();
	DrawDebugCircle(World, Anchor, Radius, 64, FColor(80, 160, 255), false, 0.f, 0, 2.f,
		FVector(1.f, 0.f, 0.f), FVector(0.f, 1.f, 0.f), false);
	for (TActorIterator<AAscendEnergyOrb> It(World); It; ++It)
	{
		const AAscendEnergyOrb* Orb = *It;
		if (!IsValid(Orb)) { continue; }
		const bool bInRange = FVector::DistSquared(Orb->GetActorLocation(), Anchor) <= FMath::Square(Radius);
		const FColor Color = bInRange ? FColor::White : FColor(90, 90, 90);
		DrawDebugSphere(World, Orb->GetActorLocation(), 18.f, 8, Color, false, 0.f, 0, 1.5f);
		if (bInRange) { DrawDebugLine(World, Anchor, Orb->GetActorLocation(), FColor::White, false, 0.f, 0, 1.f); }
	}
}
