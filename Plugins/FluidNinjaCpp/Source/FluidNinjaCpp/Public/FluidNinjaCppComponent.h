#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "FluidNinjaOriginalComponentParameters.h"
#include "FluidNinjaScalarOverride.h"
#include "FluidNinjaCppComponent.generated.h"

struct FSceneViewProjectionData;
class UTextureRenderTarget2D;
class UStaticMeshComponent;
class UFluidNinjaPresetAsset;
class UFluidNinjaWaterPreset;
class UFluidNinjaWaterSimulation;

UENUM(BlueprintType)
enum class EFluidNinjaSimulationMode : uint8 { SmokeFire, SideViewWater, FLIPWater UMETA(DisplayName="FLIP Water (2D)"), CanvasFLIP UMETA(DisplayName="FLIP (Ninja Canvas)") };

USTRUCT()
struct FFluidNinjaCppInjection
{
    GENERATED_BODY()
    FVector2D UV = FVector2D(0.5, 0.5);
    FVector2D PreviousUV = FVector2D(0.5, 0.5);
    double Radius = 0.05;
    float Density = 1.0f;
    int32 TrackId = 0;
    FLinearColor ExplicitVelocity = FLinearColor::Black;
    bool bExplicitVelocity = false;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FFluidNinjaCollectExternalInputs, float);

