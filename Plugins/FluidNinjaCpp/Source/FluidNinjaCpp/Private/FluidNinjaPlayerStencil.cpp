#include "FluidNinjaCppComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/LocalPlayer.h"
#include "Engine/GameViewportClient.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/TextureRenderTarget2D.h"
#include "FXRenderingUtils.h"
#include "Math/OrthoMatrix.h"
#include "NinjaStencilDensity.h"
#include "RenderGraphBuilder.h"
#include "PhysicsEngine/BodySetup.h"
#include "SceneTexturesConfig.h"
#include "SceneViewExtension.h"
#include "TextureResource.h"
#include "PostProcess/PostProcessMaterialInputs.h"

// The game-thread solver runs before the main view. Retain the last completed
// view's stencil and matching projection, without copying a full-screen mask.
class FNinjaStencilViewExtension : public FWorldSceneViewExtension
{
public:
    FNinjaStencilViewExtension(const FAutoRegister& Reg, UWorld* World, UFluidNinjaCppComponent* InSim)
        : FWorldSceneViewExtension(Reg, World), Sim(InSim) {}
    void SetupViewFamily(FSceneViewFamily&) override {}
    void SetupView(FSceneViewFamily&, FSceneView& View) override
    {
        if (!View.bIsGameView || !View.AllowGPUParticleUpdate()) return;
        auto* Component = Sim.Get();
        if (!Component || !Component->TraceMeshComponent || !Component->bScreenSpaceFire) return;
        // Avoid stretching the charged silhouette during the release roll.
        if (Component->PlayerStencilID) View.FinalPostProcessSettings.MotionBlurAmount = 0.f;
        const FTransform Pose = Component->TraceMeshComponent->GetComponentTransform();
        ENQUEUE_RENDER_COMMAND(NinjaRecordCanvasPose)(
            [Self = AsShared(), this, Pose](FRHICommandListImmediate&) { ViewCanvas = Pose; });
    }
    void BeginRenderViewFamily(FSceneViewFamily&) override {}

    void PrePostProcessPass_RenderThread(FRDGBuilder& Graph, const FSceneView& View, const FPostProcessingInputs&) override
    {
        if (!View.bIsGameView || !View.AllowGPUParticleUpdate() || View.Family->Views[0] != &View) return;
        Stencil.SafeRelease();
        const auto Uniforms = GetSceneTextureShaderParameters(View).SceneTextures;
        if (!Uniforms) return;
        const auto SRV = Uniforms->GetParameters()->CustomStencilTexture;
        if (!SRV || SRV->Desc.Texture->Desc.Extent == FIntPoint(1, 1)) return;
        Stencil = Graph.ConvertToExternalTexture(SRV->Desc.Texture);
        StencilFormat = SRV->Desc.Format;
        // Texture, view and canvas must all describe the same rendered frame.
        StencilCanvas = ViewCanvas;
        ViewProjection = View.ViewMatrices.GetViewProjectionMatrix();
        Rect = UE::FXRenderingUtils::GetRawViewRectUnsafe(View);
        LastFrame = GFrameNumberRenderThread;
    }

    bool bViewportUV = false;
    FTextureRHIRef DisplayTexture;
    FVector Corner, UAxis, VAxis, Anchor;
    uint32 DisplayID = 0;


    void SubscribeToPostProcessingPass(EPostProcessingPass Pass, const FSceneView& View,
        FPostProcessingPassDelegateArray& Callbacks, bool) override
    {
        if (Pass == EPostProcessingPass::BeforeDOF && DisplayTexture && View.bIsGameView &&
            View.AllowGPUParticleUpdate() && View.Family->Views[0] == &View)
            Callbacks.Add(FAfterPassCallbackDelegate::CreateRaw(this, &FNinjaStencilViewExtension::CompositeFire));
    }

