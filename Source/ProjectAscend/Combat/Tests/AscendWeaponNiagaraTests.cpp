#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Effects/AscendWeaponNiagaraNotify.h"
#include "Effects/AscendNinjaNiagaraNotify.h"
#include "Effects/AscendNinjaCanvasBindingComponent.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Player/AscendPlayerState.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAscendWeaponNiagaraTest, "Ascend.Combat.WeaponNiagara.Lifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FAscendWeaponNiagaraTest::RunTest(const FString&)
{
    auto* Profile = LoadObject<UAscendMeleeProfile>(nullptr, TEXT("/Game/Combat/Melee/Profiles/DA_Saber_Manny.DA_Saber_Manny"));
    auto* Mesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
    auto* System = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/ArtAsset/VFX/Niagara/Katana/NS_Katana_Trail.NS_Katana_Trail"));
    if (!Profile || Profile->LightAttacks.IsEmpty() || !Mesh || !System) { AddError(TEXT("Missing fixtures")); return false; }
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    auto& Context = GEngine->CreateNewWorldContext(EWorldType::Game); Context.SetCurrentWorld(World);
    World->InitializeActorsForPlay(FURL());
    auto* Hero = World->SpawnActor<AAscendCharacterBase>();
    Hero->SetPlayerState(World->SpawnActor<AAscendPlayerState>());
    Hero->MeleeCombat->Profile = Profile; Hero->GetMesh()->SetSkeletalMesh(Mesh); Hero->DispatchBeginPlay();
    auto Cleanup = [&]() { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
    auto* Anim = Hero->GetMesh()->GetAnimInstance();
    auto* Weapon = Hero->MeleeCombat->GetWeaponVisual();
    if (!Anim || !Weapon) { AddError(TEXT("Missing runtime weapon or animation")); Cleanup(); return false; }
    auto* Montage = Profile->LightAttacks[0].Montage.Get();
    auto* Notify = NewObject<UAscendWeaponNiagaraNotify>(); Notify->NiagaraSystem = System;
    Notify->SocketName = NAME_None; Notify->TailLifetime = .3f; Notify->LocationOffset = FVector(3,4,5);
    FAnimNotifyEvent Event; Event.NotifyStateClass = Notify; Event.SetDuration(.5f);
    Anim->Montage_Play(Montage);
    auto* Instance = Anim->GetActiveInstanceForMontage(Montage);
    if (!Instance) { AddError(TEXT("Montage did not start")); Cleanup(); return false; }
    FBranchingPointNotifyPayload Payload(Hero->GetMesh(), Montage, &Event, Instance->GetInstanceID());
    Notify->BranchingPointNotifyBegin(Payload);
    auto* Driver = Hero->FindComponentByClass<UAscendWeaponNiagaraComponent>();
    auto* FX = Driver ? Driver->BeginWindow(Notify, Payload) : nullptr;
    if (!FX) { AddError(TEXT("No weapon Niagara spawned (run with rendering enabled)")); Cleanup(); return false; }
    TestEqual(TEXT("Attaches to actual weapon, not character mesh"), FX->GetAttachParent(), Weapon);
    TestTrue(TEXT("Preserves authored offset"), FX->GetRelativeLocation().Equals(Notify->LocationOffset));
    TestEqual(TEXT("Duplicate begin is idempotent"), Driver->BeginWindow(Notify, Payload), FX);
    TWeakObjectPtr<UNiagaraComponent> First(FX);
    Notify->BranchingPointNotifyEnd(Payload);
    Driver->TickComponent(.4f, LEVELTICK_All, nullptr);
    TestTrue(TEXT("Tail has bounded lifetime"), !First.IsValid() || First->IsBeingDestroyed());
    const auto OldPayload = Payload;
    Anim->Montage_Stop(0); Anim->Montage_Play(Montage);
    Instance = Anim->GetActiveInstanceForMontage(Montage); Payload.MontageInstanceID = Instance->GetInstanceID();
    FX = Driver->BeginWindow(Notify, Payload);
    if (!FX) { AddError(TEXT("Replay did not spawn")); Cleanup(); return false; }
    auto LateEnd = OldPayload; Notify->BranchingPointNotifyEnd(LateEnd);
    Driver->TickComponent(.01f, LEVELTICK_All, nullptr);
    TestFalse(TEXT("Old end cannot destroy replay"), FX->IsBeingDestroyed());
    TWeakObjectPtr<UNiagaraComponent> Replay(FX);
    Anim->Montage_Stop(.2f); Driver->TickComponent(.4f, LEVELTICK_All, nullptr);
    TestTrue(TEXT("Interruption cleans up without End notify"), !Replay.IsValid() || Replay->IsBeingDestroyed());
    Anim->Montage_Play(Montage); Instance = Anim->GetActiveInstanceForMontage(Montage);
    Payload.MontageInstanceID = Instance->GetInstanceID();
    Notify->SocketName = TEXT("MissingWeaponSocketForTest");
    AddExpectedError(TEXT("socket 'MissingWeaponSocketForTest' missing"), EAutomationExpectedErrorFlags::Contains, 1);
    TestNull(TEXT("Missing socket fails explicitly"), Driver->BeginWindow(Notify, Payload));
    Notify->SocketName = NAME_None; FX = Driver->BeginWindow(Notify, Payload);
    TWeakObjectPtr<UNiagaraComponent> Last(FX); Driver->DestroyComponent();
    TestTrue(TEXT("Destroying driver destroys remaining FX"), !Last.IsValid() || Last->IsBeingDestroyed());
    auto* CanvasNotify = NewObject<UAscendNinjaNiagaraNotify>();
    CanvasNotify->Template = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/Combat/FX/NS_AttackKatana_Light001.NS_AttackKatana_Light001"));
    CanvasNotify->Attached = true;
    const FAnimNotifyEventReference CanvasReference;
    CanvasNotify->Notify(Hero->GetMesh(), Montage, CanvasReference);
    auto* CanvasFX = Cast<UNiagaraComponent>(CanvasNotify->GetSpawnedEffect());
    TestNotNull(TEXT("Canvas notify preserves character attachment by default"), CanvasFX);
    if (CanvasFX) TestEqual(TEXT("Default parent is character mesh"), CanvasFX->GetAttachParent(), static_cast<USceneComponent*>(Hero->GetMesh()));
    CanvasNotify->AttachmentTarget = EAscendNinjaAttachmentTarget::PrimaryWeapon;
    CanvasNotify->WeaponSocketName = TEXT("Socket");
    CanvasNotify->LocationOffset = FVector(3,4,5);
    CanvasNotify->Notify(Hero->GetMesh(), Montage, CanvasReference);
    CanvasFX = Cast<UNiagaraComponent>(CanvasNotify->GetSpawnedEffect());
    TestNotNull(TEXT("Canvas notify spawns on weapon socket"), CanvasFX);
    if (CanvasFX)
    {
        TestEqual(TEXT("Canvas FX parent is actual weapon"), CanvasFX->GetAttachParent(), Weapon);
        TestEqual(TEXT("Canvas FX uses weapon socket"), CanvasFX->GetAttachSocketName(), CanvasNotify->WeaponSocketName);
        TestTrue(TEXT("Canvas FX preserves offset"), CanvasFX->GetRelativeLocation().Equals(CanvasNotify->LocationOffset));
    }
    TestNotNull(TEXT("Canvas binding is retained"), Hero->FindComponentByClass<UAscendNinjaCanvasBindingComponent>());
    CanvasNotify->Attached = false;
    CanvasNotify->Notify(Hero->GetMesh(), Montage, CanvasReference);
    CanvasFX = Cast<UNiagaraComponent>(CanvasNotify->GetSpawnedEffect());
    TestNotNull(TEXT("Detached weapon canvas FX spawns"), CanvasFX);
    if (CanvasFX)
    {
        TestNull(TEXT("Detached FX has no parent"), CanvasFX->GetAttachParent());
        TestTrue(TEXT("Detached FX snapshots weapon socket position"), CanvasFX->GetComponentLocation().Equals(
            Weapon->GetSocketTransform(CanvasNotify->WeaponSocketName).TransformPosition(CanvasNotify->LocationOffset)));
    }
    CanvasNotify->WeaponSocketName = TEXT("MissingCanvasWeaponSocketForTest");
    AddExpectedError(TEXT("weapon socket 'MissingCanvasWeaponSocketForTest' missing"), EAutomationExpectedErrorFlags::Contains, 1);
    CanvasNotify->Notify(Hero->GetMesh(), Montage, CanvasReference);
    TestNull(TEXT("Invalid weapon socket does not silently attach elsewhere"), CanvasNotify->GetSpawnedEffect());
    Cleanup();
    auto* PreviewWorld = UWorld::CreateWorld(EWorldType::EditorPreview, false);
    auto& PreviewContext = GEngine->CreateNewWorldContext(EWorldType::EditorPreview); PreviewContext.SetCurrentWorld(PreviewWorld);
    auto* PreviewOwner = PreviewWorld->SpawnActor<AActor>();
    auto* PreviewMesh = NewObject<USkeletalMeshComponent>(PreviewOwner); PreviewMesh->SetSkeletalMesh(Mesh);
    PreviewOwner->SetRootComponent(PreviewMesh); PreviewMesh->RegisterComponent();
    auto* PreviewWeapon = NewObject<UStaticMeshComponent>(PreviewOwner);
    PreviewWeapon->SetStaticMesh(Profile->WeaponAttachments[0].StaticMesh);
    PreviewWeapon->SetupAttachment(PreviewMesh, TEXT("AscendPreviewWeapon")); PreviewWeapon->RegisterComponent();
    Notify->SocketName = NAME_None;
    const FAnimNotifyEventReference Reference;
    Notify->NotifyBegin(PreviewMesh, Montage, .5f, Reference);
    auto* PreviewDriver = PreviewOwner->FindComponentByClass<UAscendWeaponNiagaraComponent>();
    FBranchingPointNotifyPayload PreviewPayload(PreviewMesh, Montage, &Event, INDEX_NONE);
    auto* PreviewFX = PreviewDriver ? PreviewDriver->BeginWindow(Notify, PreviewPayload) : nullptr;
    TestNotNull(TEXT("Editor preview spawns without gameplay combat component or anim instance"), PreviewFX);
    if (PreviewFX)
    {
        TestEqual(TEXT("Preview uses preview weapon attachment"), PreviewFX->GetAttachParent(), static_cast<USceneComponent*>(PreviewWeapon));
        TWeakObjectPtr<UNiagaraComponent> PreviewWeak(PreviewFX);
        Notify->NotifyEnd(PreviewMesh, Montage, Reference);
        PreviewDriver->TickComponent(.4f, LEVELTICK_All, nullptr);
        TestTrue(TEXT("Preview tail cleanup"), !PreviewWeak.IsValid() || PreviewWeak->IsBeingDestroyed());
    }
    CanvasNotify->Attached = true; CanvasNotify->WeaponSocketName = TEXT("Socket");
    CanvasNotify->Notify(PreviewMesh, Montage, Reference);
    CanvasFX = Cast<UNiagaraComponent>(CanvasNotify->GetSpawnedEffect());
    TestNotNull(TEXT("Canvas notify supports preview weapon"), CanvasFX);
    if (CanvasFX) TestEqual(TEXT("Canvas preview attaches to weapon"), CanvasFX->GetAttachParent(), static_cast<USceneComponent*>(PreviewWeapon));
    PreviewWorld->DestroyWorld(false); GEngine->DestroyWorldContext(PreviewWorld);
    return true;
}
#endif
