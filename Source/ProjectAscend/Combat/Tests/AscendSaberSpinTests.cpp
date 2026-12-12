#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendMeleeAbility.h"
#include "Combat/AscendFighterSkillProfile.h"
#include "Combat/AscendFighterSkillWindow.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Character/Player/AscendPlayerState.h"
#include "Player/AscendPlayerController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "AscendWindMotorComponent.h"
#include "Combat/AscendCrowdControlComponent.h"
#include "Components/BoxComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSaberSpinTest,"Ascend.Combat.Saber.SpinSkill",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendSaberSpinTest::RunTest(const FString&)
{
    auto* Saved=LoadObject<UAscendMeleeProfile>(nullptr,TEXT("/Game/Combat/Melee/Profiles/DA_Saber_Manny.DA_Saber_Manny"));
    auto* Mesh=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
    if (!Saved || !Saved->SaberSkill1 || Saved->SaberSkill1->Stages.Num()!=4 || !Mesh) { AddError(TEXT("Saber spin assets missing")); return false; }
    auto* Skill=DuplicateObject<UAscendFighterSkillProfile>(Saved->SaberSkill1,GetTransientPackage());
    TestFalse(TEXT("Spin does not inherit Fighter's target chase"),Skill->bEnableRushTracking);
    TestTrue(TEXT("Saber uses capsule-following airborne root motion"),Skill->bUseAirborneRootMotion);
    TestTrue(TEXT("Floor-to-air uppercut is not cut before its ascent"),Skill->Stages[0].ComboTransitionTime>=1.f);
    const FTransform Ascent=Skill->Stages[0].Montage->ExtractRootMotionFromTrackRange(0,Skill->Stages[0].ComboTransitionTime,FAnimExtractContext());
    TestTrue(TEXT("Opener contains the authored vertical ascent"),Ascent.GetTranslation().Z>300.f);
    auto* Loop=Skill->Stages[2].Montage.Get();
    const FTransform Delta=Loop->ExtractRootMotionFromTrackRange(0,Loop->GetPlayLength(),FAnimExtractContext());
    TestTrue(TEXT("A spin cycle cannot drift or rotate the capsule at its seam"),Delta.GetTranslation().IsNearlyZero(.01f) && Delta.GetRotation().Equals(FQuat::Identity,.001f));
    auto* World=UWorld::CreateWorld(EWorldType::Game,false,MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("SaberSpinWorld")));
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);World->InitializeActorsForPlay(FURL());
    auto* Hero=World->SpawnActor<AAscendCharacterBase>();
    auto* PS=World->SpawnActor<AAscendPlayerState>();Hero->SetPlayerState(PS);
    auto* PC=World->SpawnActor<AAscendPlayerController>();
    auto* Combat=Hero->MeleeCombat.Get();Combat->Profile=DuplicateObject<UAscendMeleeProfile>(Saved,Hero);Combat->Profile->SaberSkill1=Skill;
    Hero->GetMesh()->SetSkeletalMesh(Mesh);Hero->DispatchBeginPlay();PC->Possess(Hero);PC->SpawnPlayerCameraManager();
    auto* Anim=Hero->GetMesh()->GetAnimInstance();
    if (!Anim) { AddError(TEXT("Saber animation instance missing"));World->DestroyWorld(false);GEngine->DestroyWorldContext(World);return false; }
    auto* ASC=Hero->GetAbilitySystemComponent();
    auto Energy=[&]() { return ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute()); };
    // Each case starts with a fresh fixture; production cancellation deliberately keeps cooldowns.
    auto Reset=[&]() { Combat->CancelAttack();Combat->SkillReadyTimes.Reset();Anim->Montage_Stop(0);Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking);ASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(),100); };
    auto RT=[&]() { PC->Input_AbilityInputTagPressed(Skill->InputTag);PC->Input_AbilityInputTagReleased(Skill->InputTag); };
    auto X=[&]() { Combat->LastRushPress-=.1;PC->FireLightAttack(); };
    auto Land=[&]() { Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking);Combat->UpdateFighterSkill(); };
    auto ToLoop=[&]() {
        for (int32 Stage=0;Stage<2;++Stage)
        {
            auto* Old=Combat->CurrentAttack.Montage.Get();Anim->Montage_SetPosition(Old,Combat->GetComboTransitionTime()+.001f);Combat->UpdateFighterSkill();
            TestFalse(TEXT("Entry notify is retired on handoff"),Combat->AcceptsDamageNotify(Old));
        }
        TestEqual(TEXT("Uppercut and spin entry lead directly to loop"),Combat->GetPrimaryMeleeSkillStage(),2);
    };
    auto Advance=[&](float Dt) { if (auto* Instance=Anim->GetActiveInstanceForMontage(Combat->CurrentAttack.Montage)) { Instance->UpdateWeight(Dt);Instance->Advance(Dt,nullptr,false); } };
    Reset();RT();Advance(.4f);
    TestEqual(TEXT("Uppercut remains active past the old premature handoff"),Combat->GetPrimaryMeleeSkillStage(),0);
    TestEqual(TEXT("Vertical root motion is permitted during uppercut"),Hero->GetCharacterMovement()->MovementMode.GetValue(),MOVE_Flying);
    Advance(Skill->Stages[0].ComboTransitionTime-.4f+.05f);
    TestEqual(TEXT("Real entry transition notify survives a long frame"),Combat->GetPrimaryMeleeSkillStage(),1);
    Advance(.2f);
    TestEqual(TEXT("Short spin entry transitions even when a frame spans its end"),Combat->GetPrimaryMeleeSkillStage(),2);
    for (int32 Presses : {0,1})
    {
        Reset();RT();TestEqual(TEXT("Saber RT starts the uppercut"),Combat->GetPrimaryMeleeSkillStage(),0);
        for (int32 I=0;I<Presses;++I) { X(); }
        ToLoop();Combat->RushEnteredAt=-1;Combat->UpdateFighterSkill();
        TestEqual(TEXT("Stopped input first falls without playing a ground landing in midair"),Combat->GetPrimaryMeleeSkillStage(),2);
        TestTrue(TEXT("Stopped input releases hover"),Hero->GetCharacterMovement()->IsFalling());
        Land();
        TestEqual(TEXT("No input or one early X cannot sustain spin"),Combat->GetPrimaryMeleeSkillStage(),3);
    }
    Reset();RT();X();X();ToLoop();Combat->RushEnteredAt=-1;Combat->UpdateFighterSkill();
    TestEqual(TEXT("Repeated early X is buffered into the spin"),Combat->GetPrimaryMeleeSkillStage(),2);
    auto* Ability=Combat->ActiveAbility.Get();
    const int32 InstanceID=Anim->GetActiveInstanceForMontage(Loop)->GetInstanceID();
    for (float Rate : {.5f,1.f,2.5f})
    {
        Anim->Montage_SetPlayRate(Loop,Rate);
        for (int32 Frame=0;Frame<120;++Frame) { if (Frame%8==0) { X(); } Advance(1.f/60.f);Combat->UpdateFighterSkill(); }
        TestEqual(TEXT("Continuous X sustains spin across multiple animation speeds"),Combat->GetPrimaryMeleeSkillStage(),2);
        TestEqual(TEXT("Loop keeps the same montage instance"),Anim->GetActiveInstanceForMontage(Loop)->GetInstanceID(),InstanceID);
        TestEqual(TEXT("Whiffed rotations do not consume energy"),Energy(),100.f);
    }
    RT();PC->FireHeavyAttack();TestTrue(TEXT("RT and Y cannot restart or queue ordinary attacks"),Combat->GetPrimaryMeleeSkillStage()==2 && !Combat->bQueuedFollowUp);
    auto* Window=NewObject<UAscendFighterSkillWindow>(Hero);
    Combat->WindowToken.Reset();Combat->BeginDamageWindow(Window);Combat->LastRushPress=-100;Combat->UpdateFighterSkill();
    TestEqual(TEXT("Stopped input finishes the current damage window"),Combat->GetPrimaryMeleeSkillStage(),2);
    Combat->EndDamageWindow(Window);Combat->UpdateFighterSkill();
    TestTrue(TEXT("Stop input descends under gravity"),Hero->GetCharacterMovement()->IsFalling());
    TestTrue(TEXT("Descent keeps the attack lock"),Combat->IsAttackMovementLocked());
    Combat->BeginDamageWindow(Window);
    TestFalse(TEXT("Descent cannot reopen an unpaid spin strike"),Combat->IsDamageWindowOpen());
    Land();
    TestEqual(TEXT("Stopped input plays the authored end clip"),Combat->GetPrimaryMeleeSkillStage(),3);
    TestTrue(TEXT("All four stages retain the ability and movement lock"),Combat->ActiveAbility.Get()==Ability && Combat->IsAttackMovementLocked());
    FBranchingPointNotifyPayload Stale(Hero->GetMesh(),Loop,nullptr,InstanceID);Window->BranchingPointNotifyBegin(Stale);
    TestFalse(TEXT("Stale loop notify cannot reopen recovery damage"),Combat->IsDamageWindowOpen());
    Reset();RT();ToLoop();Combat->BeginDamageWindow(Window);
    TestTrue(TEXT("Dodge can cancel Saber spin"),Hero->TryInterruptNormalAttack());
    TestFalse(TEXT("Dodge clears spin state, damage and movement lock"),Combat->IsPrimaryMeleeSkillActive() || Combat->IsDamageWindowOpen() || Combat->IsAttackMovementLocked());
    TestTrue(TEXT("Cancelled aerial skill restores gravity"),Hero->GetCharacterMovement()->IsFalling());
    Reset();RT();Hero->GetCharacterMovement()->DisableMovement();Combat->CancelAttack();
    TestFalse(TEXT("Cancellation cannot resurrect flight after an external movement disable"),Combat->bSkillOwnsFlight);
    Reset();RT();ToLoop();
    auto* Victim=World->SpawnActor<AAscendEnemyCharacter>(FVector(1000,0,0),FRotator::ZeroRotator);
    auto* TargetASC=Victim->GetAbilitySystemComponent();TargetASC->InitAbilityActorInfo(Victim,Victim);TargetASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Victim));
    TargetASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(),1000);TargetASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(),1000);
    Victim->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);Victim->GetCapsuleComponent()->SetCollisionObjectType(ECC_Pawn);
    Combat->BeginDamageWindow(Window);Combat->TraceBlade(FTransform(FVector(850,0,0)),FTransform(FVector(1100,0,0)));
    TestEqual(TEXT("Confirmed spin strike consumes its configured cost once"),Energy(),100-Skill->RushEnergyCostPerPunch);
    const float Health=TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());TestTrue(TEXT("Spin actually damages an enemy"),Health<1000);
    Combat->TraceBlade(FTransform(FVector(850,0,0)),FTransform(FVector(1100,0,0)));
    TestEqual(TEXT("Repeated sweeps do not hit the same target twice per rotation"),TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()),Health);
    Combat->EndDamageWindow(Window);
    if (Skill->RushEnergyCostPerPunch>0)
    {
        ASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(),0);X();X();Combat->UpdateFighterSkill();
        TestTrue(TEXT("Resource exhaustion releases hover"),Hero->GetCharacterMovement()->IsFalling());
        Land();
        TestEqual(TEXT("Resource exhaustion ends spin despite X input"),Combat->GetPrimaryMeleeSkillStage(),3);
    }
    Reset();RT();ToLoop();
    Hero->SetActorLocation(FVector(0,0,478));Victim->SetActorLocation(FVector(200,0,100));
    TargetASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(),1000);
    TestTrue(TEXT("Saved Saber enables ground-reaching area and attraction"),Skill->bEnableAreaHitboxes && Skill->PullRadius>0);
    Combat->BeginDamageWindow(Window);Combat->TraceSkillArea();
    const float AreaHealth=TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
    TestTrue(TEXT("Aerial spin reaches a ground target 378 cm below"),AreaHealth<1000);
    TestEqual(TEXT("Area strike charges once"),Energy(),100-Skill->RushEnergyCostPerPunch);
    Combat->TraceSkillArea();Combat->TraceBlade(FTransform(FVector(100,0,100)),FTransform(FVector(260,0,100)));
    TestEqual(TEXT("Area and blade share one damage window"),TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()),AreaHealth);
    Combat->EndDamageWindow(Window);Combat->BeginDamageWindow(Window);Combat->TraceSkillArea();
    TestEqual(TEXT("Next rotation charges again"),Energy(),100-2*Skill->RushEnergyCostPerPunch);
    Combat->EndDamageWindow(Window);
    auto* TargetMove=Victim->GetCharacterMovement();TargetMove->SetMovementMode(MOVE_Walking);TargetMove->StopMovementImmediately();
    Combat->UpdateSkillAreaWind(1.f/60);TargetMove->ApplyAccumulatedForces(1.f/60);
    TestTrue(TEXT("Loop pulls ground target inward without launching it"),Victim->GetActorLocation().X<200 && FMath::IsNearlyEqual(Victim->GetActorLocation().Z,100.));
    FAscendWindMotorGPU WindData;
    TestTrue(TEXT("Loop injects inward radial wind"),Combat->SkillWindMotor && Combat->SkillWindMotor->BuildGPUData(WindData,1.f,1.f/60) && WindData.DirectionStrength.W<0 && WindData.BoxExtentType.W==float(EAscendWindMotorType::Omni) && WindData.ShapeAndFalloff.Z==0);
    auto* Wall=World->SpawnActor<AActor>();auto* WallBox=NewObject<UBoxComponent>(Wall);Wall->SetRootComponent(WallBox);
    WallBox->SetBoxExtent(FVector(20,200,600));WallBox->SetCollisionObjectType(ECC_WorldStatic);WallBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    WallBox->SetCollisionResponseToAllChannels(ECR_Block);WallBox->RegisterComponent();Wall->SetActorLocation(FVector(100,0,300));
    const FVector CoveredPosition=Victim->GetActorLocation();
    TargetMove->StopMovementImmediately();Combat->UpdateSkillAreaWind(1.f/60);TargetMove->ApplyAccumulatedForces(1.f/60);
    TestTrue(TEXT("Solid cover blocks attraction"),Victim->GetActorLocation().Equals(CoveredPosition));
    const float CoveredHealth=TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
    Combat->BeginDamageWindow(Window);Combat->TraceSkillArea();
    TestEqual(TEXT("Solid cover blocks area damage"),TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()),CoveredHealth);
    Combat->EndDamageWindow(Window);Wall->Destroy();
    Hero->SetActorLocation(FVector(0,0,100));Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking);Combat->AdvanceFighterSkill(3);
    TestTrue(TEXT("Handoff stops inward wind before final hit"),Combat->SkillWindMotor && !Combat->SkillWindMotor->bEnabled);
    Combat->BeginDamageWindow(Window);Combat->TraceSkillArea();
    TestTrue(TEXT("Final confirmed hit pushes out and up"),TargetMove->PendingLaunchVelocity.X>0 && TargetMove->PendingLaunchVelocity.Z>0 && Victim->IsStaggered());
    TestFalse(TEXT("Final damage window does not emit the retired radial wind; its montage owns Directional Wind"),Combat->SkillWindMotor->bEnabled);
    Combat->EndDamageWindow(Window);TestFalse(TEXT("Final window end stops wind injection"),Combat->SkillWindMotor->bEnabled);
    Reset();RT();ToLoop();Combat->UpdateSkillAreaWind(0);Combat->CancelAttack();
    TestFalse(TEXT("Cancel removes skill wind injection"),Combat->SkillWindMotor->bEnabled);
    Reset();RT();ToLoop();Combat->UpdateSkillAreaWind(0);Hero->Die();TestFalse(TEXT("Death clears the loop and hit window"),Combat->IsPrimaryMeleeSkillActive() || Combat->IsDamageWindowOpen());
    TestFalse(TEXT("Death clears skill wind"),Combat->SkillWindMotor->bEnabled);
    TestFalse(TEXT("Dead Saber rejects RT"),Combat->RequestPrimaryMeleeSkill());
    Victim->Destroy();Hero->Destroy();PS->Destroy();PC->Destroy();World->DestroyWorld(false);GEngine->DestroyWorldContext(World);
    return true;
}
#endif
