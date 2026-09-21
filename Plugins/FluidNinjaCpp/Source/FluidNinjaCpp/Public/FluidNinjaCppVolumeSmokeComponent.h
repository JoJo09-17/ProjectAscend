#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FluidNinjaCppVolumeSmokeComponent.generated.h"

class UStaticMeshComponent;
class UStaticMesh;
class UBoxComponent;
class UTextureRenderTarget2D;
class UMaterialInterface;
class UMaterialInstanceDynamic;

// Native counterpart of Volumetrics/VolumeSmokeComponent. No Blueprint execution.
UCLASS(ClassGroup=(FluidNinja), BlueprintType, Blueprintable, meta=(BlueprintSpawnableComponent))
class FLUIDNINJACPP_API UFluidNinjaCppVolumeSmokeComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UFluidNinjaCppVolumeSmokeComponent();
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Default", meta=(MultiLine="true", DisplayName="Depth Slicer Component", NinjaOriginalName="DepthSlicerComponent")) UStaticMeshComponent* DepthSlicerComponent = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Default", meta=(MultiLine="true", DisplayName="Disable", NinjaOriginalName="Disable")) bool Disable = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Default", meta=(MultiLine="true", tooltip="IF TRUE, VolumeSmoke container is DIRECTLY assigned with Material and RenderTarget by Ninja ----- PREREQUISITES: (1) SET VolumeSmoke Container TAG (see \"ComponentTag\" input field below -- (2) SET Ninja to watch the same TAG (see NinjaLiveComponent /LiveGeneric /Apply2ndOutMatToActorsWithTag) -- (3) EQUIP Ninja with VolumeSmoke a material that could be assigned to this container (see: LiveComponent /LiveGeneric /SecondaryOutputMaterials) ------------ Legacy: before Live 1.7, Ninja fed Volumes with data INDIRECTLY: writing sim buffers to on-disk (pre-made) RenderTargets, forwarding positional and scale information via external Blueprints", DisplayName="Directly Set Material by Ninja", NinjaOriginalName="DirectlySetMaterialByNinja")) bool DirectlySetMaterialByNinja = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Default", meta=(MultiLine="true", tooltip="IF TRUE, Ninja could forward sim POSITIONAL and SCALING information to VolumeSmoke Containers (using \"SecondaryOutputMaterials\") --- This is OPTIONAL / Volume position and scale could be defined manually", DisplayName="Directly Set Position and Scale by Ninja", NinjaOriginalName="DirectlySetPositionAnd ScaleByNinja")) bool DirectlySetPositionAndScaleByNinja = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Default", meta=(MultiLine="true", tooltip="IF TRUE, VolumeSmoke Container is locked to a fix WorldPosition - while Sim-Scale and Sim-Position is directly controlled by a moving Ninja Sim Container. Practical use: fix-bound environmental effect that tracks an agent that moves through. ---- IMPORTANT: the VolumeSmoke Container should be UNPARENTED / DETACHED from the moving pawn!", DisplayName="Anchor Volume", NinjaOriginalName="AnchorVolume")) bool AnchorVolume = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Default", meta=(MultiLine="true", tooltip="Set a TAG HERE --- and the SAME tag at NinjaLiveComponent /LiveGeneric /Apply2ndOutMatToComponentsWithTag ------ so ninja could identify this VolumeSmoke container as TARGET and directly assign Materials and RenderTargets to tagged components ----- PREREQUISITE: the owner ACTOR of this VolumeSmoke Component should be tagged as well!", DisplayName="Component Tag to Get Directly Identified by Ninja", NinjaOriginalName="ComponentTagToGetDirectlyIdentifiedByNinja")) FName ComponentTagToGetDirectlyIdentifiedByNinja;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Default", meta=(MultiLine="true", DisplayName="Null Tag", NinjaOriginalName="NullTag")) FName NullTag;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Default", meta=(MultiLine="true", tooltip="In case the VolumeSmoke Container is NOT directly controlled by ninja: input RenderTargets could be set up manually -- (Do not forget to set VolumeSmokeMaterial too!)", DisplayName="Input Render Target", NinjaOriginalName="InputRenderTarget")) UTextureRenderTarget2D* InputRenderTarget = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Default", meta=(MultiLine="true", tooltip="In case the VolumeSmoke Container is NOT directly controlled by ninja: Materials could be set up manually -- (Do not forget to set InputRenderTarget too!)", DisplayName="Volume Smoke Material", NinjaOriginalName="VolumeSmokeMaterial")) UMaterialInterface* VolumeSmokeMaterial = nullptr;
    UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category="Default", meta=(MultiLine="true", tooltip="Use the POSITION of ANY Actor (not necessarily a PointLight!) to calculate self-shadows for VolumeSmoke", DisplayName="Track This Actor as Point Light", NinjaOriginalName="TrackThisActorAsPointLight")) AActor* TrackThisActorAsPointLight = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Default", meta=(MultiLine="true", tooltip="In case the VolumeSmoke Container is parented to a rotating actor: ignore parent / keep original rotation", DisplayName="Lock Rotation", NinjaOriginalName="LockRotation")) bool LockRotation = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Default", meta=(MultiLine="true", tooltip="VolumeSmoke Container always looking towards the camera", DisplayName="Camera Facing", NinjaOriginalName="CameraFacing")) bool CameraFacing = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Default", meta=(MultiLine="true", tooltip="VolumeSmoke Container always looking towards the camera WHILE vertical axis is LOCKED (\"billboard\")", DisplayName="Camera Facing Lock Y", NinjaOriginalName="CameraFacingLockY")) bool CameraFacingLockY = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Default", meta=(MultiLine="true", DisplayName="Use Legacy Camera Facing", NinjaOriginalName="UseLegacyCameraFacing")) bool UseLegacyCameraFacing = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Default", meta=(MultiLine="true", DisplayName="Position Offset", NinjaOriginalName="PositionOffset")) FVector PositionOffset = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Default", meta=(MultiLine="true", DisplayName="Point Light Position Offset", NinjaOriginalName="PointLightPositionOffset")) FVector PointLightPositionOffset = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Default", meta=(MultiLine="true", tooltip="Extends the smoke VOLUME beyond the simulated area. Practical use: we could create a large scale noisy volume, driven by a small scale simulation area. In case the sim DIRECTLY controls the volume material, position and scale: the simulated-area around the pawn is following the camera/spectator - while out-of-range areas could be filled with non-simulated, noisy density", DisplayName="Volume Size Multiplier", NinjaOriginalName="VolumeSizeMultiplier")) double VolumeSizeMultiplier = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Default", meta=(MultiLine="true", tooltip="Adjusts VolumeBox Side Ratio --- 0-1 stretches horizontally, 1-n stretches vertically", UIMin="0", UIMax="10", ClampMin="0", ClampMax="10", DisplayName="Volume Side Ratio", NinjaOriginalName="VolumeSideRatio")) double VolumeSideRatio = 1;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Default", meta=(MultiLine="true", DisplayName="Dynamic Material Instance", NinjaOriginalName="DynamicMaterialInstance")) UMaterialInstanceDynamic* DynamicMaterialInstance = nullptr;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Default", meta=(MultiLine="true", DisplayName="Initial Rotation", NinjaOriginalName="InitialRotation")) FRotator InitialRotation = FRotator::ZeroRotator;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Default", meta=(MultiLine="true", DisplayName="Previous Material", NinjaOriginalName="PreviousMaterial")) UMaterialInterface* PreviousMaterial = nullptr;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Default", meta=(MultiLine="true", DisplayName="Depth Slicer", NinjaOriginalName="DepthSlicer")) UStaticMesh* DepthSlicer = nullptr;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Default", meta=(MultiLine="true", DisplayName="Volume Visualize Box", NinjaOriginalName="Volume Visualize Box")) UBoxComponent* VolumeVisualizeBox = nullptr;
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Default", meta=(MultiLine="true", DisplayName="Owner Is Volume Smoke Actor", NinjaOriginalName="OwnerIsVolumeSmokeActor")) bool OwnerIsVolumeSmokeActor = false;
    UFUNCTION(BlueprintCallable, Category="Live Volume") void RefreshLighting();
    UFUNCTION(BlueprintCallable, Category="Live Volume") void InitializeLocallySetMaterial();
    UFUNCTION(BlueprintCallable, Category="Live Volume") void InitializeRemotelySetMaterial();
protected:
    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
private:
    void ApplyMaterialParameters();
};
