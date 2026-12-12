#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Effects/AscendNinjaCanvasBindingComponent.h"
#include "AI/AscendEnemyAIController.h"
#include "Character/Player/AscendPlayerState.h"
#include "AbilitySystem/AscendAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Combat/AscendRangedProjectile.h"
#include "Combat/AscendImpactFXProfile.h"
#include "Materials/AscendMaterialController.h"
#include "Materials/AscendMaterialControllerComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Combat/Magic/AscendMagicScrollComponent.h"
#include "Combat/Magic/AscendSpellbookSubsystem.h"
#include "AbilitySystem/Attributes/AscendAttributeTypes.h"
#include "Engine/World.h"

EAscendEnemyCombatStyle AAscendEnemyCharacter::GetCombatStyle() const
{
	if (MeleeCombat && MeleeCombat->Profile)
	{
		return UAscendMeleeProfile::IsMeleeStyle(MeleeCombat->Profile->CombatStyle)
			? EAscendEnemyCombatStyle::Melee : EAscendEnemyCombatStyle::Ranged;
	}
	return CombatStyle;
}

AAscendEnemyCharacter::AAscendEnemyCharacter()
{
	CreateDefaultSubobject<UAscendNinjaCanvasBindingComponent>(TEXT("NinjaCanvasBinding"));
	AbilitySystemComponent = CreateDefaultSubobject<UAscendAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AIControllerClass = AAscendEnemyAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	GetCharacterMovement()->bOrientRotationToMovement = false;
}

void AAscendEnemyCharacter::BeginPlay()
{
	Super::BeginPlay();
	// Combat AI owns facing; controller yaw must not overwrite attack direction.
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bUseControllerDesiredRotation = false;
	GetCharacterMovement()->bOrientRotationToMovement = false;

	// Existing Blueprint children may have serialized the old empty controller
	// class. Repair that legacy default so placed demo enemies become active.
	if (HasAuthority() && !GetController())
	{
		AIControllerClass = AAscendEnemyAIController::StaticClass();
		SpawnDefaultController();
	}
}

void AAscendEnemyCharacter::HandleDeathFinished()
{
	Super::HandleDeathFinished();
	// Ragdoll the mesh and disable navigation collision
	GetMesh()->SetSimulatePhysics(true);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
	GetMesh()->SetCollisionResponseToAllChannels(ECR_Block);
	
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->DisableMovement();

	SetLifeSpan(3.0f);
}

void AAscendEnemyCharacter::HandleOutOfHealth(const FAscendAttributeSetExecutionData& ExecutionData)
{
	if (IsDead()) { return; }
	// Effect causers may be projectiles or persistent hazards. Resolve the actual
	// player from the source ASC/avatar, not the physical actor delivering damage.
	APawn* SourcePawn = ExecutionData.SourceASC ? Cast<APawn>(ExecutionData.SourceASC->GetAvatarActor()) : nullptr;
	if (!SourcePawn) { SourcePawn = ExecutionData.SourcePawn; }
	auto* Player = SourcePawn ? Cast<APlayerController>(SourcePawn->GetController()) : nullptr;
	UAscendMagicScrollComponent* Magic = SourcePawn ? SourcePawn->FindComponentByClass<UAscendMagicScrollComponent>() : nullptr;
	const bool bEarned = HasAuthority() && GetWorld() && GetWorld()->GetNetMode() == NM_Standalone &&
		CanGrantCharacterRewards() && Player && Player->IsLocalController() && Magic && Magic->IsEnabled() &&
		UAscendMeleeCombatComponent::AreHostile(SourcePawn, this);
	if (bEarned && !CharacterRewardReceipt.IsValid()) { CharacterRewardReceipt = FGuid::NewGuid(); }
	const EAscendElement RewardElement = Magic ? Magic->GetCurrentElement() : EAscendElement::None;
	// Preserve the shared death/cancel path. Marking dead happens before any reward
	// listener can re-enter damage; repeated death callbacks cannot award twice.
	Super::HandleOutOfHealth(ExecutionData);
	if (bEarned && IsValid(Magic))
	{
		Magic->RefreshCharacterProgression();
		if (auto* Book = Magic->GetSpellbook(); Book && Book->IsReady() && Book->GetCatalog()->bUnlockByLevelDrops)
		{
			Book->QueueWorldCombatReward(CharacterRewardReceipt, CharacterRewardKind, RewardElement, GetWorld(), GetActorLocation());
		}
	}
}

