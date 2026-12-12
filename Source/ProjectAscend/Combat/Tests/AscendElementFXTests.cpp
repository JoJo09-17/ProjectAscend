#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Effects/AscendElementFX.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Player/AscendPlayerState.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "NiagaraSystem.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendElementFXTest,"Ascend.Combat.ElementFX.RoutingAndMigration",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FAscendElementFXTest::RunTest(const FString&)
{
    auto* Set=NewObject<UAscendElementFXSet>();
    Set->DefaultProfile=NewObject<UAscendElementFXProfile>(Set);
    auto* Fire=NewObject<UAscendElementFXProfile>(Set);
    auto* Water=NewObject<UAscendElementFXProfile>(Set);
    Set->Elements.Add(EAscendElement::Fire,Fire); Set->Elements.Add(EAscendElement::Water,Water);
    const FName Key(TEXT("Saber.Light01.Trail01"));
    Set->DefaultProfile->Cues.Add(Key);
    Fire->Cues.Add(Key);
    auto& WaterCue=Water->Cues.Add(Key); WaterCue.Mode=EAscendFXOverride::Inherit;
    TestTrue(TEXT("Inherit resolves the common configuration"),Set->Resolve(Key,EAscendElement::Water)==Set->DefaultProfile->Cues.Find(Key));
    WaterCue.Mode=EAscendFXOverride::Disabled;
    TestNull(TEXT("Explicit disable suppresses common fallback"),Set->Resolve(Key,EAscendElement::Water));
    WaterCue.Mode=EAscendFXOverride::Replace;
    TestTrue(TEXT("Empty replacement stays empty instead of inheriting"),Set->Resolve(Key,EAscendElement::Water)==&WaterCue);
    TestNull(TEXT("Unknown event stays silent"),Set->Resolve(TEXT("Missing"),EAscendElement::Fire));
    // Migrate temporary copies: live profiles may have been tuned by artists
    // since migration, so historical backups must not freeze their settings.
    auto* Authored=LoadObject<UAscendMeleeProfile>(nullptr,TEXT("/Game/ArtAsset/Character/HellGirl/Gameplay/Configuration/DA_Saber_HellGirl.DA_Saber_HellGirl"));
    auto* SavedSet=LoadObject<UAscendElementFXSet>(nullptr,TEXT("/Game/Combat/FX/Saber/Light/DA_SaberFX_Light_Set.DA_SaberFX_Light_Set"));
    if (!Authored || !SavedSet) { AddError(TEXT("Run MigrateSaberLightElementFX.py first")); return false; }
    TArray<FAscendMeleeAttack> Attacks=Authored->LightAttacks; Attacks.Append(Authored->LightThirdFollowUps);
    int32 Migrated=0;
    for (const auto& Attack:Attacks)
    {
        auto* AuthoredMontage=Attack.Montage.Get();
        const FString BackupPath=TEXT("/Game/Combat/FX/Saber/Light/LegacyBackup/")+AuthoredMontage->GetName()+TEXT(".")+AuthoredMontage->GetName();
        auto* Backup=LoadObject<UAnimMontage>(nullptr,*BackupPath);
        if (!Backup) { AddError(TEXT("Missing pre-migration montage backup")); continue; }
        auto* Montage=DuplicateObject<UAnimMontage>(Backup,GetTransientPackage(),MakeUniqueObjectName(GetTransientPackage(),UAnimMontage::StaticClass()));
        auto* MigrationSet=NewObject<UAscendElementFXSet>();
        auto* MigrationFire=NewObject<UAscendElementFXProfile>(MigrationSet);
        MigrationSet->Elements.Add(EAscendElement::Fire,MigrationFire);
        TestTrue(TEXT("Backup FX can be migrated"),MigrationSet->MigrateMontage(Montage,MigrationFire,TEXT("Test.Attack"))>0);
        TestEqual(TEXT("Event count unchanged"),Montage->Notifies.Num(),Backup->Notifies.Num());
        for (int32 I=0;I<FMath::Min(Montage->Notifies.Num(),Backup->Notifies.Num());++I)
        {
            const auto& Before=Backup->Notifies[I]; const auto& After=Montage->Notifies[I];
            TestEqual(TEXT("Exact trigger time preserved"),After.GetTriggerTime(),Before.GetTriggerTime());
            TestEqual(TEXT("Exact window duration preserved"),After.GetDuration(),Before.GetDuration());
            TestEqual(TEXT("Notify track preserved"),After.TrackIndex,Before.TrackIndex);
            UObject* Original=Before.Notify ? static_cast<UObject*>(Before.Notify.Get()) : Before.NotifyStateClass.Get();
            UObject* Copy=nullptr;
            if (auto* Marker=Cast<UAscendElementFXNotify>(After.Notify))
            { const auto* Recipe=MigrationSet->Resolve(Marker->Cue,EAscendElement::Fire); if (Recipe && Recipe->Bursts.Num()==1) Copy=Recipe->Bursts[0]; }
            else if (auto* WindowMarker=Cast<UAscendElementFXWindow>(After.NotifyStateClass))
            {
                const auto* Recipe=MigrationSet->Resolve(WindowMarker->Cue,EAscendElement::Fire);
                if (Recipe && Recipe->WeaponTrails.Num()==1) Copy=Recipe->WeaponTrails[0];
                if (Recipe && Recipe->CanvasParameters.Num()==1) Copy=Recipe->CanvasParameters[0];
            }
            else Copy=After.Notify ? static_cast<UObject*>(After.Notify.Get()) : After.NotifyStateClass.Get();
            if (!Original || !Copy || Original->GetClass()!=Copy->GetClass()) { AddError(TEXT("Migrated preset type mismatch")); continue; }
            for (TFieldIterator<FProperty> It(Original->GetClass()); It; ++It)
                if (It->HasAnyPropertyFlags(CPF_Edit))
                    TestTrue(FString::Printf(TEXT("%s preserves %s"),*Montage->GetName(),*It->GetName()),It->Identical_InContainer(Original,Copy));
            if (Cast<UAscendElementFXNotify>(After.Notify) || Cast<UAscendElementFXWindow>(After.NotifyStateClass)) ++Migrated;
        }
    }
    TestTrue(TEXT("All four light ordinals plus third-light slices migrated"),Migrated>=20);
    // Exercise two montage instances against the same marker. Late End must not
    // affect its replay, and selecting a different recipe must not mutate Fire.
    auto* Manny=LoadObject<UAscendMeleeProfile>(nullptr,TEXT("/Game/Combat/Melee/Profiles/DA_Saber_Manny.DA_Saber_Manny"));
    auto* Mesh=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
    if (!Manny || !Mesh) { AddError(TEXT("Missing runtime fixture")); return false; }
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    auto& Context=GEngine->CreateNewWorldContext(EWorldType::Game); Context.SetCurrentWorld(World); World->InitializeActorsForPlay(FURL());
    auto* Hero=World->SpawnActor<AAscendCharacterBase>(); Hero->SetPlayerState(World->SpawnActor<AAscendPlayerState>());
    Hero->MeleeCombat->Profile=Manny; Hero->GetMesh()->SetSkeletalMesh(Mesh); Hero->DispatchBeginPlay();
    auto* Anim=Hero->GetMesh()->GetAnimInstance();
    if (!Anim) { AddError(TEXT("Missing anim instance")); World->DestroyWorld(false); GEngine->DestroyWorldContext(World); return false; }
    auto* Montage=Manny->LightAttacks[0].Montage.Get();
    auto* Marker=NewObject<UAscendElementFXWindow>(); Marker->Set=Set; Marker->Cue=Key;
    FAnimNotifyEvent Event; Event.NotifyStateClass=Marker; Event.SetDuration(.3f);
    Anim->Montage_Play(Montage);
    auto* Instance=Anim->GetActiveInstanceForMontage(Montage);
    FBranchingPointNotifyPayload Payload(Hero->GetMesh(),Montage,&Event,Instance->GetInstanceID());
    Marker->BranchingPointNotifyBegin(Payload);
    auto* Driver=Hero->FindComponentByClass<UAscendElementFXComponent>();
    if (!Driver) { AddError(TEXT("No FX driver")); World->DestroyWorld(false); GEngine->DestroyWorldContext(World); return false; }
    TestEqual(TEXT("One event resolves once"),Driver->GetPlaybackCount(),1);
    Marker->BranchingPointNotifyBegin(Payload); TestEqual(TEXT("Duplicate Begin does not duplicate FX"),Driver->GetResolvedEventCount(),1);
    for (int32 Loop=0;Loop<20;++Loop)
    {
        Payload.bReachedEnd=true; Marker->BranchingPointNotifyEnd(Payload);
        Payload.bReachedEnd=false; Marker->BranchingPointNotifyBegin(Payload);
        TestEqual(TEXT("Looping skill re-entry retires its previous window"),Driver->GetPlaybackCount(),1);
    }
    const auto OldPayload=Payload;
    Anim->Montage_Stop(0); Driver->TickComponent(.01f,LEVELTICK_All,nullptr);
    TestEqual(TEXT("Interrupted montage removes its playback"),Driver->GetPlaybackCount(),0);
    Anim->Montage_Play(Montage); Payload.MontageInstanceID=Anim->GetActiveInstanceForMontage(Montage)->GetInstanceID();
    Marker->BranchingPointNotifyBegin(Payload);
    auto LateEnd=OldPayload; Marker->BranchingPointNotifyEnd(LateEnd);
    TestEqual(TEXT("Late old End retains the new playback"),Driver->GetPlaybackCount(),1);
    Anim->Montage_Stop(0); Driver->TickComponent(.01f,LEVELTICK_All,nullptr);
    TestEqual(TEXT("Cancellation needs no End notification"),Driver->GetPlaybackCount(),0);
    World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
    // Components may receive deferred EndPlay after their transient world is
    // destroyed. Exercise that boundary before the next real PIE session.
    CollectGarbage(RF_NoFlags);
    return true;
}
#endif
