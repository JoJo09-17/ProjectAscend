#include "Combat/Dragon/AscendDragonHazard.h"
#include "Combat/Dragon/AscendElementalDragon.h"
#include "Combat/AscendCrowdControlComponent.h"
#include "Combat/AscendRangedDamageEffect.h"
#include "Character/Base/AscendCharacterBase.h"
#include "AbilitySystemComponent.h"
#include "AscendGameplayTags.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

AAscendDragonHazard::AAscendDragonHazard()
{
	bReplicates = true; SetReplicateMovement(true); SetNetUpdateFrequency(30.f);
	PrimaryActorTick.bCanEverTick = true;
	Ball = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ball")); RootComponent = Ball;
	Warning = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Warning")); Warning->SetupAttachment(Ball);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder"));
	Ball->SetStaticMesh(Sphere.Object); Warning->SetStaticMesh(Cylinder.Object);
	for (auto* Mesh : {Ball.Get(), Warning.Get()})
	{
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); Mesh->SetCanEverAffectNavigation(false); Mesh->SetCastShadow(false);
	}
	Warning->SetAbsolute(true, true, true);
}

int32 AAscendDragonHazard::CountMeteors(UWorld* World)
{
	int32 Count = 0;
	for (TActorIterator<AAscendDragonHazard> It(World); It; ++It)
	{
		if (!It->IsActorBeingDestroyed() && It->Skill && It->Skill->Pattern == EAscendDragonSkillPattern::MeteorRain) { ++Count; }
	}
	return Count;
}

void AAscendDragonHazard::Initialize(UAscendDragonSkillProfile* Profile, const FVector& Point, const FVector& Direction)
{
	Skill = Profile; TargetPoint = Point; TravelDirection = Direction.GetSafeNormal();
}

void AAscendDragonHazard::BeginPlay()
{
	Super::BeginPlay(); ApplyVisuals();
	if (HasAuthority()) { SetLifeSpan(12.f); }
}

void AAscendDragonHazard::ApplyVisuals()
{
	if (!Skill) { return; }
	Ball->SetWorldScale3D(FVector(FMath::Max(1.f, Skill->Radius) / 50.f));
	Warning->SetWorldLocation(TargetPoint + FVector(0,0,3));
	Warning->SetWorldScale3D(FVector(Skill->ImpactRadius/50.f, Skill->ImpactRadius/50.f, .035f));
	if (Skill->Material) { Ball->SetMaterial(0, Skill->Material); Warning->SetMaterial(0, Skill->Material); }
	Ball->SetVisibility(bActivated);
	Warning->SetVisibility(Skill->Pattern != EAscendDragonSkillPattern::WindFan);
	if (Skill->Pattern == EAscendDragonSkillPattern::TidalWave && bActivated)
	{ Ball->SetWorldScale3D(FVector(CurrentWaveRadius/50.f,CurrentWaveRadius/50.f,.12f)); Warning->SetVisibility(false); }
}

void AAscendDragonHazard::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!HasAuthority() || !Skill || bImpacted) { return; }
	const auto* Caster = Cast<AAscendElementalDragon>(GetOwner());
	if (!IsValid(Caster) || Caster->IsDead()) { Destroy(); return; }
	Age += Dt;
	if (Age < FMath::Max(.1f, Skill->WarningSeconds)) { return; }
	if (!bActivated) { bActivated = true; ApplyVisuals(); ForceNetUpdate(); }
	const float ActiveAge = Age - FMath::Max(.1f, Skill->WarningSeconds);
	if (Skill->Pattern == EAscendDragonSkillPattern::TidalWave)
	{
		const float Radius = FMath::Min(Skill->WaveRadius, ActiveAge * FMath::Max(100.f, Skill->Speed));
		Impact(TargetPoint, FMath::Max(0.f, PreviousWaveRadius-50.f), Radius+50.f);
		PreviousWaveRadius = Radius;
		CurrentWaveRadius = Radius; ApplyVisuals();
		if (Radius >= Skill->WaveRadius) { Destroy(); }
		return;
	}
	if (Skill->Pattern == EAscendDragonSkillPattern::ThunderField || Skill->Pattern == EAscendDragonSkillPattern::EarthLine)
	{
		bImpacted = true; Impact(TargetPoint); SetActorLocation(TargetPoint + FVector(0,0,Skill->Radius)); SetLifeSpan(.35f); return;
	}
	const FVector Start = GetActorLocation();
	const FVector End = Start + (Skill->Pattern == EAscendDragonSkillPattern::MeteorRain ? FVector::DownVector : TravelDirection) * FMath::Max(100.f,Skill->Speed) * FMath::Min(Dt,ActiveAge);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DragonHazard), false, this); Params.AddIgnoredActor(GetOwner());
	// Enemies never stop allied hazards. Players are handled by the radial damage query.
	for (TActorIterator<APawn> It(GetWorld()); It; ++It) { Params.AddIgnoredActor(*It); }
	FHitResult Hit;
	const bool bWall = GetWorld()->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(FMath::Max(1.f,Skill->Radius)), Params);
	SetActorLocation(bWall ? Hit.Location : End);
	if (Skill->Pattern == EAscendDragonSkillPattern::WindFan)
	{
		// Swept distance-to-segment avoids tunnelling through players during a slow server frame.
		for (FConstPlayerControllerIterator It=GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			auto* Hero=Cast<AAscendCharacterBase>(It->Get() ? It->Get()->GetPawn() : nullptr);
			if (Hero && !Hero->IsDead() && FMath::PointDistToSegment(Hero->GetActorLocation(),Start,GetActorLocation()) <= Skill->Radius + Hero->GetCapsuleComponent()->GetScaledCapsuleRadius())
			{ bImpacted=true; Impact(Hero->GetActorLocation()); Destroy(); return; }
		}
	}
	if (bWall || (Skill->Pattern == EAscendDragonSkillPattern::MeteorRain && End.Z <= TargetPoint.Z + Skill->Radius))
	{
		bImpacted = true; Impact(bWall ? Hit.ImpactPoint : TargetPoint); Destroy();
	}
}

