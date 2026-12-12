#include "Roguelike/Tests/AscendBuildUITestLibrary.h"

#if WITH_EDITOR
#include "Editor.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Input/Events.h"
#include "Roguelike/AscendBuildWidget.h"
#include "Roguelike/AscendRoguelikeRunComponent.h"
#include "World/SkyCity/AscendSkyCityDungeon.h"
#include "World/Journey/AscendJourneyDirector.h"
#include "Widgets/SViewport.h"
#include "Widgets/SWindow.h"
#include "Slate/WidgetRenderer.h"
#include "Engine/TextureRenderTarget2D.h"
#include "TextureResource.h"
#include "RenderingThread.h"
#include "ImageUtils.h"
#include "UnrealClient.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "UObject/StrongObjectPtr.h"
#include "Layout/Children.h"

namespace AscendBuildUIVerification
{
    // Only releases keys this helper pressed in the same PIE world. Releasing after
    // A/Enter closes the modal is necessary to leave Slate's pressed-key state clean.
    TMap<FKey, TWeakObjectPtr<UWorld>> PressedKeys;

    struct FInputScope
    {
        UWorld* World = nullptr;
        APlayerController* Controller = nullptr;
        TSharedPtr<SViewport> Viewport;
        UAscendRoguelikeRunComponent* Run = nullptr;
    };

    bool ResolveScope(FInputScope& Out, bool bAllowOwnedReleaseAfterRun = false)
    {
        if (!IsInGameThread() || !GEditor || !GEditor->PlayWorld || !FSlateApplication::IsInitialized()) { return false; }
        Out.World = GEditor->PlayWorld;
        if (Out.World->WorldType != EWorldType::PIE) { return false; }
        for (auto It = PressedKeys.CreateIterator(); It; ++It)
        {
            if (It.Value().Get() != Out.World) { It.RemoveCurrent(); }
        }
        Out.Controller = UGameplayStatics::GetPlayerController(Out.World, 0);
        if (!Out.Controller || !Out.Controller->IsLocalController()) { return false; }
        UGameViewportClient* Client = Out.World->GetGameViewport();
        if (!Client || Client->GetWorld() != Out.World) { return false; }
        Out.Viewport = Client->GetGameViewportWidget();
        if (!Out.Viewport.IsValid()) { return false; }
        for (TActorIterator<AAscendSkyCityDungeon> It(Out.World); It; ++It)
        {
            auto* Run = It->FindComponentByClass<UAscendRoguelikeRunComponent>();
            if (Run && Run->IsHandlingRun()) { Out.Run = Run; break; }
        }
        if (!Out.Run && !AAscendJourneyDirector::FindDirector(Out.World) && !bAllowOwnedReleaseAfterRun) { return false; }
        const auto Focus = FSlateApplication::Get().GetUserFocusedWidget(0);
        if (!Focus.IsValid()) { return false; }
        const auto ViewportWindow = FSlateApplication::Get().FindWidgetWindow(Out.Viewport.ToSharedRef());
        const auto FocusWindow = FSlateApplication::Get().FindWidgetWindow(Focus.ToSharedRef());
        // Reject editor tabs, other PIE windows, tool windows and any non-PIE focus.
        return ViewportWindow.IsValid() && FocusWindow == ViewportWindow;
    }

    bool HasViewportFocus(const FInputScope& Scope)
    {
        return Scope.Viewport->HasUserFocus(0).IsSet() || Scope.Viewport->HasUserFocusedDescendants(0);
    }

    bool HasBuildModalFocus(const FInputScope& Scope)
    {
        if (!Scope.Run || Scope.Run->GetScreen() == EAscendBuildScreen::None) { return false; }
        TArray<UUserWidget*> Widgets;
        UWidgetBlueprintLibrary::GetAllWidgetsOfClass(Scope.World, Widgets, UAscendBuildWidget::StaticClass(), false);
        for (UUserWidget* Candidate : Widgets)
        {
            auto* Dialog = Cast<UAscendBuildWidget>(Candidate);
            if (Dialog && Dialog->GetWorld() == Scope.World && Dialog->GetOwningPlayer() == Scope.Controller && Dialog->IsInViewport()
                && (Dialog->HasUserFocus(Scope.Controller) || Dialog->HasUserFocusedDescendants(Scope.Controller)))
            {
                return true;
            }
        }
        return false;
    }

    bool IsOverviewKey(const FKey& Key)
    {
        return Key == EKeys::I || Key == EKeys::Gamepad_Special_Right;
    }

    bool ContainsGameLayer(const TSharedRef<SWidget>& Widget, int32 Depth = 0)
    {
        if (Widget->GetType() == FName(TEXT("SGameLayerManager"))) { return true; }
        if (Depth >= 16) { return false; }
        FChildren* Children = Widget->GetChildren();
        for (int32 Index = 0; Children && Index < Children->Num(); ++Index)
        {
            if (ContainsGameLayer(Children->GetChildAt(Index), Depth + 1)) { return true; }
        }
        return false;
    }
}
#endif

