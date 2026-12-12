#include "CompositionViewport.h"

#include "AscendCompositionTypes.h"
#include "CameraController.h"
#include "Editor.h"
#include "EditorViewportCommands.h"
#include "Brushes/SlateDynamicImageBrush.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureCube.h"
#include "EngineUtils.h"
#include "Framework/Commands/UICommandList.h"
#include "GameFramework/Actor.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Misc/FileHelper.h"
#include "Modules/ModuleManager.h"
#include "PreviewScene.h"
#include "RenderingThread.h"
#include "SceneManagement.h"
#include "SceneView.h"
#include "Slate/SceneViewport.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"

namespace CompositionViewport
{
    const FLinearColor Background = FLinearColor::FromSRGBColor(FColor(43, 55, 61));
    const FLinearColor FloorColor = FLinearColor::FromSRGBColor(FColor(57, 70, 74));
    const FLinearColor SelectedColor = FLinearColor::FromSRGBColor(FColor(210, 238, 145));
}

/** FPreviewScene is an FGCObject and retains every component added to it. */
class FCompositionPreviewScene final : public FPreviewScene
{
public:
    FCompositionPreviewScene()
        : FPreviewScene(ConstructionValues().SetCreatePhysicsScene(false).ShouldSimulatePhysics(false)
            .SetTransactional(false).SetCreateDefaultLighting(false))
    {
        FActorSpawnParameters LightingParams;
        LightingParams.ObjectFlags=RF_Transient;
        LightingParams.bHideFromSceneOutliner=true;
        UClass* LightingClass=LoadClass<AActor>(nullptr,TEXT("/Game/LevelPrototyping/Blueprints/LevelVisuals.LevelVisuals_C"));
        if(LightingClass)
        {
            Lighting=GetWorld()->SpawnActor<AActor>(LightingClass,LightingParams);
            if(Lighting.IsValid()) Lighting->Tags.Add(TEXT("AscendCompositionPreviewLighting"));
        }
        ensureMsgf(Lighting.IsValid(),TEXT("Composition preview requires the project's LevelVisuals blueprint."));
        SyncLighting();

        Floor = NewObject<UStaticMeshComponent>(GetTransientPackage(), NAME_None, RF_Transient);
        Floor->SetMobility(EComponentMobility::Movable);
        Floor->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
        Floor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Floor->bSelectable = false;
        Floor->SetCastShadow(false);
        Floor->SetMaterial(0, MakeFloorMaterial());
        AddComponent(Floor, FTransform(FRotator::ZeroRotator, FVector(0, 0, -.6), FVector(200.f)));

        FActorSpawnParameters Params;
        Params.ObjectFlags = RF_Transient;
        Params.bHideFromSceneOutliner = true;
        PreviewOwner = GetWorld()->SpawnActor<AActor>(Params);
        UpdateCaptureContents();
    }

    virtual ~FCompositionPreviewScene() override
    {
        ClearItems();
    }

    virtual FLinearColor GetBackgroundColor() const override { return CompositionViewport::Background; }

    void SyncLighting()
    {
        if(!Lighting.IsValid()) return;
        // Reuse the same DA references/time selection as the level, with an isolated transient
        // actor. The project's native LevelVisuals class applies every light/fog/PP property.
        AActor* Source=Lighting->GetClass()->GetDefaultObject<AActor>();
        if(GEditor) if(UWorld* EditorWorld=GEditor->GetEditorWorldContext().World())
            for(TActorIterator<AActor> It(EditorWorld,Lighting->GetClass());It;++It) { Source=*It; break; }
        bool bChanged=false;
        for(const FName Name:{FName(TEXT("DAList")),FName(TEXT("TimeIndex"))})
            if(FProperty* Property=FindFProperty<FProperty>(Lighting->GetClass(),Name))
                if(!Property->Identical_InContainer(Lighting.Get(),Source))
                { Property->CopyCompleteValue_InContainer(Lighting.Get(),Source); bChanged=true; }
        const FTransform Transform=Source->HasAnyFlags(RF_ClassDefaultObject)?FTransform::Identity:Source->GetActorTransform();
        if(!Lighting->GetActorTransform().Equals(Transform)) { Lighting->SetActorTransform(Transform); bChanged=true; }
        if(bChanged) if(UFunction* Apply=Lighting->FindFunction(TEXT("ApplyLighting")))
        { struct { bool ReturnValue=false; } Params; Lighting->ProcessEvent(Apply,&Params); }
    }

