#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/AscendPlayer3CComponent.h"
#include "Combat/AscendPlayer3CProfile.h"
#include "Combat/AscendSaberAnimInstance.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendDummyEnemy.h"
#include "Character/Player/AscendPlayerCharacter.h"
#include "Character/Player/AscendPlayerState.h"
#include "Player/AscendPlayerController.h"
#include "Animation/AnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "GameFramework/SpringArmComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "InputActionValue.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendPlayer3CTest,"Ascend.Combat.Player3C.InputCameraSprint",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendPlayer3CTest::RunTest(const FString&)
{
    auto* Saved=LoadObject<UAscendPlayer3CProfile>(nullptr,TEXT("/Game/Combat/Player/DA_Player3C.DA_Player3C"));
    auto* Fighter=LoadObject<UAscendMeleeProfile>(nullptr,TEXT("/Game/Combat/Melee/Profiles/DA_Fighter_Manny.DA_Fighter_Manny"));
    auto* Mesh=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
    if (!Saved || !Fighter || !Mesh) { AddError(TEXT("Player 3C assets missing")); return false; }
    const FName Name=MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("Player3CWorld"));
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,Name,GetTransientPackage());
    Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
    auto* Floor=World->SpawnActor<AActor>();
    auto* Box=NewObject<UBoxComponent>(Floor); Floor->SetRootComponent(Box);
    Box->SetBoxExtent(FVector(10000,10000,20)); Box->SetCollisionProfileName(TEXT("BlockAll"));
    Box->RegisterComponent(); Floor->SetActorLocation(FVector(0,0,-20));
    FActorSpawnParameters Spawn; Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Hero=World->SpawnActor<AAscendPlayerCharacter>(FVector(0,0,98),FRotator::ZeroRotator,Spawn);
    Hero->SetPlayerState(World->SpawnActor<AAscendPlayerState>());
    auto* Controller=World->SpawnActor<AAscendPlayerController>();
    Controller->SetAsLocalPlayerController(); Controller->SpawnPlayerCameraManager();
    Hero->MeleeCombat->Profile=Fighter; Hero->GetMesh()->SetSkeletalMesh(Mesh);
    Hero->DispatchBeginPlay(); Controller->Possess(Hero);
    auto* Controls=Hero->FindComponentByClass<UAscendPlayer3CComponent>();
    auto* Settings=DuplicateObject<UAscendPlayer3CProfile>(Saved,Hero); Controls->Profile=Settings;
    auto* Move=Hero->GetCharacterMovement(); Move->SetMovementMode(MOVE_Walking); Move->MaxWalkSpeed=600.f;
    auto* Camera=Hero->GetTopDownCameraComponent(); auto* Boom=Hero->GetCameraBoom();
    const float InitialFOV=Camera->FieldOfView;
    const FRotator InitialRotation=Boom->GetComponentRotation();
    auto B=[&](bool Pressed) { Controller->HandleMappedButton(FInputActionValue(Pressed),2,true,Pressed); };
    auto Step=[&](int32 Frames,float Dt,bool bMovement)
    {
        for (int32 I=0;I<Frames;++I)
        {
            World->Tick(LEVELTICK_TimeOnly,Dt);
            if (bMovement)
            {
                Controls->SetMoveInput(1.f); Hero->AddMovementInput(FVector::YAxisVector);
                Move->TickComponent(Dt,LEVELTICK_All,nullptr);
            }
            Controls->TickComponent(Dt,LEVELTICK_All,nullptr);
            Boom->TickComponent(Dt,LEVELTICK_All,nullptr);
        }
    };
    Controller->GamepadMoveValue=FVector2D(1,0);
    B(true);
    TestTrue(TEXT("B starts dodge immediately"),Move->GetRootMotionSource(TEXT("GamepadDodge")).IsValid());
    TestFalse(TEXT("Press cannot sprint during dodge"),Controls->IsSprinting());
    const double Cooldown=Controller->NextDodgeTime;
    B(true); TestEqual(TEXT("Repeated press cannot replay dodge"),Controller->NextDodgeTime,Cooldown);
    B(false); Step(70,1.f/60,true);
    TestFalse(TEXT("Tap never leaves sprint intent"),Controls->IsSprinting());
    B(true); Step(90,1.f/60,true);
    TestTrue(TEXT("Held B flows from dodge to sprint"),Controls->IsSprinting());
    TestTrue(TEXT("Actual movement reaches sprint speed"),Move->Velocity.Size2D()>880.f);
    TestEqual(TEXT("Sprint preserves authored base speed"),Move->MaxWalkSpeed,600.f);
    TestTrue(TEXT("Real sprint widens FOV"),Camera->FieldOfView>InitialFOV+8.f);
    auto* Anim=Cast<UAscendSaberAnimInstance>(Hero->GetMesh()->GetAnimInstance());
    if (TestNotNull(TEXT("Shared locomotion instance"),Anim))
    {
        Anim->NativeUpdateAnimation(1.f/60);
        TestTrue(TEXT("Stride rate tracks speed"),FMath::IsNearlyEqual(Anim->SaberLocomotionPlayRate,1.5f,.03f));
    }
    B(false); TestEqual(TEXT("Release restores base speed cap immediately"),Move->GetMaxSpeed(),600.f);
    Step(60,1.f/60,true);
    TestTrue(TEXT("FOV eases back after release"),FMath::IsNearlyEqual(Camera->FieldOfView,InitialFOV,.1f));
    const double ReleasedCooldown=Controller->NextDodgeTime;
    B(false); TestEqual(TEXT("Release never dodges again"),Controller->NextDodgeTime,ReleasedCooldown);
    auto Hold=[&]() { Controls->ResetSprintInput(); Controls->SetDodgeButtonHeld(true); Controls->SetMoveInput(1.f); Step(30,1.f/60,false); };
    Hold(); Move->Velocity=FVector::ZeroVector; Step(80,1.f/60,false);
    TestTrue(TEXT("Holding B without velocity cannot zoom out"),FMath::IsNearlyEqual(Camera->FieldOfView,InitialFOV,.1f));
    Controls->SetMoveInput(0.f); TestFalse(TEXT("No movement input suspends sprint"),Controls->IsSprinting());
    Controls->SetMoveInput(1.f); Move->SetMovementMode(MOVE_Falling);
    TestFalse(TEXT("Sprint cannot accelerate airborne movement"),Controls->IsSprinting()); Move->SetMovementMode(MOVE_Walking);
    Controller->PostProcessInput(1.f/60,true); TestFalse(TEXT("Pause clears sprint input"),Controls->IsSprinting());
    Hold(); Controller->FlushPressedKeys(); TestFalse(TEXT("Focus flush clears sprint input"),Controls->IsSprinting());
    Hold(); Controller->HandleKeyboardActivity(FInputActionValue(FVector2D(1,0)));
    Controller->ProcessGamepadInput(1.f/60); TestFalse(TEXT("Keyboard clears gamepad sprint"),Controls->IsSprinting());
    for (const TCHAR* Role : {TEXT("Saber"),TEXT("Fighter"),TEXT("Archer")})
    {
        const FString Path=FString::Printf(TEXT("/Game/Combat/Melee/Profiles/DA_%s_Manny.DA_%s_Manny"),Role,Role);
        auto* Profile=LoadObject<UAscendMeleeProfile>(nullptr,*Path); Hero->MeleeCombat->Profile=Profile;
        Hold();
        const bool Started=Profile->CombatStyle==EAscendCombatProfileStyle::Archer ? Hero->PlayRangedAttackAnimation(false,0.f) : Hero->MeleeCombat->RequestAttack(false);
        TestTrue(FString::Printf(TEXT("%s attack starts"),Role),Started);
        TestFalse(FString::Printf(TEXT("%s attack blocks sprint"),Role),Controls->IsSprinting());
        TestEqual(TEXT("Attack cannot inherit sprint cap"),Move->GetMaxSpeed(),600.f);
        Hero->TryInterruptNormalAttack(); Hero->MeleeCombat->CancelAttack();
        if (auto* Instance=Hero->GetMesh()->GetAnimInstance()) { Instance->Montage_Stop(0.f); }
    }
    Hero->MeleeCombat->Profile=Fighter; Controls->ResetSprintInput();
    auto* Target=World->SpawnActor<AAscendDummyEnemy>(Hero->GetActorLocation()+FVector(500,0,0),FRotator::ZeroRotator,Spawn);
    Target->DispatchBeginPlay(); Controller->bUsingGamepad=true; Controller->LockedTarget=Target;
    Step(90,1.f/60,false);
    TestTrue(TEXT("Framing biases toward enemy within bound"),Boom->TargetOffset.X>130.f && Boom->TargetOffset.Size2D()<=Settings->MaximumTargetOffset+.1f);
    const FVector BeforeSwitch=Boom->TargetOffset;
    Target->SetActorLocation(Hero->GetActorLocation()+FVector(-500,0,0)); Step(1,1.f/60,false);
    TestTrue(TEXT("Target changes blend smoothly"),(Boom->TargetOffset-BeforeSwitch).Size2D()<30.f);
    TestTrue(TEXT("Camera yaw and pitch stay fixed"),Boom->GetComponentRotation().Equals(InitialRotation,.001f));
    Target->Die(); Step(120,1.f/60,false);
    TestTrue(TEXT("Dead target releases composition"),Boom->TargetOffset.IsNearlyZero(.1f));
    for (int32 FPS : {30,60,120})
    {
        Hold(); Move->Velocity=FVector(0,900,0); Step(FPS,1.f/FPS,false);
        const FVector Ideal=Hero->GetActorLocation()+Boom->TargetOffset-Boom->GetComponentRotation().Vector()*Boom->TargetArmLength;
        TestTrue(TEXT("Camera stays inside lag bound"),FVector::Dist(Camera->GetComponentLocation(),Ideal)<=Boom->CameraLagMaxDistance+1.f);
        TestTrue(FString::Printf(TEXT("FOV converges at %d FPS"),FPS),FMath::IsNearlyEqual(Camera->FieldOfView,InitialFOV+Settings->SprintFOVIncrease,.15f));
        Controls->ResetSprintInput(); Step(FPS*2,1.f/FPS,false);
    }
    Hold(); Controller->UnPossess(); TestFalse(TEXT("Unpossess clears sprint"),Controls->IsSprinting());
    Controller->Possess(Hero); TestFalse(TEXT("Repossess cannot reuse held B"),Controls->IsSprinting());
    Hold(); Hero->Die(); TestFalse(TEXT("Death blocks sprint immediately"),Controls->IsSprinting());
    World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
    return true;
}
#endif
