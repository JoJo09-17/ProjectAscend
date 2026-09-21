#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "FluidNinjaOriginalComponentParameters.h"
#include "FluidNinjaCppComponent.generated.h"

class UTextureRenderTarget2D;
class UStaticMeshComponent;
class UFluidNinjaPresetAsset;
class UFluidNinjaWaterPreset;
class UFluidNinjaWaterSimulation;

UENUM(BlueprintType)
enum class EFluidNinjaSimulationMode : uint8 { SmokeFire, SideViewWater };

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

UCLASS(ClassGroup=(FluidNinja), BlueprintType, Blueprintable, meta=(BlueprintSpawnableComponent))
class FLUIDNINJACPP_API UFluidNinjaCppComponent : public UFluidNinjaOriginalComponentParameters
{
    GENERATED_BODY()
public:
    UFluidNinjaCppComponent();
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Live Simulation")
    EFluidNinjaSimulationMode SimulationMode = EFluidNinjaSimulationMode::SmokeFire;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Water 2D")
    TObjectPtr<UFluidNinjaWaterPreset> WaterPreset;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Water 2D", meta=(ToolTip="Legacy brush/character inputs add water when enabled; otherwise they only apply velocity."))
    bool WaterInteractionAddsLiquid = false;
    UFUNCTION(BlueprintCallable, Category="Water 2D") void InjectWaterUV(FVector2D UV, float RadiusUV = 0.04f, float FillDelta = 0.2f, FVector2D VelocityMetersPerSecond = FVector2D(0,0));
    UFUNCTION(BlueprintPure, Category="Water 2D") double GetWaterVolume() const;
    UPROPERTY(EditAnywhere, Category="Live Generic", meta=(UseComponentPicker, AllowedClasses="/Script/Engine.StaticMeshComponent", ToolTip="Select a StaticMeshComponent on this actor. If unset, use the existing TraceMeshComponent binding or a component named/tagged TraceMesh."))
    FComponentReference TraceMeshReference;
    UStaticMeshComponent* ResolveTraceMesh() const;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Live Generic", meta=(ToolTip="For components mounted on ordinary actors, display the fluid surface even when a copied preset hides its trace mesh. Disable when driving external volumes."))
    bool ShowTraceMeshOnStandaloneOwner = true;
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
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Live Generic")
    TObjectPtr<UFluidNinjaPresetAsset> LoadedPresetAsset;
    UFUNCTION(BlueprintCallable, Category="Live Presets")
    void LoadPresetAsset(UFluidNinjaPresetAsset* Asset);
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
    TWeakObjectPtr<UStaticMeshComponent> CameraFacingRotationMesh;
    bool CameraFacingPreviousAbsoluteRotation = false;
    void SyncCameraFacingRotationInheritance();
    void RestoreCameraFacingRotationInheritance();
    UPROPERTY(Transient) TObjectPtr<UFluidNinjaWaterSimulation> WaterSimulation;
    void ApplyPresetValues(const TMap<FString,FString>& Values, const FString& Directory, UFluidNinjaPresetAsset* Asset);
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
    void CreateOutputMaterials();
    void UpdateRaymarchLighting();
    void PaintInputs(float DeltaTime);
    void InitializePainterV2();
    void UpdatePainterV2();
};