    void ClearItems()
    {
        // Engine shutdown can uninitialize FPreviewScene before this widget is destroyed.
        if (GetWorld()) for (UStaticMeshComponent* Component : Meshes)
        {
            if (Component)
            {
                RemoveComponent(Component);
                Component->DestroyComponent();
            }
        }
        Meshes.Reset();
        Items.Reset();
        Bounds = FBox(ForceInit);
    }

    void SetRecord(const FAscendCompositionRecord* Record)
    {
        ClearItems();
        if (!Record || !PreviewOwner.IsValid()) return;
        Items = Record->Items;
        Meshes.SetNumZeroed(Items.Num());
        for (int32 Index = 0; Index < Items.Num(); ++Index)
        {
            const FAscendCompositionItem& Item = Items[Index];
            UStaticMesh* Mesh = Item.Mesh.LoadSynchronous();
            if (!Mesh) continue;
            // An actor owner is required by UE's HActor hit proxies; the owner is preview-world only.
            UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(PreviewOwner.Get(), NAME_None, RF_Transient);
            Component->SetMobility(EComponentMobility::Movable);
            Component->SetStaticMesh(Mesh);
            for(int32 Slot=0;Slot<Item.MaterialOverrides.Num();++Slot)
                if(!Item.MaterialOverrides[Slot].IsNull()) Component->SetMaterial(Slot,Item.MaterialOverrides[Slot].LoadSynchronous());
            Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Component->SetGenerateOverlapEvents(false);
            Component->bSelectable = true;
            AddComponent(Component, Item.MeshLocalTransform * Item.Transform);
            Meshes[Index] = Component;
            Bounds += Component->Bounds.GetBox();
        }

        // Normalize only the preview origin. The source record and its level-relative transforms stay intact.
        const FVector Offset = Bounds.IsValid
            ? FVector(-Bounds.GetCenter().X, -Bounds.GetCenter().Y, -Bounds.Min.Z) : FVector::ZeroVector;
        Bounds = FBox(ForceInit);
        for (UStaticMeshComponent* Component : Meshes)
        {
            if (Component)
            {
                Component->AddWorldOffset(Offset);
                Bounds += Component->Bounds.GetBox();
            }
        }
        if (Floor && Bounds.IsValid)
        {
            const double Extent = FMath::Max(10000.0, Bounds.GetExtent().GetMax() * 15.0);
            Floor->SetWorldScale3D(FVector(Extent / 50.0));
        }
    }

    int32 FindItem(const UPrimitiveComponent* Component) const
    {
        return Meshes.IndexOfByPredicate([Component](const UStaticMeshComponent* Candidate) { return Candidate == Component; });
    }

    const TArray<UStaticMeshComponent*>& GetMeshes() const { return Meshes; }
    const FBox& GetBounds() const { return Bounds; }

private:
    static UMaterial* MakeFloorMaterial()
    {
        UMaterial* Material = NewObject<UMaterial>(GetTransientPackage(), NAME_None, RF_Transient);
        UMaterialExpressionConstant3Vector* Color = NewObject<UMaterialExpressionConstant3Vector>(Material);
        Color->Constant = CompositionViewport::FloorColor;
        Material->GetExpressionCollection().AddExpression(Color);
        Material->GetEditorOnlyData()->BaseColor.Expression = Color;
        UMaterialExpressionConstant* Roughness = NewObject<UMaterialExpressionConstant>(Material);
        Roughness->R = 1.f;
        Material->GetExpressionCollection().AddExpression(Roughness);
        Material->GetEditorOnlyData()->Roughness.Expression = Roughness;
        Material->PostEditChange();
        return Material;
    }

    // Components are strongly referenced by FPreviewScene::Components; the world retains PreviewOwner.
    TWeakObjectPtr<AActor> PreviewOwner;
    TWeakObjectPtr<AActor> Lighting;
    UStaticMeshComponent* Floor = nullptr;
    TArray<UStaticMeshComponent*> Meshes;
    TArray<FAscendCompositionItem> Items;
    FBox Bounds = FBox(ForceInit);
};

class FCompositionViewportClient final : public FEditorViewportClient
{
public:
    FCompositionViewportClient(const TSharedRef<FCompositionPreviewScene>& InScene,
        const TWeakPtr<SEditorViewport>& Widget, FOnCompositionItemSelected InSelected)
        : FEditorViewportClient(nullptr, &InScene.Get(), Widget), OwnedScene(InScene), OnSelected(InSelected)
    {
        SetViewMode(VMI_Lit);
        SetViewportType(LVT_Perspective);
        ViewFOV = FOVAngle = 90.f;
        bSetListenerPosition = false;
        bDrawAxes = false;
        bUsingOrbitCamera = false;
        bUsesDrawHelper = false;
        bShowWidget = false;
        EngineShowFlags.SetGrid(false);
        EngineShowFlags.SetSelectionOutline(false);
        EngineShowFlags.SetBillboardSprites(false);
        EngineShowFlags.SetCompositeEditorPrimitives(true);
        EngineShowFlags.SetMotionBlur(false);
        EngineShowFlags.SetScreenPercentage(false);
        EngineShowFlags.SetTemporalAA(false);
        OverrideNearClipPlane(2.f);
        SetRealtime(true);
        SetViewLocation(FVector(400,-400,400));
        SetViewRotation(FRotator(-35.f,135.f,0));
        SetLookAtLocation(FVector(0,0,50));
    }

