#include "Combat/Dragon/AscendElementalDragon.h"
#include "Combat/Dragon/AscendDragonHazard.h"
#include "Combat/AscendCrowdControlComponent.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"

void AAscendElementalDragon::ReleaseRoar()
{
	if (!HasAuthority() || IsDead() || !Settings().Roar.bEnabled) { return; }
	const auto& Roar = Settings().Roar;
	NextRoarTime = GetWorld()->GetTimeSeconds() + FMath::Max(1.f, Roar.Cooldown);
	for (FConstPlayerControllerIterator It=GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		auto* Hero=Cast<AAscendCharacterBase>(It->Get() ? It->Get()->GetPawn() : nullptr);
		if (!Hero || Hero->IsDead() || !Hero->CrowdControl) { continue; }
		FVector Velocity = FVector::ZeroVector;
		if (FVector::Dist(GetActorLocation(),Hero->GetActorLocation()) <= Roar.KnockbackRadius && CanSee(Hero))
		{
			FVector Direction = (Hero->GetActorLocation()-GetActorLocation()).GetSafeNormal2D();
			if (Direction.IsNearlyZero()) { Direction = GetActorForwardVector(); }
			Velocity = Direction * Roar.Knockback + FVector(0,0,Roar.Knockup);
		}
		Hero->CrowdControl->ApplyStagger(Roar.StaggerSeconds, Velocity, Roar.PlayerReaction);
		Hero->CrowdControl->MulticastFeedback(Roar.Feedback,Hero->GetActorLocation()-GetActorLocation());
	}
}

void AAscendElementalDragon::StartTakeOffSkill()
{
	if (!HasAuthority() || IsDead() || !Settings().TakeOffSkill) { return; }
	CancelTakeOffSkill();
	CastingSkill = Settings().TakeOffSkill; SkillWave=0; NextSkillWave=GetWorld()->GetTimeSeconds();
	UpdateTakeOffSkill();
}

void AAscendElementalDragon::CancelTakeOffSkill()
{
	CastingSkill=nullptr;
	if (!HasAuthority() || !GetWorld()) { return; }
	for (TActorIterator<AAscendDragonHazard> It(GetWorld()); It; ++It) { if (It->GetOwner()==this) { It->Destroy(); } }
}

bool AAscendElementalDragon::SpawnSkillHazard(UAscendDragonSkillProfile* Skill, const FVector& Center, const FVector& Direction)
{
	if (!Skill || IsDead()) { return false; }
	const auto Pattern=Skill->Pattern;
	if (Pattern==EAscendDragonSkillPattern::MeteorRain && AAscendDragonHazard::CountMeteors(GetWorld())>=FMath::Clamp(Skill->MaxActiveMeteors,1,8)) { return false; }
	FVector Ground=Center;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DragonSkillSpawn),false,this);
	for (TActorIterator<APawn> It(GetWorld()); It; ++It) { Params.AddIgnoredActor(*It); }
	FHitResult Floor;
	if (Pattern!=EAscendDragonSkillPattern::WindFan)
	{
		// Search from just above the target's floor, never the top of a roof overhead.
		if (!GetWorld()->LineTraceSingleByChannel(Floor,Center+FVector(0,0,120),Center-FVector(0,0,1000),ECC_Visibility,Params) || Floor.ImpactNormal.Z<.7f) { return false; }
		Ground=Floor.ImpactPoint;
	}
	FVector Origin=Ground;
	if (Pattern==EAscendDragonSkillPattern::MeteorRain)
	{
		Origin.Z+=FMath::Clamp(Skill->SpawnHeight,100.f,4000.f);
		FHitResult Ceiling;
		if (GetWorld()->SweepSingleByChannel(Ceiling,Ground+FVector(0,0,Skill->Radius+5),Origin,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(FMath::Max(1.f,Skill->Radius)),Params)) { return false; }
	}
	const FTransform Transform(FRotator::ZeroRotator,Origin);
	UClass* Class=Skill->HazardClass ? Skill->HazardClass.Get() : AAscendDragonHazard::StaticClass();
	auto* Hazard=GetWorld()->SpawnActorDeferred<AAscendDragonHazard>(Class,Transform,this,this,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Hazard) { return false; }
	Hazard->Initialize(Skill,Ground,Direction); Hazard->FinishSpawning(Transform); return true;
}

void AAscendElementalDragon::UpdateTakeOffSkill()
{
	if (!CastingSkill || !HasAuthority() || IsDead() || GetWorld()->GetTimeSeconds()<NextSkillWave) { return; }
	TArray<AAscendCharacterBase*> Players;
	for (FConstPlayerControllerIterator It=GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		auto* Hero=Cast<AAscendCharacterBase>(It->Get() ? It->Get()->GetPawn() : nullptr);
		if (Hero && !Hero->IsDead() && FVector::Dist2D(Hero->GetActorLocation(),HomeLocation)<=Settings().LeashRadius) { Players.Add(Hero); }
	}
	if (Players.IsEmpty()) { CancelTakeOffSkill(); return; }
	auto* Skill=CastingSkill.Get();
	const FVector Target=Players[SkillTargetCursor++ % Players.Num()]->GetActorLocation();
	FVector Direction=(Target-TakeOffOrigin).GetSafeNormal2D(); if (Direction.IsNearlyZero()) { Direction=GetActorForwardVector(); }
	switch (Skill->Pattern)
	{
	case EAscendDragonSkillPattern::WindFan:
		for (int32 I=0,N=FMath::Clamp(Skill->FanCount,1,12);I<N;++I)
		{
			const float Angle=N>1 ? FMath::Lerp(-Skill->FanAngle*.5f,Skill->FanAngle*.5f,float(I)/(N-1)) : 0.f;
			SpawnSkillHazard(Skill,TakeOffOrigin+Direction*180.f,(Target-(TakeOffOrigin+Direction*180.f)).GetSafeNormal().RotateAngleAxis(Angle,FVector::UpVector));
		}
		break;
	case EAscendDragonSkillPattern::TidalWave: SpawnSkillHazard(Skill,TakeOffOrigin,Direction); break;
	case EAscendDragonSkillPattern::EarthLine: SpawnSkillHazard(Skill,TakeOffOrigin+Direction*FMath::Max(50.f,Skill->LineSpacing)*(SkillWave+1),Direction); break;
	default:
		{
			const float Minimum=FMath::Max(0.f,Skill->ScatterMin), Maximum=FMath::Max(Minimum,Skill->ScatterMax);
			const float Radius=FMath::Sqrt(FMath::FRandRange(Minimum*Minimum,Maximum*Maximum));
			const FVector Point=Target+FVector(Radius,0,0).RotateAngleAxis(FMath::FRand()*360.f,FVector::UpVector);
			SpawnSkillHazard(Skill,Point,Direction);
		}
	}
	// One wave per tick; a hitch never releases a backlog of unavoidable hits.
	NextSkillWave=GetWorld()->GetTimeSeconds()+FMath::Max(.1f,Skill->Interval);
	if (++SkillWave>=FMath::Clamp(Skill->Waves,1,32)) { CastingSkill=nullptr; }
}
