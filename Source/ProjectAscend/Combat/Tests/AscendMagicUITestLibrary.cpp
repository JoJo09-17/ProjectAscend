#include "Combat/Tests/AscendMagicUITestLibrary.h"

#if WITH_EDITOR
#include "Combat/Magic/AscendSpellbookWidget.h"
#include "Combat/Magic/AscendMagicEffects.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Character/Base/AscendCharacterBase.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Editor.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Widgets/SViewport.h"
#include "Widgets/SWindow.h"

namespace MagicUIVerification
{
    struct FScope
    {
        UWorld* World = nullptr;
        APlayerController* Controller = nullptr;
        TSharedPtr<SViewport> Viewport;
    };

    bool Resolve(FScope& Out)
    {
        if (!IsInGameThread() || !GEditor || !GEditor->PlayWorld || !FSlateApplication::IsInitialized()) { return false; }
        Out.World = GEditor->PlayWorld;
        if (Out.World->WorldType != EWorldType::PIE) { return false; }
        Out.Controller = UGameplayStatics::GetPlayerController(Out.World, 0);
        if (!Out.Controller || !Out.Controller->IsLocalController()) { return false; }
        auto* Client = Out.World->GetGameViewport();
        if (!Client || Client->GetWorld() != Out.World) { return false; }
        Out.Viewport = Client->GetGameViewportWidget();
        if (!Out.Viewport) { return false; }
        auto& Slate = FSlateApplication::Get();
        const auto Focus = Slate.GetUserFocusedWidget(0);
        if (!Focus) { return false; }
        const auto Window = Slate.FindWidgetWindow(Out.Viewport.ToSharedRef());
        return Window.IsValid() && Slate.FindWidgetWindow(Focus.ToSharedRef()) == Window;
    }

    bool BookHasFocus(const FScope& Scope)
    {
        TArray<UUserWidget*> Widgets;
        UWidgetBlueprintLibrary::GetAllWidgetsOfClass(Scope.World, Widgets, UAscendSpellbookWidget::StaticClass(), false);
        for (auto* Widget : Widgets)
        {
            if (Widget && Widget->GetWorld() == Scope.World && Widget->GetOwningPlayer() == Scope.Controller
                && Widget->IsInViewport() && Widget->IsVisible()
                && (Widget->HasUserFocus(Scope.Controller) || Widget->HasUserFocusedDescendants(Scope.Controller))) { return true; }
        }
        return false;
    }

    bool IsAllowed(const FKey& Key)
    {
        return Key == EKeys::One || Key == EKeys::Two || Key == EKeys::Three || Key == EKeys::Up || Key == EKeys::Down
            || Key == EKeys::Left || Key == EKeys::Right || Key == EKeys::W || Key == EKeys::S || Key == EKeys::Tab
            || Key == EKeys::Enter || Key == EKeys::Delete || Key == EKeys::Escape || Key == EKeys::K
            || Key == EKeys::Gamepad_LeftShoulder || Key == EKeys::Gamepad_RightShoulder
            || Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_DPad_Down
            || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_DPad_Right
            || Key == EKeys::Gamepad_FaceButton_Bottom || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_FaceButton_Left || Key == EKeys::Gamepad_FaceButton_Top;
    }
}
#endif

bool UAscendMagicUITestLibrary::ApplyPlayerProgressionDamage(AActor* Target, float Damage)
{
#if WITH_EDITOR
    auto* Enemy=Cast<AAscendEnemyCharacter>(Target);
    if (!IsValid(Enemy) || Enemy->IsDead() || !GEditor || GEditor->PlayWorld!=Enemy->GetWorld()
        || !FMath::IsFinite(Damage) || Damage<=0.f || Damage>1000000.f) return false;
    auto* PC=UGameplayStatics::GetPlayerController(Enemy,0);
    if (!PC || !PC->IsLocalController()) return false;
    FHitResult Hit; Hit.ImpactPoint=Enemy->GetActorLocation(); Hit.ImpactNormal=FVector::UpVector;
    return FAscendMagicDamage::Apply(PC->GetPawn(),Enemy,nullptr,Damage,Hit);
#else
    return false;
#endif
}

AActor* UAscendMagicUITestLibrary::SpawnProgressionTestEnemy(EAscendProgressionRewardKind Kind)
{
#if WITH_EDITOR
    MagicUIVerification::FScope Scope;
    if (uint8(Kind)>uint8(EAscendProgressionRewardKind::Boss) || !MagicUIVerification::Resolve(Scope)) { return nullptr; }
    APawn* Hero=Scope.Controller->GetPawn();
    if (!Hero) { return nullptr; }
    FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    Params.ObjectFlags|=RF_Transient;
    auto* Enemy=Scope.World->SpawnActor<AAscendEnemyCharacter>(Hero->GetActorLocation()+Hero->GetActorForwardVector()*600.f,
        FRotator::ZeroRotator,Params);
    if (!Enemy) { return nullptr; }
    Enemy->CharacterRewardKind=Kind;
    Enemy->bGrantsCharacterRewards=true;
    Enemy->Tags.Add(TEXT("CharacterProgressionVerification"));
    if (Enemy->GetController()) { Enemy->GetController()->Destroy(); }
    auto* ASC=Enemy->GetAbilitySystemComponent();
    ASC->InitAbilityActorInfo(Enemy,Enemy);
    if (!ASC->HasAttributeSetForAttribute(UAscendAttributeSet::GetHealthAttribute()))
    { ASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Enemy)); }
    ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(),100.f);
    ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(),100.f);
    Enemy->SetLifeSpan(15.f);
    return Enemy;