    virtual FLinearColor GetBackgroundColor() const override { return CompositionViewport::Background; }

    virtual void Tick(float DeltaSeconds) override
    {
        FEditorViewportClient::Tick(DeltaSeconds);
        OwnedScene->SyncLighting();
        if (OwnedScene->GetWorld()) OwnedScene->GetWorld()->Tick(LEVELTICK_ViewportsOnly, DeltaSeconds);
        OwnedScene->UpdateCaptureContents();
    }

    void ResetRecord()
    {
        SelectedIndex = INDEX_NONE;
        OnSelected.ExecuteIfBound(INDEX_NONE);
        Focus(true);
    }

    void Focus(bool bInstant=false)
    {
        const auto& Meshes=OwnedScene->GetMeshes();
        const FBox Box=Meshes.IsValidIndex(SelectedIndex)&&Meshes[SelectedIndex]
            ? Meshes[SelectedIndex]->Bounds.GetBox():OwnedScene->GetBounds();
        if(Box.IsValid) FocusViewportOnBox(Box,bInstant);
    }

    void ToggleTop()
    {
        const bool bToTop=!IsTop();
        GetCameraController()->ResetVelocity();
        GetViewTransform().TransitionToLocation(GetViewLocation(),TWeakPtr<SWidget>(),true);
        ToggleOrbitCamera(false);
        if(bToTop)
        {
            SavedLocation=GetViewLocation(); SavedRotation=GetViewRotation(); SavedLookAt=GetLookAtLocation();
            FVector Pivot; GetPivotForOrbit(Pivot);
            const double Distance=FMath::Max(155.,FVector::Distance(GetViewLocation(),Pivot));
            SetViewLocation(Pivot+FVector(0,0,Distance));
            SetViewRotation(FRotator(-90.,SavedRotation.Yaw,0)); SetLookAtLocation(Pivot);
        }
        else { SetViewLocation(SavedLocation); SetViewRotation(SavedRotation); SetLookAtLocation(SavedLookAt); }
        bTop=bToTop; Invalidate();
    }
    void ToggleBounds() { bBounds = !bBounds; Invalidate(); }
    void ToggleGrid() { bGrid = !bGrid; Invalidate(); }
    bool IsTop() const { return bTop && FMath::IsNearlyEqual(GetViewRotation().Pitch,-90.,.01); }
    bool IsBounds() const { return bBounds; }
    bool IsGrid() const { return bGrid; }

    virtual void ProcessClick(FSceneView& View,HHitProxy* Hit,FKey Key,EInputEvent Event,uint32 HitX,uint32 HitY) override
    {
        // Base viewport navigation distinguishes clicks from drags and manages capture/focus.
        // Only plain selection belongs to this tool; never change the level editor selection.
        if(Key!=EKeys::LeftMouseButton || IsAltPressed() || IsCtrlPressed() || IsShiftPressed()) return;
        SelectedIndex=INDEX_NONE;
        if(Hit&&Hit->IsA(HActor::StaticGetType()))
            SelectedIndex=OwnedScene->FindItem(static_cast<HActor*>(Hit)->PrimComponent.Get());
        OnSelected.ExecuteIfBound(SelectedIndex);
        Invalidate();
    }

    virtual bool GetPivotForOrbit(FVector& OutPivot) const override
    {
        const auto& Meshes=OwnedScene->GetMeshes();
        OutPivot=Meshes.IsValidIndex(SelectedIndex)&&Meshes[SelectedIndex]
            ? Meshes[SelectedIndex]->Bounds.Origin:GetLookAtLocation();
        return true;
    }

