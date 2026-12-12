#include "Combat/Emissary/AscendElementalEmissary.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendMeleeDamageEffect.h"
#include "Combat/AscendRangedProjectile.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/AscendAbilitySystemComponent.h"
#include "AscendGameplayTags.h"
#include "AIController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "UI/AscendAbilitySystemWidget.h"
#include "NavigationSystem.h"
#include "Net/UnrealNetwork.h"
#include "EngineUtils.h"
#include "Components/PrimitiveComponent.h"

AAscendElementalEmissary::AAscendElementalEmissary()
{
	PrimaryActorTick.bCanEverTick=true; AIControllerClass=AAIController::StaticClass();
	GetCapsuleComponent()->InitCapsuleSize(60,100);
	GetMesh()->SetRelativeLocation(FVector(0,0,-95)); GetMesh()->SetRelativeRotation(FRotator(0,-90,0));
	GetMesh()->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	GetCharacterMovement()->MaxAcceleration=700; GetCharacterMovement()->BrakingDecelerationWalking=1100;
	GetCharacterMovement()->bUseRVOAvoidance=true;
	WorldHealthBar=CreateDefaultSubobject<UWidgetComponent>(TEXT("WorldHealthBar")); WorldHealthBar->SetupAttachment(RootComponent);
	WorldHealthBar->SetWidgetSpace(EWidgetSpace::Screen); WorldHealthBar->SetDrawSize(FVector2D(180,180)); WorldHealthBar->SetRelativeLocation(FVector(0,0,130));
}