    FScreenPassTexture CompositeFire(FRDGBuilder& Graph, const FSceneView& View, const FPostProcessMaterialInputs& Inputs)
    {
        const auto Input = Inputs.GetInput(EPostProcessMaterialInput::SceneColor);
        if (!DisplayTexture || !Input.IsValid()) return Inputs.ReturnUntouchedSceneColorForPostProcessing(Graph);
        // A new output invalidates any precomputed half-resolution color used for bloom.
        auto Color = Inputs.OverrideOutput;
        if (!Color.IsValid())
            Color = FScreenPassRenderTarget::CreateFromInput(Graph, FScreenPassTexture(Input.TextureSRV->GetParent(), Input.ViewRect),
                ERenderTargetLoadAction::ENoAction, TEXT("ArcherFireBeforeAA"));
        AddDrawTexturePass(Graph, FScreenPassViewInfo(View), Input, Color);
        if (bViewportUV)
        {
            DrawNinjaViewportFire(Graph, Color.Texture, Color.ViewRect, DisplayTexture, View);
            return Color;
        }
        const auto Textures = GetSceneTextureShaderParameters(View).SceneTextures;
        if (Textures && DisplayTexture && Color.IsValid())
        {
            const auto& T = Textures->GetParameters();
            const FMatrix& VP = View.ViewMatrices.GetViewProjectionMatrix();
            DrawNinjaScreenFire(Graph, Color.Texture, Color.ViewRect, UE::FXRenderingUtils::GetRawViewRectUnsafe(View),
                DisplayTexture, T->SceneDepthTexture, T->CustomDepthTexture, T->CustomStencilTexture,
                FVector4f(VP.TransformPosition(ViewCanvas.TransformPosition(Corner))), FVector4f(VP.TransformVector(ViewCanvas.TransformVector(UAxis))), FVector4f(VP.TransformVector(ViewCanvas.TransformVector(VAxis))),
                View.InvDeviceZToWorldZTransform, VP.TransformPosition(ViewCanvas.TransformPosition(Anchor)).W, View, DisplayID);
        }
        return Color;
    }

    void Inject(FRHICommandListImmediate& Cmd, FTextureRenderTargetResource* Resource,
        FVector Origin, FVector AxisU, FVector AxisV, uint8 ID, float Density, bool bLocal)
    {
        if (!Stencil || GFrameNumberRenderThread - LastFrame > 1) return;
        const FTextureRHIRef Target = Resource->GetRenderTargetTexture();
        if (!Target) return;
        if (bViewportUV)
        {
            DrawNinjaStencilDensity(Cmd, Resource->GetRenderTargetTexture(), Stencil, StencilFormat, FMatrix::Identity,
                Rect, FVector(-1,1,0), FVector(2,0,0), FVector(0,-2,0), ID, Density);
            return;
        }
        if (bLocal)
        {
            Origin = StencilCanvas.TransformPosition(Origin);
            AxisU = StencilCanvas.TransformVector(AxisU);
            AxisV = StencilCanvas.TransformVector(AxisV);
        }
        DrawNinjaStencilDensity(Cmd, Target, Stencil, StencilFormat, ViewProjection, Rect, Origin, AxisU, AxisV, ID, Density);
    }

private:
    TWeakObjectPtr<UFluidNinjaCppComponent> Sim;
    FTransform ViewCanvas = FTransform::Identity;
    FTransform StencilCanvas = FTransform::Identity;
    TRefCountPtr<IPooledRenderTarget> Stencil;
    EPixelFormat StencilFormat = PF_Unknown;
    FMatrix ViewProjection;
    FIntRect Rect;
    uint32 LastFrame = 0;
};

bool UFluidNinjaCppComponent::GetViewportProjection(FSceneViewProjectionData& Out) const
{
    auto* PC = UGameplayStatics::GetPlayerController(this, 0);
    auto* Player = PC ? PC->GetLocalPlayer() : nullptr;
    return Player && Player->ViewportClient && Player->ViewportClient->Viewport &&
        Player->GetProjectionData(Player->ViewportClient->Viewport, Out);
}

void UFluidNinjaCppComponent::StopScreenFireCapture()
{
    if (!ScreenFireCapture && !ScreenFireLayer) return;
    FWorldDelegates::OnWorldPostActorTick.RemoveAll(this);
    if (auto* Mesh = ScreenFireMesh.Get()) Mesh->SetVisibleInSceneCaptureOnly(bPreviousCaptureOnly);
    ScreenFireMesh.Reset();
    if (ScreenFireCapture)
    {
        ScreenFireCapture->TextureTarget = nullptr;
        ScreenFireCapture->DestroyComponent();
    }
    // A view family may still own the extension after the game-thread owner lets go.
    if (StencilView)
    {
        ENQUEUE_RENDER_COMMAND(NinjaDetachScreenLayer)([View = StencilView](FRHICommandListImmediate&)
        {
            View->DisplayTexture.SafeRelease();
        });
    }
    // The capture stores inverse opacity. An empty layer is black with alpha one.
    if (ScreenFireLayer && GetWorld())
        UKismetRenderingLibrary::ClearRenderTarget2D(GetWorld(), ScreenFireLayer, FLinearColor::Black);
    ScreenFireCapture = nullptr;
    ScreenFireLayer = nullptr;
    StencilView.Reset();
}

