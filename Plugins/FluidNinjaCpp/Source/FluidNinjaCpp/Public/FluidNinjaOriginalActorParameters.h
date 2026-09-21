#pragma once

// Parameter contract extracted from NinjaLive.uasset; behavior lives in derived native classes.
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/EngineTypes.h"
#include "FluidNinjaOriginalEnums.h"
#include "FluidNinjaOriginalActorParameters.generated.h"

class AActor;
class UMaterialInstance;
class UPrimitiveComponent;
class UTextureRenderTarget2D;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FFluidNinjaOriginalOwnerRePlayEvent);

UCLASS(Abstract, BlueprintType)
class FLUIDNINJACPP_API AFluidNinjaOriginalActorParameters : public AActor
{
    GENERATED_BODY()
public:
    AFluidNinjaOriginalActorParameters();

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive System", meta = (DisplayName = "RT Density Preview", NinjaOriginalName = "RT_DensityPreview"))
    UTextureRenderTarget2D* RT_DensityPreview;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive System", meta = (DisplayName = "Inactive Gray Material", NinjaOriginalName = "InactiveGrayMaterial"))
    UMaterialInstance* InactiveGrayMaterial;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Activation", meta = (tooltip = "Disabled sim containers do not initialize", DisplayName = "Disable Blueprint", NinjaOriginalName = "DisableBlueprint"))
    bool DisableBlueprint;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive System", meta = (DisplayName = "Time Counter for Brush", NinjaOriginalName = "TimeCounterForBrush"))
    double TimeCounterForBrush;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive System", meta = (DisplayName = "Delta Seconds", NinjaOriginalName = "DeltaSeconds"))
    double DeltaSeconds;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive Interaction", meta = (DisplayName = "Mouse Pressed", NinjaOriginalName = "MousePressed"))
    bool MousePressed;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "(1) Fluid sim Output Material is mapped on TraceMesh--- (2) Line trace is performed against TraceMesh to project 3D collision data to the 2D sim", DisplayName = "Show Trace Mesh in Editor", NinjaOriginalName = "ShowTraceMeshInEditor"))
    bool ShowTraceMeshInEditor;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (ExposeOnSpawn = "true", tooltip = "Default TraceMesh is a planar mesh. For this reason, when you set size, the Z component of the input field does not have any effect on the visuals and workings. --- You can replace TraceMesh with a non-planar object, and the Z-scaling factor could be used.", DisplayName = "Trace Mesh Size", NinjaOriginalName = "TraceMeshSize"))
    FVector TraceMeshSize;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "If disabled, mouse and touch gestures are ignored", DisplayName = "User Input Based Interaction", NinjaOriginalName = "UserInputBasedInteraction"))
    EFluidNinjaUserInput_Enum UserInputBasedInteraction;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "If disabled, collision/overlapping is ignored", DisplayName = "Overlap Based Interaction", NinjaOriginalName = "OverlapBasedInteraction"))
    bool OverlapBasedInteraction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive System", meta = (DisplayName = "Ninja LIVECollision Exclude", NinjaOriginalName = "NinjaLIVECollisionExclude"))
    TArray<AActor*> NinjaLIVECollisionExclude;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive System", meta = (tooltip = "", DisplayName = "Time", NinjaOriginalName = "Time"))
    double Time;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Activation", meta = (tooltip = "Container \"disabled\" state is controlled by the proximity of a user defined, arbitrary object (called \"Activator\"). --- If NO Activator is defined: using actually possessed pawn --- If container is disabled while running (eg. the Activator left the activation area), state is not preserved, container shuts down, memory returned to the manager. Re-initialized by Activator proximity (by calling \"RePlay\")", DisplayName = "Sim Activated by Pawn Proximity", NinjaOriginalName = "SimActivatedByPawnProximity"))
    bool SimActivatedByPawnProximity;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Activation", meta = (tooltip = "Show Activation Bounds", DisplayName = "Show Activation Volume in Editor", NinjaOriginalName = "ShowActivationVolumeInEditor"))
    bool ShowActivationVolumeInEditor;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Activation", meta = (ExposeOnSpawn = "true", tooltip = "Set Activation Bounds", DisplayName = "Activation Volume Size", NinjaOriginalName = "ActivationVolumeSize"))
    FVector ActivationVolumeSize;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Activation", meta = (tooltip = "Activation response time: the frequency of Activator proximity tracking. Default value is 0.1 second", DisplayName = "Activator Proximity Check Frequency", NinjaOriginalName = "ActivatorProximityCheckFrequency"))
    double ActivatorProximityCheckFrequency;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Activation", meta = (tooltip = "Activator Collision Object Type (eg. Pawn, Vehicle, Dynamic)", DisplayName = "Activator Type", NinjaOriginalName = "ActivatorType"))
    TEnumAsByte<ECollisionChannel> ActivatorType;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Activation", meta = (tooltip = "User defined agent, activates given container by proximity", DisplayName = "Activator", NinjaOriginalName = "Activator"))
    AActor* Activator;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive System", meta = (DisplayName = "Pawn Inside Activation Bounds", NinjaOriginalName = "PawnInsideActivationBounds"))
    bool PawnInsideActivationBounds;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive System", meta = (DisplayName = "Init Done", NinjaOriginalName = "InitDone"))
    bool InitDone;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive System", meta = (DisplayName = "Begin Play Supressed", NinjaOriginalName = "BeginPlaySupressed"))
    bool BeginPlaySupressed;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (MultiLine = "true", tooltip = "If TRUE, simulation uses TraceMesh to detect overlap (instead of InteractionVolume) --- use it for precise surface hit detection --- also set TraceMesh \"Collision Complexity\" to: \"Use Complex Collision As Simple\"", DisplayName = "Use Trace Mesh as Interaction Volume", NinjaOriginalName = "UseTraceMeshAsInteractionVolume"))
    bool UseTraceMeshAsInteractionVolume;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "Show/hide volume", DisplayName = "Show Interaction Volume in Editor", NinjaOriginalName = "ShowInteractionVolumeInEditor"))
    bool ShowInteractionVolumeInEditor;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (ExposeOnSpawn = "true", tooltip = "InteractionVolume detects collision/overlapping. By default, its X,Y size should be the same as the TraceMesh. It is a true 3D volume, Z extension also influences behaviour. Z-scale enables the sim container to detect objects in front of and behind the TraceMesh 2D plane.", DisplayName = "Interaction Volume Size", NinjaOriginalName = "InteractionVolumeSize"))
    FVector InteractionVolumeSize;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive Interaction", meta = (DisplayName = "Multiple Touch Lookup", NinjaOriginalName = "MultipleTouchLookup"))
    TArray<bool> MultipleTouchLookup;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive System", meta = (DisplayName = "Tick Rate Custom", NinjaOriginalName = "TickRateCustom"))
    double TickRateCustom;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive Components", meta = (MultiLine = "true", DisplayName = "Interaction Volume Template", NinjaOriginalName = "InteractionVolumeTemplate"))
    UPrimitiveComponent* InteractionVolumeTemplate;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "Tracking the pivot point of overlapping, TAGGED Actor PrimitiveComponents - BYPASSING \"Object Type\" based overlap filters ----- define TAG here", DisplayName = "Track Actor Primitive Components with Tag", NinjaOriginalName = "TrackActorPrimitiveComponentsWithTag"))
    FName TrackActorPrimitiveComponentsWithTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "Tracking the user defined bones of overlapping, TAGGED Actor SkeletalMeshComponents - BYPASSING \"Object Type\" based overlap filters ----- define TAG here ------ to construct a bone-name definition list, see the \"OverlapFilterInclusiveBoneNameExact\" array, below", DisplayName = "Track Actor Skeletal Mesh Components with Tag", NinjaOriginalName = "TrackActorSkeletalMeshComponentsWithTag"))
    FName TrackActorSkeletalMeshComponentsWithTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "Inclusive filter for Collision Object Type: only listed classes could cause overlap events", DisplayName = "Overlap Filter Inclusive Obj Type", NinjaOriginalName = "OverlapFilterInclusiveObjType"))
    TArray<TEnumAsByte<EObjectTypeQuery> > OverlapFilterInclusiveObjType;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "Name specific bones to inclusively track them by the overlap detection mechanism ----- WARNING: when NO bone names are defined, ALL bones are being tracked, resulting poor performance", DisplayName = "Overlap Filter Inclusive Bone Name Exact", NinjaOriginalName = "OverlapFilterInclusiveBoneNameExact"))
    TArray<FName> OverlapFilterInclusiveBoneNameExact;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "Type strings like \"feet\" or \"hand\" to include all bones containing the given string in their name", DisplayName = "Overlap Filter Inclusive Bone Name Partial", NinjaOriginalName = "OverlapFilterInclusiveBoneNamePartial"))
    TArray<FString> OverlapFilterInclusiveBoneNamePartial;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "Name specific actors to exclude them from overlap detection", DisplayName = "Exclude Specific Actors from Overlap", NinjaOriginalName = "ExcludeSpecificActorsFromOverlap"))
    TArray<AActor*> ExcludeSpecificActorsFromOverlap;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "Ignores colliders that are larger than the sim area", DisplayName = "Auto Exclude Large Overlapping Objects", NinjaOriginalName = "AutoExcludeLargeOverlappingObjects"))
    bool AutoExcludeLargeOverlappingObjects;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive Interaction", meta = (DisplayName = "Overlap Filter Inclusive Collision Type", NinjaOriginalName = "OverlapFilterInclusiveCollisionType"))
    TMap<TEnumAsByte<ECollisionChannel> ,TEnumAsByte<EObjectTypeQuery> > OverlapFilterInclusiveCollisionType;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Activation", meta = (tooltip = "Visual properties of Disabled / Deactivated state", DisplayName = "Trace Mesh Inactive Behaviour", NinjaOriginalName = "TraceMeshInactiveBehaviour"))
    EFluidNinjaInactiveBehaviour_Enum TraceMeshInactiveBehaviour;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Debug", meta = (DisplayName = "Activation Events Debug Print", NinjaOriginalName = "ActivationEventsDebugPrint"))
    bool ActivationEventsDebugPrint;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Debug", meta = (DisplayName = "Sim Container Capacity Warning", NinjaOriginalName = "SimContainerCapacityWarning"))
    bool SimContainerCapacityWarning;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Debug", meta = (DisplayName = "Save Debug Text to Log", NinjaOriginalName = "SaveDebugTextToLog"))
    bool SaveDebugTextToLog;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Debug", meta = (DisplayName = "Debug Text Life Time Length", NinjaOriginalName = "DebugTextLifeTimeLength"))
    double DebugTextLifeTimeLength;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive Components", meta = (DisplayName = "Overlapping Skeletal Mesh", NinjaOriginalName = "OverlappingSkeletalMesh"))
    UPrimitiveComponent* OverlappingSkeletalMesh;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive Interface Helpers", meta = (DisplayName = "Brush Strength Temp 2", NinjaOriginalName = "BrushStrengthTemp2"))
    double BrushStrengthTemp2;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive Interface Helpers", meta = (DisplayName = "Input Feedback Temp 1", NinjaOriginalName = "InputFeedbackTemp1"))
    double InputFeedbackTemp1;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive Interface Helpers", meta = (DisplayName = "Disable and Not Tick Block", NinjaOriginalName = "DisableAndNotTickBlock"))
    bool DisableAndNotTickBlock;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive Interaction", meta = (DisplayName = "Overlapping Components", NinjaOriginalName = "OverlappingComponents"))
    TArray<UPrimitiveComponent*> OverlappingComponents;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive Interaction", meta = (DisplayName = "Overlapping Actors", NinjaOriginalName = "OverlappingActors"))
    TArray<AActor*> OverlappingActors;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive Interaction", meta = (DisplayName = "Skeletal Mesh- Temp Array- Pairs", NinjaOriginalName = "SkeletalMesh-TempArray-Pairs"))
    TMap<int32,UPrimitiveComponent*> SkeletalMesh_TempArray_Pairs;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive Interaction", meta = (DisplayName = "Overlapping Actors Initial", NinjaOriginalName = "OverlappingActorsInitial"))
    TArray<AActor*> OverlappingActorsInitial;

    UPROPERTY(BlueprintReadWrite, BlueprintCallable, EditDefaultsOnly, BlueprintAssignable, Category = "Default", meta = (DisplayName = "Owner Re Play Event", NinjaOriginalName = "OwnerRePlayEvent"))
    FFluidNinjaOriginalOwnerRePlayEvent OwnerRePlayEvent;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Live Component Overrides", meta = (DisplayName = "Override Component Variables", NinjaOriginalName = "OverrideComponentVariables"))
    bool OverrideComponentVariables;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Live Component Overrides", meta = (DisplayName = "Auto Connect to Memory Pool- IF-Found", NinjaOriginalName = "AutoConnectToMemoryPool-IF-Found"))
    bool AutoConnectToMemoryPool_IF_Found;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Live Component Overrides", meta = (DisplayName = "Output Filter Material Index", NinjaOriginalName = "OutputFilterMaterialIndex"))
    int32 OutputFilterMaterialIndex;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Live Component Overrides", meta = (DisplayName = "Show LODdebug Messages on Screen", NinjaOriginalName = "ShowLODdebugMessagesOnScreen"))
    bool ShowLODdebugMessagesOnScreen;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Live Component Overrides", meta = (DisplayName = "Global Brush Scale", NinjaOriginalName = "GlobalBrushScale"))
    double GlobalBrushScale;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Live Component Overrides", meta = (DisplayName = "LOD1-Reduce Iterations", NinjaOriginalName = "LOD1-ReduceIterations"))
    bool LOD1_ReduceIterations;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Live Component Overrides", meta = (DisplayName = "LOD2-Reduce Sampling FPS", NinjaOriginalName = "LOD2-ReduceSamplingFPS"))
    bool LOD2_ReduceSamplingFPS;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Live Component Overrides", meta = (DisplayName = "LOD3-Reduce Collision Amount", NinjaOriginalName = "LOD3-ReduceCollisionAmount"))
    bool LOD3_ReduceCollisionAmount;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Live Component Overrides", meta = (DisplayName = "Min Sampling FPS", NinjaOriginalName = "MinSamplingFPS"))
    int32 MinSamplingFPS;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Live Component Overrides", meta = (DisplayName = "LOD-Far Bound", NinjaOriginalName = "LOD-FarBound"))
    double LOD_FarBound;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Live Component Overrides", meta = (DisplayName = "LOD-Near Bound", NinjaOriginalName = "LOD-NearBound"))
    double LOD_NearBound;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Live Component Overrides", meta = (DisplayName = "Downscale Collision Painter Resolution", NinjaOriginalName = "DownscaleCollisionPainterResolution"))
    int32 DownscaleCollisionPainterResolution;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Live Component Overrides", meta = (DisplayName = "Downscale Pressure Resolution", NinjaOriginalName = "DownscalePressureResolution"))
    int32 DownscalePressureResolution;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Live Component Overrides", meta = (DisplayName = "Single Target Mode", NinjaOriginalName = "SingleTargetMode"))
    bool SingleTargetMode;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive Interaction", meta = (MultiLine = "true", DisplayName = "Initial Actors Processed", NinjaOriginalName = "InitialActorsProcessed"))
    bool InitialActorsProcessed;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive System", meta = (DisplayName = "SKMesh Tagged", NinjaOriginalName = "SKMeshTagged"))
    bool SKMeshTagged;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "In some cases, UE changes the collision state of already tracked objects to \"No Collision\" on the fly --- for example, when a Player-controlled pawn switches to RAGDOLL. If THIS \"ForceTrack\" flag is TRUE, ninja keeps tracking these objects, despite their \"No Collision\" State ---------- Note: To make ragdoll-pawns trigger ninja overlap detection WHEN ENTERING the Interaction Volume: add a second CollisionCylinder to the doll, with \"Collision Preset = Pawn\" setting!", DisplayName = "Force Track Objects with Nocollision Flag", NinjaOriginalName = "ForceTrackObjectsWithNocollisionFlag"))
    bool ForceTrackObjectsWithNocollisionFlag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "Ninja ingnores bone-names that occure more than once in the SkeletalMeshes of a given Actor - tracking only ONE bone on a given name. Using this switch, we could force ninja to track ALL bones with similar names.", DisplayName = "Force Track Bones with Similar Name", NinjaOriginalName = "ForceTrackBonesWithSimilarName"))
    bool ForceTrackBonesWithSimilarName;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "Added to Live 1.8.5.5", DisplayName = "Overlap Filter Inclusive Bone Name Exact Temp", NinjaOriginalName = "OverlapFilterInclusiveBoneNameExactTemp"))
    TArray<FName> OverlapFilterInclusiveBoneNameExactTemp;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "Added to Live 1.8.5.5", DisplayName = "Overlap Filter Inclusive Bone Name Exact Temp 2", NinjaOriginalName = "OverlapFilterInclusiveBoneNameExactTemp2"))
    TArray<FName> OverlapFilterInclusiveBoneNameExactTemp2;

};
