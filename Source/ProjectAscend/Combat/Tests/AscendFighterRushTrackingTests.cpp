#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendFighterSkillProfile.h"
#include "Combat/AscendDummyEnemy.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Player/AscendPlayerState.h"
#include "Player/AscendPlayerController.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendFighterRushTrackingTest,"Ascend.Combat.Fighter.RushTracking",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAscendFighterRushTrackingTest::RunTest(const FString&)
{
    auto* Saved=LoadObject<UAscendMeleeProfile>(nullptr,TEXT("/Game/Combat/Melee/Profiles/DA_Fighter_Manny.DA_Fighter_Manny"));
    auto* Mesh=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
    auto* DummyClass=LoadClass<AAscendDummyEnemy>(nullptr,TEXT("/Game/Blueprints/AI/BP_Dummy.BP_Dummy_C"));
    if (!Saved || !Saved->FighterSkill1 || !Mesh || !DummyClass) { AddError(TEXT("Fighter / Dummy assets are missing")); return false; }
    const FName Name=MakeUniqueObjectName(nullptr,UWorld::StaticClass(),TEXT("RushTrackingWorld"));
    FWorldContext& Context=GEngine->CreateNewWorldContext(EWorldType::Game);
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false,Name,GetTransientPackage());
    Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
    FActorSpawnParameters Spawn; Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto AddBox=[&](const FVector& Location,const FVector& Extent,ECollisionChannel Type)
    {
        auto* Actor=World->SpawnActor<AActor>();
        auto* Box=NewObject<UBoxComponent>(Actor); Actor->SetRootComponent(Box);
        Box->SetBoxExtent(Extent); Box->SetCollisionProfileName(TEXT("BlockAll"));
        Box->SetCollisionObjectType(Type); Box->RegisterComponent(); Actor->SetActorLocation(Location);
        return Actor;
    };
    AddBox(FVector(0,0,-20),FVector(4000,4000,20),ECC_WorldStatic);
    auto* Hero=World->SpawnActor<AAscendCharacterBase>(FVector(0,0,98),FRotator::ZeroRotator,Spawn);
    Hero->GetCapsuleComponent()->InitCapsuleSize(42,96);
    auto* PS=World->SpawnActor<AAscendPlayerState>(); Hero->SetPlayerState(PS);
    auto* Controller=World->SpawnActor<AAscendPlayerController>();
    Controller->SetAsLocalPlayerController();
    Controller->SpawnPlayerCameraManager();
    auto* Combat=Hero->MeleeCombat.Get(); Combat->Profile=DuplicateObject<UAscendMeleeProfile>(Saved,Hero);
    auto* Skill=DuplicateObject<UAscendFighterSkillProfile>(Saved->FighterSkill1,Hero); Combat->Profile->FighterSkill1=Skill;
    Hero->GetMesh()->SetSkeletalMesh(Mesh);
    Hero->GetMesh()->SetRelativeLocation(FVector(0,0,-96)); Hero->GetMesh()->SetRelativeRotation(FRotator(0,-90,0));
    Hero->DispatchBeginPlay(); Controller->Possess(Hero);
    auto* Movement=Hero->GetCharacterMovement(); Movement->bOrientRotationToMovement=false;
    auto* Anim=Hero->GetMesh()->GetAnimInstance();
    auto* Target=World->SpawnActor<AAscendDummyEnemy>(DummyClass,FVector(420,60,98),FRotator(0,180,0),Spawn);
    Target->DispatchBeginPlay();
    const float Stop=Hero->GetCapsuleComponent()->GetScaledCapsuleRadius()+Target->GetCapsuleComponent()->GetScaledCapsuleRadius()+Skill->RushContactGap;
    auto Start=[&]()
    {
        Combat->CancelAttack(); Anim->Montage_Stop(0.f);
        auto* ASC=Hero->GetAbilitySystemComponent();
        ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxManaAttribute(),10000.f);
        ASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(),10000.f);
        Movement->SetMovementMode(MOVE_Walking); Hero->SetActorLocation(FVector(0,0,98)); Hero->SetActorRotation(FRotator::ZeroRotator);
        TestTrue(TEXT("Skill starts for tracking test"),Combat->RequestFighterSkill());
        Combat->AdvanceFighterSkill(2);
        // The existing RushSkill test covers input expiry. Keep a rhythm while simulating movement here.
        Combat->RushPressCount=2; Combat->LastRushPress=World->GetTimeSeconds();
    };
    Start();
    TestEqual(TEXT("Skill acquires a nearby hostile"),Combat->GetFighterRushTarget(),static_cast<AAscendCharacterBase*>(Target));
    auto* Other=World->SpawnActor<AAscendDummyEnemy>(DummyClass,FVector(170,-120,98),FRotator::ZeroRotator,Spawn); Other->DispatchBeginPlay();
    Combat->UpdateFighterRushTargeting(.016f);
    TestEqual(TEXT("A closer enemy cannot steal a running rush"),Combat->GetFighterRushTarget(),static_cast<AAscendCharacterBase*>(Target));
    Other->SetActorLocation(FVector(3000,0,98));
    const FVector Authored(120,40,7);
    const FVector Steered=Combat->SteerFighterRushRootMotion(Authored,.016f);
    TestTrue(TEXT("Approach is speed bounded and preserves vertical root motion"),Steered.Size2D()<=Skill->RushFollowSpeed*.016f+.01f && Steered.Z==7);
    Target->SetActorLocation(Hero->GetActorLocation()+FVector(Stop,0,0));
    TestTrue(TEXT("Authored entry cannot push through a target already in range"),Combat->SteerFighterRushRootMotion(Authored,.1f).Size2D()<.01f);
    Skill->bEnableRushTracking=false;
    TestTrue(TEXT("DA can restore the authored movement"),Combat->SteerFighterRushRootMotion(Authored,.1f).Equals(Authored));
    Skill->bEnableRushTracking=true;
    Target->SetActorLocation(FVector(420,60,98));
    Target->SetActorLocation(FVector(420,60,98+Skill->RushMaxHeightDifference+20));
    Combat->UpdateFighterRushTargeting(.016f);
    TestNull(TEXT("Tracking excludes other floors"),Combat->GetFighterRushTarget());
    Target->SetActorLocation(FVector(420,60,98));
    for (ECollisionChannel Type : {ECC_WorldStatic,ECC_WorldDynamic})
    {
        auto* Wall=AddBox(FVector(210,30,150),FVector(20,150,150),Type);
        Combat->UpdateFighterRushTargeting(.016f);
        TestNull(TEXT("Static walls and closed dynamic doors block acquisition"),Combat->GetFighterRushTarget());
        TestTrue(TEXT("Blocked targets do not add chase motion"),Combat->SteerFighterRushRootMotion(FVector::ZeroVector,.016f).IsNearlyZero());
        Wall->Destroy();
    }
    Target->SetActorLocation(FVector(Skill->RushTargetRange+100,0,98));
    Combat->UpdateFighterRushTargeting(.016f);
    TestNull(TEXT("Tracking respects the DA maximum range"),Combat->GetFighterRushTarget());

    // Drive the actual movement component, montage poses, native punch notifies and collision traces.
    // The target moves backwards/sideways each frame in addition to its own authored hit reaction.
    for (const FVector2D Scenario : {FVector2D(30,.5),FVector2D(60,1),FVector2D(120,2.5)})
    {
        Target->SetActorLocation(FVector(420,60,98)); Start();
        Anim->Montage_SetPlayRate(Combat->CurrentAttack.Montage,Scenario.Y);
        const float Dt=1.f/Scenario.X;
        const int32 Frames=FMath::RoundToInt(Scenario.X*2.5f);
        const float Before=Target->GetAbilitySystemComponent()->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
        int32 HitFrames=0; double WorstSettledGap=0.;
        for (int32 Frame=0;Frame<Frames;++Frame)
        {
            World->Tick(LEVELTICK_TimeOnly,Dt);
            Combat->LastRushPress=World->GetTimeSeconds();
            const float Previous=Target->GetAbilitySystemComponent()->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
            Target->AddActorWorldOffset(FVector(65,45,0)*Dt,true);
            Target->GetCharacterMovement()->TickComponent(Dt,LEVELTICK_All,nullptr);
            Target->GetMesh()->RefreshBoneTransforms();
            Movement->TickComponent(Dt,LEVELTICK_All,nullptr);
            Hero->GetMesh()->RefreshBoneTransforms();
            Combat->TickComponent(Dt,LEVELTICK_All,nullptr);
            if (Target->GetAbilitySystemComponent()->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute())<Previous) { ++HitFrames; }
            if (Frame>Frames/2) { WorstSettledGap=FMath::Max(WorstSettledGap,FVector::Dist2D(Hero->GetActorLocation(),Target->GetActorLocation())); }
        }
        const float Lost=Before-Target->GetAbilitySystemComponent()->GetNumericAttribute(UAscendAttributeSet::GetHealthAttribute());
        AddInfo(FString::Printf(TEXT("Rush tracking %.0f fps / %.1fx: %d hit frames, %.1f damage, worst settled distance %.1f (stop %.1f)"),Scenario.X,Scenario.Y,HitFrames,Lost,WorstSettledGap,Stop));
        TestTrue(TEXT("Moving, recoiling target stays in punching distance"),WorstSettledGap<Stop+35.f);
        TestTrue(TEXT("Real repeated punch sweeps damage the moving enemy"),HitFrames>=5 && Lost>=15.f);
        TestTrue(TEXT("Following preserves the same looping stage and movement lock"),Combat->GetFighterSkillStage()==2 && Combat->IsAttackMovementLocked());
    }
    Target->Die(); Other->SetActorLocation(Hero->GetActorLocation()+Hero->GetActorForwardVector()*180);
    Combat->UpdateFighterRushTargeting(.016f);
    TestEqual(TEXT("Death releases the old target and permits a nearby replacement"),Combat->GetFighterRushTarget(),static_cast<AAscendCharacterBase*>(Other));
    TestTrue(TEXT("Dodge can cancel tracking"),Hero->TryInterruptNormalAttack());
    TestNull(TEXT("Cancellation releases the target"),Combat->GetFighterRushTarget());
    TestTrue(TEXT("Cancellation cannot leave any chase delta"),Combat->SteerFighterRushRootMotion(Authored,.016f).Equals(Authored));
    TestFalse(TEXT("Cancellation closes damage and unlocks movement"),Combat->IsDamageWindowOpen() || Combat->IsAttackMovementLocked());
    Controller->UnPossess(); World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
    return true;
}
#endif
