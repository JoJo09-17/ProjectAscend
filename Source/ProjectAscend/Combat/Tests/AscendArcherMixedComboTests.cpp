#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendMeleeEditorLibrary.h"
#include "Combat/AscendRangedNotify.h"
#include "Combat/AscendRangedProjectile.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Character/Player/AscendPlayerState.h"
#include "Player/AscendPlayerController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendArcherMixedComboTest,"Ascend.Combat.Archer.MixedCombo",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendArcherMixedComboTest::RunTest(const FString&)
{
    auto* Saved=LoadObject<UAscendMeleeProfile>(nullptr,TEXT("/Game/Combat/Melee/Profiles/DA_Archer_Manny.DA_Archer_Manny"));
    auto* Mesh=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
    if (!Saved || !Mesh || !Saved->LocomotionAnimClass || Saved->RangedLightStages.Num()!=4 || Saved->RangedHeavyStages.Num()!=4)
    { AddError(TEXT("Archer requires four authored light and heavy stages")); return false; }
    
    for (int32 I=0; I<4; ++I)
    {
        auto* M=Saved->GetRangedStage(true,I).Montage.Get();
        if (!M) { AddError(TEXT("Missing heavy montage")); return false; }
        TestEqual(TEXT("Heavy uses requested Attack_02 stage"),M->GetName(),FString::Printf(TEXT("AM_Manny_Archer_Heavy_02_%02d"),I+1));
        const auto Releases=UAscendMeleeEditorLibrary::GetRangedReleaseTimes(M);
        TestEqual(TEXT("Third heavy shoots twice; other stages once"),Releases.Num(),I==2 ? 2 : 1);
        const FVector Times=UAscendMeleeEditorLibrary::GetRangedTiming(M);
        TestTrue(TEXT("Window follows the last arrow and precedes montage end"),!Releases.IsEmpty() && Releases.Last()<Times.Y && Times.Y<Times.Z && Times.Z<M->GetPlayLength());
    }
    const FName Name=MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("ArcherMixedWorld"),EUniqueObjectNameOptions::GloballyUnique);
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,Name,GetTransientPackage());
    Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
    auto* Actor=World->SpawnActor<AAscendCharacterBase>();
    auto* PS=World->SpawnActor<AAscendPlayerState>();
    auto* Controller=World->SpawnActor<AAscendPlayerController>();
    Actor->SetPlayerState(PS);
    Actor->MeleeCombat->Profile=DuplicateObject<UAscendMeleeProfile>(Saved,Actor);
    auto* Profile=Actor->MeleeCombat->Profile.Get();
    Actor->GetMesh()->SetSkeletalMesh(Mesh);
    Actor->DispatchBeginPlay(); Controller->Possess(Actor); Controller->bUsingGamepad=true;
    auto* Anim=Actor->GetMesh()->GetAnimInstance();
    if (!Anim) { AddError(TEXT("No Archer animation instance")); World->DestroyWorld(false); GEngine->DestroyWorldContext(World); return false; }
    auto Press=[&](bool Heavy) { if (Heavy) { Controller->FireHeavyAttack(); } else { Controller->FireLightAttack(); } };
    auto Reset=[&]() {
        Anim->Montage_Stop(0.f); Actor->OnRangedAttackEnded(Actor->ActiveRangedMontage.Get(),true);
        Actor->RangedComboIndex=0; Controller->bQueuedRangedAttack=false;
        Actor->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    };
    auto CountShots=[&]() { int32 Count=0; for (TActorIterator<AAscendRangedProjectile> It(World);It;++It) { if (It->GetOwner()==Actor) { ++Count; } } return Count; };
    auto AdvanceTo=[&](UAnimMontage* Montage,float Time) {
        if (auto* Instance=Anim->GetActiveInstanceForMontage(Montage))
        {
            const float Delta=FMath::Max(0.f,(Time-Instance->GetPosition())/Anim->Montage_GetPlayRate(Montage))+.001f;
            Instance->UpdateWeight(Delta); Instance->Advance(Delta,nullptr,false);
        }
        else { AddError(TEXT("Expected active ranged montage instance")); }
    };
    Profile->AttackSpeedMultiplier=1.5f;
    constexpr int32 Buttons = 0;
    {
        Reset(); Press((Buttons&1)!=0);
        for (int32 Stage=0;Stage<4;++Stage)
        {
            const bool Heavy=(Buttons&(1<<Stage))!=0;
            const auto Expected=Profile->GetRangedStage(Heavy,(!Heavy && Stage==3) ? 0 : Stage);
            UAnimMontage* Current=Actor->ActiveRangedMontage.Get();
            TestEqual(TEXT("X/Y chooses its kind at the shared ordinal"),Current,Expected.Montage.Get());
            if (!Current) { break; }
            TestTrue(TEXT("Rate and movement lock follow the selected stage"),Actor->MeleeCombat->IsAttackMovementLocked() &&
                FMath::IsNearlyEqual(Anim->Montage_GetPlayRate(Current),Actor->GetCombatAttackSpeed()*Expected.PlayRate));
            TestEqual(TEXT("Heavy cancellation policy follows the playing stage"),Actor->IsRangedHeavyAttacking(),Heavy);
            const int32 OldID=Actor->ActiveRangedMontageInstanceID;
            const int32 Before=CountShots();
            const bool NextHeavy=Heavy;
            Press(!Heavy);
            TestFalse(TEXT("Opposite tap must not enter the buffer"),Controller->bQueuedRangedAttack);
            Press(NextHeavy);
            TestTrue(TEXT("Windup keeps one buffered input without replacing the current stage"),Controller->bQueuedRangedAttack && Actor->ActiveRangedMontage.Get()==Current);
            const auto Releases=UAscendMeleeEditorLibrary::GetRangedReleaseTimes(Current);
            for (int32 Shot=0;Shot<Releases.Num();++Shot)
            {
                AdvanceTo(Current,Releases[Shot]);
                TestEqual(TEXT("Each authored release emits one arrow"),CountShots(),Before+Shot+1);
                Actor->ReleaseRangedShot(Current,Shot);
                TestEqual(TEXT("Repeated notify cannot duplicate that arrow"),CountShots(),Before+Shot+1);
                TestFalse(TEXT("Release alone does not advance before the window"),Actor->CanAdvanceRangedCombo());
            }
            AdvanceTo(Current,UAscendMeleeEditorLibrary::GetRangedTiming(Current).Y);
            const int32 NextOrdinal = !Heavy && Stage==3 ? 1 : (Stage+1)%4;
            const int32 NextStage = !NextHeavy && NextOrdinal==3 ? 0 : NextOrdinal;
            TestEqual(TEXT("Window blends into the requested next kind before recovery ends"),Actor->ActiveRangedMontage.Get(),Profile->GetRangedStage(NextHeavy,NextStage).Montage.Get());
            TestTrue(TEXT("Transition consumes exactly one input and retains movement lock"),!Controller->bQueuedRangedAttack && Actor->MeleeCombat->IsAttackMovementLocked());
            auto* Stale=NewObject<UAscendRangedNotify>();
            FBranchingPointNotifyPayload Payload(Actor->GetMesh(),Actor->ActiveRangedMontage.Get(),nullptr,OldID);
            Stale->BranchingPointNotify(Payload);
            Actor->OnRangedAttackEnded(Current,true);
            TestTrue(TEXT("Retired notifications neither shoot nor clear the new stage"),CountShots()==Before+Releases.Num() && Actor->IsRangedAttacking() && Actor->MeleeCombat->IsAttackMovementLocked());
        }
    }
    Reset(); Press(false); Press(true); Press(false); Press(true);
    UAnimMontage* First=Actor->ActiveRangedMontage.Get();
    Anim->Montage_SetPlayRate(First,.2f);
    Controller->QueuedRangedExpiresAt=-1;
    Controller->ExecuteQueuedRangedAttack();
    TestTrue(TEXT("Rejected Y preserves buffered X through slow windup"),Controller->bQueuedRangedAttack && !Controller->bQueuedRangedHeavy && Controller->QueuedRangedExpiresAt>World->GetTimeSeconds());
    TestTrue(TEXT("Pending Y still lets the current light be dodge-cancelled"),Actor->TryInterruptNormalAttack());
    const int32 CancelShots=CountShots();
    Actor->ReleaseRangedShot(First); Controller->ExecuteQueuedRangedAttack();
    TestTrue(TEXT("Cancellation clears arrows, queued input, lock and ordinal"),!Actor->IsRangedAttacking() && !Controller->bQueuedRangedAttack && !Actor->MeleeCombat->IsAttackMovementLocked() && Actor->RangedComboIndex==0 && CountShots()==CancelShots);
    Press(true);
    TestFalse(TEXT("A tap cannot start a legacy heavy stage"),Actor->IsRangedAttacking());
    Controller->FireHeavyAttack(.5f);
    Press(false); Press(true);
    TestFalse(TEXT("Neither X nor Y chains out of the charged release"),Controller->bQueuedRangedAttack);
    TestFalse(TEXT("Dodge waits for the release event"),Actor->TryInterruptNormalAttack(true));
    auto* ReleaseMontage=Actor->ActiveRangedMontage.Get();
    const int32 BeforeRelease=CountShots();
    AdvanceTo(ReleaseMontage,UAscendMeleeEditorLibrary::GetRangedTiming(ReleaseMontage).X);
    TestFalse(TEXT("Skill cancel still respects heavy recovery"),Actor->TryInterruptNormalAttack());
    TestTrue(TEXT("Dodge cancels immediately after shooting"),Actor->TryInterruptNormalAttack(true));
    Actor->ReleaseRangedShot(ReleaseMontage,0);
    TestEqual(TEXT("Cancelled recovery keeps exactly the released arrow"),CountShots(),BeforeRelease+1);

    Reset(); Press(false);
    First=Actor->ActiveRangedMontage.Get(); AdvanceTo(First,UAscendMeleeEditorLibrary::GetRangedTiming(First).Y);
    TestEqual(TEXT("Stopping input does not auto-combo"),Actor->ActiveRangedMontage.Get(),First);
    if (auto* Instance=Anim->GetActiveInstanceForMontage(First)) { Instance->OnMontageEnded.ExecuteIfBound(First,false); }
    TestFalse(TEXT("Natural completion releases lock"),Actor->MeleeCombat->IsAttackMovementLocked());
    Press(true);
    TestFalse(TEXT("Tap after recovery cannot launch an arrow"),Actor->IsRangedAttacking());
    Reset(); Actor->RangedComboIndex=3; Actor->LastRangedAttackTime=-100; Press(true);
    TestFalse(TEXT("Tap after recovery cannot launch an arrow"),Actor->IsRangedAttacking());

    Reset(); Profile->bAllowMixedCombos=false; Press(false); Press(true);
    TestFalse(TEXT("A profile can opt out of mixed input"),Controller->bQueuedRangedAttack);
    Actor->OnRangedAttackEnded(Actor->ActiveRangedMontage.Get(),false); Press(true);
    TestFalse(TEXT("Tap after recovery cannot launch an arrow"),Actor->IsRangedAttacking());
    Profile->bAllowMixedCombos=true;
    auto* Legacy=DuplicateObject<UAscendMeleeProfile>(Profile,GetTransientPackage());
    Legacy->RangedLightStages.Reset(); Legacy->RangedHeavyStages.Reset();
    TestTrue(TEXT("Empty stage arrays retain legacy asset compatibility"),Legacy->GetRangedStageCount(false)==Legacy->RangedLightMontages.Num() &&
        Legacy->GetRangedStageCount(true)==1 && Legacy->GetRangedStage(true,0).Montage==Legacy->RangedHeavyMontage);

    Reset(); Profile->RangedHeavyStages[0].PlayRate=1.25f; Profile->RangedHeavyStages[0].DamageMultiplier=.5f;
    Profile->RangedHeavyStages[0].bOverrideShot=true; Profile->RangedHeavyStages[0].Shot=Profile->RangedHeavyAttack;
    Profile->RangedHeavyStages[0].Shot.Damage=30;
    Controller->FireHeavyAttack(.5f);
    TestEqual(TEXT("Only charged release montage plays"),Actor->ActiveRangedMontage.Get(),Profile->BowReleaseMontage.Get());
    TestTrue(TEXT("Charged shots ignore legacy heavy stage overrides"),FMath::IsNearlyEqual(Actor->PendingRangedAttack.Damage,Profile->RangedHeavyAttack.Damage*1.5f));
    TestTrue(TEXT("Heavy retains its piercing projectile DA"),Actor->PendingRangedAttack.bPierceEnemies && Actor->PendingRangedAttack.ProjectileProfile==Saved->RangedHeavyAttack.ProjectileProfile);
    Press(false); Anim->Montage_Play(Profile->GetRangedStage(false,0).Montage);
    TestFalse(TEXT("External montage replacement clears pending combat state"),Actor->IsRangedAttacking() || Controller->bQueuedRangedAttack || Actor->MeleeCombat->IsAttackMovementLocked());
    Reset(); Press(false); Press(true); Actor->Die();
    TestFalse(TEXT("Death clears ranged state and pending input"),Actor->IsRangedAttacking() || Controller->bQueuedRangedAttack || Actor->MeleeCombat->IsAttackMovementLocked());
    TestFalse(TEXT("Death rejects more ranged attacks"),Actor->PlayRangedAttackAnimation());

    auto* Enemy=World->SpawnActor<AAscendEnemyCharacter>();
    Enemy->MeleeCombat->Profile=DuplicateObject<UAscendMeleeProfile>(Saved,Enemy);
    Enemy->MeleeCombat->Profile->HitReactionMaterial=nullptr;
    Enemy->GetMesh()->SetSkeletalMesh(Mesh); Enemy->DispatchBeginPlay();
    TestTrue(TEXT("Ranged enemy starts heavy"),Enemy->PlayRangedAttackAnimation(true));
    Enemy->HandleDamageReaction(nullptr,nullptr);
    TestTrue(TEXT("Enemy hit reaction clears shot state while retaining reaction lock"),Enemy->IsHitReacting() && !Enemy->IsRangedAttacking() && Enemy->MeleeCombat->IsAttackMovementLocked());
    TestFalse(TEXT("Enemy cannot fire during hit reaction"),Enemy->PlayRangedAttackAnimation());
    Enemy->Die();
    TestFalse(TEXT("Enemy death releases reaction lock"),Enemy->MeleeCombat->IsAttackMovementLocked());
    Controller->Destroy(); Actor->Destroy(); PS->Destroy(); Enemy->Destroy();
    World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
    return true;
}
#endif