    virtual void Draw(const FSceneView* View, FPrimitiveDrawInterface* PDI) override
    {
        if (bGrid)
        {
            const FBox& Box = OwnedScene->GetBounds();
            const double Extent = Box.IsValid ? FMath::Max(2000.0, Box.GetExtent().GetMax() * 2.5) : 2000.0;
            const double Step = FMath::Pow(10.0, FMath::FloorToDouble(FMath::LogX(10.0, Extent / 40.0)));
            const int32 Count = FMath::Min(100, FMath::CeilToInt(Extent / Step));
            for (int32 I = -Count; I <= Count; ++I)
            {
                const float C = I * Step;
                const FLinearColor Color = I == 0 ? FLinearColor(.14f, .20f, .19f) : FLinearColor(.07f, .11f, .12f);
                PDI->DrawLine(FVector(C, -Count * Step, -.4), FVector(C, Count * Step, -.4), Color, SDPG_World);
                PDI->DrawLine(FVector(-Count * Step, C, -.4), FVector(Count * Step, C, -.4), Color, SDPG_World);
            }
        }
        const TArray<UStaticMeshComponent*>& Meshes = OwnedScene->GetMeshes();
        for (int32 Index = 0; Index < Meshes.Num(); ++Index)
        {
            if (Meshes[Index] && (bBounds || Index == SelectedIndex))
            {
                DrawWireBox(PDI, Meshes[Index]->Bounds.GetBox(),
                    Index == SelectedIndex ? CompositionViewport::SelectedColor : CompositionViewport::SelectedColor * .5f,
                    Index == SelectedIndex ? SDPG_Foreground : SDPG_World, Index == SelectedIndex ? 1.5f : .75f);
            }
        }
    }

private:
    // Keeps the scene valid until FEditorViewportClient's last shared reference is released by SEditorViewport.
    TSharedRef<FCompositionPreviewScene> OwnedScene;
    FOnCompositionItemSelected OnSelected;
    FVector SavedLocation=FVector::ZeroVector;
    FRotator SavedRotation=FRotator::ZeroRotator;
    FVector SavedLookAt=FVector::ZeroVector;
    int32 SelectedIndex = INDEX_NONE;
    bool bTop = false;
    bool bBounds = false;
    bool bGrid = true;
};

void SCompositionViewport::Construct(const FArguments& InArgs)
{
    OnItemSelected = InArgs._OnItemSelected;
    CompositionScene = MakeShared<FCompositionPreviewScene>();
    SEditorViewport::Construct(SEditorViewport::FArguments());
    SetRenderDirectlyToWindow(false);
}

SCompositionViewport::~SCompositionViewport()
{
    if (CompositionClient) CompositionClient->Viewport = nullptr;
}

TSharedRef<FEditorViewportClient> SCompositionViewport::MakeEditorViewportClient()
{
    CompositionClient = MakeShared<FCompositionViewportClient>(CompositionScene.ToSharedRef(), SharedThis(this), OnItemSelected);
    return CompositionClient.ToSharedRef();
}

void SCompositionViewport::BindCommands()
{
    // Keep tool commands scoped, but use UE's configurable focus shortcut and input routing.
    CommandList->MapAction(FEditorViewportCommands::Get().FocusViewportToSelection,
        FExecuteAction::CreateSP(this,&SCompositionViewport::Focus),
        FCanExecuteAction::CreateLambda([this]
        {
            return SceneViewport && !SceneViewport->KeyState(EKeys::LeftMouseButton)
                && !SceneViewport->KeyState(EKeys::MiddleMouseButton) && !SceneViewport->KeyState(EKeys::RightMouseButton);
        }));
}

FReply SCompositionViewport::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    return SEditorViewport::OnKeyDown(Geometry,Event);
}

void SCompositionViewport::SetRecord(const FAscendCompositionRecord* Record)
{
    CompositionScene->SetRecord(Record);
    CompositionClient->ResetRecord();
    Invalidate();
}

void SCompositionViewport::Focus() { if (CompositionClient) CompositionClient->Focus(); }
void SCompositionViewport::ToggleTop() { if (CompositionClient) CompositionClient->ToggleTop(); }
void SCompositionViewport::ToggleBounds() { if (CompositionClient) CompositionClient->ToggleBounds(); }
void SCompositionViewport::ToggleGrid() { if (CompositionClient) CompositionClient->ToggleGrid(); }
bool SCompositionViewport::IsTop() const { return CompositionClient && CompositionClient->IsTop(); }
bool SCompositionViewport::IsBounds() const { return CompositionClient && CompositionClient->IsBounds(); }
bool SCompositionViewport::IsGrid() const { return CompositionClient && CompositionClient->IsGrid(); }

