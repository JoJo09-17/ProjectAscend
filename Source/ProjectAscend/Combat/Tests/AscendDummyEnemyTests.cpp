#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/AscendDummyEnemy.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendMeleeDamageEffect.h"
#include "Combat/AscendRangedDamageEffect.h"
#include "Combat/AscendImpactFXProfile.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AscendGameplayTags.h"
#include "Energy/AscendEnergyComponent.h"
#include "Energy/AscendEnergyOrb.h"
#include "Energy/AscendEnergyProfile.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/DecalComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendDummyEnemyTest, "Ascend.Combat.Enemy.Dummy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendDummyEnemyTest::RunTest(const FString&)
{
	UClass* DummyClass = LoadClass<AAscendDummyEnemy>(nullptr, TEXT("/Game/Blueprints/AI/BP_Dummy.BP_Dummy_C"));
	UClass* SaberClass = LoadClass<AAscendEnemyCharacter>(nullptr, TEXT("/Game/Blueprints/AI/BP_Saber.BP_Saber_C"));
	if (!TestNotNull(TEXT("Configured Dummy Blueprint exists"), DummyClass) || !TestNotNull(TEXT("Saber reference exists"), SaberClass)) { return false; }
	const auto* Reference = Cast<AAscendEnemyCharacter>(SaberClass->GetDefaultObject());
	const FName Name = MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("DummyTestWorld"));
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, Name, GetTransientPackage());
	Context.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto* Dummy = World->SpawnActor<AAscendDummyEnemy>(DummyClass, FVector(0,0,100), FRotator::ZeroRotator, Spawn);
	Dummy->DispatchBeginPlay();
	UAbilitySystemComponent* ASC = Dummy->GetAbilitySystemComponent();
	auto CountOrbs = [&]() { int32 Count = 0; for (TActorIterator<AAscendEnergyOrb> It(World); It; ++It) { ++Count; } return Count; };
	auto Damage = [&](AAscendDummyEnemy* Target, UClass* Effect, float Amount)
	{
		auto* TargetASC = Target->GetAbilitySystemComponent();
		auto Spec = TargetASC->MakeOutgoingSpec(Effect, 1.f, TargetASC->MakeEffectContext());
		Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_Damage, Amount);
		Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_DamageMultiplier, 0.f);
		TargetASC->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
	};
	TestEqual(TEXT("Initial and maximum HP are 99999"), ASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()), 99999.f);
	TestEqual(TEXT("Maximum HP is 99999"), ASC->GetNumericAttribute(UAscendAttributeSet::GetMaxHealthAttribute()), 99999.f);
	TestNull(TEXT("Dummy has no combat AI"), Dummy->GetController());
	Dummy->SpawnDefaultController();
	TestNull(TEXT("Base enemy controller repair cannot activate the dummy"), Dummy->GetController());
	TestTrue(TEXT("Gravity and reaction movement work without an AI"), Dummy->GetCharacterMovement()->bRunPhysicsWithNoController);
	TestTrue(TEXT("Dummy is targetable as an enemy"), Dummy->IsA<AAscendEnemyCharacter>());
	TestEqual(TEXT("Dummy references the current enemy combat DA directly"), Dummy->MeleeCombat->Profile.Get(), Reference->MeleeCombat->Profile.Get());
	TestEqual(TEXT("Current energy DA is shared"), Dummy->Energy->ResolveProfile(), Reference->Energy->ResolveProfile());
	TestFalse(TEXT("No additional death reward"), Dummy->Energy->bDropsEnergyOnDeath);
	TestEqual(TEXT("Initialization creates no pickups"), CountOrbs(), 0);

	Damage(Dummy, UAscendMeleeDamageEffect::StaticClass(), 0.f);
	TestFalse(TEXT("Zero damage has no reaction"), Dummy->IsHitReacting());
	Damage(Dummy, UAscendMeleeDamageEffect::StaticClass(), 60.f);
	TestEqual(TEXT("Normal melee damage reduces HP"), ASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()), 99939.f);
	TestEqual(TEXT("Subthreshold damage does not drop"), CountOrbs(), 0);
	TestTrue(TEXT("Normal enemy hit reaction plays"), Dummy->IsHitReacting());
	TestTrue(TEXT("Hit reaction uses movement lock"), Dummy->MeleeCombat->IsAttackMovementLocked());
	TestFalse(TEXT("No melee attack starts during reaction"), Dummy->MeleeCombat->RequestAttack());
	TestFalse(TEXT("No ranged attack starts during reaction"), Dummy->PlayRangedAttackAnimation());
	const float HealthBeforeReinit = ASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
	Dummy->InitializeGAS();
	TestEqual(TEXT("GAS reinitialization does not refill HP"), ASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()), HealthBeforeReinit);

	Damage(Dummy, UAscendRangedDamageEffect::StaticClass(), 60.f);
	TestEqual(TEXT("Mixed damage sources share the accumulator"), CountOrbs(), 1);
	TestEqual(TEXT("Remainder after 120 damage"), Dummy->GetDamageTowardNextOrb(), 20.);
	Damage(Dummy, UAscendMeleeDamageEffect::StaticClass(), 250.f);
	TestEqual(TEXT("One large hit can drop multiple pickups"), CountOrbs(), 3);
	TestEqual(TEXT("Remainder is carried"), Dummy->GetDamageTowardNextOrb(), 70.);
	ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), ASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()) + 50.f);
	TestEqual(TEXT("Healing neither creates orbs nor consumes progress"), Dummy->GetDamageTowardNextOrb(), 70.);
	Damage(Dummy, UAscendRangedDamageEffect::StaticClass(), 29.5f);
	TestEqual(TEXT("Fractional damage below the boundary waits"), CountOrbs(), 3);
	Damage(Dummy, UAscendMeleeDamageEffect::StaticClass(), .5f);
	TestEqual(TEXT("Exact 100 threshold drops once"), CountOrbs(), 4);
	TestEqual(TEXT("No remainder at the boundary"), Dummy->GetDamageTowardNextOrb(), 0.);
	TestEqual(TEXT("Runtime drop counter"), Dummy->GetDroppedOrbCount(), 4);
	const UAscendEnergyProfile* EnergyProfile = Dummy->Energy->ResolveProfile();
	for (TActorIterator<AAscendEnergyOrb> It(World); It; ++It)
	{
		TestEqual(TEXT("Each threshold grants exactly one orb's energy"), It->GetEnergy(), EnergyProfile->EnergyPerOrb);
		const auto* FX = It->FindComponentByClass<UNiagaraComponent>();
		TestEqual(TEXT("Orb uses the current Niagara effect"), FX->GetAsset(), EnergyProfile->OrbNiagaraSystem.Get());
		if (FX->GetAsset())
		{
			bool Valid = false;
			const FName Param(TEXT("User.spawncount"));
			const bool Float = FX->GetAsset()->GetExposedParameters().IndexOf(FNiagaraVariable(FNiagaraTypeDefinition::GetFloatDef(), Param)) != INDEX_NONE;
			const float Count = Float ? FX->GetVariableFloat(Param, Valid) : float(FX->GetVariableInt(Param, Valid));
			TestTrue(TEXT("Orb spawncount is exposed"), Valid);
			TestEqual(TEXT("Each threshold also asks Niagara for one orb"), Count, 1.f);
		}
	}
	// Exercise the same authored effect notifies against a real floor.
	auto* Floor = World->SpawnActor<AActor>();
	auto* Box = NewObject<UBoxComponent>(Floor);
	Floor->SetRootComponent(Box); Box->SetBoxExtent(FVector(1000,1000,10));
	Box->SetCollisionProfileName(TEXT("BlockAll")); Box->RegisterComponent();
	auto CountDecals = [&]() { int32 Count=0; for (TObjectIterator<UDecalComponent> It; It; ++It) { if (It->GetWorld()==World && It->IsRegistered()) { ++Count; } } return Count; };
	UAnimInstance* Anim = Dummy->GetMesh()->GetAnimInstance();
	UAnimMontage* Hit = Dummy->GetActiveHitMontage();
	if (auto* Instance = Anim && Hit ? Anim->GetActiveInstanceForMontage(Hit) : nullptr)
	{
		const int32 Before = CountDecals();
		Instance->UpdateWeight(.14f); Instance->Advance(.14f, nullptr, false);
		TestTrue(TEXT("Shared reaction notify creates its decal"), CountDecals() > Before);
		bool FoundFX = false;
		for (TObjectIterator<UNiagaraComponent> It; It; ++It)
		{
			if (It->GetWorld()==World && It->GetAsset()==Dummy->MeleeCombat->Profile->HitFXProfile->NiagaraSystem) { FoundFX=true; }
		}
		TestTrue(TEXT("Shared reaction notify creates current impact effect"), FoundFX);
	}
	else { AddError(TEXT("No hit montage instance to validate shared notifies")); }
	if (Anim && Hit)
	{
		Anim->Montage_Stop(0.f, Hit);
		Dummy->GetMesh()->TickAnimation(.01f, false);
		Dummy->GetMesh()->RefreshBoneTransforms();
	}
	TestFalse(TEXT("Ending reaction releases movement lock"), Dummy->MeleeCombat->IsAttackMovementLocked());

	// A smaller independent instance tests lethal overkill without spawning 999 pickups.
	auto* Mortal = World->SpawnActor<AAscendDummyEnemy>(FVector(500,0,100), FRotator::ZeroRotator, Spawn);
	Mortal->DummyProfile = NewObject<UAscendDummyProfile>(Mortal);
	Mortal->DummyProfile->MaxHealth = 150.f;
	Mortal->DispatchBeginPlay();
	const int32 BeforeDeath = CountOrbs();
	Damage(Mortal, UAscendMeleeDamageEffect::StaticClass(), 5000.f);
	TestTrue(TEXT("Dummy retains normal lethal damage handling"), Mortal->IsDead());
	TestEqual(TEXT("Overkill rewards actual 150 HP, not requested 5000"), CountOrbs(), BeforeDeath+1);
	TestEqual(TEXT("Lethal remainder"), Mortal->GetDamageTowardNextOrb(), 50.);
	Mortal->Die(); Damage(Mortal, UAscendRangedDamageEffect::StaticClass(), 100.f);
	TestEqual(TEXT("Death and damage after death do not duplicate drops"), CountOrbs(), BeforeDeath+1);
	TestEqual(TEXT("Per-instance accumulation remains independent"), Dummy->GetDamageTowardNextOrb(), 0.);
	World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
	return true;
}
#endif
