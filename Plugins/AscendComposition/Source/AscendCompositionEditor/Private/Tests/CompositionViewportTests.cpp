#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "CompositionViewport.h"
#include "AscendCompositionGenerator.h"
#include "CameraController.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Editor.h"
#include "EditorViewportClient.h"
#include "EditorViewportCommands.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Commands/UICommandList.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/FileManager.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "RenderingThread.h"
#include "RHIGlobals.h"
#include "ShaderCompiler.h"
#include "Settings/LevelEditorViewportSettings.h"
#include "Slate/SceneViewport.h"
#include "Styling/SlateBrush.h"
#include "UObject/GarbageCollection.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SWindow.h"

namespace CompositionViewportTests
{
/** A local input adapter, not an OS window. The production client still handles every
 * key, delta, click threshold and camera update. Synthetic hit pixels avoid an RHI
 * dependency; the separate RenderAndExport test checks the real rendered viewport. */
class FInputViewport final : public FViewport
{
public:
    explicit FInputViewport(FViewportClient* Client) : FViewport(Client)
    {
        SizeX=800; SizeY=600; WindowMode=EWindowMode::Windowed;
        CacheHitPixels();
    }
    virtual void* GetWindow() override { return nullptr; }
    virtual void MoveWindow(int32,int32,int32,int32) override {}
    virtual void Destroy() override {}
    virtual bool SetUserFocus(bool bFocus) override { bFocused=bFocus; return true; }
    virtual bool HasFocus() const override { return bFocused; }
    virtual bool HasMouseCapture() const override { return bCaptured; }
    virtual void CaptureMouse(bool bCapture) override { bCaptured=bCapture; }
    virtual bool KeyState(FKey Key) const override { return Keys.Contains(Key); }
    virtual int32 GetMouseX() const override { return Mouse.X; }
    virtual int32 GetMouseY() const override { return Mouse.Y; }
    virtual void GetMousePos(FIntPoint& Out,const bool=true) override { Out=Mouse; }
    virtual void SetMouse(int32 X,int32 Y) override { Mouse=FIntPoint(X,Y); }
    virtual void ProcessInput(float) override {}
    virtual FVector2D VirtualDesktopPixelToViewport(FIntPoint P) const override { return FVector2D(P.X/double(SizeX),P.Y/double(SizeY)); }
    virtual FIntPoint ViewportToVirtualDesktopPixel(FVector2D P) const override { return FIntPoint(int32(P.X*SizeX),int32(P.Y*SizeY)); }
    virtual FViewportFrame* GetViewportFrame() override { return nullptr; }
    virtual void InvalidateDisplay() override { CacheHitPixels(); }
    virtual void DeferInvalidateHitProxy() override { CacheHitPixels(); }
    virtual void ShowCursor(bool bVisible) override { bCursorVisible=bVisible; }
    virtual bool IsCursorVisible() const override { return bCursorVisible; }

    void SetHit(HHitProxy* Hit) { HitColor=Hit?Hit->Id.GetColor():FColor::White; CacheHitPixels(); }
    bool Key(FEditorViewportClient& Client,FKey Key,EInputEvent Event)
    {
        if(Event==IE_Released) Keys.Remove(Key); else Keys.Add(Key);
        if(Key==EKeys::LeftMouseButton||Key==EKeys::MiddleMouseButton||Key==EKeys::RightMouseButton)
            bCaptured=KeyState(EKeys::LeftMouseButton)||KeyState(EKeys::MiddleMouseButton)||KeyState(EKeys::RightMouseButton);
        return Client.InputKey(FInputKeyEventArgs(this,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),Key,Event,uint64(0)));
    }
    void Axis(FEditorViewportClient& Client,FKey Key,float Amount)
    {
        Client.InputAxis(FInputKeyEventArgs(this,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),Key,Amount,1.f/60.f,1,uint64(0)));
    }
    void LoseFocus(FEditorViewportClient& Client)
    {
        // FSceneViewport::OnFocusLost clears its key map before notifying the client.
        Keys.Reset(); bCaptured=false; bFocused=false; Client.LostFocus(this);
    }
private:
    void CacheHitPixels() { CachedHitProxyData.Init(HitColor,SizeX*SizeY); bHitProxiesCached=true; }
    TSet<FKey> Keys;
    FIntPoint Mouse=FIntPoint(400,300);
    FColor HitColor=FColor::White;
    bool bFocused=true,bCaptured=false,bCursorVisible=true;
};

