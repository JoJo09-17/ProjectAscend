#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/AscendCameraShake.h"
#include "Combat/AscendCombatFeedbackComponent.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Camera/PlayerCameraManager.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AscendGameplayTags.h"
#include "Combat/AscendMeleeDamageEffect.h"
#include "Combat/AscendMeleeAbility.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Player/AscendPlayerController.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendCombatFeedbackTest, "Ascend.Combat.Feedback.Impulse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendCombatFeedbackTest::RunTest(const FString& Parameters)
{
	// The impulse curve itself: displacement, directional kick, and an envelope that
	// reaches exactly zero so the camera never snaps back from a leftover offset.
	// Kick-only pattern keeps the directional and decay assertions deterministic.
	UAscendCameraShakePattern* Pattern = NewObject<UAscendCameraShakePattern>();
	Pattern->Duration = .2f;
	Pattern->Frequency = 20.f;
	Pattern->LocationAmplitude = 0.f;
	Pattern->RotationAmplitude = 0.f;
	Pattern->Falloff = 2.5f;
	Pattern->KickAmplitude = 5.f;
	Pattern->KickRotation = .4f;
	Pattern->KickDirection = FVector(0, 0, -1);
	Pattern->StartShakePattern(FCameraShakePatternStartParams());
	TestFalse(TEXT("A fresh impulse is still running"), Pattern->IsFinished());

	FCameraShakePatternUpdateParams UpdateParams;
	UpdateParams.DeltaTime = .02f;
	FCameraShakePatternUpdateResult Result;
	Pattern->UpdateShakePattern(UpdateParams, Result);
	TestTrue(TEXT("The kick follows its configured direction"), Result.Location.Z < 0.f);
	TestTrue(TEXT("The kick starts near its full amplitude"), Result.Location.Z > -Pattern->KickAmplitude);
	TestTrue(TEXT("The kick also tips the camera"), Result.Rotation.Pitch > 0.f);

	FCameraShakePatternUpdateResult SecondResult;
	Pattern->UpdateShakePattern(UpdateParams, SecondResult);
	TestTrue(TEXT("The kick decays over the impulse"), SecondResult.Location.Size() < Result.Location.Size());

	int32 Steps = 0;
	while (!Pattern->IsFinished() && Steps++ < 100)
	{
		Pattern->UpdateShakePattern(UpdateParams, Result);
	}
	TestTrue(TEXT("The impulse ends with its duration"), Pattern->IsFinished());
	TestTrue(TEXT("The envelope reaches zero instead of snapping back"), Result.Location.IsNearlyZero(.01f) && Result.Rotation.IsNearlyZero(.01f));

	// Noise-only pattern: the perlin layer must displace and tilt the camera on its own.
	UAscendCameraShakePattern* NoisePattern = NewObject<UAscendCameraShakePattern>();
	NoisePattern->Duration = .2f;
	NoisePattern->Frequency = 20.f;
	NoisePattern->LocationAmplitude = 10.f;
	NoisePattern->RotationAmplitude = 1.f;
	NoisePattern->KickAmplitude = 0.f;
	NoisePattern->StartShakePattern(FCameraShakePatternStartParams());
	NoisePattern->UpdateShakePattern(UpdateParams, Result);
	TestTrue(TEXT("The noise layer displaces the camera"), Result.Location.Size() > 0.f);
	TestTrue(TEXT("The noise layer tilts the camera"), !Result.Rotation.IsNearlyZero());

	// The shake class must own the impulse pattern and refresh instead of stacking.
	UAscendCombatCameraShake* ShakeInstance = NewObject<UAscendCombatCameraShake>();
	TestNotNull(TEXT("The shake owns an impulse pattern"), ShakeInstance->GetImpulsePattern());
	TestTrue(TEXT("Repeated hits refresh one shake instead of stacking"), ShakeInstance->bSingleInstance);

	// Component wiring: impulses are local cosmetics, so only a resolved local
	// controller may play them.
	const FName WorldName = MakeUniqueObjectName(nullptr, UWorld::StaticClass(), TEXT("FeedbackWorld"), EUniqueObjectNameOptions::GloballyUnique);
	FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, WorldName, GetTransientPackage());
	WorldContext.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());
	World->SetBegunPlay(true);

	AAscendCharacterBase* Hero = World->SpawnActor<AAscendCharacterBase>(FVector::ZeroVector, FRotator::ZeroRotator);
	AAscendPlayerController* Controller = World->SpawnActor<AAscendPlayerController>();
	TestNotNull(TEXT("A spawned character owns a combat feedback component"), Hero->CombatFeedback.Get());
	if (!Hero->CombatFeedback) { return false; }

	// An enemy has no local controller, so nothing may play for it.
	AAscendEnemyCharacter* Enemy = World->SpawnActor<AAscendEnemyCharacter>(FVector(200, 0, 0), FRotator::ZeroRotator);
	Enemy->CombatFeedback->PlayHitLanded(FVector::ForwardVector);
	TestEqual(TEXT("A character without a local controller plays no impulse"), Enemy->CombatFeedback->GetPlayedImpulseCount(), 0);

	// A character with no controller at all is the negative case that matters: the
	// enemy above stays silent. A possessed character resolves its own controller.
	Controller->Possess(Hero);
	TestNotNull(TEXT("A possessed character resolves an impulse controller"), Hero->CombatFeedback->GetImpulseController());
	Hero->CombatFeedback->PlayHitLanded(FVector::ForwardVector);
	TestEqual(TEXT("A possessed character plays its impulse"), Hero->CombatFeedback->GetPlayedImpulseCount(), 1);
	TestTrue(TEXT("A local controller allocates a rumble handle"), Hero->CombatFeedback->GetActiveRumbleHandle() != 0);
	Hero->CombatFeedback->PlayImpulse(FAscendFeedbackImpulse(), FVector::ForwardVector, 0.f);
	TestEqual(TEXT("A zero scale never plays an impulse"), Hero->CombatFeedback->GetPlayedImpulseCount(), 1);

	// Camera shake needs the camera manager; the standalone test world does not build
	// one, so spawn it through the controller, which also sets its owner.
	Controller->SpawnPlayerCameraManager();
	APlayerCameraManager* CameraManager = Controller->PlayerCameraManager;
	TestNotNull(TEXT("The local controller owns a camera manager"), CameraManager);
	TestTrue(TEXT("The camera manager keeps resolving the impulse controller"), Hero->CombatFeedback->GetImpulseController() == Controller);

	// Each shake assertion reads the impulse that was just played.
	Hero->CombatFeedback->PlayHitLanded(FVector::ForwardVector);
	UAscendCombatCameraShake* HitShake = Hero->CombatFeedback->GetActiveShake();
	TestNotNull(TEXT("A landed hit starts an impulse shake"), HitShake);
	const UAscendCameraShakePattern* HitPattern = HitShake ? HitShake->GetImpulsePattern() : nullptr;
	TestNotNull(TEXT("The started shake exposes its impulse pattern"), HitPattern);
	if (HitPattern)
	{
		TestEqual(TEXT("The shake uses the hit-landed duration"), HitPattern->Duration, Hero->CombatFeedback->HitLanded.ShakeDuration);
		TestEqual(TEXT("The shake uses the hit-landed amplitude"), HitPattern->LocationAmplitude, Hero->CombatFeedback->HitLanded.ShakeLocationAmplitude);
		TestEqual(TEXT("The shake uses the hit-landed frequency"), HitPattern->Frequency, Hero->CombatFeedback->HitLanded.ShakeFrequency);
		TestTrue(TEXT("The kick direction is a unit vector in camera space"), HitPattern->KickDirection.IsNormalized());
	}

	Hero->CombatFeedback->PlayDeath();
	UAscendCombatCameraShake* DeathShake = Hero->CombatFeedback->GetActiveShake();
	const UAscendCameraShakePattern* DeathPattern = DeathShake ? DeathShake->GetImpulsePattern() : nullptr;
	TestNotNull(TEXT("A death impulse keeps a shake pattern"), DeathPattern);
	if (DeathPattern)
	{
		TestEqual(TEXT("A death impulse reconfigures the shake"), DeathPattern->LocationAmplitude, Hero->CombatFeedback->Death.ShakeLocationAmplitude);
		TestTrue(TEXT("Death shakes harder than a landed hit"), DeathPattern->LocationAmplitude > Hero->CombatFeedback->HitLanded.ShakeLocationAmplitude);
	}
	TestEqual(TEXT("Landed hit and death both counted"), Hero->CombatFeedback->GetPlayedImpulseCount(), 3);

	// A weaker impulse right after a stronger one must still drive the shake, which is
	// what a light hit during a heavy impact looks like.
	Hero->CombatFeedback->PlayHitLanded(FVector::ForwardVector);
	UAscendCombatCameraShake* RepeatedShake = Hero->CombatFeedback->GetActiveShake();
	const UAscendCameraShakePattern* RepeatedPattern = RepeatedShake ? RepeatedShake->GetImpulsePattern() : nullptr;
	TestNotNull(TEXT("A weaker impulse after a stronger one still drives a shake"), RepeatedPattern);
	if (RepeatedPattern)
	{
		TestEqual(TEXT("A weaker impulse reconfigures the shake back down"), RepeatedPattern->LocationAmplitude, Hero->CombatFeedback->HitLanded.ShakeLocationAmplitude);
	}

	// End to end: damage resolved through the attribute set must reach the victim's
	// impulse without any caller remembering to fire one. The victim is an enemy
	// character because enemies own an ability system component directly.
	AAscendEnemyCharacter* Victim = World->SpawnActor<AAscendEnemyCharacter>(FVector(0, 300, 0), FRotator::ZeroRotator);
	if (AController* VictimAIController = Victim->GetController()) { VictimAIController->UnPossess(); }
	UAbilitySystemComponent* VictimASC = Victim->GetAbilitySystemComponent();
	// A spawned character only receives attributes from its ability set, which is
	// authored on a blueprint, so this test adds the attribute set explicitly.
	VictimASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Victim));
	Controller->Possess(Victim);
	VictimASC->InitAbilityActorInfo(Victim, Victim);
	VictimASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(), 100.f);
	VictimASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(), 100.f);

	AAscendEnemyCharacter* Attacker = World->SpawnActor<AAscendEnemyCharacter>(FVector(300, 0, 0), FRotator::ZeroRotator);
	UAbilitySystemComponent* AttackerASC = Attacker->GetAbilitySystemComponent();
	TestNotNull(TEXT("The victim exposes an ability system component"), VictimASC);
	TestNotNull(TEXT("The attacker exposes an ability system component"), AttackerASC);
	TestNotNull(TEXT("The victim resolves an impulse controller"), Victim->CombatFeedback->GetImpulseController());
	if (VictimASC && AttackerASC)
	{
		AttackerASC->InitAbilityActorInfo(Attacker, Attacker);
		FGameplayEffectContextHandle Context = AttackerASC->MakeEffectContext();
		Context.AddInstigator(Attacker, Attacker);
		FGameplayEffectSpecHandle DamageSpec = AttackerASC->MakeOutgoingSpec(UAscendMeleeDamageEffect::StaticClass(), 1.f, Context);
		TestTrue(TEXT("A damage spec can be built"), DamageSpec.IsValid());
		if (DamageSpec.IsValid())
		{
			DamageSpec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_Damage, 5.f);
			DamageSpec.Data->SetSetByCallerMagnitude(AscendGameplayTags::SetByCaller_DamageMultiplier, 1.f);
			const int32 CountBeforeDamage = Victim->CombatFeedback->GetPlayedImpulseCount();
			const float HealthBefore = VictimASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
			AttackerASC->ApplyGameplayEffectSpecToTarget(*DamageSpec.Data, VictimASC);
			TestTrue(TEXT("The applied damage reduces health"), VictimASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()) < HealthBefore);
			TestEqual(TEXT("Resolved damage plays exactly one victim impulse"), Victim->CombatFeedback->GetPlayedImpulseCount(), CountBeforeDamage + 1);
		}
	}

	// Finisher gating: the last light stage owns a stronger impulse, and it may only play
	// when a hit was actually confirmed. This drives the same entry point TraceBlade uses.
	AAscendEnemyCharacter* Fighter = World->SpawnActor<AAscendEnemyCharacter>(FVector(0, 600, 0), FRotator::ZeroRotator);
	if (AController* FighterAIController = Fighter->GetController()) { FighterAIController->UnPossess(); }
	Controller->Possess(Fighter);
	UAscendMeleeProfile* SaberProfile = LoadObject<UAscendMeleeProfile>(nullptr, TEXT("/Game/Combat/Melee/Profiles/DA_Saber_Manny.DA_Saber_Manny"));
	TestNotNull(TEXT("The saber profile loads"), SaberProfile);
	TestNotNull(TEXT("The finisher attacker resolves an impulse controller"), Fighter->CombatFeedback->GetImpulseController());
	if (SaberProfile)
	{
		UAscendMeleeCombatComponent* FighterCombat = Fighter->MeleeCombat.Get();
		FighterCombat->Profile = DuplicateObject<UAscendMeleeProfile>(SaberProfile, Fighter);
		FighterCombat->Character = Fighter;
		FighterCombat->ActiveAbility = NewObject<UAscendMeleeAbility>(Fighter); // Lets a damage window open.
		FighterCombat->bCurrentAttackIsFinisher = true;
		FighterCombat->bFinisherFeedbackPlayed = false;
		FighterCombat->CurrentAttack.HitFeedbackScale = 1.f;
		const FVector Impact = Fighter->GetActorLocation() + FVector(100, 0, 0);

		// A whiffed swing plays nothing, on the finisher stage included.
		const int32 CountBeforeWhiff = Fighter->CombatFeedback->GetPlayedImpulseCount();
		FighterCombat->TraceBlade(FTransform(FVector(0, 0, 50000)), FTransform(FVector(100, 0, 50000)));
		TestEqual(TEXT("A whiffed finisher plays no impulse"), Fighter->CombatFeedback->GetPlayedImpulseCount(), CountBeforeWhiff);

		// A confirmed hit plays the finisher impulse.
		FighterCombat->PlayHitLandedFeedback(Impact);
		TestEqual(TEXT("A confirmed finisher hit plays exactly one impulse"), Fighter->CombatFeedback->GetPlayedImpulseCount(), CountBeforeWhiff + 1);
		const UAscendCameraShakePattern* FinisherPattern = Fighter->CombatFeedback->GetActiveShake() ? Fighter->CombatFeedback->GetActiveShake()->GetImpulsePattern() : nullptr;
		TestNotNull(TEXT("The finisher impulse drives a shake"), FinisherPattern);
		if (FinisherPattern)
		{
			TestEqual(TEXT("The last stage uses the finisher impulse"), FinisherPattern->LocationAmplitude, Fighter->CombatFeedback->FinisherHitLanded.ShakeLocationAmplitude);
			TestTrue(TEXT("The finisher rumbles harder than a normal hit"), Fighter->CombatFeedback->FinisherHitLanded.RumbleIntensity > Fighter->CombatFeedback->HitLanded.RumbleIntensity);
			TestTrue(TEXT("The finisher rumble lasts longer than a normal hit"), Fighter->CombatFeedback->FinisherHitLanded.RumbleDuration > Fighter->CombatFeedback->HitLanded.RumbleDuration);
		}

		// A second target inside the same damage window falls back to the normal impulse.
		FighterCombat->PlayHitLandedFeedback(Impact);
		const UAscendCameraShakePattern* SecondPattern = Fighter->CombatFeedback->GetActiveShake() ? Fighter->CombatFeedback->GetActiveShake()->GetImpulsePattern() : nullptr;
		TestNotNull(TEXT("A second target in the same window still plays an impulse"), SecondPattern);
		if (SecondPattern)
		{
			TestEqual(TEXT("Only the first confirmed hit in a window uses the finisher impulse"), SecondPattern->LocationAmplitude, Fighter->CombatFeedback->HitLanded.ShakeLocationAmplitude);
		}

		// The next damage window is a new strike, so it re-arms the finisher impulse.
		FighterCombat->BeginDamageWindow(nullptr);
		TestFalse(TEXT("A new damage window re-arms the finisher impulse"), FighterCombat->bFinisherFeedbackPlayed);
		FighterCombat->PlayHitLandedFeedback(Impact);
		const UAscendCameraShakePattern* RearmedPattern = Fighter->CombatFeedback->GetActiveShake() ? Fighter->CombatFeedback->GetActiveShake()->GetImpulsePattern() : nullptr;
		TestNotNull(TEXT("A re-armed window plays the finisher impulse again"), RearmedPattern);
		if (RearmedPattern)
		{
			TestEqual(TEXT("The re-armed window uses the finisher impulse"), RearmedPattern->LocationAmplitude, Fighter->CombatFeedback->FinisherHitLanded.ShakeLocationAmplitude);
		}

		// A stage that is not the finisher never uses the finisher impulse.
		FighterCombat->bCurrentAttackIsFinisher = false;
		FighterCombat->PlayHitLandedFeedback(Impact);
		const UAscendCameraShakePattern* NormalPattern = Fighter->CombatFeedback->GetActiveShake() ? Fighter->CombatFeedback->GetActiveShake()->GetImpulsePattern() : nullptr;
		TestNotNull(TEXT("A normal stage plays an impulse"), NormalPattern);
		if (NormalPattern)
		{
			TestEqual(TEXT("A normal stage never uses the finisher impulse"), NormalPattern->LocationAmplitude, Fighter->CombatFeedback->HitLanded.ShakeLocationAmplitude);
		}
	}

	Controller->UnPossess();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
