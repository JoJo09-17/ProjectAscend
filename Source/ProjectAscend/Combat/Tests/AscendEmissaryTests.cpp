#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/Emissary/AscendElementalEmissary.h"
#include "Combat/Emissary/AscendEmissaryAnimInstance.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendMeleeDamageEffect.h"
#include "Combat/AscendRangedProjectile.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Character/Player/AscendPlayerState.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AscendGameplayTags.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/WidgetComponent.h"
#include "Components/BoxComponent.h"
#include "Materials/AscendMaterialControllerComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "AIController.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "UI/AscendAbilitySystemWidget.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendEmissaryTest,"Ascend.Combat.Enemy.ElementalEmissary",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendEmissaryTest::RunTest(const FString&)
{
	FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("EmissaryTests")),GetTransientPackage());
	Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
	FActorSpawnParameters Spawn; Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto* Hero=World->SpawnActor<AAscendCharacterBase>(FVector(900,0,100),FRotator::ZeroRotator,Spawn);
	auto* PC=World->SpawnActor<APlayerController>(); PC->PlayerState=World->SpawnActor<AAscendPlayerState>(); PC->Possess(Hero); Hero->DispatchBeginPlay();
	auto* HeroASC=Hero->GetAbilitySystemComponent();
	if (!HeroASC->GetSet<UAscendAttributeSet>()) { HeroASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Hero)); }
	HeroASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(),1000); HeroASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(),1000);
	int32 Variant=0;
	for (const TCHAR* Name:{TEXT("Wind"),TEXT("Thunder"),TEXT("Water"),TEXT("Fire"),TEXT("Earth")})
	{
		UClass* Class=LoadClass<AAscendElementalEmissary>(nullptr,*FString::Printf(TEXT("/Game/Blueprints/AI/Emissaries/BP_Emissary_%s.BP_Emissary_%s_C"),Name,Name));
		if (!TestNotNull(TEXT("Five placeable blueprints exist"),Class)) { continue; }
		auto* Enemy=World->SpawnActor<AAscendElementalEmissary>(Class,FVector(0,0,100),FRotator::ZeroRotator,Spawn); Enemy->DispatchBeginPlay(); Enemy->SetActorTickEnabled(false);
		Enemy->EmissaryProfile=DuplicateObject(Enemy->EmissaryProfile,Enemy); Enemy->MeleeCombat->Profile=Enemy->EmissaryProfile;
		TestEqual(TEXT("Shared elemental affinity initialized"),Enemy->Elements->GetElement(),static_cast<EAscendElement>(++Variant));
		TestTrue(TEXT("No competing humanoid AI"),Enemy->GetController() && Enemy->GetController()->GetClass()==AAIController::StaticClass());
		TestNotNull(TEXT("Native animation graph bound"),Cast<UAscendEmissaryAnimInstance>(Enemy->GetMesh()->GetAnimInstance()));
		TestNotNull(TEXT("Shared health widget configured"),Enemy->WorldHealthBar->GetWidgetClass().Get());
		TestTrue(TEXT("Mesh stays upright"),Enemy->GetMesh()->GetRelativeRotation().Equals(FRotator(0,-90,0),.01f));
		const float Health=Enemy->GetAbilitySystemComponent()->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
		TestTrue(TEXT("HP initialized by AbilitySet DA"),Health>=320.f);
		auto* UI=NewObject<UAscendAbilitySystemWidget>(); UI->InitializeAbilitySystemWidget(Enemy->GetAbilitySystemComponent()); TestEqual(TEXT("UI reads actual HP"),UI->GetCurrentHealth(),Health);
		Hero->SetActorLocation(FVector(900,0,100)); Enemy->FindTarget(); TestEqual(TEXT("Acquires player"),Enemy->Target.Get(),static_cast<APawn*>(Hero)); TestEqual(TEXT("Enters alert"),Enemy->State,EAscendEmissaryState::Alert);
		Enemy->CancelAction(); TestFalse(TEXT("Alert cancellation unlocks"),Enemy->MeleeCombat->IsAttackMovementLocked());
		TestEqual(TEXT("Too far chooses no attack"),Enemy->SelectAttack(3000,0,100),INDEX_NONE);
		TestTrue(TEXT("Close range selects melee"),Enemy->SelectAttack(160,0,100)!=INDEX_NONE);
		const int32 Spell=Enemy->SelectAttack(900,0,100); TestEqual(TEXT("Spell is ranged entry"),Spell,2);
		auto Count=[&]() { int32 N=0;for (TActorIterator<AAscendRangedProjectile> It(World);It;++It) { if (!It->IsActorBeingDestroyed() && It->GetOwner()==Enemy) { ++N; } }return N; };
		TestTrue(TEXT("Starts spell montage"),Enemy->BeginAttack(Spell)); TestEqual(TEXT("Spell windup state"),Enemy->State,EAscendEmissaryState::SpellWindup);
		TestTrue(TEXT("Spell locks movement while preserving floor physics"),Enemy->MeleeCombat->IsAttackMovementLocked() && Enemy->GetCharacterMovement()->MovementMode!=MOVE_None);
		auto* Montage=Enemy->Action.Get(); const int32 OldID=Enemy->ActionInstance;
		Enemy->HandleCombatNotify(Montage,OldID+1,EAscendEmissaryEvent::Release,0); TestEqual(TEXT("Stale instance cannot release"),Count(),0);
		Enemy->HandleCombatNotify(Montage,OldID,EAscendEmissaryEvent::Release,99); TestEqual(TEXT("Unconfigured release index rejected"),Count(),0);
		Enemy->HandleCombatNotify(Montage,OldID,EAscendEmissaryEvent::CastStart,0); TestEqual(TEXT("Cast state follows notify"),Enemy->State,EAscendEmissaryState::SpellCast);
		Enemy->HandleCombatNotify(Montage,OldID,EAscendEmissaryEvent::Release,0); const int32 Fan=Enemy->Settings().Attacks[2].FanCount;
		TestEqual(TEXT("First release uses configured fan count"),Count(),Fan);
		for (int32 Frame=0;Frame<10;++Frame)
		{
			for (TActorIterator<AAscendRangedProjectile> It(World);It;++It)
			{
				if (It->GetOwner()==Enemy && !It->IsActorBeingDestroyed())
				{ It->FindComponentByClass<UProjectileMovementComponent>()->TickComponent(1.f/120.f,LEVELTICK_All,nullptr); }
			}
		}
		TestEqual(TEXT("Fan projectiles survive movement without colliding with one another"),Count(),Fan);
		Enemy->HandleCombatNotify(Montage,OldID,EAscendEmissaryEvent::Release,0); TestEqual(TEXT("Duplicate release harmless"),Count(),Fan);
		Enemy->CancelAction(); Enemy->HandleCombatNotify(Montage,OldID,EAscendEmissaryEvent::Release,1); TestEqual(TEXT("Cancel prevents pending burst"),Count(),Fan);
		Enemy->BeginAttack(Spell); Enemy->HandleCombatNotify(Montage,OldID,EAscendEmissaryEvent::Release,0); TestEqual(TEXT("Old same-asset callback cannot affect new cast"),Count(),Fan);
		const int32 CurrentID=Enemy->ActionInstance;
		auto Damage=[&](float Amount)
		{
			auto C=HeroASC->MakeEffectContext(); C.AddInstigator(Hero,Hero);
			auto Spec=HeroASC->MakeOutgoingSpec(UAscendMeleeDamageEffect::StaticClass(),1.f,C);
			Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_Damage,Amount); Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_DamageMultiplier,0);
			HeroASC->ApplyGameplayEffectSpecToTarget(*Spec.Data,Enemy->GetAbilitySystemComponent());
		};
		Damage(10); TestTrue(TEXT("Real GAS damage interrupts casting"),Enemy->IsHitReacting()); TestTrue(TEXT("Damage starts material controller"),Enemy->IsHitReactionMaterialPlaying());
		Enemy->HandleCombatNotify(Montage,CurrentID,EAscendEmissaryEvent::Release,0); TestEqual(TEXT("Hit interruption rejects pending release"),Count(),Fan);
		Enemy->UpdateBrain(.01f); TestEqual(TEXT("Brain enters hit state"),Enemy->State,EAscendEmissaryState::HitReact);
		Enemy->MaterialController->AdvanceControllers(.1f); Damage(10);
		auto* MID=Cast<UMaterialInstanceDynamic>(Enemy->GetMesh()->GetMaterial(0));
		if (TestNotNull(TEXT("Private hit MID created"),MID)) { TestTrue(TEXT("Every damage restarts shared rim flash"),MID->K2_GetScalarParameterValue(TEXT("RimIntensity"))>5.9f); }
		Enemy->GetMesh()->GetAnimInstance()->Montage_Stop(0.f,Enemy->GetActiveHitMontage()); Enemy->GetMesh()->TickAnimation(.01f,false); Enemy->GetMesh()->RefreshBoneTransforms(); Enemy->UpdateBrain(.01f);
		TestFalse(TEXT("Shared hit montage completion clears reaction"),Enemy->IsHitReacting());
		TestFalse(TEXT("Hit recovery releases movement lock"),Enemy->MeleeCombat->IsAttackMovementLocked());
		Enemy->CancelAction(); Enemy->Target=Hero; Hero->SetActorLocation(Enemy->GetMesh()->GetSocketLocation(TEXT("Hand_L")));
		TestTrue(TEXT("Melee starts after hit"),Enemy->BeginAttack(0));
		const float HP=HeroASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
		Enemy->HandleCombatNotify(Enemy->Action,Enemy->ActionInstance,EAscendEmissaryEvent::DamageOpen,0); Enemy->SweepMelee();
		TestEqual(TEXT("Bone sweep damages once including affinity"),HeroASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()),HP-Enemy->Settings().Attacks[0].MeleeDamage*Enemy->Elements->GetAttackMultiplier());
		Enemy->CancelAction(); TestFalse(TEXT("Cancel clears melee window"),Enemy->bDamageOpen);
		Hero->SetActorLocation(FVector(900,0,100));
		auto* Wall=World->SpawnActor<AActor>();auto* Box=NewObject<UBoxComponent>(Wall);Wall->SetRootComponent(Box);Box->SetBoxExtent(FVector(20,300,250));Box->SetCollisionProfileName(TEXT("BlockAll"));Box->RegisterComponent();Wall->SetActorLocation(FVector(450,0,100));
		TestFalse(TEXT("Wall prevents spell start"),Enemy->BeginAttack(2));Wall->Destroy();
		Enemy->BeginReturn(); TestNull(TEXT("Return clears target"),Enemy->Target.Get()); TestFalse(TEXT("Return releases lock"),Enemy->MeleeCombat->IsAttackMovementLocked());
		Enemy->Target=Hero; Enemy->BeginAttack(2);const int32 DeathID=Enemy->ActionInstance;Enemy->Die();Enemy->HandleCombatNotify(Montage,DeathID,EAscendEmissaryEvent::Release,0);
		TestEqual(TEXT("Death stops state machine"),Enemy->State,EAscendEmissaryState::Dead); TestEqual(TEXT("No release after death"),Count(),Fan);
		TestFalse(TEXT("Death hides health bar"),Enemy->WorldHealthBar->IsVisible());TestFalse(TEXT("Authored death avoids ragdoll"),Enemy->GetMesh()->IsSimulatingPhysics());
		// Released shots outlive their caster; isolate each variant's visibility traces.
		for (TActorIterator<AAscendRangedProjectile> It(World);It;++It) { if (It->GetOwner()==Enemy) { It->Destroy(); } }
		Enemy->Destroy();
	}
	World->DestroyWorld(false);GEngine->DestroyWorldContext(World);return true;
}
#endif