static bool GetCanvasUVFrame(UStaticMeshComponent* MeshComponent, FVector& Origin, FVector& AxisU, FVector& AxisV)
{
    // Invert the planar trace mesh's UV0 map, including authored rotations and flips.
    // This is the same collision UV channel that the skeletal trace painter uses.
    const UBodySetup* Body = MeshComponent->GetBodySetup();
    if (!Body || Body->UVInfo.IndexBuffer.Num() < 3 || Body->UVInfo.VertUVs.IsEmpty()) return false;
    const FBodySetupUVInfo& Mesh = Body->UVInfo;
    const int32 A = Mesh.IndexBuffer[0], B = Mesh.IndexBuffer[1], C = Mesh.IndexBuffer[2];
    const auto& UV = Mesh.VertUVs[0];
    const FVector2D UV1 = UV[B] - UV[A], UV2 = UV[C] - UV[A];
    const double Det = FVector2D::CrossProduct(UV1, UV2);
    if (FMath::IsNearlyZero(Det)) return false;
    const FTransform Transform = MeshComponent->GetComponentTransform();
    const FVector Edge1 = Transform.TransformVector(Mesh.VertPositions[B] - Mesh.VertPositions[A]);
    const FVector Edge2 = Transform.TransformVector(Mesh.VertPositions[C] - Mesh.VertPositions[A]);
    AxisU = (Edge1 * UV2.Y - Edge2 * UV1.Y) / Det;
    AxisV = (Edge2 * UV1.X - Edge1 * UV2.X) / Det;
    Origin = Transform.TransformPosition(Mesh.VertPositions[A]) - AxisU * UV[A].X - AxisV * UV[A].Y;
    return true;
}

void UFluidNinjaCppComponent::UpdateScreenFireCapture(UWorld* World, ELevelTick, float)
{
    if (World != GetWorld()) return;
    if (!bScreenSpaceFire || DisableComponent || UsesWaterSolver() ||
        !TraceMeshComponent || ScreenFireMesh != TraceMeshComponent || GetOwner()->IsHidden())
    {
        StopScreenFireCapture();
        return;
    }
    auto* PC = UGameplayStatics::GetPlayerController(World, 0);
    auto* Player = PC ? PC->GetLocalPlayer() : nullptr;
    FSceneViewProjectionData Projection;
    if (!Player || !PC->PlayerCameraManager || !Player->ViewportClient || !Player->ViewportClient->Viewport ||
        !Player->GetProjectionData(Player->ViewportClient->Viewport, Projection)) return;
    const FIntPoint Size = Projection.GetConstrainedViewRect().Size();
    if (Size.X <= 0 || Size.Y <= 0) return;
    const float Scale = FMath::Clamp(ScreenFireResolutionScale, .25f, 1.f);
    const int32 X = FMath::Max(1, FMath::RoundToInt(Size.X * Scale));
    const int32 Y = FMath::Max(1, FMath::RoundToInt(Size.Y * Scale));
    if (!ScreenFireLayer)
    {
        ScreenFireLayer = NewObject<UTextureRenderTarget2D>(this);
        ScreenFireLayer->ClearColor = FLinearColor::Black;
        ScreenFireLayer->InitCustomFormat(X, Y, PF_FloatRGBA, true);
        ScreenFireCapture->TextureTarget = ScreenFireLayer;
        TraceMeshComponent->SetVisibleInSceneCaptureOnly(true);
    }
    else if (X != ScreenFireLayer->SizeX || Y != ScreenFireLayer->SizeY)
        ScreenFireLayer->ResizeTarget(X, Y);
    if (UsesViewportUV())
    {
        // Rasterize the preset material in UV space, independently of the game camera or the mesh's projected bounds.
        FVector Corner, U, V;
        if (!GetCanvasUVFrame(TraceMeshComponent, Corner, U, V)) return;
        const FVector Forward = FVector::CrossProduct(V, U).GetSafeNormal();
        const double Distance = FMath::Max(U.Size(), V.Size());
        ScreenFireCapture->SetWorldLocationAndRotation(Corner + .5 * (U + V) - Forward * Distance,
            FRotationMatrix::MakeFromXY(Forward, U).Rotator());
        ScreenFireCapture->ProjectionType = ECameraProjectionMode::Orthographic;
        ScreenFireCapture->OrthoWidth = U.Size();
        ScreenFireCapture->CustomProjectionMatrix = FReversedZOrthoMatrix(U.Size()*.5, V.Size()*.5, 1./(Distance*2.), 0.);
    }
    else
    {
        ScreenFireCapture->ProjectionType = ECameraProjectionMode::Perspective;
        ScreenFireCapture->SetWorldLocationAndRotation(Projection.ViewOrigin, PC->PlayerCameraManager->GetCameraRotation());
        ScreenFireCapture->CustomProjectionMatrix = Projection.ProjectionMatrix;
    }
    ScreenFireCapture->CaptureSceneDeferred();
}

