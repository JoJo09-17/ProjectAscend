#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendFlyingBladeProfile.h"
#include "Combat/AscendMeleeDamageEffect.h"
#include "Combat/AscendCombatOcclusion.h"
#include "Character/Base/AscendCharacterBase.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AscendGameplayTags.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

FVector UAscendMeleeCombatComponent::GetFlyingBladeLocation() const
{
	return WeaponVisual ? GetBladeTransform().GetLocation() : FVector::ZeroVector;
}

void UAscendMeleeCombatComponent::ResetFlyingBlade()
{
	if (bBladeInFlight && WeaponVisual && Profile && !Profile->WeaponAttachments.IsEmpty())
	{ WeaponVisual->SetRelativeTransform(Profile->WeaponAttachments[0].Offset); }
	bBladeInFlight=false; LastFlyingBladeTime=-1.f;
	FlyingBladeNextDamageAt.Reset(); FlyingBladeDamagedTargets.Reset();
	FlyingBladePushes.Reset();
	if (Character.IsValid() && Character->CombatFeedback) { Character->CombatFeedback->StopSustainedContact(); }
}

bool UAscendMeleeCombatComponent::ApplyFlyingBladeHits(const TArray<FHitResult>& Hits, const FVector& TraceOrigin, float SampleTime)
{
	const UAscendFlyingBladeProfile* Flight = CurrentAttack.FlyingBlade;
	if (!GetOwner()->HasAuthority() || !Flight || !Character.IsValid() || !IsAttacking()) { return false; }
	bool Contact=false;
	for (const FHitResult& Hit : Hits)
	{
		AActor* Target = Hit.GetActor();
		if (!AreHostile(GetOwner(),Target)) { continue; }
		FCollisionObjectQueryParams Obstacles;
		Obstacles.AddObjectTypesToQuery(ECC_WorldStatic); Obstacles.AddObjectTypesToQuery(ECC_WorldDynamic);
		FCollisionQueryParams Query(SCENE_QUERY_STAT(AscendFlyingBladeOcclusion),false,GetOwner());
		Query.AddIgnoredActor(Target);
		// Detached slime pieces can be far from their owning character.
		const bool bSlimeBodyProxy = Hit.GetComponent() && Hit.GetComponent()->ComponentHasTag(TEXT("SlimeBodyHitProxy"));
		const FVector Impact = Hit.bStartPenetrating
			? (bSlimeBodyProxy ? FVector(Hit.Location) : Target->GetActorLocation())
			: FVector(Hit.ImpactPoint);
		if (FAscendCombatOcclusion::IsBlocked(GetWorld(),GetOwner()->GetActorLocation(),Impact,Obstacles,Query) ||
			FAscendCombatOcclusion::IsBlocked(GetWorld(),TraceOrigin,Impact,Obstacles,Query)) { continue; }
		if (const float* Next = FlyingBladeNextDamageAt.Find(Target); Next && SampleTime+KINDA_SMALL_NUMBER < *Next)
		{ Contact |= FlyingBladeDamagedTargets.Contains(Target); continue; }
		auto* SourceASC = Character->GetAbilitySystemComponent();
		auto* TargetASC = CastChecked<AAscendCharacterBase>(Target)->GetAbilitySystemComponent();
		if (!SourceASC || !TargetASC) { continue; }
		const float HealthBefore = TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
		auto Context = SourceASC->MakeEffectContext();
		Context.AddInstigator(GetOwner(),GetOwner()); Context.AddHitResult(Hit);
		auto Spec = SourceASC->MakeOutgoingSpec(UAscendMeleeDamageEffect::StaticClass(),1.f,Context);
		if (!Spec.IsValid()) { continue; }
		const float Scale = FMath::Max(0.f,Flight->TickDamageScale);
		Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_Damage,FMath::Max(0.f,CurrentAttack.Damage)*Scale);
		Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_DamageMultiplier,FMath::Max(0.f,CurrentAttack.DamageMultiplier)*Scale);
		// Record before GAS callbacks; multiple bones/sweep subdivisions cannot multiply one tick.
		FlyingBladeNextDamageAt.Add(Target,SampleTime+FMath::Max(.02f,Flight->DamageInterval));
		const FAscendBuildHit BuildHit = MakeBuildHit(Target,Impact,HealthBefore);
		SourceASC->ApplyGameplayEffectSpecToTarget(*Spec.Data,TargetASC);
		PublishBuildHit(BuildHit,TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()));
		if (!IsAttacking() || Character->IsDead() || CurrentAttack.FlyingBlade != Flight) { return false; }
		if (TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()) < HealthBefore)
		{
			++FlyingBladeDamageTickCount;
			FlyingBladeDamagedTargets.Add(Target);
			Contact |= AreHostile(GetOwner(),Target);
			if (AreHostile(GetOwner(),Target) && Flight->KnockbackSpeed>0.f && Flight->KnockbackDuration>0.f)
			{
				auto& Push=FlyingBladePushes.FindOrAdd(Target);
				// Outward from the attacker even on the return arc: catching the blade
				// must not yank enemies back through the player. Never add repeated impulses.
				Push.Direction=(Target->GetActorLocation()-GetOwner()->GetActorLocation()).GetSafeNormal2D();
				if (Push.Direction.IsNearlyZero()) { Push.Direction=GetOwner()->GetActorForwardVector().GetSafeNormal2D(); }
				Push.Remaining=Flight->KnockbackDuration;
			}
		}
		else { FlyingBladeDamagedTargets.Remove(Target); }
	}
	return Contact;
}