bool UAscendBuildUITestLibrary::SendBuildUIKey(FName KeyName, bool bDown)
{
#if WITH_EDITOR
    using namespace AscendBuildUIVerification;
    const FKey Key(KeyName);
    if (!Key.IsValid() || Key.IsAnalog()) { return false; }
    FInputScope Scope;
    if (!ResolveScope(Scope, !bDown)) { return false; }
    const bool bModalFocus = HasBuildModalFocus(Scope);
    const bool bViewportFocus = HasViewportFocus(Scope);
    if (bDown)
    {
        if (PressedKeys.Contains(Key) || (!bModalFocus && !(IsOverviewKey(Key) && bViewportFocus))) { return false; }
        PressedKeys.Add(Key, Scope.World);
        FSlateApplication::Get().ProcessKeyDownEvent(FKeyEvent(Key, FModifierKeysState(), uint32(0), false, 0, 0));
        return true;
    }
    const auto* PressWorld = PressedKeys.Find(Key);
    const bool bOwnedRelease = PressWorld && PressWorld->Get() == Scope.World;
    if ((!bModalFocus && !bOwnedRelease) || (bOwnedRelease && !bModalFocus && !bViewportFocus)) { return false; }
    // KeyUp cannot trigger a new action; only a same-world paired release may reach
    // the viewport after a modal just closed. An unrelated editor focus is rejected above.
    PressedKeys.Remove(Key);
    FSlateApplication::Get().ProcessKeyUpEvent(FKeyEvent(Key, FModifierKeysState(), uint32(0), false, 0, 0));
    return true;
#else
    return false;
#endif
}

bool UAscendBuildUITestLibrary::PressBuildUIKey(FName KeyName)
{
#if WITH_EDITOR
    if (!SendBuildUIKey(KeyName, true)) { return false; }
    return SendBuildUIKey(KeyName, false);
#else
    return false;
#endif
}

bool UAscendBuildUITestLibrary::SendBuildUIAnalog(FName KeyName, float Value)
{
#if WITH_EDITOR
    using namespace AscendBuildUIVerification;
    const FKey Key(KeyName);
    if (!Key.IsValid() || !Key.IsAnalog() || !Key.IsGamepadKey() || !FMath::IsFinite(Value)) { return false; }
    FInputScope Scope;
    if (!ResolveScope(Scope) || !HasBuildModalFocus(Scope)) { return false; }
    FSlateApplication::Get().ProcessAnalogInputEvent(FAnalogInputEvent(
        Key, FModifierKeysState(), uint32(0), false, 0, 0, FMath::Clamp(Value, -1.f, 1.f)));
    return true;
#else
    return false;
#endif
}

bool UAscendBuildUITestLibrary::CaptureBuildUIScreenshot(const FString& AbsolutePath)
{
#if WITH_EDITOR
    using namespace AscendBuildUIVerification;
    static bool bCapturing = false;
    if (bCapturing || !IsInGameThread() || !GEditor || !GEditor->PlayWorld || !FSlateApplication::IsInitialized()) { return false; }
    TGuardValue<bool> CaptureGuard(bCapturing, true);
    UWorld* World = GEditor->PlayWorld;
    if (World->WorldType != EWorldType::PIE) { return false; }
    APlayerController* Controller = UGameplayStatics::GetPlayerController(World, 0);
    UGameViewportClient* Client = World->GetGameViewport();
    if (!Controller || !Controller->IsLocalController() || !Client || Client->GetWorld() != World || !Client->Viewport) { return false; }
    if (FScreenshotRequest::IsScreenshotRequested()) { return false; } // Do not execute another caller's unsafe UI request during Draw.
    bool bHandlingRun = false;
    for (TActorIterator<AAscendSkyCityDungeon> It(World); It; ++It)
    {
        const auto* Run = It->FindComponentByClass<UAscendRoguelikeRunComponent>();
        if (Run && Run->IsHandlingRun()) { bHandlingRun = true; break; }
    }
    if ((!bHandlingRun && !AAscendJourneyDirector::FindDirector(World)) || !Client->GetGameLayerManager().IsValid()) { return false; }
    FString Output = FPaths::ConvertRelativePathToFull(AbsolutePath);
    FString Allowed = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Screenshots"));
    FPaths::NormalizeFilename(Output);
    FPaths::NormalizeDirectoryName(Allowed);
    if (!FPaths::CollapseRelativeDirectories(Output) || !FPaths::IsUnderDirectory(Output, Allowed)
        || !FPaths::GetExtension(Output).Equals(TEXT("png"), ESearchCase::IgnoreCase)) { return false; }
    TSharedPtr<SWidget> TargetWidget = Client->GetGameViewportWidget();
    // Separate PIE windows put SGameLayerManager inside SViewport. Embedded PIE can
    // put it in the surrounding overlay: capture their nearest common ancestor.
    for (int32 Parent = 0; TargetWidget.IsValid() && !ContainsGameLayer(TargetWidget.ToSharedRef()) && Parent < 8; ++Parent)
    {
        TargetWidget = TargetWidget->GetParentWidget();
    }
    if (!TargetWidget.IsValid() || !ContainsGameLayer(TargetWidget.ToSharedRef())) { return false; }
    FVector2D DrawSize = TargetWidget->GetCachedGeometry().GetLocalSize();
    const FIntPoint Size(FMath::RoundToInt(DrawSize.X), FMath::RoundToInt(DrawSize.Y));
    if (Size.X < 160 || Size.Y < 120 || Size.X > 3840 || Size.Y > 2160) { return false; }
    DrawSize = FVector2D(Size.X, Size.Y);
    // Refresh the game texture, then paint its actual Slate content to an owned RT.
    // FWidgetRenderer uses an immediate render command and restores the widget's
    // parent. It never registers PrepareToTakeScreenshot's global raw array pointer.
    Client->Viewport->Draw(false);
    FWidgetRenderer Renderer(true);
    TStrongObjectPtr<UTextureRenderTarget2D> Target(FWidgetRenderer::CreateTargetFor(DrawSize, TF_Bilinear, true));
    if (!Target.IsValid()) { return false; }
    Renderer.DrawWidget(Target.Get(), TargetWidget.ToSharedRef(), DrawSize, 0.f, false);
    FlushRenderingCommands();
    FTextureRenderTargetResource* Resource = Target->GameThread_GetRenderTargetResource();
    TArray<FColor> Pixels;
    if (!Resource || !Resource->ReadPixels(Pixels) || Pixels.Num() != Size.X * Size.Y) { return false; }
    for (FColor& Pixel : Pixels) { Pixel.A = 255; }
    TArray64<uint8> PNG;
    FImageUtils::PNGCompressImageArray(Size.X, Size.Y, TArrayView64<const FColor>(Pixels.GetData(), Pixels.Num()), PNG);
    if (PNG.IsEmpty() || !IFileManager::Get().MakeDirectory(*FPaths::GetPath(Output), true)) { return false; }
    return FFileHelper::SaveArrayToFile(PNG, *Output);
#else
    return false;
#endif
}