void AAscendEnemyCharacter::InitializeGAS()
{
	Super::InitializeGAS();
}

UAnimMontage* AAscendEnemyCharacter::SelectHitReaction(const FVector& SourceLocation) const
{
 const auto* Profile = MeleeCombat ? MeleeCombat->Profile.Get() : nullptr;
 if (!Profile) { return nullptr; }
 const FVector Local = GetActorRotation().UnrotateVector((SourceLocation - GetActorLocation()).GetSafeNormal2D());
 UAnimMontage* Montage = FMath::Abs(Local.X) >= FMath::Abs(Local.Y)
  ? (Local.X >= 0 ? Profile->HitFrontMontage.Get() : Profile->HitBackMontage.Get())
  : (Local.Y >= 0 ? Profile->HitRightMontage.Get() : Profile->HitLeftMontage.Get());
 return Montage ? Montage : Profile->HitFrontMontage.Get();
}

void AAscendEnemyCharacter::HandleDamageReaction(AActor* DamageSource,const FHitResult* Hit)
{
 if (!HasAuthority() || IsDead() || !MeleeCombat || !MeleeCombat->Profile || !GetWorld()) { return; }
 // Actual damage drives the flash independently of animation availability and stagger cooldown.
 MulticastDamageMaterial();
 if (GetWorld()->GetTimeSeconds() < NextHitReactionTime) { return; }
 FVector SourceLocation = DamageSource ? DamageSource->GetActorLocation() : GetActorLocation() + GetActorForwardVector();
 if (const auto* Projectile = Cast<AAscendRangedProjectile>(DamageSource))
 {
  if (const auto* Movement = Projectile->FindComponentByClass<UProjectileMovementComponent>(); Movement && !Movement->Velocity.IsNearlyZero())
  {
   // Swept overlaps may dispatch after the arrow has passed through the target.
   SourceLocation = GetActorLocation() - Movement->Velocity.GetSafeNormal2D() * 100.f;
  }
 }
 UAnimMontage* Montage = SelectHitReaction(SourceLocation);
 if (!Montage || !GetMesh()->GetAnimInstance() || !GetMesh()->GetSkeletalMeshAsset() || Montage->GetSkeleton() != GetMesh()->GetSkeletalMeshAsset()->GetSkeleton()) { return; }
 NextHitReactionTime = GetWorld()->GetTimeSeconds() + MeleeCombat->Profile->HitReactionMinInterval;
 FVector Point = GetActorLocation()+FVector(0,0,45);
 FVector Normal = (SourceLocation - GetActorLocation()).GetSafeNormal(SMALL_NUMBER,GetActorForwardVector());
 if (Hit && Hit->Component.IsValid())
 {
  Point = Hit->ImpactPoint;
  if (!Hit->ImpactNormal.IsNearlyZero()) { Normal = Hit->ImpactNormal; }
 }
 FVector Direction = -Normal;
 if (const auto* Projectile = Cast<AAscendRangedProjectile>(DamageSource))
 {
  Direction = Projectile->GetActorForwardVector();
  if (const auto* Movement = Projectile->FindComponentByClass<UProjectileMovementComponent>(); Movement && !Movement->Velocity.IsNearlyZero()) { Direction = Movement->Velocity.GetSafeNormal(); }
 }
 MulticastHitReaction(Montage,Point,Normal,Direction);
}

void AAscendEnemyCharacter::MulticastHitReaction_Implementation(UAnimMontage* Montage,FVector HitPoint,FVector HitNormal,FVector ProjectileDirection)
{
 if (IsDead() || !Montage || !MeleeCombat || !MeleeCombat->Profile) { return; }
 UAnimInstance* Anim = GetMesh()->GetAnimInstance();
 if (!Anim) { return; }
 UAnimMontage* PreviousHit = ActiveHitMontage.Get();
 ActiveHitMontage.Reset();
 HitMontageInstanceID = INDEX_NONE;
 if (PreviousHit) { Anim->Montage_Stop(0.08f, PreviousHit); }
 if (UAnimMontage* Attack = ActiveRangedMontage.Get())
 {
  Anim->Montage_Stop(0.f, Attack);
  OnRangedAttackEnded(Attack, true);
 }
 MeleeCombat->CancelAttack();
 if (Anim->Montage_Play(Montage, FMath::Max(MeleeCombat->Profile->HitReactionPlayRate, .1f)) <= 0.f)
 {
  MeleeCombat->UnlockAttackMovement();
  return;
 }
 ActiveHitMontage = Montage;
 HitEffectPoint = HitPoint;
 HitEffectNormal = HitNormal;
 HitProjectileDirection = ProjectileDirection;
 bHitVFXEmitted = false;
 bHitDecalEmitted = false;
 const FAnimMontageInstance* Instance = Anim->GetActiveInstanceForMontage(Montage);
 HitMontageInstanceID = Instance ? Instance->GetInstanceID() : INDEX_NONE;
 MeleeCombat->LockAttackMovement();
 FOnMontageEnded EndDelegate;
 const int32 InstanceID = HitMontageInstanceID;
 EndDelegate.BindWeakLambda(this, [this, InstanceID](UAnimMontage* EndedMontage, bool)
 {
  if (HitMontageInstanceID != InstanceID || ActiveHitMontage.Get() != EndedMontage) { return; }
  ActiveHitMontage.Reset();
  HitMontageInstanceID = INDEX_NONE;
  MeleeCombat->UnlockAttackMovement();
 });
 Anim->Montage_SetEndDelegate(EndDelegate, Montage);

 UE_LOG(LogTemp, Display, TEXT("[AscendHitReaction] %s played %s."), *GetName(), *Montage->GetName());
}

