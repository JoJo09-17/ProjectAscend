#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendMeleeWindow.h"
#include "Combat/AscendMeleeAbility.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Character/Player/AscendPlayerState.h"
#include "Player/AscendPlayerController.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "TimerManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendFighter3CTest,"Ascend.Combat.Fighter.CurrentRole3C",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendFighter3CTest::RunTest(const FString&)
{
    auto* Saved=LoadObject<UAscendMeleeProfile>(nullptr,TEXT("/Game/ArtAsset/Character/MuscularHornedGirl/Gameplay/Configuration/DA_Fighter_MuscularHornedGirl"));
    auto* Mesh=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/ArtAsset/Character/MuscularHornedGirl/Gameplay/Mesh/SK_MuscularHornedGirl_Fighter"));
    if (!TestNotNull(TEXT("Current Fighter combat profile"),Saved) || !TestNotNull(TEXT("Current Fighter mesh"),Mesh)) return false;
    if (Saved->LightAttacks.Num()!=4 || Saved->HeavyAttacks.Num()!=4) { AddError(TEXT("Expected four punch and four kick stages")); return false; }
    TestTrue(TEXT("Fighter approach is local, not a long-range teleport"),Saved->MeleeMagnetRange<=300 && Saved->MeleeMagnetDashDuration>=.14f);
    for (const auto* Stages : {&Saved->LightAttacks,&Saved->HeavyAttacks})
    for (const auto& Strike : *Stages)
    {
        if (!TestNotNull(TEXT("Stage montage"),Strike.Montage.Get())) continue;
        float LastHit=0; int32 Windows=0;
        for (const auto& Notify : Strike.Montage->Notifies)
            if (Cast<UAscendMeleeWindow>(Notify.NotifyStateClass)) { ++Windows; LastHit=FMath::Max(LastHit,Notify.GetTime()+Notify.GetDuration()); }
        TestEqual(TEXT("Single authoritative contact window"),Windows,1);
        TestTrue(TEXT("Recovery cannot truncate a strike or its combo window"),LastHit<=Strike.ComboTransitionTime && Strike.ComboTransitionTime<=Strike.MovementRecoveryTime && Strike.MovementRecoveryTime<Strike.Montage->GetPlayLength());
        TestEqual(TEXT("Ordinary punches and kicks can be dodge-cancelled"),Strike.DodgeCancelTime,0.f);
    }
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game); Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
    // Exercise the same montage/notify ownership on both player and enemy GAS owners.
    for (bool Enemy : {false,true})
    {
        AAscendCharacterBase* Hero=Enemy ? World->SpawnActor<AAscendEnemyCharacter>() : World->SpawnActor<AAscendCharacterBase>();
        auto* PC=World->SpawnActor<AAscendPlayerController>();
        auto* State=Enemy ? nullptr : World->SpawnActor<AAscendPlayerState>();
        if (State) Hero->SetPlayerState(State);
        PC->Possess(Hero);
        Hero->GetMesh()->SetSkeletalMesh(Mesh); Hero->GetMesh()->SetAnimInstanceClass(Saved->LocomotionAnimClass);
        Hero->GetAbilitySystemComponent()->InitAbilityActorInfo(State ? static_cast<AActor*>(State) : Hero,Hero);
        auto* Combat=Hero->MeleeCombat.Get(); Combat->Character=Hero; Combat->Profile=DuplicateObject<UAscendMeleeProfile>(Saved,Hero);
        auto* Anim=Hero->GetMesh()->GetAnimInstance();
        if (!TestNotNull(TEXT("Current Fighter anim instance"),Anim)) continue;
        auto Reset=[&]() { Combat->CancelAttack(); Anim->Montage_Stop(0); Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking); };
        auto Open=[&]() { Anim->Montage_SetPosition(Combat->CurrentAttack.Montage,Combat->GetComboTransitionTime()+.01f); };
        for (int32 Buttons=0; Buttons<16; ++Buttons)
        {
            Reset(); TestTrue(TEXT("First input starts"),Combat->RequestAttack(Buttons&1));
            auto* Ability=Combat->ActiveAbility.Get();
            for (int32 Stage=0; Stage<4; ++Stage)
            {
                const auto& Expected=(Buttons&(1<<Stage)) ? Saved->HeavyAttacks[Stage] : Saved->LightAttacks[Stage];
                TestEqual(TEXT("Mixed inputs select the correct ordinal"),Combat->CurrentAttack.Montage.Get(),Expected.Montage.Get());
                TestTrue(TEXT("Chain keeps one ability and continuous movement lock"),Combat->ActiveAbility.Get()==Ability && Combat->IsAttackMovementLocked());
                UAscendMeleeCombatComponent::FAscendDamageBoxTransforms Boxes;
                Combat->GetDamageBoxTransforms(Boxes);
                TestEqual(TEXT("Contact boxes follow this punch/kick, without an extra hand box"),Boxes.Num(),Expected.DamageBones.Num());
                for (int32 I=0; I<Boxes.Num(); ++I)
                    TestTrue(TEXT("Contact box is on the configured limb"),Boxes[I].Equals(Combat->GetDamageBoxTransformForBone(Expected.DamageBones[I])));
                if (Stage==3) break;
                auto* Previous=Combat->CurrentAttack.Montage.Get();
                TestTrue(TEXT("Windup accepts next input"),Combat->RequestAttack(Buttons&(1<<(Stage+1))));
                TestEqual(TEXT("Windup does not skip current contact"),Combat->CurrentAttack.Montage.Get(),Previous);
                Open(); Combat->TryAdvanceCombo();
                TestFalse(TEXT("One buffered press advances once"),Combat->bQueuedFollowUp);
                TestFalse(TEXT("Retired montage cannot emit damage"),Combat->AcceptsDamageNotify(Previous));
            }
        }
        Reset(); Combat->RequestAttack(false); Combat->RequestAttack(true); Combat->RequestAttack(false); Combat->RequestAttack(true);
        TestTrue(TEXT("Rapid presses retain one latest-kind buffer"),Combat->bQueuedFollowUp && Combat->bQueuedHeavy);
        Open(); Combat->TryAdvanceCombo();
        TestEqual(TEXT("Rapid presses advance only to heavy two"),Combat->CurrentAttack.Montage.Get(),Saved->HeavyAttacks[1].Montage.Get());
        Open(); Combat->RequestAttack(false);
        TestEqual(TEXT("Window input advances immediately"),Combat->CurrentAttack.Montage.Get(),Saved->LightAttacks[2].Montage.Get());
        Reset(); Combat->RequestAttack(false); Open(); Combat->TryAdvanceCombo();
        TestEqual(TEXT("No input never auto-attacks"),Combat->CurrentAttack.Montage.Get(),Saved->LightAttacks[0].Montage.Get());
        TestFalse(TEXT("Zero input preserves authored recovery"),Combat->TryRecoverFromMovement(FVector::ZeroVector));
        if (!Enemy)
        {
            Anim->Montage_SetPosition(Combat->CurrentAttack.Montage,Combat->CurrentAttack.MovementRecoveryTime+.01f);
            TestTrue(TEXT("Movement takes over configured recovery"),Combat->TryRecoverFromMovement(FVector::ForwardVector));
            TestFalse(TEXT("Recovery releases damage, ability and movement together"),Combat->IsAttacking() || Combat->IsAttackMovementLocked() || Combat->IsDamageWindowOpen());
        }
        for (bool Heavy : {false,true})
        {
            Reset(); Combat->RequestAttack(Heavy); Combat->RequestAttack(!Heavy);
            TestTrue(TEXT("Both ordinary attack types allow directional dodge"),Hero->TryInterruptNormalAttack());
            TestFalse(TEXT("Dodge clears attack, buffer, lock and damage"),Combat->IsAttacking() || Combat->bQueuedFollowUp || Combat->IsAttackMovementLocked() || Combat->IsDamageWindowOpen());
        }
        Reset(); Combat->RequestAttack(true);
        Combat->CurrentAttack.DodgeCancelTime=.2f;
        TestFalse(TEXT("Authored cancel delay blocks early dodge"),Combat->CanInterruptForDodge());
        Anim->Montage_SetPosition(Combat->CurrentAttack.Montage,.21f);
        TestTrue(TEXT("Authored cancel delay opens in montage time"),Combat->CanInterruptForDodge());
        Reset(); Combat->RequestAttack(false);
        auto* Target=World->SpawnActor<AAscendEnemyCharacter>(Hero->GetActorLocation()+FVector(250,0,0),FRotator::ZeroRotator);
        PC->DashInFrontOfTarget(Hero,Target,110,.16f);
        TestTrue(TEXT("Approach owns a root motion source"),Hero->GetCharacterMovement()->GetRootMotionSource(TEXT("MeleeMagnet")).IsValid());
        TestEqual(TEXT("Approach temporarily suppresses animation translation"),int32(Anim->RootMotionMode),int32(ERootMotionMode::IgnoreRootMotion));
        Combat->CancelAttack();
        TestFalse(TEXT("Cancel retires approach restoration timer"),World->GetTimerManager().IsTimerActive(PC->MeleeMagnetTimer));
        TestFalse(TEXT("Cancel clears saved animation owner"),PC->MagnetAnim.IsValid());
        TestEqual(TEXT("Cancel restores animation root motion"),int32(Anim->RootMotionMode),int32(ERootMotionMode::RootMotionFromMontagesOnly));
        // Removal marks a source for deletion; tick the movement component before checking the list.
        Hero->GetCharacterMovement()->TickComponent(.02f,LEVELTICK_All,nullptr);
        Target->SetActorLocation(Hero->GetActorLocation()+FVector(70,0,0));
        PC->DashInFrontOfTarget(Hero,Target,110,.16f);
        TestFalse(TEXT("Already-close targets never start a backwards dash"),PC->MagnetAnim.IsValid());
        Reset(); Combat->RequestAttack(false); Combat->RequestAttack(true);
        Hero->InterruptCombatForStagger();
        TestFalse(TEXT("Stagger clears shared player/enemy attack state"),Combat->IsAttacking() || Combat->bQueuedFollowUp || Combat->IsAttackMovementLocked() || Combat->IsDamageWindowOpen());
        Reset(); Combat->RequestAttack(false);
        TestTrue(TEXT("Current role rush can replace a light attack"),Combat->RequestFighterSkill());
        TestTrue(TEXT("Rush can be cancelled for dodge"),Hero->TryInterruptNormalAttack());
        TestFalse(TEXT("Rush cancellation leaves no skill or movement lock"),Combat->IsFighterSkillActive() || Combat->IsAttackMovementLocked());
        Reset(); Combat->RequestAttack(true); Combat->RequestAttack(false);
        Hero->Die();
        TestFalse(TEXT("Death clears damage, buffered input and attack lock"),Combat->IsAttacking() || Combat->bQueuedFollowUp || Combat->IsAttackMovementLocked() || Combat->IsDamageWindowOpen());
        Target->Destroy(); PC->UnPossess(); PC->Destroy(); Hero->Destroy();
    }
    World->DestroyWorld(false); GEngine->DestroyWorldContext(World); CollectGarbage(RF_NoFlags);
    return true;
}
#endif