bool UAscendBuildUITestLibrary::SendPortalInteractionKey(FName KeyName, bool bDown)
{
#if WITH_EDITOR
    using namespace AscendBuildUIVerification;
    const FKey Key(KeyName);
    // Keep Y available for negative arbitration checks; only E/A should interact.
    if (Key != EKeys::E && Key != EKeys::Gamepad_FaceButton_Bottom && Key != EKeys::Gamepad_FaceButton_Top) { return false; }
    FInputScope Scope;
    if (!ResolveScope(Scope, !bDown)) { return false; }
    if (bDown)
    {
        if (!HasViewportFocus(Scope) || UGameplayStatics::IsGamePaused(Scope.World) || PressedKeys.Contains(Key)) { return false; }
        PressedKeys.Add(Key, Scope.World);
        FSlateApplication::Get().ProcessKeyDownEvent(FKeyEvent(Key, FModifierKeysState(), uint32(0), false, 0, 0));
    }
    else
    {
        // An interaction may open a paused modal. Only release this helper's own key
        // in the same PIE world/window; ResolveScope still rejects editor focus.
        const auto* PressWorld = PressedKeys.Find(Key);
        if (!PressWorld || PressWorld->Get() != Scope.World) { return false; }
        PressedKeys.Remove(Key);
        FSlateApplication::Get().ProcessKeyUpEvent(FKeyEvent(Key, FModifierKeysState(), uint32(0), false, 0, 0));
    }
    return true;
#else
    return false;
#endif
}

bool UAscendBuildUITestLibrary::SendJourneyKey(FName KeyName, bool bDown)
{
#if WITH_EDITOR
    using namespace AscendBuildUIVerification;
    const FKey Key(KeyName);
    const bool bAllowed=Key==EKeys::E || Key==EKeys::Gamepad_FaceButton_Top || Key==EKeys::Escape ||
        Key==EKeys::M || Key==EKeys::Tab || Key==EKeys::Gamepad_Special_Left || Key==EKeys::Gamepad_Special_Right ||
        Key==EKeys::Enter || Key==EKeys::Up || Key==EKeys::Down || Key==EKeys::Gamepad_DPad_Up ||
        Key==EKeys::Gamepad_DPad_Down || Key==EKeys::Gamepad_FaceButton_Bottom || Key==EKeys::Gamepad_FaceButton_Right;
    FInputScope Scope;
    if(!bAllowed || !ResolveScope(Scope) || !AAscendJourneyDirector::FindDirector(Scope.World)) { return false; }
    if(bDown)
    {
        if(PressedKeys.Contains(Key)) { return false; }
        PressedKeys.Add(Key,Scope.World);
        FSlateApplication::Get().ProcessKeyDownEvent(FKeyEvent(Key,FModifierKeysState(),uint32(0),false,0,0));
    }
    else
    {
        const auto* Owned=PressedKeys.Find(Key);
        if(!Owned || Owned->Get()!=Scope.World) { return false; }
        PressedKeys.Remove(Key);
        FSlateApplication::Get().ProcessKeyUpEvent(FKeyEvent(Key,FModifierKeysState(),uint32(0),false,0,0));
    }
    return true;
#else
    return false;
#endif
}