void UAscendMeleeCombatComponent::UpdateFlyingBladePush(float DeltaTime)
{
	const auto* Flight=CurrentAttack.FlyingBlade.Get();
	if (!GetOwner()->HasAuthority() || !IsAttacking() || !Flight || DeltaTime<=0.f) { FlyingBladePushes.Reset(); return; }
	for (auto It=FlyingBladePushes.CreateIterator(); It; ++It)
	{
		auto* Target=Cast<AAscendCharacterBase>(It.Key().Get());
		auto* Move=Target ? Target->GetCharacterMovement() : nullptr;
		if (!Target || !AreHostile(GetOwner(),Target) || !Move || Move->MovementMode==MOVE_None || Flight->KnockbackDuration<=0.f)
		{ It.RemoveCurrent(); continue; }
		auto& Push=It.Value();
		const float Step=FMath::Min(DeltaTime,Push.Remaining);
		// Integrate a linear fade exactly, independent of frame rate. Swept external
		// movement survives hit-reaction root motion without launching or teleporting.
		const float Distance=FMath::Max(0.f,Flight->KnockbackSpeed)*Step*(Push.Remaining-.5f*Step)/Flight->KnockbackDuration;
		FHitResult Hit;
		Move->SafeMoveUpdatedComponent(Push.Direction*Distance,Target->GetActorQuat(),true,Hit);
		Push.Remaining-=Step;
		if (Push.Remaining<=KINDA_SMALL_NUMBER || Hit.bBlockingHit) { It.RemoveCurrent(); }
	}
}

void UAscendMeleeCombatComponent::UpdateFlyingBlade()
{
	const UAscendFlyingBladeProfile* Flight = CurrentAttack.FlyingBlade;
	if (!IsAttacking() || !Flight || !Flight->IsValidFlight() || !WeaponVisual || !Character.IsValid() ||
		Profile->WeaponAttachments.IsEmpty())
	{ if (bBladeInFlight || LastFlyingBladeTime>=0.f) { ResetFlyingBlade(); } return; }
	auto* Mesh = Character->GetMesh();
	auto* Anim = Mesh ? Mesh->GetAnimInstance() : nullptr;
	if (!Anim || !CurrentAttack.Montage || LastFlyingBladeTime >= Flight->CatchTime) { return; }
	const float Position = Anim->Montage_GetPosition(CurrentAttack.Montage);
	if (Position < Flight->ReleaseTime) { return; }
	const auto& Attachment = Profile->WeaponAttachments[0];
	const FTransform Hand = Mesh->GetSocketTransform(Attachment.Bone);
	const float End = FMath::Min(Position,Flight->CatchTime);
	if (LastFlyingBladeTime < 0.f)
	{ LastFlyingBladeTime=Flight->ReleaseTime; PreviousFlyingBladeHand=Hand; }
	const float Start = LastFlyingBladeTime;
	if (End < Start) { ResetFlyingBlade(); return; }
	bBladeInFlight=true;
	const int32 Steps = FMath::Clamp(FMath::CeilToInt((End-Start)*Flight->SampleRate),1,1024);
	const FVector Extent(Profile->BladeLength*.5f, Flight->HitHalfWidth, Flight->HitHalfWidth);
	const FQuat BladeRotation = Profile->BladeRotation.Quaternion();
	auto BoxAt = [&](float T,float Alpha)
	{
		FTransform InterpolatedHand; InterpolatedHand.Blend(PreviousFlyingBladeHand,Hand,Alpha);
		const FTransform Weapon = Attachment.Offset * Flight->Sample(T) * InterpolatedHand;
		return FTransform(Weapon.GetRotation()*BladeRotation,
			Weapon.TransformPosition(Profile->BladeBaseOffset+BladeRotation.RotateVector(FVector(Extent.X,0,0))),FVector::OneVector);
	};
	FTransform From = BoxAt(Start,0.f);
	bool Contact=false;
	for (int32 Step=1; Step<=Steps; ++Step)
	{
		const float Alpha = float(Step)/Steps;
		const float T = FMath::Lerp(Start,End,Alpha);
		const FTransform To = BoxAt(T,Alpha);
		if (GetOwner()->HasAuthority() && End>Start)
		{
			TArray<FHitResult> Hits;
			SweepBlade(GetWorld(),From,To,Extent,GetOwner(),Hits);
			// Only the latest substep owns sustained feedback: leaving contact stops it.
			Contact = ApplyFlyingBladeHits(Hits,From.GetLocation(),T);
			if (!IsAttacking() || CurrentAttack.FlyingBlade != Flight) { ResetFlyingBlade(); return; }
		}
		From=To;
	}
	WeaponVisual->SetRelativeTransform(Attachment.Offset * Flight->Sample(End));
	LastFlyingBladeTime=End; PreviousFlyingBladeHand=Hand;
	if (Character->CombatFeedback) { Character->CombatFeedback->SetSustainedContact(Contact,Flight->ContactFeedback); }
	if (Position >= Flight->CatchTime)
	{
		ResetFlyingBlade();
		LastFlyingBladeTime=Flight->CatchTime; // Do not replay a completed flight during recovery.
	}
}