void UFluidNinjaCppComponent::QueueTrailDensity(FVector2D From, FVector2D To, float Radius, float Density)
{
    if (Density > 0.f)
        TrailStrokes.Add({FVector4f(From.X, From.Y, To.X, To.Y), Radius, Density});
}

void UFluidNinjaCppComponent::InjectPlayerStencil()
{
    if (!TrailStrokes.IsEmpty())
    {
        if (auto* Target = FindRenderTarget(TEXT("RT_Composite")))
        {
            auto* Resource = Target->GameThread_GetRenderTargetResource();
            ENQUEUE_RENDER_COMMAND(NinjaTrailDensity)([Resource, Strokes = MoveTemp(TrailStrokes)](FRHICommandListImmediate& Cmd)
            {
                if (!Resource) return;
                for (const auto& Stroke : Strokes)
                    DrawNinjaTrailDensity(Cmd, Resource->GetRenderTargetTexture(), Stroke.Segment, Stroke.Radius, Stroke.Density);
            });
        }
        TrailStrokes.Reset();
    }
    const bool bDisplay = bScreenSpaceFire && !GetOwner()->IsHidden() && GetWorld()->IsGameWorld() &&
        GetWorld()->GetNetMode() != NM_DedicatedServer;
    const uint8 InputID = SimplePainterMode ? 0 : PlayerStencilID;
    if (!bDisplay) StopScreenFireCapture();
    if ((!bDisplay && (!InputID || StencilDensityPerSecond <= 0)) || !TraceMeshComponent || !TraceMeshComponent->GetStaticMesh())
    {
        StencilView.Reset();
        return;
    }
    if (bDisplay && !ScreenFireCapture)
    {
        ScreenFireCapture = NewObject<USceneCaptureComponent2D>(GetOwner());
        ScreenFireCapture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
        ScreenFireCapture->CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR;
        ScreenFireCapture->bUseCustomProjectionMatrix = true;
        ScreenFireCapture->bCaptureEveryFrame = false;
        ScreenFireCapture->bCaptureOnMovement = false;
        // Registration reapplies these overrides to the capture archetype flags.
        ScreenFireCapture->SetShowFlagSettings({{TEXT("Fog"), false}, {TEXT("Atmosphere"), false},
            {TEXT("Cloud"), false}, {TEXT("PostProcessing"), false}});
        ScreenFireCapture->ShowOnlyComponent(TraceMeshComponent);
        ScreenFireMesh = TraceMeshComponent;
        bPreviousCaptureOnly = TraceMeshComponent->bVisibleInSceneCaptureOnly;
        ScreenFireCapture->RegisterComponent();
        FWorldDelegates::OnWorldPostActorTick.AddUObject(this, &ThisClass::UpdateScreenFireCapture);
        UpdateScreenFireCapture(GetWorld(), LEVELTICK_All, 0.f);
    }
    if (!StencilView)
        StencilView = FSceneViewExtensions::NewExtension<FNinjaStencilViewExtension>(GetWorld(), this);
    auto* Target = FindRenderTarget(TEXT("RT_Composite"));
    if (!Target) return;
    auto* Resource = Target->GameThread_GetRenderTargetResource();
    if (!Resource) return;
    FVector Origin, AxisU, AxisV;
    if (!GetCanvasUVFrame(TraceMeshComponent, Origin, AxisU, AxisV)) return;
    const FTransform Transform = TraceMeshComponent->GetComponentTransform();
    auto* Layer = bScreenSpaceFire && ScreenFireLayer ? ScreenFireLayer->GameThread_GetRenderTargetResource() : nullptr;
    const bool bLocal = bScreenSpaceFire;
    const AActor* AnchorActor = Cast<APawn>(GetOwner()->GetOwner());
    const FVector Anchor = Transform.InverseTransformPosition((AnchorActor ? AnchorActor : GetOwner())->GetActorLocation());
    ENQUEUE_RENDER_COMMAND(NinjaInjectPlayerStencil)(
        [View = StencilView, Resource, bLocal, Origin = bLocal ? Transform.InverseTransformPosition(Origin) : Origin,
         AxisU = bLocal ? Transform.InverseTransformVector(AxisU) : AxisU,
         AxisV = bLocal ? Transform.InverseTransformVector(AxisV) : AxisV, ID = InputID,
         Layer, Anchor, bViewport = UsesViewportUV(),
         Density = float(DeltaSeconds * StencilDensityPerSecond)](FRHICommandListImmediate& Cmd)
        {
            View->bViewportUV = bViewport;
            if (Layer)
            {
                View->DisplayTexture = Layer->GetRenderTargetTexture();
                View->Corner = Origin;
                View->UAxis = AxisU;
                View->VAxis = AxisV;
                View->Anchor = Anchor;
                View->DisplayID = ID;
            }
            else View->DisplayTexture.SafeRelease();
            if (ID && Density > 0.f) View->Inject(Cmd, Resource, Origin, AxisU, AxisV, ID, Density, bLocal);
        });
}