AActor* ValidatePreviewLighting(FAutomationTestBase& Test,UWorld* World)
{
    AActor* Lighting=nullptr;
    int32 Count=0;
    for(TActorIterator<AActor> It(World);It;++It) if(It->ActorHasTag(TEXT("AscendCompositionPreviewLighting"))) { Lighting=*It; ++Count; }
    Test.TestEqual(TEXT("Preview contains one LevelVisuals lighting actor"),Count,1);
    if(!Test.TestNotNull(TEXT("LevelVisuals actor exists in preview world"),Lighting)) return nullptr;
    Test.TestEqual(TEXT("Preview reuses the project LevelVisuals blueprint"),Lighting->GetClass()->GetPathName(),FString(TEXT("/Game/LevelPrototyping/Blueprints/LevelVisuals.LevelVisuals_C")));
    Test.TestTrue(TEXT("Lighting actor belongs to the separate preview world"),Lighting->GetWorld()==World&&World->WorldType==EWorldType::EditorPreview);
    const auto CheckComponent=[&]<typename T>(const TCHAR* Label)
    {
        TInlineComponentArray<T*> Components;
        Lighting->GetComponents(Components);
        Test.TestEqual(Label,Components.Num(),1);
        for(T* Component:Components) Test.TestTrue(TEXT("Blueprint lighting component remains registered"),IsValid(Component)&&Component->IsRegistered());
    };
    CheckComponent.operator()<UDirectionalLightComponent>(TEXT("LevelVisuals directional light"));
    CheckComponent.operator()<USkyLightComponent>(TEXT("LevelVisuals sky light"));
    CheckComponent.operator()<UExponentialHeightFogComponent>(TEXT("LevelVisuals height fog"));
    CheckComponent.operator()<UPostProcessComponent>(TEXT("LevelVisuals post process"));
    return Lighting;
}

struct FDecodedPng
{
    FIntPoint Size = FIntPoint::ZeroValue;
    TArray<FColor> Pixels;
};

bool Decode(const TArray<uint8>& Png, FDecodedPng& Out)
{
    IImageWrapperModule& Module = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
    const TSharedPtr<IImageWrapper> Wrapper = Module.CreateImageWrapper(EImageFormat::PNG);
    if (!Wrapper || !Wrapper->SetCompressed(Png.GetData(), Png.Num())) return false;
    const int64 Width = Wrapper->GetWidth(), Height = Wrapper->GetHeight();
    if (Width < 1 || Height < 1 || Width > 4096 || Height > 4096) return false;
    TArray<uint8> Bytes;
    if (!Wrapper->GetRaw(ERGBFormat::BGRA, 8, Bytes) || Bytes.Num() != Width * Height * sizeof(FColor)) return false;
    Out.Size = FIntPoint(int32(Width), int32(Height));
    Out.Pixels.SetNumUninitialized(int32(Width * Height));
    FMemory::Memcpy(Out.Pixels.GetData(), Bytes.GetData(), Bytes.Num());
    return true;
}

int32 ChangedPixels(const TArray<FColor>& A, const TArray<FColor>& B)
{
    if (A.Num() != B.Num()) return INDEX_NONE;
    int32 Count = 0;
    for (int32 I = 0; I < A.Num(); ++I)
    {
        const int32 Difference = FMath::Abs(int32(A[I].R) - B[I].R)
            + FMath::Abs(int32(A[I].G) - B[I].G) + FMath::Abs(int32(A[I].B) - B[I].B);
        Count += Difference > 12;
    }
    return Count;
}

FAscendCompositionRecord MakeRecord(FAutomationTestBase& Test)
{
    if (UAscendCompositionPreset* Preset = LoadObject<UAscendCompositionPreset>(nullptr,
        TEXT("/Game/Composition/Presets/DA_Composition_Desk.DA_Composition_Desk"), nullptr, LOAD_NoWarn))
    {
        FAscendCompositionContext Context;
        Context.GroundHeight = [](const FVector2D&, float& Height) { Height = 0.f; return true; };
        Context.IsBlocked = [](const FAscendCompositionItem&) { return false; };
        FAscendCompositionRecord Record = FAscendCompositionGenerator::Generate(*Preset, 184206, .85f, true, Context);
        Test.TestTrue(TEXT("Real Desk DA produces visible items"), !Record.Items.IsEmpty());
        Test.AddInfo(FString::Printf(TEXT("Rendering the real Desk preset: %d / %d items."), Record.Items.Num(), Record.Requested));
        return Record;
    }

    Test.AddInfo(TEXT("Desk sample assets are absent; rendering three Engine cubes as the source-only fixture."));
    FAscendCompositionRecord Record;
    UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!Test.TestNotNull(TEXT("Fallback fixture mesh"), Cube)) return Record;
    for (int32 I = 0; I < 3; ++I)
    {
        FAscendCompositionItem Item;
        Item.Id = FGuid::NewGuid();
        Item.Mesh = Cube;
        Item.Label = FString::Printf(TEXT("Render fixture %d"), I);
        Item.MeshLocalTransform = FTransform(FVector(0, 0, 50));
        Item.Transform = FTransform(FRotator(0, I * 17.f, 0), FVector((I - 1) * 145.f, I % 2 * 100.f, 0));
        Item.HalfExtent = FVector(50);
        Record.Items.Add(Item);
    }
    Record.Requested = Record.Items.Num();
    return Record;
}