const UAscendEmissaryProfile& AAscendElementalEmissary::Settings() const { return EmissaryProfile ? *EmissaryProfile : *GetDefault<UAscendEmissaryProfile>(); }
void AAscendElementalEmissary::SpawnDefaultController() { AIControllerClass=AAIController::StaticClass(); ACharacter::SpawnDefaultController(); }
void AAscendElementalEmissary::InitializeGAS()
{
	if (EmissaryProfile) { MeleeCombat->Profile=EmissaryProfile; if (Elements) { Elements->InitialElement=Settings().Element; } }
	Super::InitializeGAS();
}
void AAscendElementalEmissary::BeginPlay()
{
	Super::BeginPlay(); Home=GetActorLocation(); LastSeen=Home; NextIdle=GetWorld()->GetTimeSeconds()+3.;
	ReadyTimes.Init(0.,Settings().Attacks.Num()); WorldHealthBar->InitWidget();
	if (auto* UI=Cast<UAscendAbilitySystemWidget>(WorldHealthBar->GetUserWidgetObject())) { UI->InitializeAbilitySystemWidget(GetAbilitySystemComponent()); }
}
void AAscendElementalEmissary::EndPlay(const EEndPlayReason::Type Reason)
{
	++Serial; bDamageOpen=false; Released.Reset(); ExpectedReleases.Reset(); Super::EndPlay(Reason);
}
void AAscendElementalEmissary::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps); DOREPLIFETIME(AAscendElementalEmissary,State); DOREPLIFETIME(AAscendElementalEmissary,Target);
}
bool AAscendElementalEmissary::IsTargetAlive() const
{
	const auto* Hero=Cast<AAscendCharacterBase>(Target);
	return IsValid(Target) && Target->IsPlayerControlled() && (!Hero || !Hero->IsDead());
}
bool AAscendElementalEmissary::CanSee(const AActor* Actor) const
{
	if (!IsValid(Actor)) { return false; }
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EmissarySight),false,this); Params.AddIgnoredActor(Actor);
	FHitResult Hit; return !GetWorld()->LineTraceSingleByChannel(Hit,GetActorLocation(),Actor->GetActorLocation(),ECC_Visibility,Params);
}
void AAscendElementalEmissary::FindTarget()
{
	float Best=Settings().SightRange; APawn* Chosen=nullptr;
	for (auto It=GetWorld()->GetPlayerControllerIterator();It;++It)
	{
		APawn* Candidate=It->IsValid() ? It->Get()->GetPawn() : nullptr;
		const auto* Hero=Cast<AAscendCharacterBase>(Candidate);
		if (!Candidate || (Hero && Hero->IsDead())) { continue; }
		const FVector Offset=Candidate->GetActorLocation()-GetActorLocation(); const float Distance=Offset.Size();
		if (Distance>Best || FVector::Dist2D(Candidate->GetActorLocation(),Home)>Settings().LeashRadius) { continue; }
		if (Distance>Settings().CloseAwareness && FVector::DotProduct(Offset.GetSafeNormal2D(),GetActorForwardVector())<FMath::Cos(FMath::DegreesToRadians(Settings().SightHalfAngle))) { continue; }
		if (CanSee(Candidate)) { Best=Distance; Chosen=Candidate; }
	}
	if (!Chosen) { return; }
	Target=Chosen; LastSeen=Chosen->GetActorLocation(); LastSeenTime=GetWorld()->GetTimeSeconds(); StopMoving();
	MulticastCancel(); State=EAscendEmissaryState::Alert;
	if (Settings().AlertMontage) { MulticastAction(Settings().AlertMontage,1.f,INDEX_NONE,State); }
}
void AAscendElementalEmissary::StopMoving()
{
	if (auto* AI=Cast<AAIController>(GetController())) { AI->StopMovement(); }
	GetCharacterMovement()->StopMovementImmediately();
}
void AAscendElementalEmissary::Face(const FVector& Point,float Dt,float Rate)
{
	if (FVector::DistSquared2D(Point,GetActorLocation())<1.f) { return; }
	const float Yaw=FMath::FixedTurn(GetActorRotation().Yaw,(Point-GetActorLocation()).Rotation().Yaw,FMath::Max(0.f,Rate)*Dt);
	SetActorRotation(FRotator(0,Yaw,0));
}
void AAscendElementalEmissary::MoveTo(const FVector& Point,float Speed,float Acceptance)
{
	GetCharacterMovement()->MaxWalkSpeed=FMath::Max(1.f,Speed);
	if (GetWorld()->GetTimeSeconds()<NextMove) { return; }
	NextMove=GetWorld()->GetTimeSeconds()+FMath::Max(.05f,Settings().RepathInterval);
	if (auto* AI=Cast<AAIController>(GetController())) { AI->MoveToLocation(Point,Acceptance,true,true,true,false,nullptr,true); }
}
int32 AAscendElementalEmissary::SelectAttack(float Distance,float Angle,double Now) const
{
	TArray<TPair<int32,float>> Choices; float Total=0.f;
	for (int32 I=0;I<Settings().Attacks.Num();++I)
	{
		const auto& A=Settings().Attacks[I];
		if (!A.Montage || Distance<A.MinRange || Distance>A.MaxRange || FMath::Abs(Angle)>55.f || (ReadyTimes.IsValidIndex(I) && ReadyTimes[I]>Now)) { continue; }
		const float Weight=FMath::Max(0.f,A.Weight)*(I==LastAttack ? .4f : 1.f); if (Weight<=0.f) { continue; }
		Total+=Weight; Choices.Emplace(I,Weight);
	}
	float Roll=FMath::FRand()*Total;
	for (const auto& Choice:Choices) { Roll-=Choice.Value; if (Roll<0.f) { return Choice.Key; } }
	return INDEX_NONE;
}
bool AAscendElementalEmissary::BeginAttack(int32 Index)
{
	if (!HasAuthority() || IsDead() || IsHitReacting() || IsStaggered() || Action || !IsTargetAlive() || !Settings().Attacks.IsValidIndex(Index) || MeleeCombat->IsAttackMovementLocked() || !CanSee(Target)) { return false; }
	const auto& Attack=Settings().Attacks[Index]; StopMoving(); Aim=Target->GetActorLocation();
	MulticastAction(Attack.Montage,FMath::Max(.1f,Attack.PlayRate)*GetCombatAttackSpeed(),Index,Attack.bSpell ? EAscendEmissaryState::SpellWindup : EAscendEmissaryState::MeleeAttack);
	if (ActiveAttack!=Index) { return false; }
	if (ReadyTimes.Num()!=Settings().Attacks.Num()) { ReadyTimes.Init(0.,Settings().Attacks.Num()); }
	ReadyTimes[Index]=GetWorld()->GetTimeSeconds()+FMath::Max(.1f,Attack.Cooldown); LastAttack=Index; return true;
}
void AAscendElementalEmissary::MulticastAction_Implementation(UAnimMontage* Montage,float Rate,int32 Index,EAscendEmissaryState NewState)
{
	if (!Montage || (IsDead() && NewState!=EAscendEmissaryState::Dead)) { return; }
	MulticastCancel_Implementation();
	auto* Anim=GetMesh()->GetAnimInstance();
	if (!Anim || !GetMesh()->GetSkeletalMeshAsset() || Montage->GetSkeleton()!=GetMesh()->GetSkeletalMeshAsset()->GetSkeleton() || Anim->Montage_Play(Montage,FMath::Max(.1f,Rate))<=0.f) { return; }
	Action=Montage; ActiveAttack=Index; State=NewState; bAimLocked=false;
	const auto* Instance=Anim->GetActiveInstanceForMontage(Montage); ActionInstance=Instance ? Instance->GetInstanceID() : INDEX_NONE;
	for (const auto& Entry:Montage->Notifies)
	{ if (const auto* N=Cast<UAscendEmissaryNotify>(Entry.Notify);N && N->Event==EAscendEmissaryEvent::Release) { ExpectedReleases.Add(N->ReleaseIndex); } }
	MeleeCombat->LockAttackMovement(); const int32 Token=++Serial;
	FOnMontageEnded End; End.BindWeakLambda(this,[this,Token](UAnimMontage* M,bool Interrupted) { FinishAction(M,Interrupted,Token); });
	Anim->Montage_SetEndDelegate(End,Montage);
	FOnMontageBlendingOutStarted Blend;
	Blend.BindWeakLambda(this,[this,Token](UAnimMontage* M,bool Interrupted) { if (Interrupted) { FinishAction(M,true,Token); } });
	Anim->Montage_SetBlendingOutDelegate(Blend,Montage);
	if (NewState==EAscendEmissaryState::Dead)
	{ WorldHealthBar->SetVisibility(false); GetCharacterMovement()->DisableMovement(); GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
}
void AAscendElementalEmissary::MulticastCancel_Implementation()
{
	auto* Old=Action.Get(); ++Serial; Action=nullptr; ActionInstance=INDEX_NONE; ActiveAttack=INDEX_NONE;
	bDamageOpen=false; bAimLocked=false; Victims.Reset(); Released.Reset(); ExpectedReleases.Reset();
	if (Old && GetMesh()->GetAnimInstance()) { GetMesh()->GetAnimInstance()->Montage_Stop(.15f,Old); }
	if (!IsHitReacting()) { MeleeCombat->UnlockAttackMovement(); }
}
void AAscendElementalEmissary::CancelAction()
{
	if (!HasAuthority() || IsDead()) { return; }
	MulticastCancel(); StopMoving(); State=EAscendEmissaryState::Recover; StateUntil=GetWorld()->GetTimeSeconds()+Settings().InterruptedRecovery;
}
void AAscendElementalEmissary::FinishAction(UAnimMontage* Montage,bool bInterrupted,int32 Token)
{
	if (Token!=Serial || Action!=Montage) { return; }
	const float Recovery=!bInterrupted && Settings().Attacks.IsValidIndex(ActiveAttack) ? Settings().Attacks[ActiveAttack].Recovery : Settings().InterruptedRecovery;
	Action=nullptr; ActionInstance=INDEX_NONE; ActiveAttack=INDEX_NONE; bDamageOpen=false; Victims.Reset(); Released.Reset(); ExpectedReleases.Reset();
	if (!IsHitReacting()) { MeleeCombat->UnlockAttackMovement(); }
	if (!HasAuthority() || IsDead()) { return; }
	State=IsHitReacting() ? EAscendEmissaryState::HitReact : (Target ? EAscendEmissaryState::Recover : EAscendEmissaryState::Idle);
	StateUntil=GetWorld()->GetTimeSeconds()+FMath::Max(0.f,Recovery);
}
void AAscendElementalEmissary::HandleCombatNotify(UAnimSequenceBase* Animation,int32 InstanceID,EAscendEmissaryEvent Event,int32 ReleaseIndex)
{
	if (!HasAuthority() || IsDead() || IsHitReacting() || IsStaggered() || !Action || Animation!=Action || InstanceID!=ActionInstance || !Settings().Attacks.IsValidIndex(ActiveAttack)) { return; }
	const auto& Attack=Settings().Attacks[ActiveAttack];
	if (Attack.bSpell)
	{
		if (State!=EAscendEmissaryState::SpellWindup && State!=EAscendEmissaryState::SpellCast) { return; }
		if (Event==EAscendEmissaryEvent::CastStart) { State=EAscendEmissaryState::SpellCast; }
		if (Event==EAscendEmissaryEvent::Release) { State=EAscendEmissaryState::SpellCast; ReleaseSpell(ReleaseIndex); }
	}
	else if (State==EAscendEmissaryState::MeleeAttack)
	{
		if (Event==EAscendEmissaryEvent::DamageOpen && !bDamageOpen) { bDamageOpen=true; PreviousHit=HitLocation(); SweepMelee(); }
		if (Event==EAscendEmissaryEvent::DamageClose) { if (bDamageOpen) { SweepMelee(); } bDamageOpen=false; }
	}
}
FVector AAscendElementalEmissary::HitLocation() const
{
	return Settings().Attacks.IsValidIndex(ActiveAttack) ? GetMesh()->GetSocketLocation(Settings().Attacks[ActiveAttack].HitBone) : GetActorLocation();
}
void AAscendElementalEmissary::SweepMelee()
{
	if (!bDamageOpen || IsDead() || IsHitReacting() || IsStaggered() || !Settings().Attacks.IsValidIndex(ActiveAttack)) { return; }
	const auto Attack=Settings().Attacks[ActiveAttack]; const FVector Current=HitLocation();
	TArray<FHitResult> Hits; FCollisionQueryParams Params(SCENE_QUERY_STAT(EmissaryMelee),false,this);
	GetWorld()->SweepMultiByObjectType(Hits,PreviousHit,Current,FQuat::Identity,FCollisionObjectQueryParams(ECC_Pawn),FCollisionShape::MakeSphere(FMath::Max(1.f,Attack.HitRadius)),Params); PreviousHit=Current;
	for (const auto& Hit:Hits)
	{
		auto* Hero=Cast<AAscendCharacterBase>(Hit.GetActor());
		if (!Hero || !Hero->IsPlayerControlled() || Hero->IsDead() || Victims.Contains(Hero) || !CanSee(Hero)) { continue; }
		auto* Source=GetAbilitySystemComponent(); auto* Victim=Hero->GetAbilitySystemComponent(); if (!Source || !Victim) { continue; }
		auto Context=Source->MakeEffectContext(); Context.AddInstigator(this,this); Context.AddHitResult(Hit);
		auto Spec=Source->MakeOutgoingSpec(UAscendMeleeDamageEffect::StaticClass(),1.f,Context); if (!Spec.IsValid()) { continue; }
		Victims.Add(Hero); Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_Damage,Attack.MeleeDamage);
		Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_DamageMultiplier,0.f); Source->ApplyGameplayEffectSpecToTarget(*Spec.Data,Victim);
		if (IsDead() || !bDamageOpen) { break; }
	}
}
void AAscendElementalEmissary::ReleaseSpell(int32 Index)
{
	if (!ExpectedReleases.Contains(Index) || Released.Contains(Index) || !IsTargetAlive() || !CanSee(Target)) { return; }
	Released.Add(Index); bAimLocked=true;
	const auto Attack=Settings().Attacks[ActiveAttack];
	const FVector Origin=GetMesh()->DoesSocketExist(Attack.CastBone) ? GetMesh()->GetSocketTransform(Attack.CastBone).TransformPosition(Attack.CastOffset) : GetActorLocation()+GetActorForwardVector()*100.f;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EmissarySpell),false,this); FHitResult Wall;
	if (GetWorld()->LineTraceSingleByChannel(Wall,GetActorLocation(),Origin,ECC_Visibility,Params)) { return; }
	const FVector Base=(Aim-Origin).GetSafeNormal(SMALL_NUMBER,GetActorForwardVector());
	for (int32 I=0,N=FMath::Clamp(Attack.FanCount,1,8);I<N;++I)
	{
		const float Yaw=N>1 ? FMath::Lerp(-Attack.FanAngle*.5f,Attack.FanAngle*.5f,float(I)/(N-1)) : 0.f;
		const FVector Direction=Base.RotateAngleAxis(Yaw,FVector::UpVector); const FTransform Transform(Direction.Rotation(),Origin);
		if (auto* Ball=GetWorld()->SpawnActorDeferred<AAscendRangedProjectile>(AAscendRangedProjectile::StaticClass(),Transform,this,this,ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			Ball->SetProjectileProfile(Attack.Shot.ProjectileProfile); Ball->InitializeProjectile(Direction,Attack.Shot.Damage,FMath::Max(1.f,Attack.Shot.ProjectileSpeed),FMath::Max(1.f,Attack.Shot.ProjectileRadius),Attack.Shot.bPierceEnemies);
			if (auto* Collision=Cast<UPrimitiveComponent>(Ball->GetRootComponent()))
			{
				// Fan shots share an origin. They must neither hit each other nor obstruct later aiming traces.
				Collision->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
				for (TActorIterator<AAscendRangedProjectile> It(GetWorld());It;++It)
				{
					if (*It==Ball || It->IsActorBeingDestroyed() || It->GetOwner()!=this) { continue; }
					Collision->IgnoreActorWhenMoving(*It,true);
					if (auto* Peer=Cast<UPrimitiveComponent>(It->GetRootComponent())) { Peer->IgnoreActorWhenMoving(Ball,true); }
				}
			}
			Ball->FinishSpawning(Transform);
		}
	}
}
void AAscendElementalEmissary::BeginReturn()
{
	MulticastCancel(); StopMoving(); Target=nullptr; State=EAscendEmissaryState::ReturnHome; NextMove=0.;
}
void AAscendElementalEmissary::Tick(float Dt)
{
	Super::Tick(Dt);
	// Screen-space widgets unbind when removed from the viewport (including actor hiding).
	// Reconnect on visibility restoration, including on clients, before the next health update.
	if (!IsDead() && !IsHidden() && WorldHealthBar->IsVisible())
	{
		if (auto* UI=Cast<UAscendAbilitySystemWidget>(WorldHealthBar->GetUserWidgetObject());UI && UI->GetOwnerAbilitySystemComponent()!=GetAbilitySystemComponent())
		{ UI->InitializeAbilitySystemWidget(GetAbilitySystemComponent()); }
	}
	if (!HasAuthority() || IsDead() || !EmissaryProfile) { return; }
	UpdateBrain(Dt); if (bDamageOpen) { SweepMelee(); }
}
void AAscendElementalEmissary::UpdateBrain(float Dt)
{
	const auto& S=Settings(); const double Now=GetWorld()->GetTimeSeconds();
	if (IsHitReacting() || IsStaggered()) { if (Action) { MulticastCancel(); } StopMoving(); State=EAscendEmissaryState::HitReact; return; }
	if (State==EAscendEmissaryState::HitReact) { State=EAscendEmissaryState::Recover; StateUntil=Now+S.InterruptedRecovery; }
	if (State==EAscendEmissaryState::ReturnHome)
	{
		if (FVector::Dist2D(GetActorLocation(),Home)<80) { StopMoving(); State=EAscendEmissaryState::Idle; NextIdle=Now+3; }
		else { MoveTo(Home,S.WalkSpeed,45); Face(GetActorLocation()+GetVelocity(),Dt,S.TurnRate); } return;
	}
	if (Now>=NextPerception)
	{
		NextPerception=Now+.2;
		if (!IsTargetAlive()) { if (Target) { BeginReturn(); return; } FindTarget(); }
		else if (CanSee(Target) && FVector::Dist2D(GetActorLocation(),Target->GetActorLocation())<=S.SightRange*1.2f) { LastSeen=Target->GetActorLocation(); LastSeenTime=Now; }
	}
	if (IsTargetAlive() && (FVector::Dist2D(Home,GetActorLocation())>S.LeashRadius || FVector::Dist2D(Home,Target->GetActorLocation())>S.LeashRadius || Now-LastSeenTime>S.LoseSightSeconds)) { BeginReturn(); return; }
	if (Action)
	{
		if (Settings().Attacks.IsValidIndex(ActiveAttack) && IsTargetAlive())
		{
			const auto& Attack=S.Attacks[ActiveAttack];
			if (!bAimLocked && GetMesh()->GetAnimInstance()->Montage_GetPosition(Action)<Attack.AimLockTime) { Aim=Target->GetActorLocation(); Face(Aim,Dt,S.AttackTurnRate); }
			else { bAimLocked=true; }
		}
		return;
	}
	if (!IsTargetAlive())
	{
		State=EAscendEmissaryState::Idle;
		if (Now>=NextIdle && S.IdleMontage) { NextIdle=Now+FMath::FRandRange(FMath::Max(1.f,S.IdleInterval.X),FMath::Max(S.IdleInterval.X,S.IdleInterval.Y)); MulticastAction(S.IdleMontage,1.f,INDEX_NONE,State); } return;
	}
	if (State==EAscendEmissaryState::Recover)
	{
		Face(LastSeen,Dt,S.TurnRate); if (Now<StateUntil) { return; }
		State=EAscendEmissaryState::Chase;
		if (FMath::FRand()<S.RepositionChance && FVector::Dist2D(GetActorLocation(),LastSeen)<S.PreferredRange)
		{
			// Turn into a short lateral move; the source has forward locomotion only.
			const FVector Away=(GetActorLocation()-LastSeen).GetSafeNormal2D();
			const FVector Side=Away.RotateAngleAxis(FMath::RandBool()?65.f:-65.f,FVector::UpVector);
			FNavLocation Nav; auto* Navigation=FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
			if (Navigation && Navigation->ProjectPointToNavigation(GetActorLocation()+Side*S.RepositionDistance,Nav,FVector(80,80,160)))
			{ RepositionGoal=Nav.Location; StateUntil=Now+1.2; NextMove=0; State=EAscendEmissaryState::Reposition; }
		}
	}
	if (State==EAscendEmissaryState::Reposition)
	{
		if (Now<StateUntil && FVector::Dist2D(GetActorLocation(),RepositionGoal)>40) { MoveTo(RepositionGoal,S.WalkSpeed,25); Face(RepositionGoal,Dt,S.TurnRate); return; }
		StopMoving(); State=EAscendEmissaryState::Chase;
	}
	const FVector Offset=LastSeen-GetActorLocation(); const float Distance=Offset.Size2D();
	const int32 Attack=SelectAttack(Distance,FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw,Offset.Rotation().Yaw),Now);
	if (Attack!=INDEX_NONE && BeginAttack(Attack)) { return; }
	State=EAscendEmissaryState::Chase;
	if (Distance>S.PreferredRange || !CanSee(Target)) { MoveTo(LastSeen,Distance>S.RunDistance?S.RunSpeed:S.WalkSpeed,S.PreferredRange*.75f); Face(GetActorLocation()+(GetVelocity().IsNearlyZero()?Offset:GetVelocity()),Dt,S.TurnRate); }
	else { StopMoving(); Face(LastSeen,Dt,S.TurnRate); }
}
void AAscendElementalEmissary::HandleDeathStarted()
{
	MulticastCancel(); StopMoving(); Target=nullptr; WorldHealthBar->SetVisibility(false); Super::HandleDeathStarted();
	State=EAscendEmissaryState::Dead; GetCharacterMovement()->DisableMovement(); GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (Settings().DeathMontage) { MulticastAction(Settings().DeathMontage,1.f,INDEX_NONE,State); }
}
void AAscendElementalEmissary::HandleDeathFinished()
{
	// Preserve the authored crumble animation and final pose, rather than ragdolling a floating rig.
	GetCharacterMovement()->DisableMovement();
	SetLifeSpan(FMath::Max(Settings().CorpseSeconds,Settings().DeathMontage?Settings().DeathMontage->GetPlayLength()+1.f:1.f));
}