bool SCompositionViewport::ReadPixels(TArray<FColor>& Pixels, FIntPoint& Size)
{
    if (!SceneViewport || !CompositionClient) return false;
    Size = SceneViewport->GetSizeXY();
    if (Size.X <= 0 || Size.Y <= 0 || int64(Size.X) * Size.Y > 64 * 1024 * 1024) return false;
    SceneViewport->Invalidate();
    SceneViewport->Draw();
    FlushRenderingCommands();
    if (!SceneViewport->ReadPixels(Pixels) || Pixels.Num() != Size.X * Size.Y) return false;
    for (FColor& Pixel : Pixels) Pixel.A = 255;
    return true;
}

bool SCompositionViewport::ExportPng(const FString& Path)
{
    TArray<FColor> Pixels;
    FIntPoint Size;
    if (!ReadPixels(Pixels, Size)) return false;
    IImageWrapperModule& Module = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
    const TSharedPtr<IImageWrapper> Wrapper = Module.CreateImageWrapper(EImageFormat::PNG);
    if (!Wrapper || !Wrapper->SetRaw(Pixels.GetData(), int64(Pixels.Num()) * sizeof(FColor), Size.X, Size.Y, ERGBFormat::BGRA, 8)) return false;
    const TArray64<uint8> Data = Wrapper->GetCompressed();
    return !Data.IsEmpty() && FFileHelper::SaveArrayToFile(Data, *Path);
}

TSharedPtr<FSlateBrush> SCompositionViewport::CaptureThumbnail(TArray<uint8>* OutPng)
{
    if (OutPng) OutPng->Reset();
    TArray<FColor> Pixels;
    FIntPoint Size;
    if (!ReadPixels(Pixels, Size)) return nullptr;
    constexpr int32 Width = 140;
    constexpr int32 Height = 116;
    TArray<uint8> Bytes;
    Bytes.SetNumUninitialized(Width * Height * sizeof(FColor));
    const double Crop = FMath::Min(Size.X, Size.Y) * .97;
    for (int32 Y = 0; Y < Height; ++Y)
    {
        for (int32 X = 0; X < Width; ++X)
        {
            const double SX = (Size.X - Crop) * .5 + (X + .5) * Crop / Width;
            const double SY = (Size.Y - Crop) * .5 + (Y + .5) * Crop / Height;
            const int32 IX = FMath::Clamp(FMath::FloorToInt(SX), 0, Size.X - 1);
            const int32 IY = FMath::Clamp(FMath::FloorToInt(SY), 0, Size.Y - 1);
            const FColor Color = Pixels[IY * Size.X + IX];
            FMemory::Memcpy(Bytes.GetData() + (Y * Width + X) * sizeof(FColor), &Color, sizeof(FColor));
        }
    }
    if (OutPng)
    {
        IImageWrapperModule& Module = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
        const TSharedPtr<IImageWrapper> Wrapper = Module.CreateImageWrapper(EImageFormat::PNG);
        if (!Wrapper || !Wrapper->SetRaw(Bytes.GetData(), Bytes.Num(), Width, Height, ERGBFormat::BGRA, 8)) return nullptr;
        const TArray64<uint8> Png = Wrapper->GetCompressed();
        if (Png.IsEmpty() || Png.Num() > 1024 * 1024) return nullptr;
        OutPng->Append(Png.GetData(), int32(Png.Num()));
    }
    const FName ResourceName(*FString::Printf(TEXT("AscendCompositionThumb_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits)));
    // Slate owns the renderer texture; the shared brush releases it safely when the record leaves the tray.
    return FSlateDynamicImageBrush::CreateWithImageData(ResourceName, FVector2D(Width, Height), Bytes);
}

TSharedPtr<FSlateBrush> SCompositionViewport::ThumbnailFromPng(const TArray<uint8>& Png)
{
    if (Png.IsEmpty() || Png.Num() > 1024 * 1024) return nullptr;
    IImageWrapperModule& Module = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
    const TSharedPtr<IImageWrapper> Wrapper = Module.CreateImageWrapper(EImageFormat::PNG);
    if (!Wrapper || !Wrapper->SetCompressed(Png.GetData(), Png.Num())) return nullptr;
    const int64 Width = Wrapper->GetWidth();
    const int64 Height = Wrapper->GetHeight();
    // Inspect the header before decompression, so a corrupt record cannot request a huge raw image.
    if (Width <= 0 || Height <= 0 || Width > 512 || Height > 512) return nullptr;
    TArray<uint8> Bytes;
    if (!Wrapper->GetRaw(ERGBFormat::BGRA, 8, Bytes) || int64(Bytes.Num()) != Width * Height * sizeof(FColor)) return nullptr;
    const FName ResourceName(*FString::Printf(TEXT("AscendCompositionThumb_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits)));
    return FSlateDynamicImageBrush::CreateWithImageData(ResourceName, FVector2D(Width, Height), Bytes);
}
