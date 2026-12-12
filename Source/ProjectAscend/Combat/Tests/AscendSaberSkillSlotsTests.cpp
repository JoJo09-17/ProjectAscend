#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendFighterSkillProfile.h"
#include "Combat/AscendFighterSkillWindow.h"
#include "Combat/AscendBlinkBehindTargetNotify.h"
#include "Combat/AscendMeleeWindow.h"
#include "Combat/AscendCrowdControlComponent.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Character/Player/AscendPlayerState.h"
#include "Player/AscendPlayerController.h"
#include "AscendGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimationAsset.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputMappingContext.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendSaberSkillSlotsTest,"Ascend.Combat.Saber.SkillSlots",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendSaberSkillSlotsTest::RunTest(const FString&)
{
    auto* Saved=LoadObject<UAscendMeleeProfile>(nullptr,TEXT("/Game/Combat/Melee/Profiles/DA_Saber_Manny.DA_Saber_Manny"));
    auto* Mesh=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
    auto* Input=LoadObject<UInputMappingContext>(nullptr,TEXT("/Game/Input/IMC_Default.IMC_Default"));
    if (!Saved || !Saved->SaberSkill1 || !Saved->SaberSkill2 || !Saved->SaberUltimate || !Mesh || !Input)
    { AddError(TEXT("Saber skill and input assets are missing"));return false; }
    auto* Iaido=Saved->SaberSkill2.Get();
    auto* Power=Saved->SaberUltimate.Get();
    if (Iaido->Stages.Num()!=1 || Power->Stages.Num()!=1 || !Iaido->Stages[0].Montage || !Power->Stages[0].Montage)
    { AddError(TEXT("Iaido and ultimate each require one playable stage"));return false; }
    TestEqual(TEXT("Iaido is a single attack"),Iaido->Execution,EAscendMeleeSkillExecution::SingleAttack);
    TestEqual(TEXT("Ultimate is a single attack"),Power->Execution,EAscendMeleeSkillExecution::SingleAttack);
    TestEqual(TEXT("Iaido costs 20 elemental energy"),Iaido->ActivationEnergyCost,20.f);
    TestEqual(TEXT("Ultimate costs 100 elemental energy"),Power->ActivationEnergyCost,100.f);
    TestEqual(TEXT("Primary skill cooldown is 5 seconds"),Saved->SaberSkill1->CooldownSeconds,5.f);
    TestEqual(TEXT("Iaido cooldown is 5 seconds"),Iaido->CooldownSeconds,5.f);
    TestEqual(TEXT("Ultimate cooldown is 10 seconds"),Power->CooldownSeconds,10.f);
    TestTrue(TEXT("Iaido requires a target and a rear blink"),Iaido->bRequireTarget && Iaido->Stages[0].bBlinkBehindLockedTarget);
    TestFalse(TEXT("Ultimate can be used without a target"),Power->bRequireTarget);
    int32 HeavyBlinkCount=0;
    if (Saved->HeavyAttacks.IsValidIndex(3) && Saved->HeavyAttacks[3].Montage)
    {
        for (const FAnimNotifyEvent& Event:Saved->HeavyAttacks[3].Montage->Notifies)
        {
            if (!Event.Notify || !Event.Notify->IsA<UAscendBlinkBehindTargetNotify>()) { continue; }
            ++HeavyBlinkCount;
            TestTrue(TEXT("Ordinary heavy finisher retains queued blink timing"),Event.MontageTickType==EMontageNotifyTickType::Queued);
        }
    }
    TestEqual(TEXT("Ordinary heavy finisher retains its original blink notify"),HeavyBlinkCount,1);
    auto CheckKey=[&](const FKey& Key,const FName ActionName) {
        int32 Count=0;
        for (const auto& Mapping:Input->GetMappings())
        {
            if (Mapping.Key!=Key) { continue; }
            ++Count;
            TestTrue(TEXT("Physical shoulder button selects its configured skill action"),Mapping.Action && Mapping.Action->GetFName()==ActionName);
        }
        TestEqual(TEXT("Shoulder button has one mapping and cannot also fire a normal attack"),Count,1);
    };
    CheckKey(EKeys::Gamepad_LeftShoulder,TEXT("IA_GamepadSkill2"));
    CheckKey(EKeys::Gamepad_RightShoulder,TEXT("IA_GamepadSkill1"));

    auto* World=UWorld::CreateWorld(EWorldType::Game,false,MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("SaberSkillSlotsWorld")));
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);World->InitializeActorsForPlay(FURL());
    auto MakeBox=[&](const FVector& Location,const FVector& Extent) {
        auto* Actor=World->SpawnActor<AActor>();auto* Box=NewObject<UBoxComponent>(Actor);Actor->SetRootComponent(Box);
        Box->SetBoxExtent(Extent);Box->SetCollisionProfileName(TEXT("BlockAll"));Box->SetCollisionObjectType(ECC_WorldStatic);
        Box->RegisterComponent();Actor->SetActorLocation(Location);return Actor;
    };
    auto* Floor=MakeBox(FVector(0,0,-20),FVector(10000,10000,20));
    FActorSpawnParameters Spawn;Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Hero=World->SpawnActor<AAscendCharacterBase>(FVector(0,0,100),FRotator::ZeroRotator,Spawn);
    auto* PS=World->SpawnActor<AAscendPlayerState>();Hero->SetPlayerState(PS);
    auto* PC=World->SpawnActor<AAscendPlayerController>();
    auto* Combat=Hero->MeleeCombat.Get();Combat->Profile=DuplicateObject<UAscendMeleeProfile>(Saved,Hero);
    Combat->Profile->SaberSkill1=DuplicateObject<UAscendFighterSkillProfile>(Saved->SaberSkill1,Hero);
    Combat->Profile->SaberSkill2=DuplicateObject<UAscendFighterSkillProfile>(Iaido,Hero);
    Combat->Profile->SaberUltimate=DuplicateObject<UAscendFighterSkillProfile>(Power,Hero);
    Iaido=Combat->Profile->SaberSkill2;Power=Combat->Profile->SaberUltimate;
    Hero->GetMesh()->SetSkeletalMesh(Mesh);Hero->DispatchBeginPlay();PC->Possess(Hero);PC->SpawnPlayerCameraManager();
    auto* Anim=Hero->GetMesh()->GetAnimInstance();
    auto Cleanup=[&]() { Hero->Destroy();PS->Destroy();PC->Destroy();Floor->Destroy();World->DestroyWorld(false);GEngine->DestroyWorldContext(World); };
    if (!Anim) { AddError(TEXT("Saber skill fixture has no animation instance"));Cleanup();return false; }
    auto* ASC=Hero->GetAbilitySystemComponent();
    auto Energy=[&]() { return ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute()); };
    auto SetEnergy=[&](float Value) { ASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(),Value); };
    auto Button=[&](int32 Command) {
        PC->HandleMappedButton(FInputActionValue(true),Command,true,true);
        PC->HandleMappedButton(FInputActionValue(false),Command,true,false);
    };
    auto LB=[&]() { Button(4); };
    auto RB=[&]() { Button(3); };
    const float HeroZ=Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2.f;
    auto Reset=[&]() {
        Combat->CancelAttack();Combat->SkillReadyTimes.Reset();Anim->Montage_Stop(0);
        Hero->CrowdControl->ClearStagger();Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        Hero->GetCharacterMovement()->StopMovementImmediately();Hero->GetCharacterMovement()->ClearAccumulatedForces();
        Hero->SetActorLocationAndRotation(FVector(0,0,HeroZ),FRotator::ZeroRotator);PC->LockedTarget.Reset();SetEnergy(100);
    };
    TestEqual(TEXT("RT input tag resolves primary skill"),Combat->GetMeleeSkillSlotForInputTag(AscendGameplayTags::InputTag_Ability_Slot3),1);
    TestEqual(TEXT("LB input tag resolves second skill"),Combat->GetMeleeSkillSlotForInputTag(AscendGameplayTags::InputTag_Ability_Slot2),2);
    TestEqual(TEXT("RB input tag resolves ultimate"),Combat->GetMeleeSkillSlotForInputTag(AscendGameplayTags::InputTag_Ability_Slot1),3);
    TestFalse(TEXT("Invalid skill slot cannot start an ability"),Combat->RequestMeleeSkill(4));

    Reset();Combat->RequestAttack(false);auto* Ordinary=Combat->CurrentAttack.Montage.Get();LB();
    TestEqual(TEXT("No target preserves the ordinary montage"),Combat->CurrentAttack.Montage.Get(),Ordinary);
    TestFalse(TEXT("No target cannot start Iaido"),Combat->IsPrimaryMeleeSkillActive());
    TestEqual(TEXT("No target consumes no energy"),Energy(),100.f);
    TestEqual(TEXT("No target starts no cooldown"),Combat->GetMeleeSkillCooldownRemaining(2),0.f);

    auto* Victim=World->SpawnActor<AAscendEnemyCharacter>(FVector(400,0,HeroZ),FRotator(0,180,0),Spawn);
    auto* TargetASC=Victim->GetAbilitySystemComponent();TargetASC->InitAbilityActorInfo(Victim,Victim);
    TargetASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Victim));
    TargetASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(),1000);
    TargetASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(),1000);
    Victim->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);Victim->GetCapsuleComponent()->SetCollisionObjectType(ECC_Pawn);
    Reset();Combat->RequestAttack(false);Ordinary=Combat->CurrentAttack.Montage;
    SetEnergy(19);LB();TestEqual(TEXT("Unaffordable Iaido preserves the ordinary montage"),Combat->CurrentAttack.Montage.Get(),Ordinary);
    TestEqual(TEXT("Unaffordable Iaido does not deduct energy"),Energy(),19.f);
    SetEnergy(99);RB();TestEqual(TEXT("Unaffordable ultimate preserves the ordinary montage"),Combat->CurrentAttack.Montage.Get(),Ordinary);
    TestEqual(TEXT("Unaffordable ultimate does not deduct energy"),Energy(),99.f);

    Reset();LB();
    TestEqual(TEXT("LB starts Iaido through the real controller route"),Combat->GetActiveMeleeSkillSlot(),2);
    TestEqual(TEXT("Iaido starts with one activation charge"),Energy(),80.f);
    TestEqual(TEXT("Iaido starts its cooldown on activation"),Combat->GetMeleeSkillCooldownRemaining(2),5.f);
    auto* IaidoMontage=Combat->CurrentAttack.Montage.Get();
    LB();RB();PC->FireLightAttack();PC->FireHeavyAttack();Combat->UpdateFighterSkill();
    TestTrue(TEXT("Repeated input cannot restart, queue, or turn a single skill into a loop"),
        Combat->GetActiveMeleeSkillSlot()==2 && Combat->CurrentAttack.Montage==IaidoMontage && !Combat->bQueuedFollowUp && Combat->GetPrimaryMeleeSkillStage()==0);
    TestEqual(TEXT("Repeated input does not recharge activation"),Energy(),80.f);
    TestTrue(TEXT("Iaido notify moves behind the automatically selected enemy"),Combat->BlinkBehindLockedTarget(IaidoMontage));
    const FVector RearOffset=Hero->GetActorLocation()-Victim->GetActorLocation();
    TestTrue(TEXT("Iaido ends behind the enemy and faces it"),FVector::DotProduct(RearOffset.GetSafeNormal2D(),Victim->GetActorForwardVector())<-.95f &&
        FVector::DotProduct(Hero->GetActorForwardVector(),-RearOffset.GetSafeNormal2D())>.95f);
    const FVector BlinkPosition=Hero->GetActorLocation();
    const FVector TargetPosition=Victim->GetActorLocation();Victim->AddActorWorldOffset(FVector(0,50,0));
    Combat->BlinkBehindLockedTarget(IaidoMontage);
    TestTrue(TEXT("Duplicate blink cannot move the player again"),Hero->GetActorLocation().Equals(BlinkPosition));
    Victim->SetActorLocation(TargetPosition);
    auto* Window=NewObject<UAscendMeleeWindow>(Hero);Combat->BeginDamageWindow(Window);Combat->TraceSkillArea();
    const float HitHealth=TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
    TestTrue(TEXT("Iaido damages its target after the blink"),HitHealth<1000.f);
    Combat->TraceSkillArea();
    TestEqual(TEXT("Iaido area sweeps cannot duplicate the hit"),TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()),HitHealth);
    TestEqual(TEXT("Confirmed Iaido damage does not charge a second time"),Energy(),80.f);
    Combat->EndDamageWindow(Window);
    if (auto* Instance=Anim->GetActiveInstanceForMontage(IaidoMontage)) { Instance->OnMontageEnded.ExecuteIfBound(IaidoMontage,false); }
    TestFalse(TEXT("Natural single-montage completion clears skill, damage and movement lock"),Combat->IsPrimaryMeleeSkillActive() || Combat->IsDamageWindowOpen() || Combat->IsAttackMovementLocked());
    TestEqual(TEXT("Natural completion clears the active slot"),Combat->GetActiveMeleeSkillSlot(),0);
    TestTrue(TEXT("Natural completion preserves cooldown"),Combat->GetMeleeSkillCooldownRemaining(2)>0);
    Hero->SetActorLocationAndRotation(FVector(0,0,HeroZ),FRotator::ZeroRotator);
    Combat->RequestAttack(false);Ordinary=Combat->CurrentAttack.Montage;LB();
    TestEqual(TEXT("Cooling skill cannot interrupt a normal attack"),Combat->CurrentAttack.Montage.Get(),Ordinary);
    TestEqual(TEXT("Cooling skill cannot charge again"),Energy(),80.f);
    Combat->CancelAttack();SetEnergy(100);RB();
    TestEqual(TEXT("RB starts ultimate while Iaido is cooling"),Combat->GetActiveMeleeSkillSlot(),3);
    TestEqual(TEXT("Ultimate deducts 100 exactly once"),Energy(),0.f);
    TestEqual(TEXT("Ultimate starts a separate 10 second cooldown"),Combat->GetMeleeSkillCooldownRemaining(3),10.f);
    TestEqual(TEXT("Ultimate does not reset Iaido cooldown"),Combat->GetMeleeSkillCooldownRemaining(2),5.f);
    Combat->CancelAttack();Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking);SetEnergy(100);Button(5);
    TestEqual(TEXT("RT remains independent of LB and RB cooldowns"),Combat->GetActiveMeleeSkillSlot(),1);
    TestEqual(TEXT("RT starts its new five second cooldown"),Combat->GetMeleeSkillCooldownRemaining(1),5.f);
    Combat->CancelAttack();Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    TestEqual(TEXT("Cancellation does not refund primary cooldown"),Combat->GetMeleeSkillCooldownRemaining(1),5.f);
    TestFalse(TEXT("Primary skill cannot immediately restart after cancel"),Combat->RequestPrimaryMeleeSkill());
    TestTrue(TEXT("Light attack still works while all skills cool"),Combat->RequestAttack(false));
    Combat->CancelAttack();TestTrue(TEXT("Heavy attack still works while all skills cool"),Combat->RequestAttack(true));
    Combat->CancelAttack();
    // UWorld clamps a long single-frame delta, including TimeOnly ticks. Advance
    // below that limit so cooldown expiry is tested against 5.01 real world seconds.
    for (int32 Frame=0;Frame<50;++Frame) { World->Tick(LEVELTICK_TimeOnly,.1f); }
    World->Tick(LEVELTICK_TimeOnly,.01f);
    TestEqual(TEXT("Expired cooldown reports ready"),Combat->GetMeleeSkillCooldownRemaining(2),0.f);
    TestTrue(TEXT("Ultimate remains cooling after the five second skills recover"),FMath::IsNearlyEqual(Combat->GetMeleeSkillCooldownRemaining(3),4.99f,.01f));
    TestTrue(TEXT("Iaido can start again after its timer expires"),Combat->RequestMeleeSkill(2));

    Reset();auto* Nearer=World->SpawnActor<AAscendEnemyCharacter>(FVector(220,120,HeroZ),FRotator(0,180,0),Spawn);
    PC->LockedTarget=Victim;LB();
    TestTrue(TEXT("Explicit lock takes priority over a nearer automatic candidate"),Combat->SkillBlinkTarget.Get()==Victim);
    Combat->CancelAttack();Nearer->Destroy();
    Reset();auto* Wall=MakeBox(FVector(200,0,200),FVector(20,200,200));
    TestFalse(TEXT("A wall between player and target rejects Iaido"),Combat->RequestMeleeSkill(2));
    TestEqual(TEXT("Obstructed target consumes no energy"),Energy(),100.f);Wall->Destroy();
    Wall=MakeBox(FVector(400+Iaido->Stages[0].BlinkBehindDistance,0,200),FVector(80,200,200));
    TestFalse(TEXT("Blocked rear landing rejects Iaido before activation"),Combat->RequestMeleeSkill(2));
    TestEqual(TEXT("Blocked rear landing starts no cooldown"),Combat->GetMeleeSkillCooldownRemaining(2),0.f);Wall->Destroy();

    // Advance across both authored branching points in one frame. The blink must
    // happen first, otherwise the guarded damage begin would be lost for this cast.
    Reset();TargetASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(),1000);LB();
    float BlinkTime=-1.f,HitTime=-1.f,HitMiddle=-1.f;
    int32 IaidoBlinkCount=0;
    for (const FAnimNotifyEvent& Event:IaidoMontage->Notifies)
    {
        if (Event.Notify && Event.Notify->IsA<UAscendBlinkBehindTargetNotify>())
        {
            BlinkTime=Event.GetTriggerTime();++IaidoBlinkCount;
            TestTrue(TEXT("Iaido explicitly requests branching-point blink timing"),Event.MontageTickType==EMontageNotifyTickType::BranchingPoint);
        }
        if (Event.NotifyStateClass && Event.NotifyStateClass->IsA<UAscendFighterSkillWindow>())
        { HitTime=Event.GetTriggerTime();HitMiddle=HitTime+Event.GetDuration()*.5f; }
    }
    TestEqual(TEXT("Iaido has exactly one blink notify"),IaidoBlinkCount,1);
    TestTrue(TEXT("Iaido authors a blink before its native damage window"),BlinkTime>=0.f && HitTime>BlinkTime && HitMiddle>HitTime);
    if (HitMiddle>0.f)
    {
        if (auto* Instance=Anim->GetActiveInstanceForMontage(IaidoMontage))
        {
            const float Dt=HitMiddle/FMath::Max(.01f,Anim->Montage_GetPlayRate(IaidoMontage));
            FRootMotionMovementParams ExtractedRootMotion;
            Instance->UpdateWeight(Dt);Instance->Advance(Dt,&ExtractedRootMotion,false);
            const FTransform RootDelta=ExtractedRootMotion.GetRootMotionTransform();
            TestTrue(TEXT("Iaido root extraction across blink adds less than 1 cm of planar travel"),RootDelta.GetTranslation().Size2D()<1.f);
            if (!RootDelta.GetRotation().Equals(FQuat::Identity,.001f))
            { AddInfo(FString::Printf(TEXT("Iaido root extraction across blink retains %.3f degrees of yaw (%s)."),RootDelta.Rotator().Yaw,*RootDelta.Rotator().ToCompactString())); }
        }
        TestTrue(TEXT("A long frame dispatches the real blink before opening damage"),Combat->bSkillBlinkSucceeded && Combat->IsDamageWindowOpen());
        Combat->TraceSkillArea();
        TestTrue(TEXT("The real authored Iaido window can damage after that long frame"),TargetASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute())<1000);
        TestEqual(TEXT("Real notifies retain one activation charge"),Energy(),80.f);
    }

    Reset();LB();auto* CancelledMontage=Combat->CurrentAttack.Montage.Get();
    TestTrue(TEXT("Iaido allows dodge cancellation"),Hero->TryInterruptNormalAttack());
    TestFalse(TEXT("Dodge clears single-skill state and movement lock"),Combat->IsPrimaryMeleeSkillActive() || Combat->IsDamageWindowOpen() || Combat->IsAttackMovementLocked() || Combat->SkillBlinkTarget.IsValid());
    TestFalse(TEXT("Cancelled Iaido cannot react to a late blink notify"),Combat->BlinkBehindLockedTarget(CancelledMontage));
    TestEqual(TEXT("Dodge retains paid cost"),Energy(),80.f);
    TestEqual(TEXT("Dodge retains cooldown"),Combat->GetMeleeSkillCooldownRemaining(2),5.f);
    Reset();LB();Hero->CrowdControl->ApplyStagger(.5f,FVector::ZeroVector);
    TestFalse(TEXT("Stagger clears the single attack and its damage window"),Combat->IsPrimaryMeleeSkillActive() || Combat->IsDamageWindowOpen());
    TestFalse(TEXT("Stagger rejects another skill"),Combat->RequestMeleeSkill(3));

    Reset();LB();const FVector BeforeLostTarget=Hero->GetActorLocation();auto* LostTargetMontage=Combat->CurrentAttack.Montage.Get();Victim->Destroy();
    TestFalse(TEXT("Target destruction before notify prevents the blink"),Combat->BlinkBehindLockedTarget(LostTargetMontage));
    TestTrue(TEXT("Lost target cannot move the player"),Hero->GetActorLocation().Equals(BeforeLostTarget));
    Combat->BeginDamageWindow(Window);TestFalse(TEXT("Failed blink cannot open an Iaido damage window"),Combat->IsDamageWindowOpen());
    Reset();RB();Combat->BeginDamageWindow(Window);Hero->Die();
    TestFalse(TEXT("Death clears ultimate, hit window and movement lock"),Combat->IsPrimaryMeleeSkillActive() || Combat->IsDamageWindowOpen() || Combat->IsAttackMovementLocked());
    TestFalse(TEXT("Death rejects all skill slots"),Combat->RequestMeleeSkill(1) || Combat->RequestMeleeSkill(2) || Combat->RequestMeleeSkill(3));
    Cleanup();return true;
}
#endif
