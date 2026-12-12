#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendMeleeDamageEffect.h"
#include "Combat/AscendRangedDamageEffect.h"
#include "Combat/AscendRangedProjectile.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AscendGameplayTags.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Combat/AscendImpactFXProfile.h"
#include "Components/BoxComponent.h"
#include "Components/DecalComponent.h"
#include "UObject/UObjectIterator.h"
#include "NiagaraComponent.h"
#include "Misc/App.h"
#include "Materials/AscendMaterialController.h"
#include "Materials/AscendMaterialControllerComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendEnemyHitReactionTest,"Ascend.Combat.Enemy.HitReaction",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendEnemyHitReactionTest::RunTest(const FString&)
{
 const FName Name = MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("HitReactionWorld"),EUniqueObjectNameOptions::GloballyUnique);
 FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
 UWorld* World = UWorld::CreateWorld(EWorldType::Game,false,Name,GetTransientPackage());
 Context.SetCurrentWorld(World);
 World->InitializeActorsForPlay(FURL());
 USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
 UClass* AnimClass = LoadClass<UAnimInstance>(nullptr,TEXT("/Game/Characters/Mannequins/Animations/ABP_Manny.ABP_Manny_C"));
 AActor* Source = World->SpawnActor<AActor>();
 AActor* Floor = World->SpawnActor<AActor>();
 UBoxComponent* FloorBox = NewObject<UBoxComponent>(Floor);
 Floor->SetRootComponent(FloorBox);
 FloorBox->SetBoxExtent(FVector(2000,2000,10));
 FloorBox->SetCollisionProfileName(TEXT("BlockAll"));
 FloorBox->RegisterComponent();
 Floor->SetActorLocation(FVector(0,0,390));
 auto CountDecals = [&]()
 {
  int32 Count = 0;
  for (TObjectIterator<UDecalComponent> It; It; ++It) { if (It->GetWorld()==World && It->IsRegistered()) { ++Count; } }
  return Count;
 };
 for (const TCHAR* Style : {TEXT("Saber"),TEXT("Archer")})
 {
  UAscendMeleeProfile* Authored = LoadObject<UAscendMeleeProfile>(nullptr,*FString::Printf(TEXT("/Game/Combat/Melee/Profiles/DA_%s_Manny.DA_%s_Manny"),Style,Style));
  TestNotNull(TEXT("Enemy profile is authored"),Authored);
  if (!Authored || !Mesh || !AnimClass) { AddError(TEXT("Hit reaction assets are missing")); continue; }
  AAscendEnemyCharacter* Enemy = World->SpawnActor<AAscendEnemyCharacter>(FVector(0,0,500),FRotator(0,90,0));
  Enemy->MeleeCombat->Profile = DuplicateObject<UAscendMeleeProfile>(Authored,Enemy);
  auto* Profile = Enemy->MeleeCombat->Profile.Get();
  Enemy->GetMesh()->SetSkeletalMesh(Mesh);
  Enemy->GetMesh()->SetAnimInstanceClass(AnimClass);
  UAbilitySystemComponent* ASC = Enemy->GetAbilitySystemComponent();
  ASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Enemy));
  Enemy->DispatchBeginPlay();
  Enemy->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
  ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(),100.f);
  ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(),100.f);
  const FVector Position = Enemy->GetActorLocation();
  TestEqual(TEXT("Front damage chooses front reaction"),Enemy->SelectHitReaction(Position+Enemy->GetActorForwardVector()*100),Profile->HitFrontMontage.Get());
  TestEqual(TEXT("Back damage chooses back reaction"),Enemy->SelectHitReaction(Position-Enemy->GetActorForwardVector()*100),Profile->HitBackMontage.Get());
  TestEqual(TEXT("Right damage chooses right reaction"),Enemy->SelectHitReaction(Position+Enemy->GetActorRightVector()*100),Profile->HitRightMontage.Get());
  TestEqual(TEXT("Left damage chooses left reaction"),Enemy->SelectHitReaction(Position-Enemy->GetActorRightVector()*100),Profile->HitLeftMontage.Get());
  auto Damage = [&](UClass* Effect,float Amount,AActor* Causer = nullptr)
  {
   FGameplayEffectContextHandle EffectContext = ASC->MakeEffectContext();
   EffectContext.AddInstigator(Source,Causer ? Causer : Source);
   auto Spec = ASC->MakeOutgoingSpec(Effect,1.f,EffectContext);
   if (!Spec.IsValid()) { AddError(TEXT("Damage spec failed")); return; }
   Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_Damage,Amount);
   ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
  };
  // A root component is required for an actor's position to be meaningful.
  Source->SetRootComponent(NewObject<USceneComponent>(Source));
  Source->GetRootComponent()->RegisterComponent();
  Source->SetActorLocation(Position+Enemy->GetActorForwardVector()*100);
  Damage(UAscendMeleeDamageEffect::StaticClass(),0.f);
  TestFalse(TEXT("Zero damage does not trigger hit reaction"),Enemy->IsHitReacting());
  if (FCString::Strcmp(Style,TEXT("Saber"))==0)
  {
   TestTrue(TEXT("Enemy begins its melee attack"),Enemy->MeleeCombat->RequestAttack());
  }
  if (FCString::Strcmp(Style,TEXT("Archer"))==0)
  {
   TestTrue(TEXT("Enemy begins its ranged attack"),Enemy->PlayRangedAttackAnimation());
  }
  Damage(UAscendMeleeDamageEffect::StaticClass(),5.f);
  TestTrue(TEXT("Melee damage triggers enemy hit reaction"),Enemy->IsHitReacting());
  TestFalse(TEXT("Hit reaction cancels pending ranged attack"),Enemy->IsRangedAttacking());
  TestFalse(TEXT("Hit reaction cancels melee attack and hit window"),Enemy->MeleeCombat->IsAttacking() || Enemy->MeleeCombat->IsDamageWindowOpen());
  TestTrue(TEXT("Hit reaction blocks movement input"),Enemy->MeleeCombat->IsAttackMovementLocked());
  TestFalse(TEXT("Enemy cannot start ranged attack while hit reacting"),Enemy->PlayRangedAttackAnimation());
  TestFalse(TEXT("Enemy cannot start melee attack while hit reacting"),Enemy->MeleeCombat->RequestAttack());
  UAnimInstance* Anim = Enemy->GetMesh()->GetAnimInstance();
  FAnimMontageInstance* First = Anim->GetActiveInstanceForMontage(Enemy->GetActiveHitMontage());
  const int32 FirstID = First ? First->GetInstanceID() : INDEX_NONE;
  TestNotNull(TEXT("Enemy has an impact FX preset"),Profile->HitFXProfile.Get());
  TestFalse(TEXT("FX waits for its notify"),Enemy->bHitVFXEmitted);
  TestFalse(TEXT("Decal waits for its own notify"),Enemy->bHitDecalEmitted);
  if (First)
  {
   First->UpdateWeight(.065f);
   First->Advance(.065f,nullptr,false);
   TestTrue(TEXT("VFX notify fires first without spawning decal"),Enemy->bHitVFXEmitted && !Enemy->bHitDecalEmitted);
   const int32 BeforeDecals = CountDecals();
   First->UpdateWeight(.06f);
   First->Advance(.06f,nullptr,false);
   TestTrue(TEXT("Later decal notify fires separately"),Enemy->bHitDecalEmitted);
   TestEqual(TEXT("Ground decal notify creates one decal on the floor"),CountDecals(),BeforeDecals+1);
   Enemy->EmitHitEffects(Enemy->GetActiveHitMontage(),FirstID,nullptr,true,true);
   TestEqual(TEXT("Duplicate notify cannot spawn a second decal"),CountDecals(),BeforeDecals+1);
  }
  Damage(UAscendRangedDamageEffect::StaticClass(),5.f);
  TestEqual(TEXT("Rapid successive hits still apply damage"),ASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()),90.f);
  TestEqual(TEXT("Reaction debounce preserves the active animation instance"),Anim->GetActiveInstanceForMontage(Enemy->GetActiveHitMontage())->GetInstanceID(),FirstID);
  Profile->HitReactionMinInterval = 0.f;
  // Advance only the test world's clock, avoiding AI simulation.
  World->Tick(LEVELTICK_TimeOnly,.2f);
  Source->SetActorLocation(Position+Enemy->GetActorRightVector()*100);
  Damage(UAscendRangedDamageEffect::StaticClass(),5.f);
  TestEqual(TEXT("Ranged damage selects the new reaction direction"),Enemy->GetActiveHitMontage(),Profile->HitRightMontage.Get());
  Enemy->EmitHitEffects(Enemy->GetActiveHitMontage(),FirstID,nullptr,true,true);
  TestFalse(TEXT("Stale montage instance cannot emit new hit FX"),Enemy->bHitVFXEmitted || Enemy->bHitDecalEmitted);
  AAscendRangedProjectile* Arrow = World->SpawnActor<AAscendRangedProjectile>(Position+Enemy->GetActorRightVector()*1000,FRotator::ZeroRotator);
  Arrow->InitializeProjectile(Enemy->GetActorForwardVector(),5.f,2600.f,5.f,true);
  Damage(UAscendRangedDamageEffect::StaticClass(),5.f,Arrow);
  TestEqual(TEXT("Arrow reaction uses travel direction instead of deferred overlap position"),Enemy->GetActiveHitMontage(),Profile->HitBackMontage.Get());
  TestTrue(TEXT("Impact snapshots the projectile travel vector for delayed Niagara bursts"),Enemy->HitProjectileDirection.Equals(Enemy->GetActorForwardVector(),.001f));
  Arrow->Destroy();
  // The source projectile is gone when the delayed burst starts.
  if (FAnimMontageInstance* BurstInstance=Anim->GetActiveInstanceForMontage(Enemy->GetActiveHitMontage()))
  {
   BurstInstance->UpdateWeight(.065f); BurstInstance->Advance(.065f,nullptr,false);
   bool FoundDirection=false;
   int32 BurstComponents=0;
   for (TObjectIterator<UNiagaraComponent> It; It; ++It)
   {
    if (It->GetWorld()!=World || It->GetAsset()!=Profile->HitFXProfile->NiagaraSystem) { continue; }
    ++BurstComponents;
    bool Valid=false;
    const FVector Value=It->GetVariableVec3(Profile->HitFXProfile->NiagaraDirectionParameter,Valid);
    if (Valid && Value.Equals(Enemy->GetActorForwardVector(),.001f)) { FoundDirection=true; }
   }
   // Niagara pre-culls every spawn when there is no renderer, so a -nullrhi run cannot
   // observe the burst component. The direction snapshot itself is asserted above.
   if (FApp::CanEverRender())
   {
    TestTrue(TEXT("Delayed burst receives the destroyed projectile's world direction"),FoundDirection);
   }
   else
   {
    AddWarning(FString::Printf(TEXT("Skipped the burst direction check: Niagara is culled without a renderer (burst components=%d); rerun without -nullrhi to cover it."),BurstComponents));
   }
  }
  Anim->Montage_Stop(0.f,Enemy->GetActiveHitMontage());
  Enemy->GetMesh()->TickAnimation(.01f,false);
  Enemy->GetMesh()->RefreshBoneTransforms();
  TestFalse(TEXT("Reaction completion releases its state"),Enemy->IsHitReacting());
  TestFalse(TEXT("Reaction completion releases movement lock"),Enemy->MeleeCombat->IsAttackMovementLocked());
  Damage(UAscendRangedDamageEffect::StaticClass(),5.f);
  TestTrue(TEXT("Subsequent damage can start another reaction"),Enemy->IsHitReacting());

  // The hit reaction also drives the profile's material DA. The Manny body exposes the rim
  // parameters, so the effect has to be readable straight off the private MID.
  UAscendMaterialController* HitMaterial = LoadObject<UAscendMaterialController>(nullptr,TEXT("/Game/Materials/DA_HitReact_Enemy.DA_HitReact_Enemy"));
  TestNotNull(TEXT("Hit reaction material is authored"),HitMaterial);
  if (HitMaterial && Enemy->MaterialController)
  {
   // Earlier damage in this test has already played the authored hit material.
   Enemy->ClearHitReactionMaterial();
   // Baseline capture forces the private MIDs to exist, so the comparison below is between
   // the same MID before and after the hit instead of against a not-yet-created one.
   TArray<TPair<UMaterialInstanceDynamic*,FLinearColor>> BaselineColours;
   TArray<TPair<UMaterialInstanceDynamic*,float>> BaselineExponents;
   for (int32 Slot=0;Slot<Enemy->GetMesh()->GetNumMaterials();++Slot)
   {
    if (UMaterialInstanceDynamic* Mid=Enemy->MaterialController->GetDynamicMaterial(Slot))
    {
     BaselineColours.Emplace(Mid,Mid->K2_GetVectorParameterValue(TEXT("RimColor")));
     BaselineExponents.Emplace(Mid,Mid->K2_GetScalarParameterValue(TEXT("RimExponentIn")));
    }
   }
   Profile->HitReactionMaterial = HitMaterial;
   // The DA is a live authoring asset, so expectations come from it rather than from literals: a
   // later tweak to its colours or curve keys must not turn this into a false failure.
   const float ExpectedIntensity = HitMaterial->EvaluateScalarParameter(TEXT("RimIntensity"),0.f);
   const float ExpectedExponent = HitMaterial->EvaluateScalarParameter(TEXT("RimExponentIn"),0.f);
   const FLinearColor ExpectedColour = HitMaterial->EvaluateVectorParameter(TEXT("RimColor"),0.f);
   TestFalse(TEXT("No hit material runs before a hit"),Enemy->IsHitReactionMaterialPlaying());
   Damage(UAscendRangedDamageEffect::StaticClass(),5.f);
   TestTrue(TEXT("Hit reaction starts its material"),Enemy->IsHitReactionMaterialPlaying());
   TestEqual(TEXT("Hit material is one layer on the character component"),Enemy->MaterialController->GetActiveControllerCount(),1);
   UMaterialInstanceDynamic* HitMID = Enemy->MaterialController->GetDynamicMaterial(0);
   TestNotNull(TEXT("Hit material built a private MID"),HitMID);
   if (HitMID)
   {
    TestEqual(TEXT("Curved rim intensity reaches the mesh"),HitMID->K2_GetScalarParameterValue(TEXT("RimIntensity")),ExpectedIntensity);
    TestEqual(TEXT("Uncurved rim exponent reaches the mesh"),HitMID->K2_GetScalarParameterValue(TEXT("RimExponentIn")),ExpectedExponent);
    TestTrue(TEXT("Rim colour reaches the mesh"),HitMID->K2_GetVectorParameterValue(TEXT("RimColor")).Equals(ExpectedColour,.001f));
   }
   // Rapid hits must restart that one layer, not pile another copy onto the mesh.
   Damage(UAscendRangedDamageEffect::StaticClass(),5.f);
   TestEqual(TEXT("A second hit replaces the hit material instead of stacking"),Enemy->MaterialController->GetActiveControllerCount(),1);
   Enemy->ClearHitReactionMaterial();
   TestFalse(TEXT("Clearing the hit material releases it"),Enemy->IsHitReactionMaterialPlaying());
   TestEqual(TEXT("Clearing leaves no layer behind"),Enemy->MaterialController->GetActiveControllerCount(),0);
   // Removing a layer resets the parameters to their baseline but deliberately keeps the
   // reusable private MIDs; the authored material objects come back with RestoreOriginalMaterials.
   for (const TPair<UMaterialInstanceDynamic*,FLinearColor>& Entry : BaselineColours)
   {
    TestTrue(TEXT("Clearing resets the rim colour to its baseline"),Entry.Key->K2_GetVectorParameterValue(TEXT("RimColor")).Equals(Entry.Value,.001f));
   }
   for (const TPair<UMaterialInstanceDynamic*,float>& Entry : BaselineExponents)
   {
    TestEqual(TEXT("Clearing resets the rim exponent to its baseline"),Entry.Key->K2_GetScalarParameterValue(TEXT("RimExponentIn")),Entry.Value);
   }
   // Death clears the flash and keeps it clear.
   Damage(UAscendRangedDamageEffect::StaticClass(),5.f);
   TestTrue(TEXT("Reaction restarts the material before the fatal blow"),Enemy->IsHitReactionMaterialPlaying());
   Damage(UAscendMeleeDamageEffect::StaticClass(),200.f);
   TestTrue(TEXT("Lethal damage enters death"),Enemy->IsDead());
   TestFalse(TEXT("Death clears the hit reaction material"),Enemy->IsHitReactionMaterialPlaying());
   TestFalse(TEXT("Death leaves no material layer"),Enemy->MaterialController->GetActiveControllerCount()>0);
   Profile->HitReactionMaterial = nullptr;
  }
  else
  {
   Damage(UAscendMeleeDamageEffect::StaticClass(),200.f);
   TestTrue(TEXT("Lethal damage enters death"),Enemy->IsDead());
  }
  TestFalse(TEXT("Death cancels hit reaction"),Enemy->IsHitReacting());
  const int32 DecalsBeforeDeathNotify = CountDecals();
  Enemy->EmitHitEffects(Profile->HitBackMontage,INDEX_NONE,nullptr,true,true);
  TestEqual(TEXT("Cancelled or dead reaction cannot emit a late decal"),CountDecals(),DecalsBeforeDeathNotify);
  TestFalse(TEXT("Death clears reaction movement lock"),Enemy->MeleeCombat->IsAttackMovementLocked());
  Enemy->Destroy();
 }
 World->DestroyWorld(false);
 GEngine->DestroyWorldContext(World);
 return true;
}