#else
    return nullptr;
#endif
}

bool UAscendMagicUITestLibrary::PressSpellbookKey(FName KeyName)
{
#if WITH_EDITOR
    using namespace MagicUIVerification;
    static bool bDispatching = false;
    const FKey Key = KeyName == FName(TEXT("Del")) ? EKeys::Delete : FKey(KeyName);
    FScope Before;
    if (bDispatching || !Key.IsValid() || !IsAllowed(Key) || !Resolve(Before) || !BookHasFocus(Before)) { return false; }
    TGuardValue<bool> Guard(bDispatching, true);
    FSlateApplication::Get().ProcessKeyDownEvent(FKeyEvent(Key, FModifierKeysState(), uint32(0), false, 0, 0));
    FScope After;
    if (!Resolve(After) || After.World != Before.World || After.Controller != Before.Controller || After.Viewport != Before.Viewport) { return false; }
    const bool bViewportFocus = After.Viewport->HasUserFocus(0).IsSet() || After.Viewport->HasUserFocusedDescendants(0);
    // Escape/B may close this dialog during the paired down. Only this same PIE viewport may receive its release.
    if (!BookHasFocus(After) && !bViewportFocus) { return false; }
    FSlateApplication::Get().ProcessKeyUpEvent(FKeyEvent(Key, FModifierKeysState(), uint32(0), false, 0, 0));
    return true;
#else
    return false;
#endif
}

float UAscendMagicUITestLibrary::GetPlayerElementalEnergy()
{
#if WITH_EDITOR
    MagicUIVerification::FScope Scope;
    if (!MagicUIVerification::Resolve(Scope)) { return -1.f; }
    auto* Hero = Cast<AAscendCharacterBase>(Scope.Controller->GetPawn());
    auto* ASC = Hero ? Hero->GetAbilitySystemComponent() : nullptr;
    if (ASC && ASC->GetAvatarActor() == Hero && ASC->HasAttributeSetForAttribute(UAscendAttributeSet::GetManaAttribute()))
    { return ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute()); }
#endif
    return -1.f;
}

bool UAscendMagicUITestLibrary::SetPlayerElementalEnergy(float Amount)
{
#if WITH_EDITOR
    MagicUIVerification::FScope Scope;
    if (!FMath::IsFinite(Amount) || Amount < 0.f || !MagicUIVerification::Resolve(Scope)) { return false; }
    auto* Hero = Cast<AAscendCharacterBase>(Scope.Controller->GetPawn());
    auto* ASC = Hero ? Hero->GetAbilitySystemComponent() : nullptr;
    if (!Hero || !Hero->HasAuthority() || !ASC || ASC->GetAvatarActor() != Hero ||
        !ASC->HasAttributeSetForAttribute(UAscendAttributeSet::GetManaAttribute()) ||
        Amount > ASC->GetNumericAttribute(UAscendAttributeSet::GetMaxManaAttribute())) { return false; }
    ASC->SetNumericAttributeBase(UAscendAttributeSet::GetManaAttribute(), Amount);
    return FMath::IsNearlyEqual(ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute()), Amount, .001f);
#else
    return false;
#endif
}

bool UAscendMagicUITestLibrary::PrepareScrollCastingPlatform()
{
#if WITH_EDITOR
    MagicUIVerification::FScope Scope;
    if (!MagicUIVerification::Resolve(Scope) || Scope.World->IsPaused()) { return false; }
    auto* Hero = Cast<AAscendCharacterBase>(Scope.Controller->GetPawn());
    if (!Hero || Hero->IsDead() || !Hero->HasAuthority() || !Hero->GetCharacterMovement()) { return false; }
    auto* Platform = Scope.World->SpawnActor<AActor>();
    if (!Platform) { return false; }
    auto* Ground = NewObject<UBoxComponent>(Platform);
    Platform->SetRootComponent(Ground);
    Ground->SetBoxExtent(FVector(3000.f, 3000.f, 25.f));
    Ground->SetCollisionProfileName(TEXT("BlockAll"));
    Ground->SetCollisionObjectType(ECC_WorldStatic);
    Ground->RegisterComponent();
    const FVector Center = Hero->GetActorLocation() + FVector(0.f, 0.f, 10000.f);
    Platform->SetActorLocation(Center);
    const FVector Stand = Center + FVector(0.f, 0.f, 27.f + Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    if (!Hero->SetActorLocation(Stand, false, nullptr, ETeleportType::TeleportPhysics)) { Platform->Destroy(); return false; }
    Hero->GetCharacterMovement()->StopMovementImmediately();
    Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    return true;
#else
    return false;
#endif
}