/** All changes are confined to the viewport's EditorPreview world, never the current level. */
class FRenderAndExportCommand final : public IAutomationLatentCommand
{
public:
    explicit FRenderAndExportCommand(FAutomationTestBase& InTest) : Test(InTest)
    {
        OriginalWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
        Record = MakeRecord(Test);
        Viewport = SNew(SCompositionViewport);
        Window = SNew(SWindow)
            .Title(FText::FromString(TEXT("Composition render automation")))
            .ClientSize(FVector2D(800, 600))
            .AdjustInitialSizeAndPositionForDPIScale(false)
            .SizingRule(ESizingRule::FixedSize)
            .AutoCenter(EAutoCenter::None)
            .ScreenPosition(FVector2D(40, 40))
            .FocusWhenFirstShown(false)
            .ActivationPolicy(EWindowActivationPolicy::Never)
            .SupportsMaximize(false).SupportsMinimize(false).HasCloseButton(false)
            .CreateTitleBar(false)
            [Viewport.ToSharedRef()];
        FSlateApplication::Get().AddWindow(Window.ToSharedRef(), true);
        Viewport->SetRecord(&Record);
    }

    virtual ~FRenderAndExportCommand() override { CloseWindow(); }

    virtual bool Update() override
    {
        if (GetCurrentRunTime() > 120.0)
        {
            Test.AddError(TEXT("Timed out waiting for the composition Slate viewport and its shaders to render."));
            return Finish();
        }
        if (!FSlateApplication::IsInitialized() || !Window || !Viewport)
        {
            Test.AddError(TEXT("Slate or the test window became unavailable during rendering."));
            return Finish();
        }

        // Offscreen editor commandlets need explicit Slate layout/drawing; no activation or input simulation is required.
        Window->SlatePrepass();
        Viewport->GetViewportClient()->Tick(1.f / 60.f);
        // This fixture paints in addition to the editor loop. Retire its previous
        // render commands before acquiring another Slate draw buffer.
        FlushRenderingCommands();
        FSlateApplication::Get().Tick(ESlateTickType::All);
        ++Frames;
        if (GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
        {
            GShaderCompilingManager->ProcessAsyncResults(false, false);
            Frames = 0;
            return false;
        }
        if (Frames < 8) return false;
        const FIntPoint Size = Viewport->GetSceneViewport()->GetSizeXY();
        if (Size.X < 320 || Size.Y < 240) return false;

        if (Stage == 0)
        {
            Test.TestTrue(TEXT("Preview uses a separate editor world"),
                Viewport->GetViewportClient()->GetWorld() != OriginalWorld.Get()
                && Viewport->GetViewportClient()->GetWorld()->WorldType == EWorldType::EditorPreview);
            LightingActor=ValidatePreviewLighting(Test,Viewport->GetViewportClient()->GetWorld());
            Test.TestFalse(TEXT("Preview lighting does not draw editor billboard sprites"),
                Viewport->GetViewportClient()->EngineShowFlags.BillboardSprites);
            Viewport->Focus();
            // Settle native smooth focus before comparing populated/hidden pixels;
            // otherwise camera animation itself could satisfy the image-difference test.
            FBox ItemBounds(ForceInit);
            for(TActorIterator<AActor> It(Viewport->GetViewportClient()->GetWorld());It;++It)
            {
                if(It->ActorHasTag(TEXT("AscendCompositionPreviewLighting"))) continue;
                TInlineComponentArray<UStaticMeshComponent*> Components; It->GetComponents(Components);
                for(const UStaticMeshComponent* Component:Components)
                    if(Component->bSelectable&&Component->GetStaticMesh()) ItemBounds+=Component->Bounds.GetBox();
            }
            if(ItemBounds.IsValid) Viewport->GetViewportClient()->FocusViewportOnBox(ItemBounds,true);
            const FString Output = FPaths::ProjectSavedDir() / TEXT("Composition/CompositionPreview.png");
            IFileManager::Get().MakeDirectory(*FPaths::GetPath(Output), true);
            if (!Test.TestTrue(TEXT("Export populated composition PNG"), Viewport->ExportPng(Output))) return Finish();
            TArray<uint8> Png;
            if (!Test.TestTrue(TEXT("Exported PNG exists and decodes"), FFileHelper::LoadFileToArray(Png, *Output) && Decode(Png, Populated))) return Finish();
            Test.TestEqual(TEXT("Export width matches the rendered viewport"), Populated.Size.X, Size.X);
            Test.TestEqual(TEXT("Export height matches the rendered viewport"), Populated.Size.Y, Size.Y);
            TSet<uint32> Colors;
            int32 MinLuma = 765, MaxLuma = 0;
            for (const FColor& Pixel : Populated.Pixels)
            {
                Colors.Add((uint32(Pixel.R) << 16) | (uint32(Pixel.G) << 8) | Pixel.B);
                const int32 Luma = int32(Pixel.R) + Pixel.G + Pixel.B;
                MinLuma = FMath::Min(MinLuma, Luma); MaxLuma = FMath::Max(MaxLuma, Luma);
            }
            Test.TestTrue(TEXT("PNG contains multiple rendered colors, not a blank buffer"), Colors.Num() > 32 && MaxLuma - MinLuma > 30);
            Test.AddInfo(FString::Printf(TEXT("PNG %dx%d, %d colors: %s"), Size.X, Size.Y, Colors.Num(), *Output));

            TArray<uint8> ThumbnailPng;
            Thumbnail = Viewport->CaptureThumbnail(&ThumbnailPng);
            FDecodedPng ThumbnailPixels;
            Test.TestTrue(TEXT("Thumbnail has a retained Slate resource and persisted PNG"), Thumbnail.IsValid() && Decode(ThumbnailPng, ThumbnailPixels));
            Test.TestEqual(TEXT("Persisted thumbnail width"), ThumbnailPixels.Size.X, 140);
            Test.TestEqual(TEXT("Persisted thumbnail height"), ThumbnailPixels.Size.Y, 116);
            RestoredThumbnail = SCompositionViewport::ThumbnailFromPng(ThumbnailPng);
            Test.TestTrue(TEXT("Persisted thumbnail restores a Slate resource"), RestoredThumbnail.IsValid());
            Test.TestFalse(TEXT("Empty thumbnail is rejected"), SCompositionViewport::ThumbnailFromPng({}).IsValid());
            TArray<uint8> Oversized; Oversized.SetNumZeroed(1024 * 1024 + 1);
            Test.TestFalse(TEXT("Oversized thumbnail is rejected before decoding"), SCompositionViewport::ThumbnailFromPng(Oversized).IsValid());

            // Hide only item meshes, retaining the exact camera, grid, floor and lighting for a meaningful nonblank test.
            for (TActorIterator<AActor> It(Viewport->GetViewportClient()->GetWorld()); It; ++It)
            {
                if(It->ActorHasTag(TEXT("AscendCompositionPreviewLighting"))) continue;
                TInlineComponentArray<UStaticMeshComponent*> Components;
                It->GetComponents(Components);
                for (UStaticMeshComponent* Component : Components)
                {
                    if (Component->GetStaticMesh() && Component->IsVisible() && Component->bSelectable)
                    {
                        HiddenItems.Add(Component);
                        Component->SetVisibility(false);
                    }
                }
            }
            Test.TestEqual(TEXT("Every record item has a real preview mesh"), HiddenItems.Num(), Record.Items.Num());
            if (HiddenItems.IsEmpty()) return Finish();
            Stage = 1; Frames = 0;
            return false;
        }
        if (Stage == 1)
        {
            TArray<FColor> WithoutItems;
            Viewport->GetSceneViewport()->Draw();
            FlushRenderingCommands();
            if (!Test.TestTrue(TEXT("Read empty-scene comparison pixels"), Viewport->GetSceneViewport()->ReadPixels(WithoutItems))) return Finish();
            const int32 Changed = ChangedPixels(Populated.Pixels, WithoutItems);
            Test.TestTrue(TEXT("Actual prop meshes visibly change the framebuffer"), Changed > Populated.Pixels.Num() / 200);
            Test.AddInfo(FString::Printf(TEXT("Hiding only prop meshes changes %d pixels."), Changed));
            for (const TWeakObjectPtr<UStaticMeshComponent>& Component : HiddenItems) if (Component.IsValid()) Component->SetVisibility(true);
            HiddenItems.Reset();
            Viewport->ToggleTop(); Viewport->ToggleBounds(); Viewport->ToggleGrid();
            Test.TestTrue(TEXT("Top view is enabled"), Viewport->IsTop());
            Test.TestTrue(TEXT("Bounds are enabled"), Viewport->IsBounds());
            Test.TestFalse(TEXT("Grid is disabled"), Viewport->IsGrid());
            // The scene's FGCObject and both shared Slate thumbnail resources must survive a normal GC.
            CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
            Stage = 2; Frames = 0;
            return false;
        }
        if (Stage == 2)
        {
            AActor* LightingAfterGC=ValidatePreviewLighting(Test,Viewport->GetViewportClient()->GetWorld());
            Test.TestTrue(TEXT("LevelVisuals and its components survive GC without respawning"),LightingActor.IsValid()&&LightingAfterGC==LightingActor.Get());
            Test.TestTrue(TEXT("Top view changes the actual camera pitch"), Viewport->GetViewportClient()->GetViewRotation().Pitch < -80.f);
            const FString Output = FPaths::ProjectSavedDir() / TEXT("Composition/CompositionPreviewTop.png");
            TArray<uint8> Png;
            FDecodedPng Top;
            if (Test.TestTrue(TEXT("Top/bounds/grid view renders and exports after GC"), Viewport->ExportPng(Output)
                && FFileHelper::LoadFileToArray(Png, *Output) && Decode(Png, Top)))
            {
                Test.TestTrue(TEXT("View controls visibly change the rendered image"), ChangedPixels(Populated.Pixels, Top.Pixels) > Populated.Pixels.Num() / 200);
            }
            Test.TestTrue(TEXT("Shared thumbnail resources remain valid after GC"), Thumbnail.IsValid() && RestoredThumbnail.IsValid()
                && Thumbnail->GetResourceName() != NAME_None && RestoredThumbnail->GetResourceName() != NAME_None);
            Viewport->ToggleTop(); Viewport->ToggleBounds(); Viewport->ToggleGrid();
            Test.TestFalse(TEXT("Perspective view is restored"), Viewport->IsTop());
            Test.TestFalse(TEXT("Bounds are restored"), Viewport->IsBounds());
            Test.TestTrue(TEXT("Grid is restored"), Viewport->IsGrid());
            return Finish();
        }
        return Finish();
    }

private:
    bool Finish()
    {
        Test.TestTrue(TEXT("Rendering does not replace the user's editor world"),
            !GEditor || GEditor->GetEditorWorldContext().World() == OriginalWorld.Get());
        CloseWindow();
        return true;
    }

    void CloseWindow()
    {
        if (Window && FSlateApplication::IsInitialized())
        {
            Window->SetContent(SNullWidget::NullWidget);
            FSlateApplication::Get().RequestDestroyWindow(Window.ToSharedRef());
        }
        HiddenItems.Reset(); Thumbnail.Reset(); RestoredThumbnail.Reset();
        Viewport.Reset(); Window.Reset();
    }

    FAutomationTestBase& Test;
    TWeakObjectPtr<UWorld> OriginalWorld;
    TWeakObjectPtr<AActor> LightingActor;
    FAscendCompositionRecord Record;
    TSharedPtr<SWindow> Window;
    TSharedPtr<SCompositionViewport> Viewport;
    TSharedPtr<FSlateBrush> Thumbnail, RestoredThumbnail;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> HiddenItems;
    FDecodedPng Populated;
    int32 Stage = 0, Frames = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCompositionViewportNavigationTest,"Ascend.Composition.Viewport.NativeNavigation",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCompositionViewportNavigationTest::RunTest(const FString&)
{
    if(!TestTrue(TEXT("Slate available for the production viewport widget"),FSlateApplication::IsInitialized())) return false;
    UStaticMesh* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    if(!TestNotNull(TEXT("Navigation fixture mesh"),Cube)) return false;
    const TWeakObjectPtr<UWorld> OriginalWorld=GEditor?GEditor->GetEditorWorldContext().World():nullptr;
    ULevelEditorViewportSettings* Settings=GetMutableDefault<ULevelEditorViewportSettings>();
    // Scope only the inputs this fixture specifies; preserve the user's saved preferences.
    TGuardValue<TEnumAsByte<EWASDType>> FlightMode(Settings->FlightCameraControlType,WASD_RMBOnly);
    TGuardValue<bool> OrbitMode(Settings->bUseUE3OrbitControls,false);
    TGuardValue<bool> OrbitSelection(Settings->bOrbitCameraAroundSelection,true);
    int32 SelectedIndex=INDEX_NONE;
    TSharedRef<SCompositionViewport> Widget=SNew(SCompositionViewport)
        .OnItemSelected(FOnCompositionItemSelected::CreateLambda([&](int32 Index){SelectedIndex=Index;}));
    FAscendCompositionRecord Record;
    for(int32 I=0;I<2;++I)
    {
        FAscendCompositionItem Item; Item.Id=FGuid::NewGuid(); Item.Mesh=Cube; Item.HalfExtent=FVector(50);
        Item.MeshLocalTransform=FTransform(FVector(0,0,50));
        Item.Transform=FTransform(FVector(I*300,0,0)); Record.Items.Add(Item);
    }
    Widget->SetRecord(&Record);
    const TSharedPtr<FEditorViewportClient> Client=Widget->GetViewportClient();
    CompositionViewportTests::FInputViewport Input(Client.Get());
    TGuardValue<FViewport*> ViewportBinding(Client->Viewport,&Input);
    const auto Tick=[&]()
    {
        // Camera transitions use Slate time, not the supplied viewport delta.
        // A synchronous test must advance that clock as the editor frame does.
        FSlateApplication::Get().Tick(ESlateTickType::Time);
        Client->Tick(1.f/60.f);
    };
    const auto ResetCamera=[&](const FVector& Pivot)
    {
        Client->ToggleOrbitCamera(false); Client->GetCameraController()->ResetVelocity();
        const FVector Location=Pivot+FVector(-600,-600,400);
        Client->GetViewTransform().TransitionToLocation(Location,TWeakPtr<SWidget>(),true);
        Client->SetViewRotation((Pivot-Location).Rotation()); Client->SetLookAtLocation(Pivot);
        // JumpToEnd still counts as playing at its exact end timestamp (<=).
        // Without a new Slate timestamp the native Tick skips all camera input.
        FSlateApplication::Get().Tick(ESlateTickType::Time);
        TestFalse(TEXT("Instant fixture positioning has finished before native input"),Client->GetViewTransform().IsPlaying());
    };
    ResetCamera(FVector(0,0,50));
    const FVector InitialLocation=Client->GetViewLocation();
    const FRotator InitialRotation=Client->GetViewRotation();
    Tick(); Tick();
    TestTrue(TEXT("Idle Tick preserves a freely positioned camera"),Client->GetViewLocation().Equals(InitialLocation,.001)&&Client->GetViewRotation().Equals(InitialRotation,.001));

    Input.Key(*Client,EKeys::RightMouseButton,IE_Pressed);
    Input.Axis(*Client,EKeys::MouseX,32); Input.Axis(*Client,EKeys::MouseY,12); Tick();
    TestTrue(TEXT("RMB mouse-look changes rotation"),!Client->GetViewRotation().Equals(InitialRotation,.01));
    TestTrue(TEXT("RMB mouse-look does not pan or orbit the camera"),Client->GetViewLocation().Equals(InitialLocation,.01));
    const FVector BeforeFlightF=Client->GetViewLocation(); const FRotator BeforeFlightFRotation=Client->GetViewRotation();
    const bool bFlightFHandled=Input.Key(*Client,EKeys::F,IE_Pressed);
    TestTrue(TEXT("RMB navigation consumes F before the Slate focus command"),bFlightFHandled);
    TestTrue(TEXT("F while flying does not focus or reset the camera"),Client->GetViewLocation().Equals(BeforeFlightF,.01)&&Client->GetViewRotation().Equals(BeforeFlightFRotation,.01));
    Input.Key(*Client,EKeys::F,IE_Released); Input.Key(*Client,EKeys::RightMouseButton,IE_Released);
    const FRotator AfterLook=Client->GetViewRotation(); Tick();
    TestTrue(TEXT("Tick keeps the user's mouse-look rotation"),Client->GetViewRotation().Equals(AfterLook,.01));

    ResetCamera(FVector(0,0,50));
    const FKey ForwardKey=FViewportNavigationCommands::Get().Forward->GetActiveChord(EMultipleKeyBindingIndex::Primary)->Key;
    const FKey UpKey=FViewportNavigationCommands::Get().WorldUp->GetActiveChord(EMultipleKeyBindingIndex::Primary)->Key;
    const FKey DownKey=FViewportNavigationCommands::Get().WorldDown->GetActiveChord(EMultipleKeyBindingIndex::Primary)->Key;
    const FVector BeforeFly=Client->GetViewLocation(), FlyForward=Client->GetViewRotation().Vector();
    Input.Key(*Client,EKeys::RightMouseButton,IE_Pressed); Input.Key(*Client,ForwardKey,IE_Pressed);
    for(int32 Frame=0;Frame<8;++Frame) Tick();
    TestTrue(TEXT("RMB plus the forward binding flies the camera"),FVector::DotProduct(Client->GetViewLocation()-BeforeFly,FlyForward)>.1);
    Input.Key(*Client,ForwardKey,IE_Released); Client->GetCameraController()->ResetVelocity();
    const double BeforeUp=Client->GetViewLocation().Z;
    Input.Key(*Client,UpKey,IE_Pressed); for(int32 Frame=0;Frame<8;++Frame) Tick();
    TestTrue(TEXT("RMB plus world-up binding raises the camera"),Client->GetViewLocation().Z>BeforeUp+.1);
    Input.Key(*Client,UpKey,IE_Released); Client->GetCameraController()->ResetVelocity();
    const double BeforeDown=Client->GetViewLocation().Z;
    Input.Key(*Client,DownKey,IE_Pressed); for(int32 Frame=0;Frame<8;++Frame) Tick();
    TestTrue(TEXT("RMB plus world-down binding lowers the camera"),Client->GetViewLocation().Z<BeforeDown-.1);
    Input.Key(*Client,DownKey,IE_Released); Input.Key(*Client,EKeys::RightMouseButton,IE_Released);

    ResetCamera(FVector(0,0,50));
    const FVector BeforePan=Client->GetViewLocation(); const FRotator BeforePanRotation=Client->GetViewRotation();
    Input.Key(*Client,EKeys::MiddleMouseButton,IE_Pressed);
    Input.Axis(*Client,EKeys::MouseX,28); Input.Axis(*Client,EKeys::MouseY,16); Tick();
    TestTrue(TEXT("MMB translates the camera"),!Client->GetViewLocation().Equals(BeforePan,.01));
    TestTrue(TEXT("MMB pan preserves orientation"),Client->GetViewRotation().Equals(BeforePanRotation,.01));
    Input.Key(*Client,EKeys::MiddleMouseButton,IE_Released);

    ResetCamera(FVector(0,0,50));
    const FVector BeforeTwoButtonPan=Client->GetViewLocation(); const FRotator BeforeTwoButtonRotation=Client->GetViewRotation();
    Input.Key(*Client,EKeys::RightMouseButton,IE_Pressed); Input.Key(*Client,EKeys::LeftMouseButton,IE_Pressed);
    Input.Axis(*Client,EKeys::MouseX,28); Input.Axis(*Client,EKeys::MouseY,16); Tick();
    TestTrue(TEXT("LMB plus RMB pans without rotating"),!Client->GetViewLocation().Equals(BeforeTwoButtonPan,.01)&&Client->GetViewRotation().Equals(BeforeTwoButtonRotation,.01));
    Input.Key(*Client,EKeys::LeftMouseButton,IE_Released); Input.Key(*Client,EKeys::RightMouseButton,IE_Released);

    UStaticMeshComponent* SelectedMesh=nullptr;
    for(TActorIterator<AActor> It(Client->GetWorld());It&&!SelectedMesh;++It)
    {
        if(It->ActorHasTag(TEXT("AscendCompositionPreviewLighting"))) continue;
        TInlineComponentArray<UStaticMeshComponent*> Meshes; It->GetComponents(Meshes);
        for(UStaticMeshComponent* Mesh:Meshes) if(Mesh->GetStaticMesh()==Cube&&Mesh->bSelectable) {SelectedMesh=Mesh; break;}
    }
    if(!TestNotNull(TEXT("Selectable navigation fixture component"),SelectedMesh)) return false;
    TRefCountPtr<HActor> Hit=new HActor(SelectedMesh->GetOwner(),SelectedMesh);
    Input.SetHit(Hit.GetReference());
    Input.Key(*Client,EKeys::LeftMouseButton,IE_Pressed); Input.Key(*Client,EKeys::LeftMouseButton,IE_Released);
    TestTrue(TEXT("Native click dispatch selects the hit preview item"),SelectedIndex!=INDEX_NONE);
    const FVector Pivot=SelectedMesh->Bounds.Origin;
    FVector ActualPivot;
    TestTrue(TEXT("Orbit pivot follows the selected component"),Client->GetPivotForOrbit(ActualPivot)&&ActualPivot.Equals(Pivot,.01));
    ResetCamera(Pivot);
    const FVector BeforeOrbit=Client->GetViewLocation(); const double OrbitDistance=FVector::Distance(BeforeOrbit,Pivot);
    Input.Key(*Client,EKeys::LeftAlt,IE_Pressed); Input.Key(*Client,EKeys::LeftMouseButton,IE_Pressed);
    Input.Axis(*Client,EKeys::MouseX,30); Input.Axis(*Client,EKeys::MouseY,12); Tick();
    TestTrue(TEXT("Alt LMB rotates around the selected pivot"),!Client->GetViewLocation().Equals(BeforeOrbit,.01));
    TestTrue(TEXT("Orbit preserves radius around the selected pivot"),FMath::IsNearlyEqual(FVector::Distance(Client->GetViewLocation(),Pivot),OrbitDistance,.1));
    Input.Key(*Client,EKeys::LeftMouseButton,IE_Released); Input.Key(*Client,EKeys::LeftAlt,IE_Released); Tick();
    Input.SetHit(nullptr);

    ResetCamera(Pivot);
    const double BeforeAltDolly=FVector::Distance(Client->GetViewLocation(),Pivot);
    Input.Key(*Client,EKeys::LeftAlt,IE_Pressed); Input.Key(*Client,EKeys::RightMouseButton,IE_Pressed);
    Input.Axis(*Client,EKeys::MouseX,25); Tick();
    TestTrue(TEXT("Alt RMB changes distance to the orbit point"),!FMath::IsNearlyEqual(FVector::Distance(Client->GetViewLocation(),Pivot),BeforeAltDolly,.1));
    Input.Key(*Client,EKeys::RightMouseButton,IE_Released); Input.Key(*Client,EKeys::LeftAlt,IE_Released); Tick();

    ResetCamera(Pivot);
    const FVector BeforeWheel=Client->GetViewLocation(), Forward=Client->GetViewRotation().Vector();
    Input.Key(*Client,EKeys::MouseScrollUp,IE_Pressed); Input.Key(*Client,EKeys::MouseScrollUp,IE_Released);
    const FVector WheelDelta=Client->GetViewLocation()-BeforeWheel;
    TestTrue(TEXT("Unmodified wheel moves forward along the current view"),FVector::DotProduct(WheelDelta,Forward)>1&&FVector::CrossProduct(WheelDelta,Forward).Size()<.1);

    ResetCamera(Pivot);
    Input.Key(*Client,EKeys::RightMouseButton,IE_Pressed); Input.Axis(*Client,EKeys::MouseX,20); Tick();
    Input.LoseFocus(*Client);
    TestFalse(TEXT("Focus loss ends native mouse tracking"),Client->IsTracking());
    TestFalse(TEXT("Focus loss releases capture and button states"),Input.HasMouseCapture()||Input.KeyState(EKeys::RightMouseButton));
    const FVector AfterLostLocation=Client->GetViewLocation(); const FRotator AfterLostRotation=Client->GetViewRotation();
    Input.Axis(*Client,EKeys::MouseX,40); Tick(); Tick();
    TestTrue(TEXT("Mouse deltas after focus loss cannot keep dragging"),Client->GetViewLocation().Equals(AfterLostLocation,.01)&&Client->GetViewRotation().Equals(AfterLostRotation,.01));
    Input.SetUserFocus(true);

    // The actual Slate command binding is exercised, not a direct call to Focus().
    const FInputChord FocusChord=FEditorViewportCommands::Get().FocusViewportToSelection->GetActiveChord(EMultipleKeyBindingIndex::Primary).Get();
    const FModifierKeysState FocusModifiers(FocusChord.bShift,false,FocusChord.bCtrl,false,FocusChord.bAlt,false,FocusChord.bCmd,false,false);
    const FKeyEvent FocusEvent(FocusChord.Key,FocusModifiers,0,false,0,0);
    TestTrue(TEXT("Standard focus command is bound in the viewport"),Widget->GetCommandList()->ProcessCommandBindings(FocusEvent));
    TestTrue(TEXT("Focus uses the selected item's center, not the whole composition"),Client->GetLookAtLocation().Equals(Pivot,.01));
    // Cancel the smooth focus transition before verifying saved/restored free camera state.
    ResetCamera(Pivot+FVector(60,-35,20));
    const FVector SavedLocation=Client->GetViewLocation(), SavedLookAt=Client->GetLookAtLocation();
    const FRotator SavedRotation=Client->GetViewRotation();
    Widget->ToggleTop(); Widget->ToggleTop();
    TestTrue(TEXT("Top view restores the exact freely navigated camera"),Client->GetViewLocation().Equals(SavedLocation,.01)&&Client->GetViewRotation().Equals(SavedRotation,.01)&&Client->GetLookAtLocation().Equals(SavedLookAt,.01));
    TestTrue(TEXT("Native navigation never replaces the editor level world"),!GEditor||GEditor->GetEditorWorldContext().World()==OriginalWorld.Get());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCompositionViewportRenderTest, "Ascend.Composition.Viewport.RenderAndExport",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCompositionViewportRenderTest::RunTest(const FString&)
{
    if (GUsingNullRHI)
    {
        AddInfo(TEXT("SKIPPED: Composition viewport rendering needs a real RHI; run the editor with -RenderOffscreen and without -NullRHI."));
        return true;
    }
    if (!TestTrue(TEXT("Slate is initialized for the rendering test"), FSlateApplication::IsInitialized())) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<CompositionViewportTests::FRenderAndExportCommand>(*this));
    return true;
}
#endif
