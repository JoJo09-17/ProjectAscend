#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/Dragon/AscendElementalDragon.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Combat/Dragon/AscendDragonAnimInstance.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendRangedProjectile.h"
#include "Combat/AscendMeleeDamageEffect.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "Character/Player/AscendPlayerState.h"
#include "AscendGameplayTags.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "AIController.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
#include "Components/WidgetComponent.h"
#include "UI/AscendAbilitySystemWidget.h"
#include "Energy/AscendEnergyComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/AscendMaterialController.h"
#include "Materials/AscendMaterialControllerComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendDragonCombatTest, "Ascend.Combat.Enemy.ElementalDragon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendDragonCombatTest::RunTest(const FString&)
{
	UClass* Class = LoadClass<AAscendElementalDragon>(nullptr, TEXT("/Game/Blueprints/AI/BP_ElementalDragon.BP_ElementalDragon_C"));
	if (!TestNotNull(TEXT("Placeable dragon Blueprint exists"), Class)) { return false; }
	const FName Name = MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("DragonTestWorld"));
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, Name, GetTransientPackage());
	Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
	FActorSpawnParameters Spawn; Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto* Dragon = World->SpawnActor<AAscendElementalDragon>(Class, FVector(0,0,110), FRotator::ZeroRotator, Spawn);
	Dragon->DispatchBeginPlay();
	auto* Player = World->SpawnActor<AAscendCharacterBase>(FVector(1000,0,110), FRotator::ZeroRotator, Spawn);
	auto* PC = World->SpawnActor<APlayerController>();
	auto* PS = World->SpawnActor<AAscendPlayerState>();
	PC->PlayerState = PS; PC->Possess(Player); Player->DispatchBeginPlay();
	auto* PlayerASC = Player->GetAbilitySystemComponent();
	if (!PlayerASC->GetSet<UAscendAttributeSet>()) { PlayerASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Player)); }
	PlayerASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(), 1000.f);
	PlayerASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), 1000.f);
	auto CountBalls = [&]() { int32 N = 0; for (TActorIterator<AAscendRangedProjectile> It(World); It; ++It) { if (!It->IsActorBeingDestroyed()) { ++N; } } return N; };
	auto DamageDragon = [&](float Amount)
	{
		auto* ASC = Dragon->GetAbilitySystemComponent();
		auto EffectContext = PlayerASC->MakeEffectContext(); EffectContext.AddInstigator(Player, Player);
		auto Spec = PlayerASC->MakeOutgoingSpec(UAscendMeleeDamageEffect::StaticClass(), 1.f, EffectContext);
		Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_Damage, Amount);
		Spec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_DamageMultiplier, 0.f);
		PlayerASC->ApplyGameplayEffectSpecToTarget(*Spec.Data, ASC);
	};
	TestTrue(TEXT("Dragon uses dedicated generic path controller, no humanoid combat AI"), Dragon->GetController() && Dragon->GetController()->GetClass() == AAIController::StaticClass());
	TestNotNull(TEXT("Dragon animation graph initializes"), Cast<UAscendDragonAnimInstance>(Dragon->GetMesh()->GetAnimInstance()));
	TestEqual(TEXT("AbilitySet DA initializes HP"), Dragon->GetAbilitySystemComponent()->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()), 900.f);
	TestEqual(TEXT("Dragon DA is the shared combat profile"), Dragon->MeleeCombat->Profile.Get(), static_cast<UAscendMeleeProfile*>(Dragon->DragonProfile));
	TestTrue(TEXT("Mesh rotation is horizontal yaw, never pitch or roll"), Dragon->GetMesh()->GetRelativeRotation().Equals(FRotator(0,-90,0),.01f));
	TestNotNull(TEXT("Existing world health bar class is configured"), Dragon->WorldHealthBar->GetWidgetClass().Get());
	auto* HealthWidget = NewObject<UAscendAbilitySystemWidget>(GetTransientPackage());
	TestTrue(TEXT("Shared UI binds the enemy ASC"), HealthWidget->InitializeAbilitySystemWidget(Dragon->GetAbilitySystemComponent()));
	TestEqual(TEXT("Health UI starts at configured maximum"), HealthWidget->GetMaxHealth(), 900.f);
	TestTrue(TEXT("Existing energy drop DA is connected"), Dragon->Energy->EnergyProfile && Dragon->Energy->bDropsEnergyOnDeath);
	TestNotNull(TEXT("Shared hit material DA is assigned"), Dragon->MeleeCombat->Profile->HitReactionMaterial.Get());
	Dragon->FindTarget();
	TestEqual(TEXT("Visible player is acquired"), Dragon->DragonTarget.Get(), static_cast<APawn*>(Player));
	TestEqual(TEXT("Acquisition enters alert before attacking"), Dragon->DragonState, EAscendDragonState::Alert);
	Dragon->CancelDragonAction();
	TestEqual(TEXT("No out of range attack"), Dragon->SelectAttack(2500.f, 0.f, 0.), INDEX_NONE);
	const int32 Shot = Dragon->SelectAttack(1000.f, 0.f, 0.);
	if (!TestTrue(TEXT("Midrange picks a projectile"), Shot != INDEX_NONE)) { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); return false; }
	TestTrue(TEXT("Ranged attack starts"), Dragon->BeginAttack(Shot));
	TestTrue(TEXT("Attack locks movement without disabling floor simulation"), Dragon->MeleeCombat->IsAttackMovementLocked() && Dragon->GetCharacterMovement()->MovementMode != MOVE_None);
	auto* OldMontage = Dragon->ActionMontage.Get(); const int32 OldID = Dragon->ActionInstance;
	Dragon->HandleCombatNotify(OldMontage, OldID + 1, EAscendDragonEvent::Release);
	TestEqual(TEXT("Wrong instance cannot release"), CountBalls(), 0);
	Dragon->CancelDragonAction();
	Dragon->HandleCombatNotify(OldMontage, OldID, EAscendDragonEvent::Release);
	TestEqual(TEXT("Cancelled windup cannot release"), CountBalls(), 0);
	TestFalse(TEXT("Cancel releases movement lock"), Dragon->MeleeCombat->IsAttackMovementLocked());
	TestTrue(TEXT("Next ranged attack starts"), Dragon->BeginAttack(Shot));
	Dragon->HandleCombatNotify(OldMontage, OldID, EAscendDragonEvent::Release);
	TestEqual(TEXT("Old callback on same montage cannot affect new instance"), CountBalls(), 0);
	Dragon->HandleCombatNotify(Dragon->ActionMontage, Dragon->ActionInstance, EAscendDragonEvent::Release);
	Dragon->HandleCombatNotify(Dragon->ActionMontage, Dragon->ActionInstance, EAscendDragonEvent::Release);
	TestEqual(TEXT("Release is idempotent"), CountBalls(), 1);
	TestTrue(TEXT("Authored cooldown excludes repeat selection"), Dragon->SelectAttack(1000.f, 0.f, 0.) == INDEX_NONE);
	Dragon->CancelDragonAction();
	for (TActorIterator<AAscendRangedProjectile> It(World); It; ++It) { It->Destroy(); }
	TestTrue(TEXT("Attack starts before hit interruption"), Dragon->BeginAttack(Shot));
	OldMontage = Dragon->ActionMontage; const int32 HitCancelledID = Dragon->ActionInstance;
	DamageDragon(10.f);
	TestTrue(TEXT("Damage uses the shared directional enemy reaction"), Dragon->IsHitReacting());
	TestTrue(TEXT("Real damage starts the shared material controller"), Dragon->IsHitReactionMaterialPlaying());
	if (auto* MID = Dragon->MaterialController->GetDynamicMaterial(0))
	{
		TestTrue(TEXT("Dragon material receives the DA rim color"), MID->K2_GetVectorParameterValue(TEXT("RimColor")).Equals(Dragon->Settings().HitReactionMaterial->EvaluateVectorParameter(TEXT("RimColor"),0.f),.001f));
	}
	else { AddError(TEXT("Dragon hit material has no dynamic instance")); }
	TestEqual(TEXT("Health UI reflects real damage"), HealthWidget->GetCurrentHealth(), 890.f);
	Dragon->UpdateBrain(.016f);
	TestEqual(TEXT("Real GAS damage enters reaction"), Dragon->DragonState, EAscendDragonState::HitReact);
	TestEqual(TEXT("Hit cancels active attack index"), Dragon->ActiveAttack, INDEX_NONE);
	Dragon->HandleCombatNotify(OldMontage, HitCancelledID, EAscendDragonEvent::Release);
	TestEqual(TEXT("Hit reaction prevents pending shot"), CountBalls(), 0);
	TestTrue(TEXT("Cancelling dragon attack preserves shared reaction movement lock"), Dragon->MeleeCombat->IsAttackMovementLocked());
	Dragon->GetMesh()->GetAnimInstance()->Montage_Stop(0.f, Dragon->GetActiveHitMontage());
	Dragon->GetMesh()->TickAnimation(.01f, false);
	Dragon->GetMesh()->RefreshBoneTransforms();
	TestFalse(TEXT("Shared hit completion clears active reaction"), Dragon->IsHitReacting());
	TestFalse(TEXT("Shared hit completion releases movement"), Dragon->MeleeCombat->IsAttackMovementLocked());
	Dragon->CancelDragonAction();
	TestTrue(TEXT("Melee starts"), Dragon->BeginAttack(0));
	Dragon->GetMesh()->TickAnimation(.6f, false); Dragon->GetMesh()->RefreshBoneTransforms();
	Player->SetActorLocation(Dragon->HitLocation());
	const float Before = PlayerASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
	Dragon->HandleCombatNotify(Dragon->ActionMontage, Dragon->ActionInstance, EAscendDragonEvent::DamageOpen);
	Dragon->TraceMelee(); Dragon->TraceMelee();
	TestEqual(TEXT("Bone sweep damages player once per attack including elemental attack bonus"), PlayerASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()), Before - Dragon->Settings().Attacks[0].Damage * Dragon->Elements->GetAttackMultiplier());
	Dragon->CancelDragonAction();
	TestFalse(TEXT("Cancellation clears damage window"), Dragon->bDamageOpen);
	Dragon->BeginReturn();
	TestNull(TEXT("Returning clears target"), Dragon->DragonTarget.Get());
	TestEqual(TEXT("Return state is explicit"), Dragon->DragonState, EAscendDragonState::ReturnHome);
	Dragon->UpdateBrain(.016f);
	TestEqual(TEXT("At home settles into idle"), Dragon->DragonState, EAscendDragonState::Idle);
	Dragon->DragonTarget = Player;
	Player->SetActorLocation(FVector(1000,0,110));
	Dragon->BeginAttack(Shot);
	OldMontage = Dragon->ActionMontage; const int32 DeadID = Dragon->ActionInstance;
	DamageDragon(10000.f);
	TestTrue(TEXT("Lethal damage uses normal death path"), Dragon->IsDead());
	TestFalse(TEXT("Death hides the health bar"), Dragon->WorldHealthBar->IsVisible());
	TestEqual(TEXT("Death owns the state machine"), Dragon->DragonState, EAscendDragonState::Dead);
	TestFalse(TEXT("Death clears melee damage window"), Dragon->bDamageOpen);
	TestEqual(TEXT("Death disables movement"), Dragon->GetCharacterMovement()->MovementMode, MOVE_None);
	Dragon->HandleCombatNotify(OldMontage, DeadID, EAscendDragonEvent::Release);
	TestEqual(TEXT("Death suppresses old release"), CountBalls(), 0);
	TestFalse(TEXT("Dead dragon cannot attack"), Dragon->BeginAttack(Shot));
	TestFalse(TEXT("Corpse retains authored animation instead of ragdoll"), Dragon->GetMesh()->IsSimulatingPhysics());
	World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendDragonFlightTest, "Ascend.Combat.Enemy.ElementalDragonFlight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendDragonFlightTest::RunTest(const FString&)
{
	UClass* Class=LoadClass<AAscendElementalDragon>(nullptr,TEXT("/Game/Blueprints/AI/BP_ElementalDragon.BP_ElementalDragon_C"));
	if (!TestNotNull(TEXT("Dragon Blueprint"),Class)) { return false; }
	FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("DragonFlightWorld")),GetTransientPackage());
	Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
	FActorSpawnParameters Spawn; Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	auto MakeBox=[&](FVector Position,FVector Extent)
	{
		auto* Actor=World->SpawnActor<AActor>(); auto* Box=NewObject<UBoxComponent>(Actor);
		Actor->AddInstanceComponent(Box); Actor->SetRootComponent(Box); Box->SetBoxExtent(Extent);
		Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics); Box->SetCollisionObjectType(ECC_WorldStatic); Box->SetCollisionResponseToAllChannels(ECR_Block);
		Box->RegisterComponent(); Actor->SetActorLocation(Position); return Actor;
	};
	MakeBox(FVector(0,0,-50),FVector(10000,10000,50));
	auto* Dragon=World->SpawnActor<AAscendElementalDragon>(Class,FVector(0,0,112),FRotator::ZeroRotator,Spawn);
	Dragon->DispatchBeginPlay();
	auto* Profile=DuplicateObject<UAscendDragonProfile>(Dragon->DragonProfile,Dragon);
	Dragon->DragonProfile=Profile; Dragon->MeleeCombat->Profile=Profile;
	Profile->FlightDuration=30.f; Profile->FlightCooldown=100.f;
	auto* Player=World->SpawnActor<ACharacter>(FVector(1000,0,100),FRotator::ZeroRotator,Spawn);
	auto* PC=World->SpawnActor<APlayerController>(); PC->PlayerState=World->SpawnActor<AAscendPlayerState>(); PC->Possess(Player); Player->DispatchBeginPlay();
	Dragon->DragonTarget=Player; Dragon->LastSeenLocation=Player->GetActorLocation();
	Dragon->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	auto* Ceiling=MakeBox(FVector(0,0,340),FVector(200,200,20));
	TestFalse(TEXT("Low ceiling prevents takeoff"),Dragon->BeginTakeOff()); Ceiling->SetActorEnableCollision(false); Ceiling->Destroy();
	TestTrue(TEXT("Flight enabled on DA"),Profile->bEnableFlight);
	TestTrue(TEXT("Flight target is player controlled"),Dragon->IsTargetAlive());
	TestTrue(TEXT("Flight fixture is grounded"),Dragon->GetCharacterMovement()->IsMovingOnGround());
	TestTrue(TEXT("Flight fixture has no ceiling after removal"),Dragon->IsFlightPathClear(Dragon->GetActorLocation(),Dragon->GetActorLocation()+FVector(0,0,Profile->FlightHeight)));
	TestTrue(TEXT("Clear space allows takeoff"),Dragon->BeginTakeOff());
	TestEqual(TEXT("Takeoff state"),Dragon->DragonState,EAscendDragonState::TakingOff);
	TestFalse(TEXT("Takeoff animation permits capsule ascent"),Dragon->MeleeCombat->IsAttackMovementLocked());
	TestEqual(TEXT("Air selects flying reaction through shared enemy path"),Dragon->SelectHitReaction(Player->GetActorLocation()),Profile->AirHitMontage.Get());
	// Advance the actual movement/animation components, not synthetic position teleports.
	auto Tick=[&](float Seconds)
	{
		for (int32 I=0;I<FMath::CeilToInt(Seconds*60.f);++I)
		{
			Dragon->Tick(1.f/60.f);
			Dragon->GetCharacterMovement()->TickComponent(1.f/60.f,LEVELTICK_All,nullptr);
			Dragon->GetMesh()->TickAnimation(1.f/60.f,false); Dragon->GetMesh()->RefreshBoneTransforms();
		}
	};
	Tick(3.f);
	TestTrue(TEXT("Takeoff moves the capsule above ground"),Dragon->GetActorLocation().Z>240.f);
	TestTrue(TEXT("Flight survives takeoff montage completion"),Dragon->bAirborne && Dragon->DragonState!=EAscendDragonState::TakingOff);
	Dragon->CancelDragonAction();
	const int32 AirAttack=Dragon->SelectAttack(900.f,0.f,1000.);
	if (TestTrue(TEXT("Air attack is configured"),AirAttack!=INDEX_NONE))
	{
		TestTrue(TEXT("Flight cannot select a ground attack"),Profile->Attacks[AirAttack].bAirOnly);
		TestFalse(TEXT("Ground attack cannot start while flying"),Dragon->BeginAttack(0));
		TestTrue(TEXT("Aerial attack starts"),Dragon->BeginAttack(AirAttack));
		auto* Old=Dragon->ActionMontage.Get(); const int32 OldID=Dragon->ActionInstance;
		Dragon->HandleDamageReaction(Player);
		Dragon->UpdateBrain(.016f);
		TestTrue(TEXT("Air hit keeps flying physics"),Dragon->bAirborne && Dragon->GetCharacterMovement()->MovementMode==MOVE_Flying);
		TestTrue(TEXT("Air hit owns movement lock"),Dragon->MeleeCombat->IsAttackMovementLocked());
		Dragon->HandleCombatNotify(Old,OldID,EAscendDragonEvent::Release);
		int32 Balls=0; for (TActorIterator<AAscendRangedProjectile> It(World);It;++It) { if (!It->IsActorBeingDestroyed()) { ++Balls; } }
		TestEqual(TEXT("Interrupted air shot cannot release"),Balls,0);
		Tick(2.f);
		TestFalse(TEXT("Air hit recovery releases shared lock"),Dragon->MeleeCombat->IsAttackMovementLocked());
	}
	Dragon->BeginReturn();
	TestTrue(TEXT("Lost target requests landing before ground return"),Dragon->bWantsLanding && Dragon->bAirborne);
	Tick(8.f);
	TestFalse(TEXT("Landing returns to ground movement"),Dragon->bAirborne);
	TestFalse(TEXT("Landing leaves no movement lock"),Dragon->MeleeCombat->IsAttackMovementLocked());
	TestTrue(TEXT("Landing does not embed capsule below floor"),Dragon->GetActorLocation().Z>=109.f);
	Dragon->CancelDragonAction(); Dragon->DragonTarget=Player; Dragon->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	TestTrue(TEXT("Can take off after a completed landing"),Dragon->BeginTakeOff()); Tick(2.f);
	Dragon->Die();
	TestEqual(TEXT("Air death falls instead of suspending corpse"),Dragon->DragonState,EAscendDragonState::DyingAir);
	TestEqual(TEXT("Dead airborne capsule uses gravity"),Dragon->GetCharacterMovement()->MovementMode,MOVE_Falling);
	Tick(3.f);
	TestFalse(TEXT("Dead dragon lands"),Dragon->bAirborne);
	TestEqual(TEXT("Landing ends air death"),Dragon->DragonState,EAscendDragonState::Dead);
	TestFalse(TEXT("Dead dragon cannot fly again"),Dragon->BeginTakeOff());
	World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
	return true;
}
#endif