void UFluidNinjaCppComponent::UpdateViewportHistory()
{
    FSceneViewProjectionData View;
    if (!UsesViewportUV() || bFollowCanvasMovement || !GetViewportProjection(View))
    {
        PreviousViewportProjection.Reset();
        return;
    }
    const FMatrix Current = View.ComputeViewProjectionMatrix();
    const TOptional<FMatrix> Previous = PreviousViewportProjection;
    PreviousViewportProjection = Current;
    if (!Previous.IsSet() || Previous->Equals(Current, 1.e-8)) return;
    const FVector4 Anchor = Current.TransformPosition(GetOwner()->GetActorLocation());
    if (Anchor.W <= UE_SMALL_NUMBER) return;
    const FMatrix InvViewProjection = Current.Inverse();
    FMatrix ClipToPlane = FMatrix::Identity;
    if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
    {
        const auto* Capsule = Character->GetCapsuleComponent();
        const double FloorZ = Capsule->GetComponentLocation().Z - Capsule->GetScaledCapsuleHalfHeight();
        // Intersect each view ray with the floor before looking up last frame's fluid.
        // A constant camera depth slides ground effects as a tilted camera translates.
        const auto PlaneCoefficient = [&](int Row)
        {
            return InvViewProjection.M[Row][2] - FloorZ * InvViewProjection.M[Row][3];
        };
        const double Z = PlaneCoefficient(2);
        if (FMath::Abs(Z) > UE_SMALL_NUMBER && View.ViewOrigin.Z > FloorZ + 1.)
        {
            ClipToPlane.M[0][2] = -PlaneCoefficient(0) / Z;
            ClipToPlane.M[1][2] = -PlaneCoefficient(1) / Z;
            ClipToPlane.M[2][2] = 0.;
            ClipToPlane.M[3][2] = -PlaneCoefficient(3) / Z;
        }
    }
    const FMatrix44f CurrentToPrevious(ClipToPlane * InvViewProjection * Previous.GetValue());
    const float DeviceZ = Anchor.Z / Anchor.W;
    TArray<FTextureRenderTargetResource*, TInlineAllocator<4>> Buffers;
    auto Add = [&](const TCHAR* Name)
    {
        if (auto* Target = FindRenderTarget(Name)) Buffers.Add(Target->GameThread_GetRenderTargetResource());
    };
    if (!SimplePainterMode)
    {
        Add(TEXT("RT_Advection"));
        if (SimulationMode == EFluidNinjaSimulationMode::CanvasFLIP) { Add(TEXT("RT_FlipMarkers")); Add(TEXT("RT_FlipMass")); }
        Add(TEXT("RT_PressureDivergence"));
        // GPU Niagara writes during rendering. The next game-thread step consumes
        // those stamps in the previous view, just like the advection history.
        if (UseRenderTargetAsInput && SignedVelocityRenderTargetInput)
            if (auto* Input = Cast<UTextureRenderTarget2D>(InputRenderTarget))
                Buffers.AddUnique(Input->GameThread_GetRenderTargetResource());
    }
    if (EnablePainterDoubleBuffering) Add(TEXT("RT_Painter"));
    ENQUEUE_RENDER_COMMAND(NinjaMoveViewportHistory)([Buffers, CurrentToPrevious, DeviceZ](FRHICommandListImmediate& Cmd)
    {
        FRDGBuilder Graph(Cmd);
        for (auto* Resource : Buffers)
            if (Resource && Resource->GetRenderTargetTexture())
                ReprojectNinjaHistory(Graph, Resource->GetRenderTargetTexture(), CurrentToPrevious, DeviceZ);
        Graph.Execute();
    });
}