void AAscendEnemyCharacter::MulticastDamageMaterial_Implementation()
{
 PlayHitReactionMaterial();
}
void AAscendEnemyCharacter::HandleDeathStarted()
{
 UAnimMontage* Hit = ActiveHitMontage.Get();
 ActiveHitMontage.Reset();
 HitMontageInstanceID = INDEX_NONE;
 if (UAnimInstance* Anim = GetMesh()->GetAnimInstance(); Anim && Hit) { Anim->Montage_Stop(0.f, Hit); }
 if (MeleeCombat) { MeleeCombat->UnlockAttackMovement(); }
 // A corpse does not keep a hit flash; the death presentation owns the materials from here.
 ClearHitReactionMaterial();
 Super::HandleDeathStarted();
}

UAscendMaterialController* AAscendEnemyCharacter::GetHitReactionMaterial() const
{
 return MeleeCombat && MeleeCombat->Profile ? MeleeCombat->Profile->HitReactionMaterial.Get() : nullptr;
}

int32 AAscendEnemyCharacter::PlayHitReactionMaterial()
{
 if (IsDead() || !MaterialController) { return 0; }
 UAscendMaterialController* HitReactionLayer = GetHitReactionMaterial();
 if (!HitReactionLayer) { return 0; }
 // Replace our own previous layer instead of stacking one per hit, so rapid hits restart the
 // effect rather than compounding it. Layers owned by other systems are left alone.
 if (HitReactionMaterialHandle != 0)
 {
  MaterialController->RemoveController(HitReactionMaterialHandle);
  HitReactionMaterialHandle = 0;
 }
 HitReactionMaterialHandle = MaterialController->ApplyController(HitReactionLayer);
 if (HitReactionMaterialHandle == 0)
 {
  UE_LOG(LogTemp, Warning, TEXT("[AscendHitReaction] %s could not play %s: no material slot exposes its parameters."), *GetName(), *HitReactionLayer->GetName());
 }
 return HitReactionMaterialHandle;
}

void AAscendEnemyCharacter::ClearHitReactionMaterial()
{
 if (HitReactionMaterialHandle == 0) { return; }
 if (MaterialController) { MaterialController->RemoveController(HitReactionMaterialHandle); }
 HitReactionMaterialHandle = 0;
}

void AAscendEnemyCharacter::EmitHitEffects(UAnimSequenceBase* Animation,int32 InstanceID,UAscendImpactFXProfile* Override,bool bVFX,bool bDecal)
{
 if (IsDead() || !IsHitReacting() || Animation != ActiveHitMontage.Get() || (InstanceID != INDEX_NONE && InstanceID != HitMontageInstanceID)) { return; }
 const UAscendImpactFXProfile* FX = Override ? Override : (MeleeCombat && MeleeCombat->Profile ? MeleeCombat->Profile->HitFXProfile.Get() : nullptr);
 if (!FX) { return; }
 const bool SpawnVFX = bVFX && !bHitVFXEmitted;
 const bool SpawnDecal = bDecal && !bHitDecalEmitted;
 bHitVFXEmitted |= SpawnVFX;
 bHitDecalEmitted |= SpawnDecal;
 if (SpawnVFX || SpawnDecal) { FX->SpawnEffects(this,HitEffectPoint,HitEffectNormal,SpawnVFX,SpawnDecal,HitProjectileDirection); }
}