UCLASS(ClassGroup=(FluidNinja), BlueprintType, Blueprintable, meta=(BlueprintSpawnableComponent))
class FLUIDNINJACPP_API UFluidNinjaCppComponent : public UFluidNinjaOriginalComponentParameters
{
    GENERATED_BODY()
public:
    UFluidNinjaCppComponent();
    /** Player-view Custom Stencil ID that emits density. Zero disables stencil input. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Live Input|Player Stencil", meta=(ClampMin="0", ClampMax="255"))
    uint8 PlayerStencilID = 0;
    /** Composite this smoke/fire canvas in the local player view. Works with socket and stencil inputs. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Live Output|Screen Space")
    bool bScreenSpaceFire = false;
    /** Fraction of the player viewport used by the material capture. Independent of solver resolution. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Live Output|Screen Space", meta=(EditCondition="bScreenSpaceFire", ClampMin="0.25", ClampMax="1"))
    float ScreenFireResolutionScale = 1.f;
    /** Use the local player's viewport UVs for both fluid input and output. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Live Output|Screen Space", meta=(EditCondition="bScreenSpaceFire"))
    bool bSimulateInViewportUV = false;
    /** Follow the moving canvas. Disable to keep viewport history at its projected world position and omit velocity from canvas motion. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Live Simulation|Movement", meta=(DisplayName="Follow Canvas Movement"))
    bool bFollowCanvasMovement = false;
    bool UsesViewportUV() const { return bScreenSpaceFire && bSimulateInViewportUV && !UsesWaterSolver(); }
    bool UsesWaterSolver() const { return SimulationMode == EFluidNinjaSimulationMode::SideViewWater || SimulationMode == EFluidNinjaSimulationMode::FLIPWater; }
    bool GetViewportProjection(FSceneViewProjectionData& Out) const;
    void StopScreenFireCapture();
    void UpdateScreenFireCapture(UWorld* World, ELevelTick TickType, float DeltaSeconds);
    UPROPERTY(Transient) TObjectPtr<class USceneCaptureComponent2D> ScreenFireCapture;
    TWeakObjectPtr<UStaticMeshComponent> ScreenFireMesh;
    bool bPreviousCaptureOnly = false;
    UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> ScreenFireLayer;
    /** Density added per simulated second inside the projected silhouette. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Live Input|Player Stencil", meta=(ClampMin="0"))
    float StencilDensityPerSecond = 1.f;
    /** Extra tracked sources, collected after camera alignment and before each simulation step. */
    FFluidNinjaCollectExternalInputs OnCollectExternalInputs;
    // Target UV, core radius and capture radius in canvas-width units. Zero disables gathering.
    FVector4f FlipGather = FVector4f(0,0,0,0);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Live Simulation")
    EFluidNinjaSimulationMode SimulationMode = EFluidNinjaSimulationMode::SmokeFire;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Water 2D")
    TObjectPtr<UFluidNinjaWaterPreset> WaterPreset;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Water 2D", meta=(ToolTip="Legacy brush/character inputs add water when enabled; otherwise they only apply velocity."))
    bool WaterInteractionAddsLiquid = false;
    UFUNCTION(BlueprintCallable, Category="Water 2D") void InjectWaterUV(FVector2D UV, float RadiusUV = 0.04f, float FillDelta = 0.2f, FVector2D VelocityMetersPerSecond = FVector2D(0,0));
    // Input XY is velocity in cells/s, Z is deposited mass, W is normalized remaining life.
    void StepExternalParticleGrid(float DeltaTime, UTextureRenderTarget2D* ParticleGrid,
        UTextureRenderTarget2D* Feedback, UTextureRenderTarget2D* Surface);
    UFUNCTION(BlueprintPure, Category="Water 2D") UTextureRenderTarget2D* GetFlipSurfaceTexture() const;
    UFUNCTION(BlueprintPure, Category="Water 2D") double GetWaterVolume() const;
    UPROPERTY(EditAnywhere, Category="Live Generic", meta=(UseComponentPicker, AllowedClasses="/Script/Engine.StaticMeshComponent", ToolTip="Select a StaticMeshComponent on this actor. If unset, use the existing TraceMeshComponent binding or a component named/tagged TraceMesh."))
    FComponentReference TraceMeshReference;
    UStaticMeshComponent* ResolveTraceMesh() const;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Live Generic", meta=(ToolTip="For components mounted on ordinary actors, display the fluid surface even when a copied preset hides its trace mesh. Disable when driving external volumes."))
    bool ShowTraceMeshOnStandaloneOwner = true;
    /** Flat world surfaces: project contacts vertically onto this mesh, avoiding perspective parallax and hits on other objects. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Live Interaction")
    bool bProjectContactsAlongSurfaceNormal = false;
#if WITH_EDITORONLY_DATA
    UPROPERTY(EditAnywhere, Category="Editor Preview", meta=(DisplayName="Enable Editor Preview"))
    bool bEnableEditorPreview = false;
    UPROPERTY(EditAnywhere, Category="Editor Preview", meta=(ClampMin="1", ClampMax="60"))
    int32 EditorPreviewFPS = 30;
    UPROPERTY(EditAnywhere, Category="Editor Preview", meta=(ToolTip="Editor-only animated UV brush, independent of gameplay interactions."))
    bool bEditorPreviewBrush = true;
    UPROPERTY(VisibleAnywhere, Transient, Category="Editor Preview")
    bool bEditorPreviewRunning = false;
    UPROPERTY(VisibleAnywhere, Transient, Category="Editor Preview")
    int32 EditorPreviewSteps = 0;
    UPROPERTY(VisibleAnywhere, Transient, Category="Editor Preview")
    TObjectPtr<UTextureRenderTarget2D> EditorPreviewDensity;
#endif
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Live Generic", meta=(DisplayName="Default Preset (Data Asset)"))
    TObjectPtr<UFluidNinjaPresetAsset> DefaultPresetAsset;
    /** RG contains signed velocity around zero instead of the legacy 0.5 midpoint. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Live Interaction", meta=(EditCondition="UseRenderTargetAsInput"))
    bool SignedVelocityRenderTargetInput = false;
    /** Every active AscendWind motor intersecting this canvas contributes velocity at each simulation step. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Live Interaction|Wind")
    bool bReceiveWindMotors = true;
    /** Converts motor acceleration (cm/s^2) into Ninja's signed painter velocity units. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Live Interaction|Wind", meta=(ClampMin="0"))
    float WindPainterVelocityScale = .005f;
    /** Additional multiplier after converting cm/s^2 to m/s^2 for SideViewWater. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Live Interaction|Wind", meta=(ClampMin="0"))
    float WindWaterForceScale = 1.f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Transient, Category="Live Interaction|Wind")
    int32 LastWindMotorCount = 0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Live Generic")
    TObjectPtr<UFluidNinjaPresetAsset> LoadedPresetAsset;
    UFUNCTION(BlueprintCallable, Category="Live Presets")
    void LoadPresetAsset(UFluidNinjaPresetAsset* Asset);
    /** Numeric preset fields with matching runtime properties; no assets are modified. */
    UFUNCTION(BlueprintPure, Category="Live Parameters") static TArray<FName> GetRuntimeScalarNames();
    UFUNCTION(BlueprintCallable, Category="Live Parameters") int32 AddScalarOverride(const TArray<FFluidNinjaScalarOverride>& Values, int32 Priority = 0);
    UFUNCTION(BlueprintCallable, Category="Live Parameters") bool UpdateScalarOverride(int32 Handle, const TArray<FFluidNinjaScalarOverride>& Values);
    UFUNCTION(BlueprintCallable, Category="Live Parameters") void RemoveScalarOverride(int32 Handle);
    void ResolveScalarOverrides();
    /** Switch an existing SmokeFire canvas in place, preserving input/output RT identities and transforms.
     * Both assets are required. Before startup, configures the first initialization instead. */
    UFUNCTION(BlueprintCallable, Category="Live Presets")
    bool ApplyRuntimePreset(UFluidNinjaPresetAsset* Preset, UMaterialInterface* OutputMaterial, bool bClearSimulation = true);
    UFUNCTION(BlueprintCallable, Category="Live Simulation") void InitializeSimulation();
    UFUNCTION(BlueprintCallable, Category="Live Simulation") void ResetSimulation();
    UFUNCTION(BlueprintCallable, Category="Live Simulation") void StepSimulation(float DeltaTime);
    UFUNCTION(BlueprintCallable, Category="Live Simulation") void CoreFluidsimOPs();
    UFUNCTION(BlueprintCallable, Category="Live Simulation") void CreateDynamicMaterialInstances();
    UFUNCTION(BlueprintCallable, Category="Live Simulation") void SetAdditionalFluidsimParams();
    UFUNCTION(BlueprintCallable, Category="Live Simulation") void DynamicSimspeedAndWorldOffsetAdjustment();
    UFUNCTION(BlueprintCallable, Category="Live Input") void InjectAtUV(FVector2D UV, FVector2D Velocity, float Radius=0.05f, float Density=1.0f);
    UFUNCTION(BlueprintCallable, Category="Live Input") void InjectWorldPoint(FVector Point, FVector Velocity, float Radius=50.0f, float Density=1.0f);
    UFUNCTION(BlueprintCallable, Category="Live Input") void InjectLineUV(FVector2D Start, FVector2D End, FVector2D Velocity, float Radius=0.03f, float Density=1.0f);
    UFUNCTION(BlueprintPure, Category="Live Buffers") UTextureRenderTarget2D* GetDensityRenderTarget() const;
    UFUNCTION(BlueprintPure, Category="Live Buffers") UTextureRenderTarget2D* GetVelocityRenderTarget() const;
    UFUNCTION(BlueprintPure, Category="Live Buffers") UTextureRenderTarget2D* GetOutputRenderTarget() const;
    /** Last wind-composed input for debugging; smoke consumes it once, without painter feedback. */
    UFUNCTION(BlueprintPure, Category="Live Buffers") UTextureRenderTarget2D* GetWindInputRenderTarget() const;
    UTextureRenderTarget2D* FindRenderTarget(const TCHAR* Name) const;
    UFUNCTION(BlueprintCallable, Category="Live Presets|Legacy") void LoadPreset(UDataTable* Table);
    void InjectTrackedLineUV(FVector2D Start, FVector2D End, float Radius, float Density, int32 TrackId);
    void InjectTrackedWorldPoint(FVector Point, FVector WorldVelocity, double RadiusUV, float Density, int32 TrackId, bool StaticPrimitive, bool TraceOnlySurface = false);
    void UpdateCameraFacing();
    void BeginActorInputCollection() { ActorInputCollection = true; }
#if WITH_EDITOR
    void PrepareEditorPreview();
    void AdvanceEditorPreview(float DeltaTime, double Time, bool bBrush);
    void ReleaseEditorPreview();
#endif
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
private:
    struct FScalarLayer { int32 Priority; TArray<FFluidNinjaScalarOverride> Values; };
    TMap<int32, FScalarLayer> ScalarLayers;
    TMap<FName, double> ScalarFallbacks;
    int32 NextScalarHandle = 0;
    TWeakObjectPtr<UStaticMeshComponent> CameraFacingRotationMesh;
    bool CameraFacingPreviousAbsoluteRotation = false;
    void SyncCameraFacingRotationInheritance();
    void RestoreCameraFacingRotationInheritance();
    UPROPERTY(Transient) TObjectPtr<UFluidNinjaWaterSimulation> WaterSimulation;
    UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> WindPainterScratch;
    TOptional<FMatrix> PreviousViewportProjection;
    void UpdateViewportHistory();
    void ApplyWindMotors(float DeltaTime);
    void ApplyPresetValues(const TMap<FString,FString>& Values, const FString& Directory, UFluidNinjaPresetAsset* Asset);
    TSharedPtr<class FNinjaStencilViewExtension, ESPMode::ThreadSafe> StencilView;
    void InjectPlayerStencil();
public:
    // Native owners with a trace mesh bound before BeginPlay can start on the first tick.
    bool bTraceMeshReadyAtSpawn = false;
    void QueueTrailDensity(FVector2D From, FVector2D To, float Radius, float Density);
private:
    struct FTrailStroke { FVector4f Segment; float Radius, Density; };
    TArray<FTrailStroke> TrailStrokes;
    void ResolveTraceChannels();
    bool StartupPending = false;
    bool ActorInputCollection = false;
    UFUNCTION() void CompleteStartup(int32 Linkage);
    UFUNCTION() void CompletePainterStartup(int32 Linkage);
    UFUNCTION() void CompletePainterInputBinding(int32 Linkage);
    void ForwardPainterScalars();
    UFUNCTION() void CustomSimulationTick(int32 Linkage);
    UFUNCTION() void ApplyDelayedSimulationSpeed(int32 Linkage);
    void RunScheduledSimulation(float DeltaTime);
    void GatherOwnerInputs(float DeltaTime);
    TMap<FString, int32> OwnerTrackIds;
    TMap<FString, FVector> OwnerTrackPositions;
    int32 NextOwnerTrackId = 1000000;
    bool CustomTickStarted = false;
    double LODElapsed = 0;
    bool LODInitialized = false;
    void UpdateLOD(float DeltaTime);
    TArray<FFluidNinjaCppInjection> PendingInjections;
    TArray<int32> LastPainterTrackIds;
    void Draw(UMaterialInterface* Material, const TCHAR* RenderTarget);
    void CreateOutputMaterials(bool bReinitializeNiagara = true);
    void UpdateRaymarchLighting();
    void PaintInputs(float DeltaTime);
    void InitializePainterV2();
    void UpdatePainterV2();
};