/**
 * The wiring above is only as good as the authored data: a profile whose HitReactionMaterial is
 * empty plays nothing, silently. This drives the shipped enemy profiles instead of a duplicated
 * copy, so a missing or mis-targeted binding fails here rather than only being noticed in PIE.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendEnemyHitMaterialBindingTest,"Ascend.Combat.Enemy.HitMaterialBinding",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendEnemyHitMaterialBindingTest::RunTest(const FString&)
{
 const FName Name = MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("HitMaterialWorld"),EUniqueObjectNameOptions::GloballyUnique);
 FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
 UWorld* World = UWorld::CreateWorld(EWorldType::Game,false,Name,GetTransientPackage());
 Context.SetCurrentWorld(World);
 World->InitializeActorsForPlay(FURL());
 USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
 UClass* AnimClass = LoadClass<UAnimInstance>(nullptr,TEXT("/Game/Characters/Mannequins/Animations/ABP_Manny.ABP_Manny_C"));
 AActor* Source = World->SpawnActor<AActor>();
 Source->SetRootComponent(NewObject<USceneComponent>(Source));
 Source->GetRootComponent()->RegisterComponent();
 for (const TCHAR* Style : {TEXT("Saber"),TEXT("Archer")})
 {
  UAscendMeleeProfile* Authored = LoadObject<UAscendMeleeProfile>(nullptr,*FString::Printf(TEXT("/Game/Combat/Melee/Profiles/DA_%s_Manny.DA_%s_Manny"),Style,Style));
  if (!TestNotNull(TEXT("Enemy profile is authored"),Authored) || !Mesh || !AnimClass) { continue; }
  // A profile with no material binding plays nothing, and does so silently at runtime, which is
  // exactly how a mis-targeted binding goes unnoticed until someone hits an enemy in PIE.
  UAscendMaterialController* Bound = Authored->HitReactionMaterial.Get();
  if (!TestNotNull(*FString::Printf(TEXT("%s profile binds a hit reaction material"),Style),Bound)) { continue; }
  AAscendEnemyCharacter* Enemy = World->SpawnActor<AAscendEnemyCharacter>(FVector(0,0,500),FRotator(0,90,0));
  if (!Enemy || !Enemy->MeleeCombat || !Enemy->MaterialController) { AddError(TEXT("Enemy could not be spawned")); continue; }
  Enemy->MeleeCombat->Profile = Authored;
  Enemy->GetMesh()->SetSkeletalMesh(Mesh);
  Enemy->GetMesh()->SetAnimInstanceClass(AnimClass);
  UAbilitySystemComponent* ASC = Enemy->GetAbilitySystemComponent();
  ASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Enemy));
  Enemy->DispatchBeginPlay();
  ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(),100.f);
  ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(),100.f);
  Source->SetActorLocation(Enemy->GetActorLocation()+Enemy->GetActorForwardVector()*100);
  FGameplayEffectContextHandle EffectContext = ASC->MakeEffectContext();
  EffectContext.AddInstigator(Source,Source);
  auto Spec = ASC->MakeOutgoingSpec(UAscendMeleeDamageEffect::StaticClass(),1.f,EffectContext);
  if (!Spec.IsValid()) { AddError(TEXT("Damage spec failed")); continue; }
  Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_Damage,5.f);
  ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
  TestTrue(*FString::Printf(TEXT("%s enemy plays the hit material on damage"),Style),Enemy->IsHitReactionMaterialPlaying());
  UMaterialInstanceDynamic* Mid = Enemy->MaterialController->GetDynamicMaterial(0);
  if (TestNotNull(*FString::Printf(TEXT("%s enemy built a MID for it"),Style),Mid))
  {
   // Expect what the bound DA says at time zero: reaching the MID proves the whole chain,
   // asset binding included, and not merely that some layer was created.
   TestEqual(*FString::Printf(TEXT("%s hit material reaches the mesh"),Style),
    Mid->K2_GetScalarParameterValue(TEXT("RimIntensity")),
    Bound->EvaluateScalarParameter(TEXT("RimIntensity"),0.f));
  }
  Enemy->Destroy();
 }
 World->DestroyWorld(false);
 GEngine->DestroyWorldContext(World);
 return true;
}
#endif
