#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendMeleeAbility.h"
#include "Combat/AscendFighterSkillProfile.h"
#include "Combat/AscendFighterSkillWindow.h"
#include "Combat/AscendCameraShake.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Character/Player/AscendPlayerState.h"
#include "Player/AscendPlayerController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "InputActionValue.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "Components/CapsuleComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendFighterRushTest,"Ascend.Combat.Fighter.RushSkill",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendFighterRushTest::RunTest(const FString&)
{
    auto* Saved=LoadObject<UAscendMeleeProfile>(nullptr,TEXT("/Game/Combat/Melee/Profiles/DA_Fighter_Manny.DA_Fighter_Manny"));
    auto* Mesh=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
    if (!Saved || !Saved->FighterSkill1 || Saved->FighterSkill1->Stages.Num()!=4 || !Mesh) { AddError(TEXT("Fighter rush assets missing")); return false; }
    auto* Skill=DuplicateObject<UAscendFighterSkillProfile>(Saved->FighterSkill1,GetTransientPackage());
    auto* RushMontage=Skill->Stages[2].Montage.Get();
    const int32 RushSection=RushMontage ? RushMontage->GetSectionIndex(Skill->RushLoopSection) : INDEX_NONE;
    if (RushSection==INDEX_NONE || !RushMontage->CompositeSections.IsValidIndex(RushSection+1)) { AddError(TEXT("Rush loop section missing")); return false; }
    const float LoopStart=RushMontage->CompositeSections[RushSection].GetTime();
    const float LoopEnd=RushMontage->CompositeSections[RushSection+1].GetTime();
    const FAnimExtractContext ExtractContext;
    TestTrue(TEXT("Seq3 entry retains its authored dash"),RushMontage->ExtractRootMotionFromTrackRange(0,LoopStart,ExtractContext).GetTranslation().Size2D()>100);
    const FTransform LoopDelta=RushMontage->ExtractRootMotionFromTrackRange(LoopStart,LoopEnd,ExtractContext);
    TestTrue(TEXT("Repeated punches add neither a second dash nor a root rotation jump"),LoopDelta.GetTranslation().IsNearlyZero(.01f) && LoopDelta.GetRotation().Equals(FQuat::Identity,.001f));
    const FName Name=MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("FighterRushWorld"),EUniqueObjectNameOptions::GloballyUnique);
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,Name,GetTransientPackage());
    Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
    auto* Hero=World->SpawnActor<AAscendCharacterBase>();
    auto* PS=World->SpawnActor<AAscendPlayerState>(); Hero->SetPlayerState(PS);
    auto* Controller=World->SpawnActor<AAscendPlayerController>();
    Hero->MeleeCombat->Profile=DuplicateObject<UAscendMeleeProfile>(Saved,Hero);
    auto* Combat=Hero->MeleeCombat.Get(); Combat->Profile->FighterSkill1=Skill;
    Hero->GetMesh()->SetSkeletalMesh(Mesh); Hero->DispatchBeginPlay();
    Controller->Possess(Hero); Controller->SpawnPlayerCameraManager();
    auto* Anim=Hero->GetMesh()->GetAnimInstance();
    if (!Anim) { AddError(TEXT("Fighter animation instance missing")); World->DestroyWorld(false); GEngine->DestroyWorldContext(World); return false; }
    auto* ASC=Hero->GetAbilitySystemComponent();
    ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxManaAttribute(),10000.f);
    auto SetEnergy=[&](float Value) { ASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(),Value); };
    auto Energy=[&]() { return ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute()); };
    auto Reset=[&]() { Combat->CancelAttack(); Anim->Montage_Stop(0); Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking); SetEnergy(10000.f); };
    TestEqual(TEXT("Saved skill defaults to five energy per punch"),Skill->RushEnergyCostPerPunch,5.f);
    auto RT=[&]() { Controller->HandleMappedButton(FInputActionValue(1.f),5,true,true); };
    auto X=[&]() { Controller->HandleMappedButton(FInputActionValue(true),0,true,true); };
    auto DistinctX=[&]() { Combat->LastRushPress-=.1; X(); };
    auto ToRush=[&]() {
        for (int32 I=0;I<2;++I)
        {
            auto* Old=Combat->CurrentAttack.Montage.Get();
            Anim->Montage_SetPosition(Old,Combat->GetComboTransitionTime()+.001f);
            Combat->UpdateFighterSkill();
            TestFalse(TEXT("Old stage damage cannot survive the handoff"),Combat->AcceptsDamageNotify(Old));
        }
        TestEqual(TEXT("Automatic opening reaches Seq3"),Combat->GetFighterSkillStage(),2);
    };
    auto Advance=[&](float Dt) {
        if (auto* Instance=Anim->GetActiveInstanceForMontage(Combat->CurrentAttack.Montage))
        { Instance->UpdateWeight(Dt); Instance->Advance(Dt,nullptr,false); }
    };

    for (int32 Presses : {0,1})
    {
        Reset(); RT(); TestEqual(TEXT("RT starts skill Seq1"),Combat->GetFighterSkillStage(),0);
        auto* Ability=Combat->ActiveAbility.Get(); ToRush();
        if (Presses) { X(); }
        Combat->RushEnteredAt=World->GetTimeSeconds()-Skill->EntryGraceTime-.01;
        Combat->UpdateFighterSkill();
        TestEqual(TEXT("No X or one X goes straight to Seq4"),Combat->GetFighterSkillStage(),3);
        TestTrue(TEXT("The same ability and movement lock span all four stages"),Combat->ActiveAbility.Get()==Ability && Combat->IsAttackMovementLocked());
        TestFalse(TEXT("Skill taps never queue ordinary attacks"),Combat->bQueuedFollowUp);
    }
    Reset(); RT(); ToRush(); X();
    Controller->HandleMappedButton(FInputActionValue(false),0,true,false);
    X(); // Duplicate routing at the same world time is not a second physical edge.
    TestEqual(TEXT("Release and duplicate same-frame events cannot sustain the rush"),Combat->RushPressCount,1);
    DistinctX();
    Combat->RushEnteredAt=-1;
    Combat->UpdateFighterSkill();
    TestEqual(TEXT("Two recent distinct X presses establish the rush"),Combat->GetFighterSkillStage(),2);
    const int32 StageInstance=Anim->GetActiveInstanceForMontage(Combat->CurrentAttack.Montage)->GetInstanceID();
    auto* Loop=Combat->CurrentAttack.Montage.Get();
    const int32 BeforeFeedback=Hero->CombatFeedback->GetPlayedImpulseCount();
    for (float Rate : {.5f,1.f,2.5f})
    {
        Anim->Montage_SetPlayRate(Loop,Rate);
        for (int32 Frame=0;Frame<100;++Frame)
        {
            if (Frame%8==0) { DistinctX(); }
            Advance(1.f/60.f); Combat->UpdateFighterSkill();
        }
        TestEqual(TEXT("Holding a rhythm loops in Seq3 at different attack speeds"),Combat->GetFighterSkillStage(),2);
        TestEqual(TEXT("The loop preserves its montage instance"),Anim->GetActiveInstanceForMontage(Loop)->GetInstanceID(),StageInstance);
        const float Position=Anim->Montage_GetPosition(Loop);
        const int32 LoopIndex=Loop->GetSectionIndex(Skill->RushLoopSection);
        TestTrue(TEXT("Sustain never replays the entry dash or recovery"),Position>=Loop->CompositeSections[LoopIndex].GetTime() && Position<Loop->CompositeSections[LoopIndex+1].GetTime());
    }
    TestTrue(TEXT("Whiffed rush punches still produce repeated feedback"),Hero->CombatFeedback->GetPlayedImpulseCount()>BeforeFeedback+20);
    TestTrue(TEXT("Rush has both a camera shake and gamepad motor handle"),Hero->CombatFeedback->GetActiveShake()!=nullptr && Hero->CombatFeedback->GetActiveRumbleHandle()!=0);
    if (auto* Shake=Hero->CombatFeedback->GetActiveShake())
    { TestEqual(TEXT("Camera amplitude comes from the skill DA"),Shake->GetImpulsePattern()->LocationAmplitude,Skill->RushFeedback.ShakeLocationAmplitude); }
    RT(); Controller->FireHeavyAttack();
    TestTrue(TEXT("RT/Y cannot restart the skill or insert a normal combo"),Combat->GetFighterSkillStage()==2 && !Combat->bQueuedFollowUp);
    Combat->LastRushPress=World->GetTimeSeconds()-Skill->MaxPressGap-.01;
    // End any existing window, then open one controlled strike to exercise deferred exit.
    Combat->WindowToken.Reset();
    auto* Window=NewObject<UAscendFighterSkillWindow>(Hero);
    Combat->BeginDamageWindow(Window);
    Combat->UpdateFighterSkill(); TestEqual(TEXT("Stopping X lets the active punch finish tracing"),Combat->GetFighterSkillStage(),2);
    Combat->EndDamageWindow(Window); Combat->UpdateFighterSkill();
    TestEqual(TEXT("Stopping X blends to Seq4 at the next safe gap"),Combat->GetFighterSkillStage(),3);
    TestTrue(TEXT("Rush feedback stops on exit"),Hero->CombatFeedback->GetActiveRumbleHandle()==0 && !Hero->CombatFeedback->GetActiveShake());
    FBranchingPointNotifyPayload Stale(Hero->GetMesh(),Loop,nullptr,StageInstance);
    Window->BranchingPointNotifyBegin(Stale);
    TestFalse(TEXT("A retired rush window cannot damage during Seq4"),Combat->IsDamageWindowOpen());
    if (auto* Instance=Anim->GetActiveInstanceForMontage(Combat->CurrentAttack.Montage))
    { Instance->OnMontageEnded.ExecuteIfBound(Combat->CurrentAttack.Montage,false); }
    TestFalse(TEXT("Natural finish clears skill, input and movement lock"),Combat->IsFighterSkillActive() || Combat->IsAttacking() || Combat->IsAttackMovementLocked());
    Controller->FireLightAttack();
    TestEqual(TEXT("Ordinary combo resumes at light one"),Combat->CurrentAttack.Montage.Get(),Saved->LightAttacks[0].Montage.Get());
    RT(); TestEqual(TEXT("RT can cancel a normal light into the skill"),Combat->GetFighterSkillStage(),0);
    ToRush(); Combat->BeginDamageWindow(Window);
    TestTrue(TEXT("Dodge can cancel the rush"),Hero->TryInterruptNormalAttack());
    TestFalse(TEXT("Dodge clears rush input, damage, feedback and movement lock"),Combat->IsFighterSkillActive() || Combat->IsDamageWindowOpen() || Combat->IsAttackMovementLocked() || Hero->CombatFeedback->GetActiveRumbleHandle()!=0);
    Reset(); Controller->FireHeavyAttack(); RT();
    TestTrue(TEXT("RT retains the existing heavy cancellation policy"),Combat->IsHeavyAttacking() && !Combat->IsFighterSkillActive());
    Reset(); RT(); ToRush(); X();
    Anim->Montage_Play(Saved->LightAttacks[0].Montage);
    TestFalse(TEXT("External skill replacement clears rush state"),Combat->IsFighterSkillActive() || Combat->bQueuedFollowUp || Combat->IsAttackMovementLocked());
    Reset(); RT(); ToRush();
    auto* Victim=World->SpawnActor<AAscendEnemyCharacter>(FVector(1000,0,0),FRotator::ZeroRotator);
    auto* VictimASC=Victim->GetAbilitySystemComponent(); VictimASC->InitAbilityActorInfo(Victim,Victim);
    VictimASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Victim));
    VictimASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(),1000);
    VictimASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(),1000);
    Victim->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Victim->GetCapsuleComponent()->SetCollisionObjectType(ECC_Pawn);
    const FTransform From(FVector(850,0,0)), To(FVector(1100,0,0));
    Combat->BeginDamageWindow(Window); Combat->TraceBlade(From,To);
    TestEqual(TEXT("First confirmed hit consumes five energy"),Energy(),9995.f);
    const float Once=VictimASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
    TestTrue(TEXT("Rush punch deals authoritative damage"),Once<1000);
    Combat->TraceBlade(From,To);
    TestEqual(TEXT("Repeated trace samples do not charge again"),Energy(),9995.f);
    TestEqual(TEXT("One punch damages each target only once"),VictimASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute()),Once);
    Combat->EndDamageWindow(Window); Combat->BeginDamageWindow(Window); Combat->TraceBlade(From,To);
    TestTrue(TEXT("The next punch can damage the same target again"),VictimASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute())<Once);
    TestEqual(TEXT("A new punch charges again on hit"),Energy(),9990.f);
    Combat->EndDamageWindow(Window);
    // Resource exhaustion wins over continued input, at every supported animation rate.
    for (float Rate : {.5f,1.f,2.5f})
    {
        Reset(); SetEnergy(15.f); RT(); ToRush(); X(); DistinctX();
        auto* Ability=Combat->ActiveAbility.Get();
        auto* Rush=Combat->CurrentAttack.Montage.Get();
        Anim->Montage_SetPlayRate(Rush,Rate);
        const int32 FeedbackBefore=Hero->CombatFeedback->GetPlayedImpulseCount();
        for (int32 Frame=0;Frame<180;++Frame)
        {
            if (Frame%8==0) { DistinctX(); }
            Advance(1.f/60.f); Combat->UpdateFighterSkill();
        }
        TestEqual(TEXT("Real whiffed punches preserve energy at every attack speed"),Energy(),15.f);
        TestEqual(TEXT("Whiffs can sustain the rush while energy remains"),Combat->GetFighterSkillStage(),2);
        TestTrue(TEXT("Whiffs still play punch feedback"),Hero->CombatFeedback->GetPlayedImpulseCount()>FeedbackBefore);
        for (int32 Frame=0;Frame<600 && Combat->GetFighterSkillStage()==2;++Frame)
        {
            if (Frame%8==0) { DistinctX(); }
            Advance(1.f/60.f);
            if (Combat->IsDamageWindowOpen()) { Combat->TraceBlade(From,To); }
            Combat->UpdateFighterSkill();
        }
        TestEqual(TEXT("Confirmed punches consume all fifteen energy"),Energy(),0.f);
        TestEqual(TEXT("Exhaustion blends directly to montage four despite mashing"),Combat->GetFighterSkillStage(),3);
        TestTrue(TEXT("Exhaustion preserves ability and movement lock"),Combat->ActiveAbility.Get()==Ability && Combat->IsAttackMovementLocked());
        TestFalse(TEXT("Exhaustion leaves no rush damage window"),Combat->IsDamageWindowOpen());
        Combat->BeginDamageWindow(Window); Combat->EndDamageWindow(Window);
        TestEqual(TEXT("The finisher costs no punch energy"),Energy(),0.f);
    }
    for (float Remaining : {0.f,4.999f})
    {
        Reset(); SetEnergy(Remaining); RT(); ToRush();
        const int32 FeedbackBefore=Hero->CombatFeedback->GetPlayedImpulseCount();
        Combat->BeginDamageWindow(Window);
        TestFalse(TEXT("Insufficient energy never opens an unpaid punch"),Combat->IsDamageWindowOpen());
        TestEqual(TEXT("Rejected punch has no feedback or partial charge"),Energy(),Remaining);
        TestEqual(TEXT("Rejected punch has no impulse"),Hero->CombatFeedback->GetPlayedImpulseCount(),FeedbackBefore);
        Combat->UpdateFighterSkill();
        TestEqual(TEXT("Zero or fractional insufficient energy exits to montage four"),Combat->GetFighterSkillStage(),3);
    }
    Reset(); SetEnergy(5.f); RT(); ToRush();
    Combat->BeginDamageWindow(Window);
    TestTrue(TEXT("Exactly five energy allows the final paid punch"),Combat->IsDamageWindowOpen());
    Combat->BeginDamageWindow(Window);
    TestEqual(TEXT("Duplicate punch begin never charges before a hit"),Energy(),5.f);
    Combat->TraceBlade(From,To);
    TestEqual(TEXT("Exactly five is consumed on the confirmed hit"),Energy(),0.f);
    auto* SecondVictim=World->SpawnActor<AAscendEnemyCharacter>(FVector(1050,0,0),FRotator::ZeroRotator);
    auto* SecondASC=SecondVictim->GetAbilitySystemComponent(); SecondASC->InitAbilityActorInfo(SecondVictim,SecondVictim);
    SecondASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(SecondVictim));
    SecondASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(),1000);
    SecondASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(),1000);
    SecondVictim->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    SecondVictim->GetCapsuleComponent()->SetCollisionObjectType(ECC_Pawn);
    Combat->TraceBlade(From,To);
    TestTrue(TEXT("One paid punch can also hit a second target"),SecondASC->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute())<1000);
    TestEqual(TEXT("Multiple targets still cost only five total"),Energy(),0.f);
    SecondVictim->Destroy();
    Combat->UpdateFighterSkill();
    TestEqual(TEXT("The final paid punch completes before resource exit"),Combat->GetFighterSkillStage(),2);
    Combat->EndDamageWindow(Window); Combat->UpdateFighterSkill();
    TestEqual(TEXT("Final paid punch end hands off to montage four"),Combat->GetFighterSkillStage(),3);
    Reset(); SetEnergy(7.f); RT(); ToRush(); Combat->BeginDamageWindow(Window);
    Combat->TraceBlade(From,To);
    TestEqual(TEXT("Payment preserves a remainder below five"),Energy(),2.f);
    TestTrue(TEXT("Dodge still cancels a paid punch"),Hero->TryInterruptNormalAttack());
    TestEqual(TEXT("Cancellation neither refunds nor charges again"),Energy(),2.f);
    TestFalse(TEXT("Paid punch cancellation clears window and movement lock"),Combat->IsDamageWindowOpen() || Combat->IsAttackMovementLocked());
    Victim->Destroy();
    Reset(); RT(); ToRush(); Combat->BeginDamageWindow(Window); Controller->UnPossess();
    TestFalse(TEXT("Unpossess stops the skill and motors"),Combat->IsFighterSkillActive() || Hero->CombatFeedback->GetActiveRumbleHandle()!=0);
    Controller->Possess(Hero); Reset(); RT(); ToRush(); Hero->Die();
    TestFalse(TEXT("Death cannot leave a rush loop or damage behind"),Combat->IsFighterSkillActive() || Combat->IsDamageWindowOpen() || Combat->IsAttacking());
    TestFalse(TEXT("Dead fighters reject RT"),Combat->RequestFighterSkill());

    auto* Enemy=World->SpawnActor<AAscendEnemyCharacter>();
    Enemy->MeleeCombat->Profile=DuplicateObject<UAscendMeleeProfile>(Saved,Enemy);
    Enemy->MeleeCombat->Profile->HitReactionMaterial=nullptr;
    Enemy->GetMesh()->SetSkeletalMesh(Mesh); Enemy->DispatchBeginPlay(); Enemy->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    TestTrue(TEXT("Shared combat supports an enemy skill instance"),Enemy->MeleeCombat->RequestFighterSkill());
    Enemy->HandleDamageReaction(nullptr,nullptr);
    TestTrue(TEXT("Enemy hit reaction takes over movement and clears skill"),Enemy->IsHitReacting() && !Enemy->MeleeCombat->IsFighterSkillActive() && Enemy->MeleeCombat->IsAttackMovementLocked());
    TestFalse(TEXT("A hit-reacting enemy cannot restart the skill"),Enemy->MeleeCombat->RequestFighterSkill());
    Enemy->Die(); Enemy->Destroy(); Controller->Destroy(); Hero->Destroy(); PS->Destroy();
    World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
    return true;
}
#endif
