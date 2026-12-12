#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/AscendCharacterWindComponent.h"
#include "Combat/AscendCharacterWindProfile.h"
#include "Combat/AscendDirectionalWindNotifyState.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendFighterSkillProfile.h"
#include "Combat/AscendCrowdControlComponent.h"
#include "AscendWindMotorComponent.h"
#include "AscendWindMotorProfile.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Player/AscendPlayerState.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendDirectionalWindTest,"Ascend.Combat.Wind.DirectionalWind",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendDirectionalWindTest::RunTest(const FString&)
{
    auto* Saved=LoadObject<UAscendMeleeProfile>(nullptr,TEXT("/Game/Combat/Melee/Profiles/DA_Saber_Manny.DA_Saber_Manny"));
    auto* Mesh=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
    if (!Saved || !Saved->SaberSkill1 || Saved->SaberSkill1->Stages.Num()!=4 || Saved->LightAttacks.IsEmpty() || !Mesh)
    { AddError(TEXT("Saber montage fixtures missing"));return false; }
    auto* Landing=Saved->SaberSkill1->Stages[3].Montage.Get();
    auto* Ordinary=Saved->LightAttacks[0].Montage.Get();
    if (!Landing || !Ordinary) { AddError(TEXT("Saber montage fixtures missing"));return false; }
    UAscendDirectionalWindNotifyState* Authored=nullptr;
    int32 AuthoredCount=0;
    for (const auto& Event:Landing->Notifies)
    { if (auto* Notify=Cast<UAscendDirectionalWindNotifyState>(Event.NotifyStateClass)) { Authored=Notify;++AuthoredCount; } }
    TestEqual(TEXT("Saber landing owns one reusable Directional Wind window"),AuthoredCount,1);
    TestNull(TEXT("Saber no longer couples radial wind to final damage"),Saved->SaberSkill1->FinisherWind.Get());
    if (!Authored || !Authored->MotorProfile) { AddError(TEXT("Authored downward wind missing"));return false; }
    TestTrue(TEXT("Saved wind points down in world space"),Authored->bWorldSpaceDirection && Authored->Direction.GetSafeNormal().Equals(-FVector::UpVector));
    TestEqual(TEXT("Saved wind uses a directional motor"),Authored->MotorProfile->MotorType,EAscendWindMotorType::Directional);
    TestEqual(TEXT("Saved wind uses a concentrated box"),Authored->MotorProfile->Shape,EAscendWindMotorShape::Box);

    auto* World=UWorld::CreateWorld(EWorldType::Game,false,MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("DirectionalWindWorld")));
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game);Context.SetCurrentWorld(World);World->InitializeActorsForPlay(FURL());
    auto* Hero=World->SpawnActor<AAscendCharacterBase>();
    auto* PS=World->SpawnActor<AAscendPlayerState>();Hero->SetPlayerState(PS);
    Hero->MeleeCombat->Profile=Saved;Hero->GetMesh()->SetSkeletalMesh(Mesh);Hero->DispatchBeginPlay();
    auto* Anim=Hero->GetMesh()->GetAnimInstance();
    auto Cleanup=[&]() { Hero->Destroy();PS->Destroy();World->DestroyWorld(false);GEngine->DestroyWorldContext(World); };
    if (!Anim) { AddError(TEXT("Wind fixture animation instance missing"));Cleanup();return false; }
    auto* Wind=Hero->WindOutput.Get();Wind->Profile=nullptr;
    auto Tick=[&]() { Wind->TickComponent(1.f/60,LEVELTICK_All,nullptr); };
    auto FindMotor=[&](const UAscendWindMotorProfile* Profile) -> UAscendWindMotorComponent* {
        TArray<UAscendWindMotorComponent*> Motors;Hero->GetComponents(Motors);
        for (auto* Motor:Motors) { if (Motor->Profile==Profile && Motor->IsRegistered()) { return Motor; } }
        return nullptr;
    };
    auto Play=[&](UAnimMontage* Montage) {
        Anim->Montage_Stop(0);Anim->Montage_Play(Montage);
        auto* Instance=Anim->GetActiveInstanceForMontage(Montage);
        TestNotNull(TEXT("Montage fixture is playing"),Instance);
        return Instance ? Instance->GetInstanceID() : INDEX_NONE;
    };
    auto Advance=[&](UAnimMontage* Montage,float Delta) {
        if (auto* Instance=Anim->GetActiveInstanceForMontage(Montage)) { Instance->UpdateWeight(Delta);Instance->Advance(Delta,nullptr,false); }
    };
    Play(Landing);Advance(Landing,.04f);Tick();
    TestEqual(TEXT("Actual montage notify starts without a skeletal-motion profile or active skill"),Wind->GetActiveDirectionalWindCount(),1);
    FAscendWindMotorGPU Data;
    auto* AuthoredMotor=FindMotor(Authored->MotorProfile);
    TestTrue(TEXT("Actual window emits fixed downward force, not sampled motion"),AuthoredMotor && AuthoredMotor->BuildGPUData(Data,1.f,1.f/60) && Data.DirectionStrength.Z<0 && FMath::IsNearlyZero(Data.DirectionStrength.X) && FMath::IsNearlyZero(Data.DirectionStrength.Y) && Data.ShapeAndFalloff.Z==0);
    Advance(Landing,.2f);Tick();
    TestEqual(TEXT("Actual notify end retires its active window"),Wind->GetActiveDirectionalWindCount(),0);
    TestTrue(TEXT("Authored window end retains a fading source"),AuthoredMotor && AuthoredMotor->IsRegistered() &&
        AuthoredMotor->StrengthScale>0 && AuthoredMotor->StrengthScale<1);
    for (int32 I=0;I<150;++I) Tick();
    TestNull(TEXT("Ended directional window removes its transient motor after release"),FindMotor(Authored->MotorProfile));

    auto* Profile=NewObject<UAscendWindMotorProfile>(Hero);Profile->MotorType=EAscendWindMotorType::Directional;Profile->NotifyReleaseSeconds=0;
    Profile->Shape=EAscendWindMotorShape::Box;Profile->BoxExtent=FVector(350,220,220);Profile->Strength=12000;
    auto* Token=NewObject<UAscendDirectionalWindNotifyState>(Hero);Token->MotorProfile=Profile;
    auto* Other=NewObject<UAscendDirectionalWindNotifyState>(Hero);
    int32 ID=Play(Ordinary);
    auto Begin=[&](const UAnimNotifyState* Notify,FVector Direction,bool WorldSpace=false) {
        return Wind->BeginDirectionalWind(Notify,Ordinary,ID,Profile,Direction,FVector(100,0,20),WorldSpace);
    };
    TestFalse(TEXT("Zero direction is rejected"),Begin(Token,FVector::ZeroVector));
    TestFalse(TEXT("Wrong animation cannot start wind"),Wind->BeginDirectionalWind(Token,Landing,ID,Profile,FVector::ForwardVector,FVector::ZeroVector,false));
    TestFalse(TEXT("Unknown montage instance cannot start wind"),Wind->BeginDirectionalWind(Token,Ordinary,INDEX_NONE,Profile,FVector::ForwardVector,FVector::ZeroVector,false));
    Profile->MotorType=EAscendWindMotorType::Omni;
    TestFalse(TEXT("A radial profile cannot masquerade as directional wind"),Begin(Token,FVector::ForwardVector));
    Profile->MotorType=EAscendWindMotorType::Directional;
    Hero->SetActorLocationAndRotation(FVector(10,20,30),FRotator(0,90,0));
    TestTrue(TEXT("Generic window works on an ordinary attack montage"),Begin(Token,FVector(2,0,0)));
    TestFalse(TEXT("Duplicate begin cannot double-inject"),Begin(Token,FVector::ForwardVector));
    auto* Motor=FindMotor(Profile);
    TestTrue(TEXT("Local direction is normalized and rotated by actor yaw"),Motor && Motor->BuildGPUData(Data,2.f,1.f/60) && FMath::IsNearlyEqual(Data.DirectionStrength.Y,12000.f,1.f) && FMath::IsNearlyZero(Data.DirectionStrength.X,.01f));
    TestTrue(TEXT("Origin offset remains actor-local"),Motor && Motor->GetComponentLocation().Equals(FVector(10,120,50),.01f));
    Wind->EndDirectionalWind(Other,ID);Wind->EndDirectionalWind(Token,INDEX_NONE);
    TestEqual(TEXT("Unrelated or stale ends cannot remove a live window"),Wind->GetActiveDirectionalWindCount(),1);
    TestTrue(TEXT("Overlapping notify tokens have independent windows"),Begin(Other,-FVector::UpVector,true));
    TestEqual(TEXT("Both valid overlapping windows remain"),Wind->GetActiveDirectionalWindCount(),2);
    Wind->EndDirectionalWind(Token,ID);
    TestEqual(TEXT("Ending one window preserves the other"),Wind->GetActiveDirectionalWindCount(),1);
    Hero->SetActorRotation(FRotator(0,180,0));Tick();Motor=FindMotor(Profile);
    TestTrue(TEXT("World-space down survives actor rotation"),Motor && Motor->BuildGPUData(Data,3.f,1.f/60) && FMath::IsNearlyEqual(Data.DirectionStrength.Z,-12000.f,1.f));
    TestTrue(TEXT("Window origin follows actor rotation independently of world direction"),Motor && Motor->GetComponentLocation().Equals(FVector(-90,20,50),.01f));
    Wind->StopAllWind();TestNull(TEXT("StopAllWind destroys directional sources"),FindMotor(Profile));
    TestTrue(TEXT("A token can be reused in the same live montage after cleanup"),Begin(Token,FVector::ForwardVector));
    const int32 OldID=ID;ID=Play(Ordinary);
    TestTrue(TEXT("Replaying a montage accepts its new instance"),Begin(Token,-FVector::UpVector,true));
    Wind->EndDirectionalWind(Token,OldID);
    TestEqual(TEXT("Old montage end cannot erase a reused token in a new instance"),Wind->GetActiveDirectionalWindCount(),1);

    auto* MotionProfile=NewObject<UAscendCharacterWindProfile>(Hero);
    MotionProfile->DefaultMotor=NewObject<UAscendWindMotorProfile>(Hero);
    FAscendWindMotionSource Source;Source.Bone=TEXT("root");MotionProfile->MotionSources.Add(Source);
    Wind->Profile=MotionProfile;Tick();Hero->AddActorWorldOffset(FVector(10,0,0));Tick();
    auto* MotionMotor=FindMotor(MotionProfile->DefaultMotor);
    TestTrue(TEXT("Continuous skeletal motion still emits alongside directional wind"),MotionMotor && MotionMotor->BuildGPUData(Data,4.f,1.f/60) && Data.ShapeAndFalloff.Z==1 && Data.DirectionStrength.X>0);
    Wind->EndDirectionalWind(Token,ID);
    TestEqual(TEXT("Ending directional wind retains the continuous motion source"),Wind->GetMotionSourceCount(),1);
    TestTrue(TEXT("Ending directional wind leaves the existing motion sample intact"),MotionMotor && MotionMotor->BuildGPUData(Data,4.f,1.f/60) && Data.ShapeAndFalloff.Z==1);

    Wind->StopAllWind();
    MotionProfile->bCombatOnly=true;MotionProfile->VelocitySmoothingRate=8.f;MotionProfile->VelocityReleaseRate=6.f;
    Tick();Hero->AddActorWorldOffset(FVector(10,0,0));Tick();
    TestTrue(TEXT("Combat-only motion ignores walking"),Wind->GetMotionSampleVelocity(0).IsNearlyZero());
    TestTrue(TEXT("Idle motion motor is disabled"),MotionMotor && !MotionMotor->bEnabled);
    TestTrue(TEXT("Combat window opens motion sampling"),Begin(Token,FVector::ForwardVector));Tick();
    TestTrue(TEXT("First combat frame discards locomotion history"),Wind->GetMotionSampleVelocity(0).IsNearlyZero());
    Hero->AddActorWorldOffset(FVector(10,0,0));Tick();
    const float SmoothedSpeed=Wind->GetMotionSampleVelocity(0).Size();
    TestTrue(TEXT("Combat velocity ramps rather than stepping to raw speed"),SmoothedSpeed>0 && SmoothedSpeed<600.f);
    Wind->EndDirectionalWind(Token,ID);Tick();
    TestTrue(TEXT("Ordinary combat window end releases rather than cutting velocity"),MotionMotor && MotionMotor->bEnabled &&
        Wind->GetMotionSampleVelocity(0).Size()>0 && Wind->GetMotionSampleVelocity(0).Size()<SmoothedSpeed);
    const FVector ReleasePosition=MotionMotor->GetComponentLocation();
    Hero->AddActorWorldOffset(FVector(10,0,0));Tick();
    TestTrue(TEXT("Walking outside combat cannot drag the release motor"),MotionMotor->GetComponentLocation().Equals(ReleasePosition));
    for (int32 I=0;I<120;++I) Tick();
    TestTrue(TEXT("Release settles and disables injection"),!MotionMotor->bEnabled && Wind->GetMotionSampleVelocity(0).IsNearlyZero());

    TestTrue(TEXT("Restart motion window"),Begin(Token,FVector::ForwardVector));Tick();
    Hero->AddActorWorldOffset(FVector(10,0,0));Tick();
    const FVector BeforeTransition=Wind->GetMotionSampleVelocity(0);
    Wind->ClearWindWindows();
    TestEqual(TEXT("Combo transition removes old directional windows"),Wind->GetActiveDirectionalWindCount(),0);
    TestTrue(TEXT("Combo transition retains velocity history"),Wind->GetMotionSampleVelocity(0).Equals(BeforeTransition) && !BeforeTransition.IsNearlyZero());
    TestTrue(TEXT("Next combo window starts"),Begin(Token,FVector::ForwardVector));
    Hero->AddActorWorldOffset(FVector(10,0,0));Tick();
    TestTrue(TEXT("Next combo frame continues ramp without a zero frame"),Wind->GetMotionSampleVelocity(0).X>BeforeTransition.X);
    Hero->AddActorWorldOffset(FVector(-10,0,0));Tick();
    TestTrue(TEXT("Direction reversal does not jump to raw reverse velocity"),Wind->GetMotionSampleVelocity(0).X>-100.f);
    Wind->StopAllWind();
    TestTrue(TEXT("Explicit cancellation still clears velocity immediately"),Wind->GetMotionSampleVelocity(0).IsNearlyZero() && !MotionMotor->bEnabled);

    // Same movement over the same time must not depend on render frame rate.
    MotionProfile->bCombatOnly=false;
    auto SampleAtRate=[&](int32 Hz) {
        Wind->StopAllWind();Wind->TickComponent(1.f/Hz,LEVELTICK_All,nullptr);
        for (int32 I=0;I<Hz;++I) {
            Hero->AddActorWorldOffset(FVector(600.f/Hz,0,0));
            Wind->TickComponent(1.f/Hz,LEVELTICK_All,nullptr);
        }
        return Wind->GetMotionSampleVelocity(0).X;
    };
    const float At30=SampleAtRate(30),At120=SampleAtRate(120);
    TestTrue(TEXT("Motion smoothing is frame-rate independent"),FMath::IsNearlyEqual(At30,At120,.1f));
    Hero->AddActorWorldOffset(FVector(1000,0,0));Tick();
    TestTrue(TEXT("Teleport resets the smoothed trail"),Wind->GetMotionSampleVelocity(0).IsNearlyZero() && !MotionMotor->bEnabled);
    Hero->AddActorWorldOffset(FVector(10,0,0));Tick();
    Wind->TickComponent(.5f,LEVELTICK_All,nullptr);
    TestTrue(TEXT("Long frame clears stale smoothed motion"),Wind->GetMotionSampleVelocity(0).IsNearlyZero());

    TestTrue(TEXT("Directional window is active before dodge"),Begin(Token,FVector::ForwardVector));Hero->TryInterruptNormalAttack();
    TestEqual(TEXT("Dodge cancellation clears directional wind"),Wind->GetActiveDirectionalWindCount(),0);
    ID=Play(Ordinary);TestTrue(TEXT("Directional window is active before stagger"),Begin(Token,FVector::ForwardVector));Hero->CrowdControl->ApplyStagger(.5f,FVector::ZeroVector);Tick();
    TestEqual(TEXT("Stagger clears directional wind"),Wind->GetActiveDirectionalWindCount(),0);
    TestFalse(TEXT("Stagger refuses late begin callbacks"),Begin(Token,FVector::ForwardVector));
    Hero->CrowdControl->ClearStagger();ID=Play(Ordinary);TestTrue(TEXT("Directional window is active before external interruption"),Begin(Token,FVector::ForwardVector));
    Anim->Montage_Stop(0);Tick();
    TestEqual(TEXT("An interrupted montage is cleaned even if its end notify is missed"),Wind->GetActiveDirectionalWindCount(),0);
    TestFalse(TEXT("Stopped montage rejects stale begin"),Begin(Token,FVector::ForwardVector));
    Profile->NotifyReleaseSeconds=.4f;
    for (int32 Hz : {30,120})
    {
        Wind->StopAllWind(); ID=Play(Ordinary);
        TestTrue(TEXT("Release test opens a valid window"),Begin(Token,FVector::ForwardVector));
        auto* Released=FindMotor(Profile); const FVector FixedPosition=Released->GetComponentLocation();
        Wind->EndDirectionalWind(Token,ID);
        TestEqual(TEXT("Ended window retires its gameplay identity immediately"),Wind->GetActiveDirectionalWindCount(),0);
        TestTrue(TEXT("Notify end retains wind injection for fade"),Released->IsRegistered() && Released->bEnabled);
        Hero->AddActorWorldOffset(FVector(10,0,0));
        for (int32 I=0;I<Hz/5;++I) Wind->TickComponent(1.f/Hz,LEVELTICK_All,nullptr);
        TestTrue(TEXT("Half-duration release is half-strength at either frame rate"),FMath::IsNearlyEqual(Released->StrengthScale,.5f,.001f));
        TestTrue(TEXT("Released wind remains at its final world position"),Released->GetComponentLocation().Equals(FixedPosition));
        for (int32 I=0;I<Hz;++I) Wind->TickComponent(1.f/Hz,LEVELTICK_All,nullptr);
        TestNull(TEXT("Release destroys its motor after settling"),FindMotor(Profile));
    }
    Profile->NotifyReleaseSeconds=0;
    ID=Play(Ordinary);TestTrue(TEXT("Directional window is active before death"),Begin(Token,FVector::ForwardVector));Hero->Die();Tick();
    TestEqual(TEXT("Death removes directional wind"),Wind->GetActiveDirectionalWindCount(),0);
    TestNull(TEXT("Death leaves no authored wind motor"),FindMotor(Profile));
    TestFalse(TEXT("Dead character rejects stale begin"),Begin(Token,FVector::ForwardVector));
    Cleanup();return true;
}
#endif