void AAscendDragonHazard::Impact(const FVector& Point, float InnerRadius, float OuterRadius)
{
	if (!Skill) { return; }
	const float Radius = OuterRadius < 0.f ? Skill->ImpactRadius : OuterRadius;
	auto* Caster = Cast<AAscendElementalDragon>(GetOwner());
	auto* Source = Caster ? Caster->GetAbilitySystemComponent() : nullptr;
	if (!Source) { return; }
	for (FConstPlayerControllerIterator It=GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		auto* Hero=Cast<AAscendCharacterBase>(It->Get() ? It->Get()->GetPawn() : nullptr);
		if (!Hero || Hero->IsDead() || Victims.Contains(Hero)) { continue; }
		const float Distance = FVector::Dist2D(Point,Hero->GetActorLocation());
		const float BodyRadius = Hero->GetCapsuleComponent()->GetScaledCapsuleRadius();
		if (Distance > Radius+BodyRadius || Distance+BodyRadius < InnerRadius || FMath::Abs(Point.Z-Hero->GetActorLocation().Z) > Radius+Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()) { continue; }
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DragonImpact),false,this); Params.AddIgnoredActor(Caster); Params.AddIgnoredActor(Hero);
		FHitResult Wall;
		if (GetWorld()->LineTraceSingleByChannel(Wall,Point+FVector(0,0,15),Hero->GetActorLocation(),ECC_Visibility,Params)) { continue; }
		Victims.Add(Hero);
		auto* Target = Hero->GetAbilitySystemComponent(); if (!Target) { continue; }
		auto Context = Source->MakeEffectContext(); Context.AddInstigator(Caster,this);
		auto Spec = Source->MakeOutgoingSpec(UAscendRangedDamageEffect::StaticClass(),1.f,Context);
		if (Spec.IsValid() && Skill->Damage > 0.f)
		{
			Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_Damage,Skill->Damage);
			Source->ApplyGameplayEffectSpecToTarget(*Spec.Data,Target);
		}
		FVector Direction=(Hero->GetActorLocation()-Point).GetSafeNormal2D(); if (Direction.IsNearlyZero()) { Direction=Hero->GetActorForwardVector(); }
		if (!Hero->IsDead() && Hero->CrowdControl) { Hero->CrowdControl->ApplyStagger(Skill->StaggerSeconds,Direction*Skill->Knockback+FVector(0,0,Skill->Knockup)); }
		MulticastImpactFeedback(Hero,Direction);
	}
}

void AAscendDragonHazard::MulticastImpactFeedback_Implementation(AAscendCharacterBase* Victim, FVector Direction)
{
	if (Skill && Victim && Victim->CombatFeedback) { Victim->CombatFeedback->PlayImpulse(Skill->ImpactFeedback,Direction,1.f,TEXT("DragonImpact")); }
}

void AAscendDragonHazard::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps); DOREPLIFETIME(AAscendDragonHazard,Skill); DOREPLIFETIME(AAscendDragonHazard,TargetPoint); DOREPLIFETIME(AAscendDragonHazard,bActivated); DOREPLIFETIME(AAscendDragonHazard,CurrentWaveRadius);
}
