#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendMeleeAbility.h"
#include "Combat/AscendMeleeWindow.h"
#include "Combat/AscendBlinkBehindTargetNotify.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Character/Player/AscendPlayerState.h"
#include "AbilitySystemComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TimerManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSaberMixedComboTest, "Ascend.Combat.Saber.MixedCombo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendSaberMixedComboTest::RunTest(const FString&)
{
	// Component teardown must remain safe after its owning world has been reclaimed.
	auto* DetachedCombat = NewObject<UAscendMeleeCombatComponent>();
	DetachedCombat->CancelAttack();
	TestFalse(TEXT("Worldless cleanup leaves no attack or queued branch"), DetachedCombat->IsAttacking() || DetachedCombat->bQueuedFollowUp);
	auto* Saved = LoadObject<UAscendMeleeProfile>(nullptr, TEXT("/Game/Combat/Melee/Profiles/DA_Saber_Manny.DA_Saber_Manny"));
	auto* Mesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	if (!Saved || !Mesh || !Saved->LocomotionAnimClass || Saved->LightAttacks.Num()!=4 ||
		Saved->LightThirdFollowUps.Num()!=2 || Saved->HeavyAttacks.Num()!=4)
	{ AddError(TEXT("Saber requires its animation class, four main stages, and two third-light follow-ups")); return false; }
	TestTrue(TEXT("Saber DA enables shared light/heavy ordinals"), Saved->bAllowMixedCombos);
	for (const FAscendMeleeAttack* Strike : {&Saved->LightAttacks[2],
		&Saved->LightThirdFollowUps[0], &Saved->LightThirdFollowUps[1]})
	{
		TestTrue(TEXT("Short Saber strike leaves time at full animation weight"),
			Strike->Montage && Strike->Montage->BlendIn.GetBlendTime() +
			Strike->Montage->BlendOut.GetBlendTime() < Strike->Montage->GetPlayLength() * .5f);
	}
	auto* FighterProfile = LoadObject<UAscendMeleeProfile>(nullptr, TEXT("/Game/Combat/Melee/Profiles/DA_Fighter_Manny.DA_Fighter_Manny"));
	TestTrue(TEXT("Fighter enables shared light/heavy ordinals"), FighterProfile && FighterProfile->bAllowMixedCombos);
	if (!FighterProfile || FighterProfile->LightAttacks.Num()!=4 || FighterProfile->HeavyAttacks.Num()!=4 || !FighterProfile->LocomotionAnimClass) { return false; }
	UAscendMeleeProfile* SaberProfile=Saved;
	const FName Name=MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("MixedComboWorld"),EUniqueObjectNameOptions::GloballyUnique);
	FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
	UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,Name,GetTransientPackage());
	Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
	for (UAscendMeleeProfile* TestedProfile : {SaberProfile,FighterProfile})
	for (bool bEnemy : {false,true})
	{
		Saved=TestedProfile;
		AAscendCharacterBase* Actor=bEnemy ? World->SpawnActor<AAscendEnemyCharacter>() : World->SpawnActor<AAscendCharacterBase>();
		if (!Actor) { AddError(TEXT("Could not spawn test combatant")); continue; }
		// Players own GAS on PlayerState; only enemies construct an ASC on the pawn.
		AAscendPlayerState* PlayerState=bEnemy ? nullptr : World->SpawnActor<AAscendPlayerState>();
		if (PlayerState) { Actor->SetPlayerState(PlayerState); }
		auto* Combat=Actor->MeleeCombat.Get();
		Combat->Character=Actor;
		Combat->Profile=DuplicateObject<UAscendMeleeProfile>(Saved,Actor);
		// Keep the four-ordinal mixed matrix generic; exercise Saber's third-light
		// button-gated strikes separately below with their authored DA entries.
		if (Saved==SaberProfile) { Combat->Profile->LightThirdFollowUps.Empty(); }
		Actor->GetMesh()->SetSkeletalMesh(Mesh);
		Actor->GetMesh()->SetAnimInstanceClass(Saved->LocomotionAnimClass);
		if (!Actor->GetAbilitySystemComponent()) { AddError(TEXT("Combatant has no ASC")); Actor->Destroy(); continue; }
		Actor->GetAbilitySystemComponent()->InitAbilityActorInfo(PlayerState ? static_cast<AActor*>(PlayerState) : Actor,Actor);
		auto* Anim=Actor->GetMesh()->GetAnimInstance();
		if (!Anim) { AddError(TEXT("No Saber animation instance")); Actor->Destroy(); continue; }
		auto Reset=[&]() { Combat->CancelAttack(); Anim->Montage_Stop(0.f); Actor->GetCharacterMovement()->SetMovementMode(MOVE_Walking); };
		auto Open=[&]() { Anim->Montage_SetPosition(Combat->CurrentAttack.Montage,Combat->GetComboTransitionTime()+.01f); };
		// All 16 four-button combinations, on both player and enemy actors, exercise
		// the actual GAS montage replacement and stage-specific combat state.
		for (int32 Buttons=0; Buttons<16; ++Buttons)
		{
			Reset();
			TestTrue(TEXT("First button starts stage one"),Combat->RequestAttack((Buttons&1)!=0));
			UAscendMeleeAbility* Ability=Combat->ActiveAbility.Get();
			for (int32 Stage=0; Stage<4; ++Stage)
			{
				const bool Heavy=(Buttons&(1<<Stage))!=0;
				const auto& Expected=Heavy ? Saved->HeavyAttacks[Stage] : Saved->LightAttacks[Stage];
				TestEqual(TEXT("Each button selects its kind at the shared ordinal"),Combat->CurrentAttack.Montage.Get(),Expected.Montage.Get());
				TestTrue(TEXT("Selected stage plays with its own rate"),Anim->Montage_IsPlaying(Expected.Montage) &&
					FMath::IsNearlyEqual(Anim->Montage_GetPlayRate(Expected.Montage),Expected.PlayRate*Actor->GetCombatAttackSpeed()));
				TestEqual(TEXT("Selected stage carries its own damage"),Combat->CurrentAttack.Damage,Expected.Damage);
				TestEqual(TEXT("Heavy policy follows the playing stage"),Combat->IsHeavyAttacking(),Heavy);
				TestEqual(TEXT("Only ordinal four is a finisher"),Combat->bCurrentAttackIsFinisher,Stage==3);
				TestEqual(TEXT("Blink belongs to the selected fourth heavy stage"),Combat->CurrentAttack.bBlinkBehindLockedTarget,Expected.bBlinkBehindLockedTarget);
				TestTrue(TEXT("The ability and movement lock survive every transition"),Combat->ActiveAbility.Get()==Ability && Combat->IsAttackMovementLocked());
                const auto Hint=Combat->GetComboHUDState();
                TestTrue(TEXT("Active combo offers a complete continuation"),!Hint.Routes.IsEmpty());
                for (const auto& Route:Hint.Routes)
                {
                    TestEqual(TEXT("Only accepted stages light up"),Route.AcceptedCount,Stage+1);
                    TestTrue(TEXT("Route includes future buttons until its finisher"),Route.Inputs.Num()>=4);
                    for (int32 I=0;I<=Stage && I<Route.Inputs.Num();++I)
                    { TestEqual(TEXT("Route preserves accepted mixed prefix"),int32(Route.Inputs[I]),(Buttons>>I)&1); }
                }
				if (Stage==3) { break; }
				const bool NextHeavy=(Buttons&(1<<(Stage+1)))!=0;
				UAnimMontage* Previous=Combat->CurrentAttack.Montage;
				TestTrue(TEXT("Early next-kind input is accepted"),Combat->RequestAttack(NextHeavy));
				TestEqual(TEXT("Early input retains the current strike"),Combat->CurrentAttack.Montage.Get(),Previous);
				TestEqual(TEXT("Early input cannot change current heavy policy"),Combat->IsHeavyAttacking(),Heavy);
                const auto BufferedHint=Combat->GetComboHUDState();
                TestTrue(TEXT("Early buffer retains valid hints"),!BufferedHint.Routes.IsEmpty());
                for (const auto& Route:BufferedHint.Routes)
                {
                    TestEqual(TEXT("Accepted early input lights immediately"),Route.AcceptedCount,Stage+2);
                    TestTrue(TEXT("Buffered kind appears at the next ordinal"),Route.Inputs.IsValidIndex(Stage+1) && Route.Inputs[Stage+1]==uint8(NextHeavy));
                }
				Open(); Combat->TryAdvanceCombo();
				TestFalse(TEXT("One press consumes exactly one stage"),Combat->bQueuedFollowUp);
				TestFalse(TEXT("Retired montage damage notifies are rejected"),Combat->AcceptsDamageNotify(Previous));
			}
			// A fourth-stage blink must stop suppressing root motion on the fifth button.
			Combat->bAttackRootMotionSuppressed=true; Anim->SetRootMotionMode(ERootMotionMode::IgnoreRootMotion);
			Open(); TestTrue(TEXT("Open-window X advances immediately"),Combat->RequestAttack(false));
			if (Saved==SaberProfile && (Buttons&8)==0 && Saved->bPrioritizeLightFourthHeavyFollowUp)
			{
				TestEqual(TEXT("Excess X preserves fourth-light heavy opportunity"),Combat->CurrentAttack.Montage.Get(),Saved->LightAttacks[3].Montage.Get());
				Combat->RequestAttack(true);
				TestEqual(TEXT("Y after excess light still enters the branch"),Combat->CurrentAttack.Montage.Get(),Saved->LightFourthHeavyFollowUps[0].Montage.Get());
			}
			else { TestEqual(TEXT("Other chain endings wrap to light one"),Combat->CurrentAttack.Montage.Get(),Saved->LightAttacks[0].Montage.Get()); }
			TestTrue(TEXT("Following stage restores root motion without unlocking movement"),
				!Combat->bAttackRootMotionSuppressed && Anim->RootMotionMode==ERootMotionMode::RootMotionFromMontagesOnly && Combat->IsAttackMovementLocked());
		}
		Reset(); Combat->RequestAttack(false);
		Combat->RequestAttack(true); Combat->RequestAttack(false); Combat->RequestAttack(true);
		TestTrue(TEXT("Rapid X/Y edits keep one pending latest-kind input"),Combat->bQueuedFollowUp && Combat->bQueuedHeavy && !Combat->IsHeavyAttacking());
		Combat->Profile->MeleeInputBufferDuration=.05f;
		Combat->QueuedFollowUpExpiresAt=World->GetTimeSeconds()-1;
		Anim->Montage_SetPlayRate(Combat->CurrentAttack.Montage,.2f);
		Combat->TryAdvanceCombo();
		TestTrue(TEXT("Slow windup retains latest mixed input until the window"),Combat->bQueuedFollowUp && Combat->QueuedFollowUpExpiresAt>World->GetTimeSeconds());
		Open();
		auto* Window=NewObject<UAscendMeleeWindow>(Actor);
		Combat->BeginDamageWindow(Window); Combat->TryAdvanceCombo();
		TestEqual(TEXT("An open damage window prevents replacement"),Combat->CurrentAttack.Montage.Get(),Saved->LightAttacks[0].Montage.Get());
		Combat->EndDamageWindow(Window); Combat->TryAdvanceCombo();
		TestEqual(TEXT("Latest Y plays heavy two when the strike closes"),Combat->CurrentAttack.Montage.Get(),Saved->HeavyAttacks[1].Montage.Get());
		Combat->RequestAttack(false);
		TestEqual(TEXT("Queued light does not change the currently playing heavy kind"),Combat->IsHeavyAttacking(),true);
		TestEqual(TEXT("Saber heavy is dodge cancellable; Fighter heavy keeps its policy"),
			Combat->CanInterruptForDodge(),Saved==SaberProfile);
		Open(); Combat->TryAdvanceCombo();
		TestEqual(TEXT("Returning X plays light three"),Combat->CurrentAttack.Montage.Get(),Saved->LightAttacks[2].Montage.Get());
		Combat->RequestAttack(true);
		TestTrue(TEXT("Buffered heavy does not prevent dodge cancelling a light stage"),Actor->TryInterruptNormalAttack());
		TestFalse(TEXT("Dodge clears mixed input, damage and movement lock"),Combat->bQueuedFollowUp || Combat->IsDamageWindowOpen() || Combat->IsAttackMovementLocked());
		TestEqual(TEXT("Dodge resets the ordinal"),Combat->ComboIndex,0);

		// No press: reaching the window alone cannot auto-play another stage.
		Reset(); Combat->RequestAttack(false); Open(); Combat->TryAdvanceCombo();
		TestEqual(TEXT("Stopping input leaves the current montage to recover"),Combat->CurrentAttack.Montage.Get(),Saved->LightAttacks[0].Montage.Get());
		// Drive the ability's real natural-completion delegate, without using cancellation.
		if (FAnimMontageInstance* Instance=Anim->GetActiveInstanceForMontage(Combat->CurrentAttack.Montage))
		{ Instance->OnMontageEnded.ExecuteIfBound(Combat->CurrentAttack.Montage,false); }
		TestFalse(TEXT("Natural completion releases movement lock"),Combat->IsAttackMovementLocked());
		TestTrue(TEXT("Y after natural completion is accepted"),Combat->RequestAttack(true));
		TestEqual(TEXT("Natural completion inside reset delay preserves shared ordinal"),Combat->CurrentAttack.Montage.Get(),Saved->HeavyAttacks[1].Montage.Get());
		Combat->RequestAttack(false);
		// External skill replacement must drop that mixed buffer rather than replay it.
		Anim->Montage_Play(Saved->LightAttacks[0].Montage);
		TestFalse(TEXT("External interruption clears ability, buffer and lock"),Combat->IsAttacking() || Combat->bQueuedFollowUp || Combat->IsAttackMovementLocked());
		Reset(); Combat->LastAttackEnd=World->GetTimeSeconds()-10; Combat->ComboIndex=2;
		Combat->RequestAttack(true);
		TestEqual(TEXT("An expired combo restarts at the pressed kind's first stage"),Combat->CurrentAttack.Montage.Get(),Saved->HeavyAttacks[0].Montage.Get());
		// Exercise completion's next-tick fallback once: this isolated world's timer
		// manager only ticks once per engine frame, shared by both combatant fixtures.
		if (!bEnemy && Saved==SaberProfile)
		{
			Combat->RequestAttack(false);
			if (FAnimMontageInstance* Instance=Anim->GetActiveInstanceForMontage(Combat->CurrentAttack.Montage))
			{ Instance->OnMontageEnded.ExecuteIfBound(Combat->CurrentAttack.Montage,false); }
			World->GetTimerManager().Tick(.016f);
			TestEqual(TEXT("Completion fallback consumes buffered X as light two"),Combat->CurrentAttack.Montage.Get(),Saved->LightAttacks[1].Montage.Get());
		}

		Reset(); Combat->Profile->bAllowMixedCombos=false;
		Combat->RequestAttack(false);
		TestFalse(TEXT("Profiles with mixing disabled still refuse the other kind"),Combat->RequestAttack(true));
		Combat->Profile->bAllowMixedCombos=true;
		Combat->RequestAttack(true);
		if (Saved==SaberProfile)
		{
			Reset();
			Combat->Profile->LightThirdFollowUps=Saved->LightThirdFollowUps;
			TestEqual(TEXT("Third light authors two extra button-gated strikes"),Combat->Profile->LightThirdFollowUps.Num(),2);
			Combat->RequestAttack(false); Open(); Combat->RequestAttack(false);
			Open(); Combat->RequestAttack(false);
			TestEqual(TEXT("Third light starts with its first slice"),Combat->CurrentAttack.Montage.Get(),Saved->LightAttacks[2].Montage.Get());
			TestEqual(TEXT("First slice holds logical ordinal three"),Combat->ComboIndex,2);
			Open(); Combat->TryAdvanceCombo();
			TestEqual(TEXT("Third light does not auto-release the next slice"),Combat->CurrentAttack.Montage.Get(),Saved->LightAttacks[2].Montage.Get());
			Combat->RequestAttack(false);
			TestEqual(TEXT("Fourth light press plays second slice"),Combat->CurrentAttack.Montage.Get(),Saved->LightThirdFollowUps[0].Montage.Get());
			Open(); Combat->RequestAttack(false);
			TestEqual(TEXT("Fifth light press plays third slice"),Combat->CurrentAttack.Montage.Get(),Saved->LightThirdFollowUps[1].Montage.Get());
			TestEqual(TEXT("Third slice advances to ordinal four"),Combat->ComboIndex,3);
			Open(); Combat->RequestAttack(false);
			TestEqual(TEXT("Next light press plays the original fourth stage"),Combat->CurrentAttack.Montage.Get(),Saved->LightAttacks[3].Montage.Get());
			TestEqual(TEXT("Fourth light authors four heavy follow-ups"), Saved->LightFourthHeavyFollowUps.Num(), 4);
			for (int32 Press=0;Press<5;++Press) { Combat->RequestAttack(false); }
			TestTrue(TEXT("Mashing the final light cannot queue a wraparound"),!Combat->bQueuedFollowUp && Combat->CurrentAttack.Montage==Saved->LightAttacks[3].Montage);
            const auto FinisherHint=Combat->GetComboHUDState();
            TestEqual(TEXT("Fourth light shows only its valid heavy finisher route"),FinisherHint.Routes.Num(),1);
            if (!FinisherHint.Routes.IsEmpty())
            {
                const auto& Route=FinisherHint.Routes[0];
                TestEqual(TEXT("Extra ignored light presses never highlight a finisher"),Route.AcceptedCount,6);
                TestEqual(TEXT("Preview includes all authored heavy follow-ups"),Route.Inputs.Num(),6+Saved->LightFourthHeavyFollowUps.Num());
                for (int32 I=6;I<Route.Inputs.Num();++I) { TestEqual(TEXT("Finisher hint requires Y"),int32(Route.Inputs[I]),1); }
            }
			Combat->RequestAttack(true); Combat->RequestAttack(false);
			TestTrue(TEXT("An extra light cannot erase the intended heavy transition"),Combat->bQueuedFollowUp && Combat->bQueuedHeavy);
			UAscendMeleeAbility* BranchAbility = Combat->ActiveAbility.Get();
			for (int32 BranchStage=0; BranchStage<Saved->LightFourthHeavyFollowUps.Num(); ++BranchStage)
			{
				UAnimMontage* Previous = Combat->CurrentAttack.Montage;
				Combat->RequestAttack(true); Combat->RequestAttack(true); Combat->RequestAttack(true);
				TestEqual(TEXT("Early rapid heavy presses buffer only one branch stage"), Combat->CurrentAttack.Montage.Get(), Previous);
				Open(); Combat->TryAdvanceCombo();
				const auto& Expected = Saved->LightFourthHeavyFollowUps[BranchStage];
				TestEqual(TEXT("Heavy continues Combo04 one authored stage per press"), Combat->CurrentAttack.Montage.Get(), Expected.Montage.Get());
				TestEqual(TEXT("Only the last branch strike is a finisher"), Combat->bCurrentAttackIsFinisher, BranchStage==Saved->LightFourthHeavyFollowUps.Num()-1);
				TestTrue(TEXT("Branch retains the ability, root motion and movement lock"), Combat->ActiveAbility.Get()==BranchAbility && Combat->IsAttackMovementLocked() && Anim->RootMotionMode==ERootMotionMode::RootMotionFromMontagesOnly);
				TestFalse(TEXT("Previous strike notifications are rejected"), Combat->AcceptsDamageNotify(Previous));
				Open(); Combat->TryAdvanceCombo();
				TestEqual(TEXT("No input does not advance the heavy branch"), Combat->CurrentAttack.Montage.Get(), Expected.Montage.Get());
				// Restore windup to exercise early input again on the next iteration.
				Anim->Montage_SetPosition(Expected.Montage, 0.f);
			}
			Open(); Combat->RequestAttack(true);
			TestEqual(TEXT("Completed branch returns to ordinary heavy one"), Combat->CurrentAttack.Montage.Get(), Saved->HeavyAttacks[0].Montage.Get());
			auto EnterFourthLight = [&]() { Reset(); Combat->ComboIndex=3; Combat->LastAttackEnd=World->GetTimeSeconds(); Combat->RequestAttack(false); };
			EnterFourthLight(); Open(); Combat->RequestAttack(true);
			Open(); Combat->RequestAttack(false);
			TestEqual(TEXT("Light exits the heavy branch at light one"), Combat->CurrentAttack.Montage.Get(), Saved->LightAttacks[0].Montage.Get());
			TestEqual(TEXT("Leaving the branch clears its progress"), Combat->LightFourthHeavyFollowUpIndex, INDEX_NONE);
			EnterFourthLight(); Open(); Combat->TryAdvanceCombo();
			if (FAnimMontageInstance* Instance=Anim->GetActiveInstanceForMontage(Combat->CurrentAttack.Montage))
			{ Instance->OnMontageEnded.ExecuteIfBound(Combat->CurrentAttack.Montage,false); }
			TestFalse(TEXT("Stopping after fourth light releases movement"), Combat->IsAttackMovementLocked());
			Combat->LastAttackEnd=World->GetTimeSeconds()-(Combat->Profile->MeleeComboResetDelay+Combat->Profile->LightFourthHeavyInputGrace)*.5f;
			Combat->RequestAttack(true);
			if (!Saved->LightFourthHeavyFollowUps.IsEmpty())
			{ TestEqual(TEXT("Heavy within reset delay still enters the branch"), Combat->CurrentAttack.Montage.Get(), Saved->LightFourthHeavyFollowUps[0].Montage.Get()); }
			Combat->RequestAttack(true);
			TestTrue(TEXT("Dodge can interrupt the branch with pending heavy input"), Actor->TryInterruptNormalAttack());
			TestFalse(TEXT("Branch dodge clears buffer, damage and movement lock"), Combat->bQueuedFollowUp || Combat->IsDamageWindowOpen() || Combat->IsAttackMovementLocked());
			TestEqual(TEXT("Branch dodge clears branch progress"), Combat->LightFourthHeavyFollowUpIndex, INDEX_NONE);
			EnterFourthLight();
			if (FAnimMontageInstance* Instance=Anim->GetActiveInstanceForMontage(Combat->CurrentAttack.Montage))
			{ Instance->OnMontageEnded.ExecuteIfBound(Combat->CurrentAttack.Montage,false); }
			Combat->LastAttackEnd=World->GetTimeSeconds()-10.; Combat->RequestAttack(true);
			TestEqual(TEXT("Expired fourth-light opportunity starts ordinary heavy one"), Combat->CurrentAttack.Montage.Get(), Saved->HeavyAttacks[0].Montage.Get());
			EnterFourthLight(); Open(); Combat->RequestAttack(true); Combat->RequestAttack(true);
			Anim->Montage_Play(Saved->LightAttacks[0].Montage);
			TestTrue(TEXT("External skill replacement clears branch state and buffer"), Combat->LightFourthHeavyFollowUpIndex==INDEX_NONE && !Combat->bQueuedFollowUp && !Combat->IsAttackMovementLocked());
			Reset(); Combat->RequestAttack(false); Open(); Combat->RequestAttack(false);
			Open(); Combat->RequestAttack(false); Open(); Combat->RequestAttack(true);
			TestEqual(TEXT("Heavy switches from light three to shared ordinal four"),
				Combat->CurrentAttack.Montage.Get(),Saved->HeavyAttacks[3].Montage.Get());
			Reset(); Combat->RequestAttack(true); Combat->RequestAttack(false);
			TestTrue(TEXT("Dodge interrupts Saber heavy despite a queued light input"),Actor->TryInterruptNormalAttack());
			TestFalse(TEXT("Heavy dodge clears combo buffer, hit window and movement lock"),
				Combat->bQueuedFollowUp || Combat->IsDamageWindowOpen() || Combat->IsAttackMovementLocked());
		}
		if (auto* Enemy=Cast<AAscendEnemyCharacter>(Actor))
		{
			Combat->Profile->HitReactionMaterial=nullptr;
			Enemy->HandleDamageReaction(nullptr,nullptr);
			TestTrue(TEXT("A real enemy hit reaction takes over from mixed attacks"),Enemy->IsHitReacting());
			TestFalse(TEXT("Hit reaction clears mixed input and attack state"),Combat->IsAttacking() || Combat->bQueuedFollowUp);
			TestTrue(TEXT("Reaction retains its own movement lock"),Combat->IsAttackMovementLocked());
			TestFalse(TEXT("Presses cannot restart a combo during hit reaction"),Combat->RequestAttack(true));
		}
		Actor->Die();
		TestFalse(TEXT("Death clears mixed input and movement lock"),Combat->IsAttacking() || Combat->bQueuedFollowUp || Combat->IsAttackMovementLocked());
		TestFalse(TEXT("Death rejects another button press"),Combat->RequestAttack(false));
		Actor->Destroy();
		if (PlayerState) { PlayerState->Destroy(); }
	}
	World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
	return true;
}
#endif
