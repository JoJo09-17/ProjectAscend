#pragma once

// Parameter contract extracted from NinjaLiveComponent.uasset; behavior lives in derived native classes.
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "FluidNinjaOriginalEnums.h"
#include "FluidNinjaOriginalComponentParameters.generated.h"

class AActor;
class ASceneCapture2D;
class UBoxComponent;
class UDataTable;
class UFileMediaSource;
class UMaterialInstance;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UMaterialParameterCollection;
class UMediaPlayer;
class UMediaTexture;
class UNiagaraComponent;
class UNiagaraSystem;
class UPrimitiveComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class UTexture;
class UTexture2D;
class UTextureRenderTarget;
class UTextureRenderTarget2D;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FFluidNinjaOriginalComponentRePlayEvent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FFluidNinjaOriginalComponentBroadcastMemConsumption, UObject*, Consumer, double, MemConsumption, bool, TakenOrReturned);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FFluidNinjaOriginalComponentShutdownEvent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFluidNinjaOriginalWorldSpaceOffset, FVector, TraceMeshPos);

UCLASS(Abstract, BlueprintType)
class FLUIDNINJACPP_API UFluidNinjaOriginalComponentParameters : public UActorComponent
{
    GENERATED_BODY()
public:
    UFluidNinjaOriginalComponentParameters();

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveActivation", meta = (DisplayName = "Component Activated by Pawn Proximity", NinjaOriginalName = "ComponentActivatedByPawnProximity"))
    bool ComponentActivatedByPawnProximity;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Activation", meta = (tooltip = "If NinjaLiveComponent is embedded in NinjaLive actor, this switch is overridden by Actor level disable. --- In case you embed LiveComponent to your custom class, use this to disable the system.", DisplayName = "Disable Component", NinjaOriginalName = "DisableComponent"))
    bool DisableComponent;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Begin Play Supressed", NinjaOriginalName = "BeginPlaySupressed"))
    bool BeginPlaySupressed;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Init Done", NinjaOriginalName = "InitDone"))
    bool InitDone;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Material Instaces Done", NinjaOriginalName = "MaterialInstacesDone"))
    bool MaterialInstacesDone;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Memory Management", meta = (tooltip = "Search for Memory Manager and connect when found", DisplayName = "Auto Connect to Memory Pool- IF-Found", NinjaOriginalName = "AutoConnectToMemoryPool-IF-Found"))
    bool AutoConnectToMemoryPool_IF_Found;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Mem Pool Manager Detected", NinjaOriginalName = "MemPoolManagerDetected"))
    bool MemPoolManagerDetected;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Live Memory Management", meta = (DisplayName = "Pool Manager Overrides Local Settings", NinjaOriginalName = "PoolManagerOverridesLocalSettings"))
    bool PoolManagerOverridesLocalSettings;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Performance", meta = (tooltip = "Sim horizontal resolution --- Important: in case the container acquires RenderTargets from the MemoryManager, the local resolution settings are OVERRIDDEN by mem.manager resolution settings!", DisplayName = "Resolution X", NinjaOriginalName = "ResolutionX"))
    int32 ResolutionX;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Performance", meta = (tooltip = "Sim vertical resolution --- Important: in case the container acquires RenderTargets from the MemoryManager, the local resolution settings are OVERRIDDEN by mem.manager resolution settings!", DisplayName = "Resolution Y", NinjaOriginalName = "ResolutionY"))
    int32 ResolutionY;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Compatibility", meta = (MultiLine = "true", tooltip = "User defined Line-Trace Channel for a given container --- the container automatically tries to find the defined channel using the Project settings. In case AUTOFIND fails, the container uses \"Fallback\" TraceChannel and CollisionChannels.", DisplayName = "Preferred Trace Channel Name", NinjaOriginalName = "PreferredTraceChannelName"))
    FString PreferredTraceChannelName;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Compatibility", meta = (MultiLine = "true", tooltip = "Fallback values - In case Trace Channel AUTOFIND fails. Should be the same as \"PreferredTraceChannelName\"!", DisplayName = "Trace Channel", NinjaOriginalName = "TraceChannel"))
    TEnumAsByte<ETraceTypeQuery> TraceChannel;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Compatibility", meta = (MultiLine = "true", tooltip = "Fallback values - In case Trace Channel AUTOFIND fails. Should be the same as \"PreferredTraceChannelName\"!", DisplayName = "Collision Channel", NinjaOriginalName = "CollisionChannel"))
    TEnumAsByte<ECollisionChannel> CollisionChannel;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Live Compatibility", meta = (tooltip = "Safety flag: OWNER will access TraceChannel dataIF \"TraceChannelsSet\" is TRUE", DisplayName = "Trace Channels Set", NinjaOriginalName = "TraceChannelsSet"))
    bool TraceChannelsSet;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Compatibility", meta = (tooltip = "Fluid sim data precision bit depth: 8/10/16/32", DisplayName = "Sim Precision", NinjaOriginalName = "SimPrecision"))
    EFluidNinjaSimPrecision_Enum SimPrecision;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Performance", meta = (tooltip = "Writing RenderTargets is a performance bottleneck in UE --- Pressure Solver1 is performing calculations using many RenderTarget writes --- Pressure Solver2 is optimized to keep the number of RT-writes low ------ Until the sim.resolution is below 2K pixel, Solver 2 is superior. Above 2K, Solver 1 starts to perform better.", DisplayName = "Use Pressure Solver 1 (Default Is 2)", NinjaOriginalName = "UsePressureSolver1_(DefaultIs2)"))
    bool UsePressureSolver1__DefaultIs2_;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Performance", meta = (tooltip = "Range: 1-32 --- Default is 5 --- Pressure Solver 1 visual quality could be improved by performing more iterations (more RenderTarget writes)", UIMin = "1", UIMax = "32", ClampMin = "1", ClampMax = "32", DisplayName = "Pressure Solver 1 Max Iterations", NinjaOriginalName = "PressureSolver1_MaxIterations"))
    int32 PressureSolver1_MaxIterations;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Performance", meta = (tooltip = "Range: 1-4 --- Default is 1 --- Pressure Solver 2 is optimized to keep RT-writes low. More iterations result slightly more details - but (1) SUBOPTIMAL and (2) sensitive to Divergence Overdriving --- use only for CINEMATIC rendering --- See LEVEL 2B for visual tests", UIMin = "1", UIMax = "4", ClampMin = "1", ClampMax = "4", DisplayName = "Pressure Solver 2 Max Iterations", NinjaOriginalName = "PressureSolver2_MaxIterations"))
    int32 PressureSolver2_MaxIterations;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Performance", meta = (tooltip = "Pressure Solver 2 checks large neighborhood areas around a given texel to calculate average values. By reducing \"Kernel size\", the number of examined neighbours could be crunched --- increasing performance, but and altering visual quality", UIMin = "0", UIMax = "1", ClampMin = "0", ClampMax = "1", DisplayName = "Pressure Solver 2 Kernel Reduction", NinjaOriginalName = "PressureSolver2_KernelReduction"))
    double PressureSolver2_KernelReduction;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Performance", meta = (tooltip = "The maximum number of fluidsim cycles per second. ---LOD scales fluidsim between min/max sample ranges.--- The value also constrains \"CollisionPainter\" temporal sampling: lower sampling causes fast moving objects painting \"discrete points\" instead of continuous lines - this could be avoided by switching on \"Single Target Mode\" (STM) at NinjaLiveComponent Details /Live Interaction.STM is drawing lines between sparse sample-points", DisplayName = "Max Sampling FPS", NinjaOriginalName = "MaxSamplingFPS"))
    int32 MaxSamplingFPS;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Performance", meta = (tooltip = "The minimum number of fluidsim cycles per second. ---LOD scales fluidsim between min/max sample ranges.", DisplayName = "Min Sampling FPS", NinjaOriginalName = "MinSamplingFPS"))
    int32 MinSamplingFPS;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Performance", meta = (tooltip = "Calculating pressure on lower resolution is optimal, but the method is sensitive to simulation SPEED adjustment: in case we increase sim speed above 1 (while HalfRes is ON) visual glitches emerge --- Note: in case a given container is receiving sim buffers (RenderTargets) from the Memory Pool, the Memory Manager RESOLUTION settings overwrite local values (including the HalfRes flag)", DisplayName = "Half Res Pressure and Divergence Buffers", NinjaOriginalName = "HalfResPressureAndDivergenceBuffers"))
    bool HalfResPressureAndDivergenceBuffers;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Debug", meta = (tooltip = "Enable on-screen debug messages for render buffer exporting", DisplayName = "Show Debug Messages- Trace Channels", NinjaOriginalName = "ShowDebugMessages-TraceChannels"))
    bool ShowDebugMessages_TraceChannels;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Debug", meta = (tooltip = "Enable on-screen debug messages for mem.management", DisplayName = "Show Debug Messages- Memory Management", NinjaOriginalName = "ShowDebugMessages-MemoryManagement"))
    bool ShowDebugMessages_MemoryManagement;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Debug", meta = (tooltip = "Enable on-screen debug messages for collision and line tracing", DisplayName = "Show Debug Messages- Collision and Tracing", NinjaOriginalName = "ShowDebugMessages-CollisionAndTracing"))
    bool ShowDebugMessages_CollisionAndTracing;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Debug", meta = (tooltip = "Enable initial on-screen debug messages for LOD", DisplayName = "Show Debug Messages- LODInitial", NinjaOriginalName = "ShowDebugMessages-LODInitial"))
    bool ShowDebugMessages_LODInitial;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Debug", meta = (tooltip = "Enable continuous on-screen debug messages for LOD", DisplayName = "Show Debug Messages- LODRuntime", NinjaOriginalName = "ShowDebugMessages-LODRuntime"))
    bool ShowDebugMessages_LODRuntime;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Debug", meta = (tooltip = "Enable on-screen debug messages for NinjaLive Interface events", DisplayName = "Show Debug Messages- Interface Control", NinjaOriginalName = "ShowDebugMessages-InterfaceControl"))
    bool ShowDebugMessages_InterfaceControl;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Debug", meta = (tooltip = "Enable on-screen debug messages for render buffer exporting", DisplayName = "Show Debug Messages- Render Target Export", NinjaOriginalName = "ShowDebugMessages-RenderTargetExport"))
    bool ShowDebugMessages_RenderTargetExport;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Debug", meta = (tooltip = "Enable on-screen debug message, showing the number of tracked Primitives and/or Bones", DisplayName = "Show Debug Messages- Number Of Tracked Objects", NinjaOriginalName = "ShowDebugMessages-NumberOfTrackedObjects"))
    bool ShowDebugMessages_NumberOfTrackedObjects;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Debug", meta = (tooltip = "Show warning when the number of tracked bones exceeds optimal value", DisplayName = "Show Warning- Number Of Bones to Track", NinjaOriginalName = "ShowWarning-NumberOfBonesToTrack"))
    bool ShowWarning_NumberOfBonesToTrack;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Debug", meta = (tooltip = "Custom Line Trace Source could be enabled under LiveInteraction --- a USER defined point - instead of Camera position", DisplayName = "Visualize Custom Trace Source", NinjaOriginalName = "VisualizeCustomTraceSource"))
    bool VisualizeCustomTraceSource;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Debug", meta = (tooltip = "Saves all debug messages to UE default log text file", DisplayName = "Save Debug Messages to Default Log", NinjaOriginalName = "SaveDebugMessagesToDefaultLog"))
    bool SaveDebugMessagesToDefaultLog;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Debug", meta = (tooltip = "Define lifetime of on screen debug msgs", DisplayName = "Debug Messages Lifetime", NinjaOriginalName = "DebugMessagesLifetime"))
    double DebugMessagesLifetime;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveComponents", meta = (DisplayName = "Trace Mesh Component", NinjaOriginalName = "TraceMeshComponent"))
    UStaticMeshComponent* TraceMeshComponent;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePerformance", meta = (DisplayName = "Sampling FPS", NinjaOriginalName = "SamplingFPS"))
    int32 SamplingFPS;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Tick Rate Custom", NinjaOriginalName = "TickRateCustom"))
    double TickRateCustom;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Performance", meta = (tooltip = "Allow view-distance based reduction of fluidsim pressure-solver quality", DisplayName = "LOD1-Reduce Sim Quality", NinjaOriginalName = "LOD1-ReduceSimQuality"))
    bool LOD1_ReduceSimQuality;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Performance", meta = (tooltip = "Allow view-distance based reduction of fluidsim cycles per second ---Min-Max ranges are defined by \"Min/Max SamplingFPS\" params", DisplayName = "LOD2-Reduce Sampling FPS", NinjaOriginalName = "LOD2-ReduceSamplingFPS"))
    bool LOD2_ReduceSamplingFPS;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Performance", meta = (tooltip = "Set LOD min distance: within this area the HIGHEST sampling values are used ---Note: this setting is NOT related to activation volume size", DisplayName = "LOD-Near Bound", NinjaOriginalName = "LOD-NearBound"))
    double LOD_NearBound;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Performance", meta = (tooltip = "Set LOD max distance: outside this area the LOWEST sampling values are used ---Note: this setting is NOT related to activation volume size", DisplayName = "LOD-Far Bound", NinjaOriginalName = "LOD-FarBound"))
    double LOD_FarBound;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Performance", meta = (tooltip = "Number of LOD adjustment steps between LOD Near-Far Bounds", DisplayName = "LOD-Steps", NinjaOriginalName = "LOD-Steps"))
    int32 LOD_Steps;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePerformance", meta = (DisplayName = "LOD-Step Range", NinjaOriginalName = "LOD-StepRange"))
    double LOD_StepRange;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePerformance", meta = (DisplayName = "LOD-Steps Array", NinjaOriginalName = "LOD-StepsArray"))
    TArray<double> LOD_StepsArray;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePerformance", meta = (DisplayName = "Sim Precision Index", NinjaOriginalName = "SimPrecisionIndex"))
    int32 SimPrecisionIndex;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Mem Consumption", NinjaOriginalName = "MemConsumption"))
    double MemConsumption;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Map Length Tmp", NinjaOriginalName = "MapLengthTmp"))
    int32 MapLengthTmp;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Inactive Gray Material", NinjaOriginalName = "InactiveGrayMaterial"))
    UMaterialInstance* InactiveGrayMaterial;

    UPROPERTY(BlueprintReadWrite, BlueprintCallable, EditDefaultsOnly, BlueprintAssignable, Category = "Default", meta = (DisplayName = "Component Re Play Event", NinjaOriginalName = "ComponentRePlayEvent"))
    FFluidNinjaOriginalComponentRePlayEvent ComponentRePlayEvent;

    UPROPERTY(BlueprintReadWrite, BlueprintCallable, EditDefaultsOnly, BlueprintAssignable, Category = "Default", meta = (DisplayName = "Component Broadcast Mem Consumption", NinjaOriginalName = "ComponentBroadcastMemConsumption"))
    FFluidNinjaOriginalComponentBroadcastMemConsumption ComponentBroadcastMemConsumption;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Pawn Inside Activation Bounds", NinjaOriginalName = "PawnInsideActivationBounds"))
    bool PawnInsideActivationBounds;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Loaded Data Table", NinjaOriginalName = "LoadedDataTable"))
    UDataTable* LoadedDataTable;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Loaded Data Table Path", NinjaOriginalName = "LoadedDataTablePath"))
    FString LoadedDataTablePath;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Preset Map", NinjaOriginalName = "PresetMap"))
    TMap<FString,double> PresetMap;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Actual Preset", NinjaOriginalName = "ActualPreset"))
    FString ActualPreset;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "This is where you could associate a default preset for a NinjaLiveComponent. --- This preset will be automatically loaded at sim area initialization. --- Note: in Preset Manager, you could easily load / swap presets as you develop visuals, but you have to provide DEFAULT here, at the Component Details.", DisplayName = "Default Preset", NinjaOriginalName = "DefaultPreset"))
    UDataTable* DefaultPreset;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "Presets for a given instance of NinjaLiveComponent are collected from a predefined folder (and its subfolders). --- Preset lookup location could be changed here. --- This could be used to separate presets. Changed in Live 1.6 from SINGLE variable to ARRAY", DisplayName = "Preset Search Paths", NinjaOriginalName = "PresetSearchPaths"))
    TArray<FName> PresetSearchPaths;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "Presets in the lookup folder are recognized IF properly named. ---The name consists of THREE parts: [FileType]_[ModuleName]_[PresetName] --- Part 1 is fixed (DT, DataTable). ---Part 2 could be changed here - this tag could be used to make presets INCLUSIVE for a given container - so they will be displayed in Preset  Manager ONLY when this specific container is selected / they won't show up for other containers.--- Part 3 is arbitrary, displayed as a preset name on the PresetManager GUI.--- Suggestion: this method also could be used to separate hundreds of presets to groups.", DisplayName = "Preset Name Filter Criteria", NinjaOriginalName = "PresetNameFilterCriteria"))
    FName PresetNameFilterCriteria;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "Forces Null Material on TraceMesh: all functions work (including collision) except the TraceMesh is not visible. Used when driving Volumetric containers with ninja - hiding 2D sim - so only the volume is visible", DisplayName = "Trace Mesh Invisible", NinjaOriginalName = "TraceMeshInvisible"))
    bool TraceMeshInvisible;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "The index of DEFAULT Material in the \"OutputMaterials\" array", DisplayName = "Output Material Selected", NinjaOriginalName = "OutputMaterialSelected"))
    int32 OutputMaterialSelected;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "An \"Output Material\" is (1) the final stage of NinjaLive Rendering pipeline, (2) mapped on the simulation TraceMesh, (3) used to COMPOSITE simulation buffers to a final visual, set colors, translucency, shading and such.--- NinjaLive rendering pipeline is a chain of RenderTargets, all accessible for \"Output Materials\". Since Output Materials are user editable, many versions could co-exist --- this array functions as a \"my favourites\" selection: users could add elements to the list --- and all these elements are listed on the Preset Manager GUI, where they could be easily swapped, compared, used to check RenderBuffers...etc. Pick output material examples from /Content/FluidninjaLive/OutputMaterials", DisplayName = "Output Materials", NinjaOriginalName = "OutputMaterials"))
    TArray<UMaterialInterface*> OutputMaterials;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Force Auto Load Preset", NinjaOriginalName = "ForceAutoLoadPreset"))
    bool ForceAutoLoadPreset;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Render Targets List", NinjaOriginalName = "RenderTargetsList"))
    TArray<FString> RenderTargetsList;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Render Targets Map", NinjaOriginalName = "RenderTargetsMap"))
    TMap<FString,UTextureRenderTarget2D*> RenderTargetsMap;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "MI Advection", NinjaOriginalName = "MI_Advection"))
    UMaterialInstanceDynamic* MI_Advection;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "MI Divergence", NinjaOriginalName = "MI_Divergence"))
    UMaterialInstanceDynamic* MI_Divergence;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "MI Pressure Cycle 1", NinjaOriginalName = "MI_PressureCycle1"))
    UMaterialInstanceDynamic* MI_PressureCycle1;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "MI Pressure Cycle 2", NinjaOriginalName = "MI_PressureCycle2"))
    UMaterialInstanceDynamic* MI_PressureCycle2;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Velo Strength", NinjaOriginalName = "VeloStrength"))
    double VeloStrength;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Velo Offset X", NinjaOriginalName = "VeloOffsetX"))
    double VeloOffsetX;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Velo Offset Y", NinjaOriginalName = "VeloOffsetY"))
    double VeloOffsetY;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Velo Rotate", NinjaOriginalName = "VeloRotate"))
    double VeloRotate;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Velo Amp Noise", NinjaOriginalName = "VeloAmpNoise"))
    double VeloAmpNoise;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Velo Dir Noise", NinjaOriginalName = "VeloDirNoise"))
    double VeloDirNoise;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Speed", NinjaOriginalName = "Speed"))
    double Speed;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (MultiLine = "true", tooltip = "Ninja can directly drive TAGGED external systems like VolumeSmoke, VolumeFog, VolumeClouds and large level objects (water surfaces, desert-plains, meadows). To drive these systems: (1) target actors should be tagged, (2) source ninja sim containers should be set up to access these tagged actors and (3) proper PrimaryOutputMaterials should be added to the \"OutputMaterials\" array", DisplayName = "Apply 1st Out Mat to Actors with Tag", NinjaOriginalName = "Apply1stOutMatToActorsWithTag"))
    FName Apply1stOutMatToActorsWithTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (MultiLine = "true", tooltip = "In case the tagged Target Actor contains (1) multiple components and (2) we'd like to control only a SUBSET of these components (not all component), COMPONENT TAGS should be used", DisplayName = "Apply 1st Out Mat to Components with Tag", NinjaOriginalName = "Apply1stOutMatToComponentsWithTag"))
    FName Apply1stOutMatToComponentsWithTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (MultiLine = "true", tooltip = "Ninja can directly drive a NiagaraSystemComponent in TAGGED Actors, forwarding internal sim buffers and params to the Niagara System. (1) Niagara TextureSample interface is provided with ninja sim composite as TEXTURE OBJECT, using the \"NinjaVelocityDensityBuffer\" Override Name. (2) Ninja Sim POSITION and SCALE are forwarded as VECTOR PARAMETERS, using the \"TraceMeshPos\" and \"TraceMeshSize\" Parameter Names", DisplayName = "Feed Tagged Actor Niagara Component", NinjaOriginalName = "FeedTaggedActorNiagaraComponent"))
    FName FeedTaggedActorNiagaraComponent;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "Primary OutputMaterials are usually mapped on the TraceMesh. Using THIS bool switch we could write them to a dynamically generated, INTERNAL RenderTarget, making them available for Secondary OutputMaterials ------ In this case we could use PrimaryOutMat to add a DETAIL MAPS on top of the basic sim buffers - feeding the detail mapped sim to SecondaryOutMat - that could be used to drive Volumes and large scale level objects", DisplayName = "Make 1st Output Available for 2nd Output", NinjaOriginalName = "Make1stOutputAvailableFor2ndOutput"))
    bool Make1stOutputAvailableFor2ndOutput;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "Make the output of the \"Primary Output Material\" available for Niagara as TextureObject, using the \"NinjaOutputBuffer\" User Parameter --- Example case: use a raymarched output material to generate self-shadows on the fluid - and use this to generate a mass of shaded particles", DisplayName = "Make 1st Output Available for Niagara", NinjaOriginalName = "Make1stOutputAvailableForNiagara"))
    bool Make1stOutputAvailableForNiagara;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "Make Pressure Buffer available for Niagara as TextureObject, using the \"NinjaPressureDivergenceBuffer\" User Parameter --- Example case: use pressure buffer (-1)-to-(+1) values to drive particle vertical offset, to imitate objects floating on a wavy-surface", DisplayName = "Make Pressure Available for Niagara", NinjaOriginalName = "MakePressureAvailableForNiagara"))
    bool MakePressureAvailableForNiagara;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "The index of DEFAULT Material in the \"SecondaryOutputMaterials\" array", DisplayName = "Secondary Output Material Selected", NinjaOriginalName = "SecondaryOutputMaterialSelected"))
    int32 SecondaryOutputMaterialSelected;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "Secondary Output Materials (SOM) are made to drive external systems directly from ninja. A SOM is reading the same internal sim buffers as a Primary Output Material, except it is NOT mapped on the TraceMesh - but driving EXTERNAL SYSTEMS like (1) Volumes and (2) large-scale level objects (water surfaces, desert-plains, meadows) using TAGS ---- Depending on the TARGETED external system, a specific BaseMaterial should be used: one type for VolumeSmoke, another type for VolumeFog ...etc. ---- The advantage of driving external systems DIRECTLY: (1) we could use internal sim buffers / no external RenderTargets should be used, (2) we could forward sim positional and scale information / no external blueprints needed", DisplayName = "Secondary Output Materials", NinjaOriginalName = "SecondaryOutputMaterials"))
    TArray<UMaterialInterface*> SecondaryOutputMaterials;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (MultiLine = "true", tooltip = "Ninja can directly drive TAGGED external systems like VolumeSmoke, VolumeFog, VolumeClouds and large level objects (water surfaces, desert-plains, meadows). To drive these systems: (1) target actors should be tagged, (2) source ninja sim containers should be set up to access these tagged actors and (3) proper SecondaryOutputMaterials should be added to the \"SecondaryOutputMaterials\" array", DisplayName = "Apply 2nd Out Mat to Actors with Tag", NinjaOriginalName = "Apply2ndOutMatToActorsWithTag"))
    FName Apply2ndOutMatToActorsWithTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (MultiLine = "true", tooltip = "In case the tagged Target Actor contains (1) multiple components and (2) we'd like to control only a SUBSET of these components (not all component), COMPONENT TAGS should be used", DisplayName = "Apply 2nd Out Mat to Components with Tag", NinjaOriginalName = "Apply2ndOutMatToComponentsWithTag"))
    FName Apply2ndOutMatToComponentsWithTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "The index of DEFAULT Material in the \"SecondaryOutputMaterials\" array", DisplayName = "Tertiary Output Material Selected", NinjaOriginalName = "TertiaryOutputMaterialSelected"))
    int32 TertiaryOutputMaterialSelected;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "Tertiary Output Materials (SOM) are made to drive external systems directly from ninja. A SOM is reading the same internal sim buffers as a Primary Output Material, except it is NOT mapped on the TraceMesh - but driving EXTERNAL SYSTEMS like (1) Volumes and (2) large-scale level objects (water surfaces, desert-plains, meadows) using TAGS ---- Depending on the TARGETED external system, a specific BaseMaterial should be used: one type for VolumeSmoke, another type for VolumeFog ...etc. ---- The advantage of driving external systems DIRECTLY: (1) we could use internal sim buffers / no external RenderTargets should be used, (2) we could forward sim positional and scale information / no external blueprints needed", DisplayName = "Tertiary Output Materials", NinjaOriginalName = "TertiaryOutputMaterials"))
    TArray<UMaterialInterface*> TertiaryOutputMaterials;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (MultiLine = "true", tooltip = "Ninja can directly drive TAGGED external systems like VolumeSmoke, VolumeFog, VolumeClouds and large level objects (water surfaces, desert-plains, meadows). To drive these systems: (1) target actors should be tagged, (2) source ninja sim containers should be set up to access these tagged actors and (3) proper SecondaryOutputMaterials should be added to the \"SecondaryOutputMaterials\" array", DisplayName = "Apply 3rd Out Mat to Actors with Tag", NinjaOriginalName = "Apply3rdOutMatToActorsWithTag"))
    FName Apply3rdOutMatToActorsWithTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (MultiLine = "true", tooltip = "In case the tagged Target Actor contains (1) multiple components and (2) we'd like to control only a SUBSET of these components (not all component), COMPONENT TAGS should be used", DisplayName = "Apply 3rd Out Mat to Components with Tag", NinjaOriginalName = "Apply3rdOutMatToComponentsWithTag"))
    FName Apply3rdOutMatToComponentsWithTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "Simulation density and velocity could be driven by user defined RenderTargets. Ninja uses texture BLUE channel for density, and RG for velocity --- Typical use: a Niagara System captures particle data on a Grid2D - writing it to a RenderTarget every frame - and the particle density and velocity is used as simulation input ---- Note: IF TRUE, the RT-input overwrites Preset-defined texture inputs", DisplayName = "Use Render Target as Input", NinjaOriginalName = "UseRenderTargetAsInput"))
    bool UseRenderTargetAsInput;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "Simulation density and velocity could be driven by user defined RenderTargets. Ninja uses texture BLUE channel for density, and RG for velocity --- Typical use: a Niagara System captures particle data on a Grid2D - writing it to a RenderTarget every frame - and the particle density and velocity is used as simulation input ---- Note: IF TRUE, the RT-input overwrites Preset-defined texture inputs", DisplayName = "Input Render Target", NinjaOriginalName = "InputRenderTarget"))
    UTextureRenderTarget* InputRenderTarget;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "Simulation could be driven by user defined materials. Default: using material RED channel to drive simulation density --- IF the RGB flag is TRUE, Ninja uses Material BLUE channel for density, and RG for velocity", DisplayName = "RGB-Input Material", NinjaOriginalName = "RGB-InputMaterial"))
    bool RGB_InputMaterial;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "IF FALSE, Input Material generated patterns could persist in world-space (when we are outside the original 0-1 UV domain)", DisplayName = "Input Material Clamp", NinjaOriginalName = "InputMaterialClamp"))
    bool InputMaterialClamp;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "The index of DEFAULT Material in the \"InputMaterials\" array", DisplayName = "Input Material Selected", NinjaOriginalName = "InputMaterialSelected"))
    int32 InputMaterialSelected;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "Simulation density could be driven by (animated/dynamic) Materials. Since Input Materials are user editable, many versions could co-exist, this array functions as a \"my favourites\" selection: users could add elements to the list --- and all these elements are listed on thePreset Manager GUI, where they could be easily swapped for testing.--- See LEVEL3 /STAGE 4-5-6 for examples--- See /Content/FluidNinjaLive/InputMaterials folder for example materials", DisplayName = "Input Materials", NinjaOriginalName = "InputMaterials"))
    TArray<UMaterialInterface*> InputMaterials;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "Simulation RenderTarget handling method: Clamp or Wrap", DisplayName = "Sim Area Clamp", NinjaOriginalName = "SimAreaClamp"))
    bool SimAreaClamp;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Debug", meta = (tooltip = "This setting is overridden by NinjaLive Utils, Preset Manager and other containers. (effects cursor only when a single container is placed on level, without managers)", DisplayName = "Show Mouse Cursor", NinjaOriginalName = "ShowMouseCursor"))
    bool ShowMouseCursor;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Divergence", NinjaOriginalName = "Divergence"))
    double Divergence;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Input Feedback", NinjaOriginalName = "InputFeedback"))
    double InputFeedback;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Flow Feedback", NinjaOriginalName = "FlowFeedback"))
    double FlowFeedback;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Velo from Sim Area Motion", NinjaOriginalName = "VeloFromSimAreaMotion"))
    double VeloFromSimAreaMotion;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (MultiLine = "true", tooltip = "Legacy Variable - REMOVED from data flow in Live 1.7", DisplayName = "Offset from Sim Area Motion", NinjaOriginalName = "OffsetFromSimAreaMotion"))
    double OffsetFromSimAreaMotion;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Velo from Brush Motion", NinjaOriginalName = "VeloFromBrushMotion"))
    double VeloFromBrushMotion;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePainter", meta = (DisplayName = "Brush Size", NinjaOriginalName = "BrushSize"))
    double BrushSize;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePainter", meta = (DisplayName = "Brush Strength", NinjaOriginalName = "BrushStrength"))
    double BrushStrength;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePainter", meta = (DisplayName = "Brush Strength Temp 1", NinjaOriginalName = "BrushStrengthTemp1"))
    double BrushStrengthTemp1;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePainter", meta = (DisplayName = "Eraser Mode", NinjaOriginalName = "EraserMode"))
    bool EraserMode;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePainter", meta = (DisplayName = "Brush Hardness", NinjaOriginalName = "BrushHardness"))
    double BrushHardness;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Particle Template", NinjaOriginalName = "ParticleTemplate"))
    FString ParticleTemplate;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Density Template", NinjaOriginalName = "DensityTemplate"))
    FString DensityTemplate;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Velocity Template", NinjaOriginalName = "VelocityTemplate"))
    FString VelocityTemplate;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Meta Data", NinjaOriginalName = "MetaData"))
    FString MetaData;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePainter", meta = (DisplayName = "Brush Puncture", NinjaOriginalName = "BrushPuncture"))
    double BrushPuncture;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "MI Collision Painter Dot", NinjaOriginalName = "MI_CollisionPainterDot"))
    UMaterialInstanceDynamic* MI_CollisionPainterDot;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "MI Collision Painter Line", NinjaOriginalName = "MI_CollisionPainterLine"))
    UMaterialInstanceDynamic* MI_CollisionPainterLine;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "MI Collision Painter Offset", NinjaOriginalName = "MI_CollisionPainterOffset"))
    UMaterialInstanceDynamic* MI_CollisionPainterOffset;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "MI Composite and Gradient", NinjaOriginalName = "MI_CompositeAndGradient"))
    UMaterialInstanceDynamic* MI_CompositeAndGradient;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "MI Output", NinjaOriginalName = "MI_Output"))
    UMaterialInstanceDynamic* MI_Output;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "MI Secondary Output", NinjaOriginalName = "MI_SecondaryOutput"))
    UMaterialInstanceDynamic* MI_SecondaryOutput;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "MI Tertiary Output", NinjaOriginalName = "MI_TertiaryOutput"))
    UMaterialInstanceDynamic* MI_TertiaryOutput;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "MI Null", NinjaOriginalName = "MI_Null"))
    UMaterialInstanceDynamic* MI_Null;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (MultiLine = "true", DisplayName = "Null Material", NinjaOriginalName = "NullMaterial"))
    UMaterialInterface* NullMaterial;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Null Name", NinjaOriginalName = "NullName"))
    FName NullName;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Null String", NinjaOriginalName = "NullString"))
    FString NullString;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Velocity Input", NinjaOriginalName = "VelocityInput"))
    UTexture2D* VelocityInput;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Density Input", NinjaOriginalName = "DensityInput"))
    UTexture2D* DensityInput;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Compatibility", meta = (tooltip = "Android graphics drivers are flipping RenderTargets vertically. To counter this, developers need to \"pre-flip\" RenderTGs BEFORE packing the project to mobile/VR.", DisplayName = "Flip Render Targets for Mobile", NinjaOriginalName = "FlipRenderTargetsForMobile"))
    bool FlipRenderTargetsForMobile;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Memory Management", meta = (tooltip = "ON: container could manage its memory autonomously --- OFF: container relies on Memory Manager and skips initialization if pool is empty or no manager found", DisplayName = "Self Service- IF-Pool Empty", NinjaOriginalName = "SelfService-IF-PoolEmpty"))
    bool SelfService_IF_PoolEmpty;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveComponents", meta = (DisplayName = "Activation Volume", NinjaOriginalName = "ActivationVolume"))
    UBoxComponent* ActivationVolume;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Autonomous Mode", NinjaOriginalName = "AutonomousMode"))
    bool AutonomousMode;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Abs Path for Velocity Template", NinjaOriginalName = "AbsPathForVelocityTemplate"))
    bool AbsPathForVelocityTemplate;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Abs Path for Density Template", NinjaOriginalName = "AbsPathForDensityTemplate"))
    bool AbsPathForDensityTemplate;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Skeletal Mesh- Temp Array- Pairs", NinjaOriginalName = "SkeletalMesh-TempArray-Pairs"))
    TMap<int32,UPrimitiveComponent*> SkeletalMesh_TempArray_Pairs;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Overlapping Components", NinjaOriginalName = "OverlappingComponents"))
    TArray<UPrimitiveComponent*> OverlappingComponents;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Continuous Interaction Skeletal Component", NinjaOriginalName = "ContinuousInteractionSkeletalComponent"))
    TArray<USkeletalMeshComponent*> ContinuousInteractionSkeletalComponent;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "List Of Available Temp Arrays", NinjaOriginalName = "ListOfAvailableTempArrays"))
    TArray<bool> ListOfAvailableTempArrays;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveComponents", meta = (DisplayName = "Overlapping Skeletal Mesh", NinjaOriginalName = "OverlappingSkeletalMesh"))
    UPrimitiveComponent* OverlappingSkeletalMesh;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Overlapping Bone", NinjaOriginalName = "OverlappingBone"))
    FName OverlappingBone;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Position 1 3D", NinjaOriginalName = "Position1_3D"))
    FVector Position1_3D;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Last Position 1 3D", NinjaOriginalName = "LastPosition1_3D"))
    FVector LastPosition1_3D;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePainter", meta = (DisplayName = "Trace Mesh Size Coeff", NinjaOriginalName = "TraceMeshSizeCoeff"))
    double TraceMeshSizeCoeff;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePainter", meta = (DisplayName = "Overlapping Mesh Size Coeff", NinjaOriginalName = "OverlappingMeshSizeCoeff"))
    double OverlappingMeshSizeCoeff;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveComponents", meta = (DisplayName = "Overlapping Component", NinjaOriginalName = "OverlappingComponent"))
    UPrimitiveComponent* OverlappingComponent;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Touch Lookup Index", NinjaOriginalName = "TouchLookupIndex"))
    int32 TouchLookupIndex;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Last Position 3 2D", NinjaOriginalName = "LastPosition3_2D"))
    TArray<FLinearColor> LastPosition3_2D;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Last Position 2 2D", NinjaOriginalName = "LastPosition2_2D"))
    FLinearColor LastPosition2_2D;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Mouse Pass", NinjaOriginalName = "MousePass"))
    bool MousePass;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Position 2 2D", NinjaOriginalName = "Position2_2D"))
    FLinearColor Position2_2D;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Position 3 2D", NinjaOriginalName = "Position3_2D"))
    TArray<FLinearColor> Position3_2D;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Pos Data Type", NinjaOriginalName = "PosDataType"))
    int32 PosDataType;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Debug", meta = (tooltip = "Displays a velocity direction oriented debug wireframe arrow of the given collider", DisplayName = "Show Velocity Debug Cone", NinjaOriginalName = "ShowVelocityDebugCone"))
    bool ShowVelocityDebugCone;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Debug", meta = (tooltip = "NinjaLive_InterfaceController commands could be ignored.", DisplayName = "Ignore Interface Commands", NinjaOriginalName = "IgnoreInterfaceCommands"))
    bool IgnoreInterfaceCommands;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInterfaceHelpers", meta = (DisplayName = "Disable and Not Tick Block", NinjaOriginalName = "DisableAndNotTickBlock"))
    bool DisableAndNotTickBlock;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInterfaceHelpers", meta = (DisplayName = "Input Feedback Interface", NinjaOriginalName = "InputFeedbackInterface"))
    double InputFeedbackInterface;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInterfaceHelpers", meta = (DisplayName = "Brush Strength Temp 2", NinjaOriginalName = "BrushStrengthTemp2"))
    double BrushStrengthTemp2;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInterfaceHelpers", meta = (DisplayName = "Tick Blocker", NinjaOriginalName = "TickBlocker"))
    bool TickBlocker;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePerformance", meta = (DisplayName = "Fluid Solver 1Iterations", NinjaOriginalName = "FluidSolver1Iterations"))
    int32 FluidSolver1Iterations;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Ninja LIVETrace Exclude", NinjaOriginalName = "NinjaLIVETraceExclude"))
    TArray<AActor*> NinjaLIVETraceExclude;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Delta Seconds", NinjaOriginalName = "DeltaSeconds"))
    double DeltaSeconds;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Compatibility", meta = (tooltip = "NinjaLive (by default) generates its own tick signal, but could be forced to use Unreal Engine ticking. --- See NinjaLiveComponent / BLOCK2 / MODULE027, 028", DisplayName = "Use Unreal Native Event Tick", NinjaOriginalName = "UseUnrealNativeEventTick"))
    bool UseUnrealNativeEventTick;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Single Input", NinjaOriginalName = "SingleInput"))
    bool SingleInput;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Touch", NinjaOriginalName = "Touch"))
    bool Touch;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Performance", meta = (tooltip = "LOD response time (frequency of view-distance change tracking) - default value is 0.1 second.", DisplayName = "LOD-Check Frequency", NinjaOriginalName = "LOD-CheckFrequency"))
    double LOD_CheckFrequency;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Performance", meta = (tooltip = "Pauses (freezes) sim when player is not looking at it, and continues when focus returns. State is preserved while paused (as opposed to \"Disable\", that erases state)", DisplayName = "Pause Sim when Not Visible", NinjaOriginalName = "PauseSimWhenNotVisible"))
    bool PauseSimWhenNotVisible;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Performance", meta = (tooltip = "Time before pausing the sim (when out of player focus)", DisplayName = "Wait Before Pause", NinjaOriginalName = "WaitBeforePause"))
    double WaitBeforePause;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Mouse Pressed", NinjaOriginalName = "MousePressed"))
    bool MousePressed;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "SET TRUE, IF NINJALIVE IS USED AS COMPONENT IN NON-NINJA ACTORS --- NinjaLiveComponent does NOT have built in overlap detection functionality, interacts only with predefined (user defined) owner components (eg. Bones, Sockets, Meshes). This type of interaction is labeled \"non-overlap based\" or \"continuous\" interaction, handled by MODULE021 in the NinjaLiveComponent blueprint. ", DisplayName = "Continuous Interaction with Owner Actor", NinjaOriginalName = "ContinuousInteractionWithOwnerActor"))
    bool ContinuousInteractionWithOwnerActor;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "Define which Components of the owner actor could interact with LiveComponent! Despite having 6 options (for legacy reasons), the logic distinguishes 3 cases: (A) IF \"WorldStatic\" is the only list item: StaticMeshes are allowed --- (B) IF \"Pawn\" is the only list item, SkeletalMeshes are allowed --- (C) IF multiple components are added to the list: all PrimitiveComponents are tracked. Using the \"NamesExact\" filters, the selection could be narrowed.", DisplayName = "Continuous Interaction Inclusive Obj Type", NinjaOriginalName = "ContinuousInteractionInclusiveObjType"))
    TArray<TEnumAsByte<EObjectTypeQuery> > ContinuousInteractionInclusiveObjType;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "User provided PrimitiveComponents - only listed components interact with FluidSim", DisplayName = "Continuous Interaction Component Names Exact", NinjaOriginalName = "ContinuousInteractionComponentNamesExact"))
    TArray<FName> ContinuousInteractionComponentNamesExact;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "User provided SkeletalMesh BONES/SOCKETS list - only listed bones interact with FluidSim", DisplayName = "Continuous Interaction Bone Names Exact", NinjaOriginalName = "ContinuousInteractionBoneNamesExact"))
    TArray<FName> ContinuousInteractionBoneNamesExact;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "User provided SkeletalMesh BONES/SOCKETS list - only listed bones interact with FluidSim", DisplayName = "Continuous Interaction Bone Names Exact Temp", NinjaOriginalName = "ContinuousInteractionBoneNamesExactTemp"))
    TArray<FName> ContinuousInteractionBoneNamesExactTemp;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "User provided SkeletalMesh BONES/SOCKETS list - only listed bones interact with FluidSim", DisplayName = "Continuous Interaction Bone Names Exact Temp 2", NinjaOriginalName = "ContinuousInteractionBoneNamesExactTemp2"))
    TArray<FName> ContinuousInteractionBoneNamesExactTemp2;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "Ninja is tracking all objects and bones entering the simulation space - representing them with a \"dot\" - a circular brush stroke, generated by a painter function. In Live 1.9 the Painter has been updated: the new version (v2) is capable to efficiently draw hundreds of dots each frame - eliminating the earlier limitation on the number of tracked objects.", DisplayName = "Use PAINTER V2 to Track Objects", NinjaOriginalName = "UsePAINTER_V2_ToTrackObjects"))
    bool UsePAINTER_V2_ToTrackObjects;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "Painter v2 could interpolate between the points that form the trajectory of a given tracked object: creating a continuous line for each tracked object. Before Live 1.9 & Painter v2, this function was limited to a single tracked object (see \"Single Target Mode\" under LiveInteraction)", DisplayName = "PV2 Connect Trackpoints with Lines", NinjaOriginalName = "PV2_Connect_TrackpointsWithLines"))
    bool PV2_Connect_TrackpointsWithLines;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "Painter v2 could interpolate between the points that form the trajectory of a given tracked object: creating a continuous line for each tracked object. Before Live 1.9 & Painter v2, this function was limited to a single tracked object (see \"Single Target Mode\" under LiveInteraction)", DisplayName = "PV2 Interpolation", NinjaOriginalName = "PV2_Interpolation"))
    bool PV2_Interpolation;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "(1) In UE 5.4, the GetPhysicsLinearVelocity node is broken, returns 0 ----- (2) Ninja is collecting bone and mesh velocity data using the above node ----- (3) To avoid the broken node, we could generate velocity, using (current.pos - last.pos)", DisplayName = "PV2 Generate Velocity", NinjaOriginalName = "PV2_GenerateVelocity"))
    bool PV2_GenerateVelocity;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "LineDrawing is prone to errors - resulting visual glitches. Ninja is momentarily switching back to \"dot drawing\" to avoid glitches. This TIME value (seconds) defines how long ninja \"waits\" before switching back to linedrawing", DisplayName = "PV2 Line Drawing Fail Cooldown Time", NinjaOriginalName = "PV2_LineDrawingFailCooldownTime"))
    double PV2_LineDrawingFailCooldownTime;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "Made to avoid sim area TELEPORT glitches --- LineDrawing in Painter v2 works by connecting last/current frame paint-marks (dots) with lines. In case the sim area moves too fast (eg. teleports), the result is a mess of long straight lines", DisplayName = "PV2 Stop Line Drawing Above This Velocity", NinjaOriginalName = "PV2_StopLineDrawingAboveThisVelocity"))
    float PV2_StopLineDrawingAboveThisVelocity;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "NinjaLive has the potential to track objects, detect collisions and write the data to a RenderTarget - this is what we call a \"Collision Painter\". --- SimplePainterMode (A) discouples Collision Painter from the rest of the system and (B) disables NinjaLive fluidsim functions --- The result is a minimal system using only 1 or 2 RenderTarget(s) - (two, in case we offset Paint-buffer in WorldSpace), keeping GPU load and memory consumption on a low level. Combined with the regular \"User Editable Output Materials\" feat, SimplePainter could be used efficiently for certain VFX types.--- See 6.4 in the Manual / Help.uasset-- See LEVEL 7", DisplayName = "Simple Painter Mode", NinjaOriginalName = "SimplePainterMode"))
    bool SimplePainterMode;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "Forces the TraceMesh to continuously look towards the Player Camera. TraceMesh transform is performed by a shared, public function, stored at: /FluidNinjaLive/Core/NinjaLiveFunctions --- Important: when using NinjaLive as a component IN MOVING AGENTS (eg.: a Pawn), keep Camera Facing in the sim component switched OFF and call \"Camera Facing\" function in the owner Blueprint's Tick flow. This results in smoother rotation. Reason: the ticking of Pawn transform and the TraceMesh transform should be synchronized.", DisplayName = "Camera Facing Trace Mesh", NinjaOriginalName = "CameraFacingTraceMesh"))
    bool CameraFacingTraceMesh;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "TraceMesh Vertical axis locked (forced to remain vertical). Result: a \"billboard\" like camera facing.", DisplayName = "Camera Facing Lock Y-Axis", NinjaOriginalName = "CameraFacing_LockY-Axis"))
    bool CameraFacing_LockY_Axis;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "Force NinjaLive to use a USER DEFINED Line Trace source POSITION - Instead Of Camera position --- The custom position is RELATIVE to NinjaLiveComponent OWNER position", DisplayName = "Use Custom Trace Source", NinjaOriginalName = "UseCustomTraceSource"))
    bool UseCustomTraceSource;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (MultiLine = "true", tooltip = "Force NinjaLive to use a USER DEFINED Line Trace source POSITION - Instead Of Camera position --- The custom position is RELATIVE to NinjaLiveComponent OWNER position", DisplayName = "Custom Trace Source Position", NinjaOriginalName = "CustomTraceSourcePosition"))
    FVector CustomTraceSourcePosition;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (MultiLine = "true", tooltip = "See full original tooltip in editor metadata.", DisplayName = "Trace Mesh Moving in World Space", NinjaOriginalName = "TraceMeshMovingInWorldSpace"))
    EFluidNinjaQuantizerMode TraceMeshMovingInWorldSpace;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (MultiLine = "true", tooltip = "Quantizer (moving sim area in discrete steps) could be selectively SWITCHED OFF on a single moving axis --- eg. pawn moves uphill, and the movement-quantization is switched off on the vertical axis to ensure: the sim plane follows the pawn smoothly and always intersects the feet in the correct position", DisplayName = "Movement Not Quantized to Steps on Axis", NinjaOriginalName = "MovementNotQuantizedToStepsOnAxis"))
    EFluidNinjaQuantizerAxisIgnore MovementNotQuantizedToStepsOnAxis;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (MultiLine = "true", tooltip = "Attached sims follow the parent, except on the locked axis --- eg. tracking a pawn horizontally (XY) to generate footsteps, while ignoring vertical movement (Z) - so the character will NOT produce footsteps while jumping", DisplayName = "Movement Is Locked on This Axis", NinjaOriginalName = "MovementIsLockedOnThisAxis"))
    EFluidNinjaQuantizerAxisIgnore MovementIsLockedOnThisAxis;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "Enable the forcing of TraceMesh Z-position", DisplayName = "Force Trace Mesh to Custom Vertical Pos", NinjaOriginalName = "ForceTraceMeshToCustomVerticalPos"))
    bool ForceTraceMeshToCustomVerticalPos;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "Set TraceMesh Custom Z-position --- IF forcing is enabled", DisplayName = "Force Trace Mesh Vertical Position", NinjaOriginalName = "ForceTraceMeshVerticalPosition"))
    double ForceTraceMeshVerticalPosition;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Live Interaction", meta = (MultiLine = "true", DisplayName = "Interaction Volume Is Present", NinjaOriginalName = "InteractionVolumeIsPresent"))
    bool InteractionVolumeIsPresent;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Live Interaction", meta = (UIMin = "0", UIMax = "100", ClampMin = "0", ClampMax = "100", tooltip = "", DisplayName = "Quantizer Step Size", NinjaOriginalName = "QuantizerStepSize"))
    int32 QuantizerStepSize;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Position 1 2D", NinjaOriginalName = "Position1_2D"))
    FLinearColor Position1_2D;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Time Since Last Click", NinjaOriginalName = "TimeSinceLastClick"))
    double TimeSinceLastClick;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Position 1 3D Static", NinjaOriginalName = "Position1_3D_Static"))
    bool Position1_3D_Static;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Time Since Last Collision", NinjaOriginalName = "TimeSinceLastCollision"))
    double TimeSinceLastCollision;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Time Counter", NinjaOriginalName = "TimeCounter"))
    double TimeCounter;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Overlap 1", NinjaOriginalName = "Overlap1"))
    bool Overlap1;

    UPROPERTY(BlueprintReadWrite, BlueprintCallable, EditDefaultsOnly, BlueprintAssignable, Category = "Default", meta = (DisplayName = "Component Shutdown Event", NinjaOriginalName = "ComponentShutdownEvent"))
    FFluidNinjaOriginalComponentShutdownEvent ComponentShutdownEvent;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Overlap Based Interaction", NinjaOriginalName = "OverlapBasedInteraction"))
    bool OverlapBasedInteraction;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "User Input Based Interaction", NinjaOriginalName = "UserInputBasedInteraction"))
    EFluidNinjaUserInput_Enum UserInputBasedInteraction;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Brush Settings", meta = (tooltip = "Brush size could be inversely scaled by canvas (TraceMesh) size. Result: a bigger canvas results in a similar brush as a small one.", DisplayName = "Brush Scaled Inversely by Trace Mesh Size", NinjaOriginalName = "BrushScaledInverselyByTraceMeshSize"))
    bool BrushScaledInverselyByTraceMeshSize;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Brush Settings", meta = (tooltip = "Brush size could be scaled by colliders: smaller object draws thinner stroke", DisplayName = "Brush Scaled by Interacting Obj Size", NinjaOriginalName = "BrushScaledByInteractingObjSize"))
    bool BrushScaledByInteractingObjSize;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Brush Settings", meta = (tooltip = "Calculate brush size from object orthogonal BOUNING BOX - instead of world scale --- The orthogonal bounding box methods is sensitive to rotation! --- This method has been used before Live 1.7", DisplayName = "Use Obj Bounds Instead Of Size", NinjaOriginalName = "UseObjBoundsInsteadOfSize"))
    bool UseObjBoundsInsteadOfSize;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Brush Settings", meta = (tooltip = "Scales all other setting", DisplayName = "Global Brush Scale", NinjaOriginalName = "GlobalBrushScale"))
    double GlobalBrushScale;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Brush Settings", meta = (tooltip = "Brush size modifier for user gestures", DisplayName = "User Input Brush Scale", NinjaOriginalName = "UserInputBrushScale"))
    double UserInputBrushScale;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Brush Settings", meta = (tooltip = "Brush size modifier for Primitives", DisplayName = "Primitive Obj Brush Scale", NinjaOriginalName = "PrimitiveObjBrushScale"))
    double PrimitiveObjBrushScale;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Brush Settings", meta = (tooltip = "Brush size modifier for SkeletalMeshes", DisplayName = "Skeletal Mesh Brush Scale", NinjaOriginalName = "SkeletalMeshBrushScale"))
    double SkeletalMeshBrushScale;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Trace Mesh Query Counter", NinjaOriginalName = "TraceMeshQueryCounter"))
    int32 TraceMeshQueryCounter;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Compatibility", meta = (tooltip = "Set max value for tick frequency (tick per second). This param affects NinjaLive only when \"UseUnrealNativeEventTick\" is on.", DisplayName = "Limit Unreal Native Event Tick", NinjaOriginalName = "LimitUnrealNativeEventTick"))
    double LimitUnrealNativeEventTick;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Global Velo Temp Condition", NinjaOriginalName = "GlobalVeloTempCondition"))
    bool GlobalVeloTempCondition;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Trace Position Temp", NinjaOriginalName = "TracePositionTemp"))
    FVector TracePositionTemp;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Last Trace Position Temp", NinjaOriginalName = "LastTracePositionTemp"))
    FVector LastTracePositionTemp;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Sim Edge Bouncyness", NinjaOriginalName = "SimEdgeBouncyness"))
    double SimEdgeBouncyness;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Fade Density at Sim Edge", NinjaOriginalName = "FadeDensityAtSimEdge"))
    double FadeDensityAtSimEdge;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Edge Mask Width", NinjaOriginalName = "EdgeMaskWidth"))
    double EdgeMaskWidth;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Velo Dir Noise Size", NinjaOriginalName = "VeloDirNoiseSize"))
    double VeloDirNoiseSize;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Velo Dir Noise Speed", NinjaOriginalName = "VeloDirNoiseSpeed"))
    double VeloDirNoiseSpeed;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Use Input Materials", NinjaOriginalName = "UseInputMaterials"))
    bool UseInputMaterials;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Density Txt Scale", NinjaOriginalName = "DensityTxtScale"))
    double DensityTxtScale;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Density Txt Offset X", NinjaOriginalName = "DensityTxtOffsetX"))
    double DensityTxtOffsetX;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Density Txt Offset Y", NinjaOriginalName = "DensityTxtOffsetY"))
    double DensityTxtOffsetY;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePainter", meta = (DisplayName = "Brush Noise", NinjaOriginalName = "BrushNoise"))
    double BrushNoise;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Brush Settings", meta = (tooltip = "Use WorldSpace instead of Local UV - to map brush Density and Velocity noises on TraceMesh", DisplayName = "Brush Noise in World Space", NinjaOriginalName = "BrushNoiseInWorldSpace"))
    bool BrushNoiseInWorldSpace;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Brush Settings", meta = (tooltip = "Lower values means SMALLER noise features --- Sets CollisionPainter BRUSH default density noise scale", DisplayName = "Brush Density Noise Scale", NinjaOriginalName = "BrushDensityNoiseScale"))
    double BrushDensityNoiseScale;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Brush Settings", meta = (tooltip = "Lower value means SLOWER noise-oscillation --- Sets CollisionPainter BRUSH default density noise anim-freq", DisplayName = "Brush Density Noise Freq", NinjaOriginalName = "BrushDensityNoiseFreq"))
    double BrushDensityNoiseFreq;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Brush Settings", meta = (tooltip = "Lower values means SMALLER noise features --- Sets CollisionPainter BRUSH default velocity noise scale", DisplayName = "Brush Velocity Noise Scale", NinjaOriginalName = "BrushVelocityNoiseScale"))
    double BrushVelocityNoiseScale;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Brush Settings", meta = (tooltip = "Lower value means SLOWER noise-oscillation --- Sets CollisionPainter BRUSH default velocity noise anim-freq", DisplayName = "Brush Velocity Noise Freq", NinjaOriginalName = "BrushVelocityNoiseFreq"))
    double BrushVelocityNoiseFreq;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Trace Mesh Initial Rotation", NinjaOriginalName = "TraceMeshInitialRotation"))
    FRotator TraceMeshInitialRotation;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Raymarching", meta = (tooltip = "To set up NinjaLiveComponent for Raymarching: (1) enable this switch, (2) please make sure that you have a \"Raymarching capable\" material added to this list: LiveGeneric /OutputMaterials and (3) the material set as container DEFAULT via \"OutputMaterialSelected\" index", DisplayName = "Enable Ray Marching", NinjaOriginalName = "EnableRayMarching"))
    bool EnableRayMarching;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Raymarching", meta = (tooltip = "Pick any object (not necessarily a light source): its transform (position OR rotation) will be used to calculate raymarched self-shadows direction.", DisplayName = "Light Direction Provider", NinjaOriginalName = "LightDirectionProvider"))
    AActor* LightDirectionProvider;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Raymarching", meta = (tooltip = "If TRUE, LightDirectionProvider's ROTATION is used to determine light direction. If FALSE, LD.Provider's relative POSITION is used as light direction", DisplayName = "Light Direction Source Is Rotation NOT Pos", NinjaOriginalName = "LightDirectionSourceIsRotation_NOT_Pos"))
    bool LightDirectionSourceIsRotation_NOT_Pos;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Raymarching", meta = (tooltip = "If TRUE LightDirectionProvider's position is used as center, to map light strength with a radial gradient", DisplayName = "Distance Based Light Attenuation", NinjaOriginalName = "DistanceBasedLightAttenuation"))
    bool DistanceBasedLightAttenuation;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Raymarching", meta = (UIMin = "0", UIMax = "999", ClampMin = "0", ClampMax = "999", tooltip = "Power function applied on light attenuation gradient", DisplayName = "Attenuation Power", NinjaOriginalName = "AttenuationPower"))
    double AttenuationPower;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Raymarching", meta = (UIMin = "0", UIMax = "999", ClampMin = "0", ClampMax = "999", tooltip = "Influences how WorldSpace PointLight source movement is scaled to simulation UV space", DisplayName = "Point Light Movement Multiplier", NinjaOriginalName = "PointLightMovementMultiplier"))
    double PointLightMovementMultiplier;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Raymarching", meta = (tooltip = "If TRUE, the light direction angle is weighted by TraceMesh up vector", DisplayName = "Two Sided Shading", NinjaOriginalName = "TwoSidedShading"))
    bool TwoSidedShading;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Raymarching", meta = (tooltip = "Influences the transition between \"light\" and \"dark\" sides of TraceMesh", DisplayName = "Two Side Blend Pow", NinjaOriginalName = "TwoSideBlendPow"))
    double TwoSideBlendPow;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Live Raymarching", meta = (DisplayName = "Facing", NinjaOriginalName = "Facing"))
    double Facing;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Raymarching", meta = (tooltip = "Offset the direction of light vector with a constant", DisplayName = "Offset Light Vector", NinjaOriginalName = "OffsetLightVector"))
    FVector OffsetLightVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Raymarching", meta = (tooltip = "If TRUE, user provided light-source direction is used", DisplayName = "Force Manual Sun Position", NinjaOriginalName = "ForceManualSunPosition"))
    bool ForceManualSunPosition;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Raymarching", meta = (tooltip = "User defined light source direction, X component", DisplayName = "Sun Latitude", NinjaOriginalName = "SunLatitude"))
    double SunLatitude;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Raymarching", meta = (tooltip = "User defined light source direction, Y component", DisplayName = "Sun Longitude", NinjaOriginalName = "SunLongitude"))
    double SunLongitude;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Raymarching", meta = (tooltip = "User defined light source direction, Z component", DisplayName = "Sun Height", NinjaOriginalName = "SunHeight"))
    double SunHeight;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Raymarching", meta = (tooltip = "Debug feature", DisplayName = "Show Light Direction Vector (Yellow)", NinjaOriginalName = "ShowLightDirectionVector_(Yellow)"))
    bool ShowLightDirectionVector__Yellow_;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Raymarching", meta = (tooltip = "Debug feature", DisplayName = "Show Niagara Sys Upvector (Red)", NinjaOriginalName = "ShowNiagaraSysUpvector_(Red)"))
    bool ShowNiagaraSysUpvector__Red_;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Raymarching", meta = (tooltip = "Debug feature", DisplayName = "Show Facing Plane", NinjaOriginalName = "ShowFacingPlane"))
    bool ShowFacingPlane;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Raymarching", meta = (tooltip = "Debug feature", DisplayName = "Print Facing", NinjaOriginalName = "PrintFacing"))
    bool PrintFacing;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Velo Input Tile", NinjaOriginalName = "VeloInputTile"))
    double VeloInputTile;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Velo Input Offset Speed", NinjaOriginalName = "VeloInputOffsetSpeed"))
    double VeloInputOffsetSpeed;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Density Txt Mult", NinjaOriginalName = "DensityTxtMult"))
    double DensityTxtMult;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Density Input Noise Amp", NinjaOriginalName = "DensityInputNoiseAmp"))
    double DensityInputNoiseAmp;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Density Input Noise Offset", NinjaOriginalName = "DensityInputNoiseOffset"))
    double DensityInputNoiseOffset;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePresetVariables", meta = (DisplayName = "Density Input Noise Tile", NinjaOriginalName = "DensityInputNoiseTile"))
    double DensityInputNoiseTile;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "Set \"TraceMeshSize\" and \"TraceMeshPos\" VEC3 params to a user defined \"Material Parameter Collection\" ---- USE: combined with the \"DrawInternalRenderTargetToExternal\" feature, ninja could EXPOSE ALL DATA needed to drive arbitrary external WORLD SPACE systems ---- (LOCAL SPACE systems do not need coordinate / size params)", UIMin = "0", ClampMin = "0", UIMax = "1", ClampMax = "1", DisplayName = "Set Internal Params to Material Param Collection", NinjaOriginalName = "SetInternalParamsToMaterialParamCollection"))
    UMaterialParameterCollection* SetInternalParamsToMaterialParamCollection;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "Draws a selected simulation buffer to a user defined external, on disk RenderTarget uasset, per tick.", DisplayName = "Draw Internal Render Target to External", NinjaOriginalName = "DrawInternalRenderTargetToExternal"))
    bool DrawInternalRenderTargetToExternal;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (MultiLine = "true", DisplayName = "Internal Render Targets to Export", NinjaOriginalName = "InternalRenderTargetsToExport"))
    TArray<EFluidNinjaRenderTargetList > InternalRenderTargetsToExport;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "Target file for drawing / saving", DisplayName = "External Render Targets", NinjaOriginalName = "ExternalRenderTargets"))
    TArray<UTextureRenderTarget2D*> ExternalRenderTargets;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (MultiLine = "true", tooltip = "Collision Mask is a Black-and-White texture with \"Alpha\" type encoding ------ BLACK areas repel fluid-currents and behave like an obstacle ------ Works ONLY if \"Sim-area-border-is-colliding-with-fluid\" Preset Parameter is set to 1 ------ ideal for masking static envionmental objects - eg: an altair in the middle of a fog-covered area", DisplayName = "Collision Mask", NinjaOriginalName = "CollisionMask"))
    UTexture* CollisionMask;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Live Generic", meta = (MultiLine = "true", DisplayName = "Collision Mask Is Non Default", NinjaOriginalName = "CollisionMaskIsNonDefault"))
    bool CollisionMaskIsNonDefault;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "Simulation density could be driven by SceneCapture Camera. IF a valid camera is provided, its input OVERRIDES Material based input. Visit LEVEL 3 / Stage 7 to see how it works!", DisplayName = "Input Scene Capture Camera", NinjaOriginalName = "InputSceneCaptureCamera"))
    ASceneCapture2D* InputSceneCaptureCamera;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "Simulation density could be driven by Local or Streaming Video, you could link your pre-configured media player here.", DisplayName = "Input Media Player", NinjaOriginalName = "InputMediaPlayer"))
    UMediaPlayer* InputMediaPlayer;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (DisplayName = "Media Texture", NinjaOriginalName = "MediaTexture"))
    UMediaTexture* MediaTexture;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "Simulation density could be driven by Local or Streaming Video, you could link your media file pointer here.", DisplayName = "Input Media Source", NinjaOriginalName = "InputMediaSource"))
    UFileMediaSource* InputMediaSource;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (MultiLine = "true", DisplayName = "Input Media Loop Length", NinjaOriginalName = "InputMediaLoopLength"))
    double InputMediaLoopLength;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "In case you have multiple containers placed nearby and would like to avoid visual similarity, you could randomize noises.", DisplayName = "Randomize Noise Offsets", NinjaOriginalName = "RandomizeNoiseOffsets"))
    bool RandomizeNoiseOffsets;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Overlap Counter", NinjaOriginalName = "OverlapCounter"))
    int32 OverlapCounter;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "In case you have multiple containers placed nearby and would like to avoid visual similarity, you could randomize density texture offset. Pre-requisite: tileable density texture", DisplayName = "Randomize Density Texture Offset", NinjaOriginalName = "RandomizeDensityTextureOffset"))
    bool RandomizeDensityTextureOffset;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Compatibility", meta = (tooltip = "Preset files could refer to bitmaps as sim density and velocity inputs. The preset-reader looks up the bitmap at sim initialization. This feature enables users to easily swap input on the preset manager GUI. --- Once a VFX and the belonging preset file is final, the parsing/lookup feature is not needed anymore - we could bypass it by directly providing the input to a given sim container.", DisplayName = "Overwrite Preset Density Input", NinjaOriginalName = "OverwritePresetDensityInput"))
    UTexture2D* OverwritePresetDensityInput;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Compatibility", meta = (tooltip = "Same as \"OverwritePresetDensityInput\"", DisplayName = "Overwrite Preset Velocity Input", NinjaOriginalName = "OverwritePresetVelocityInput"))
    UTexture2D* OverwritePresetVelocityInput;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePainter", meta = (DisplayName = "Brush Rnd", NinjaOriginalName = "BrushRnd"))
    double BrushRnd;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Performance", meta = (tooltip = "As LOD reduces sampling FPS, the fluid would seemingly slow down. ---To counter this, we are increasing simulation RenderTG SampleOffset, so density and velocity information propagates faster.  --- At the end, sim remains normal as LOD kicks in.- Default value is 0.1 sec --- Important: when \"Bullet Time FX\" is on (\"SingleTargetMoveSetSimSpeed\"),Sim speed adjustment is controlled by collider velocity!", DisplayName = "Sim Speed Adjustment Latency", NinjaOriginalName = "SimSpeedAdjustmentLatency"))
    double SimSpeedAdjustmentLatency;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive System", meta = (DisplayName = "Speed Temp", NinjaOriginalName = "SpeedTemp"))
    double SpeedTemp;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Performance", meta = (tooltip = "Halts collision painter RenderTarget overdraw when NO collision", DisplayName = "Stop Using Painter Canvas when Idle", NinjaOriginalName = "StopUsingPainterCanvasWhenIdle"))
    bool StopUsingPainterCanvasWhenIdle;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Performance", meta = (tooltip = "NinjaLive Pressure Solver v2 uses TWO type of kernels: (A) Gaussian for the feedback blurring of Pressure Buffer and (B) Custom for the blurring of primary, raw Divergence data --- Default Kernel size is 15 --- KernelIndexOffset adjusts Gauss Kernel size, relative to the Custom Kernel size --- Eg: a \"KernelReduction\" multiplier of \"0.5\" reduces both Kernel to 7 (from 15) - and a \"KernelIndexOffset\" of \"-2\" sets the Gauss Kernel to \"two level higher\" to size \"11\" --- this param is experimental, allows us to seriously ABUSE the pressure solver - use carefully!", UIMin = "-6", UIMax = "6", ClampMin = "-6", ClampMax = "6", DisplayName = "Experimental PSolver 2Kernel Index Offset", NinjaOriginalName = "Experimental_PSolver2KernelIndexOffset"))
    int32 Experimental_PSolver2KernelIndexOffset;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Performance", meta = (tooltip = "There is a global feedback component in the pressure calculation. \"PressureFeedback\" is a multiplier in this process, lower values drastically kill the feedback component, resulting short lived pressure waves", UIMin = "0", UIMax = "1", ClampMin = "0", ClampMax = "1", DisplayName = "Experimental Pressure Feedback", NinjaOriginalName = "Experimental_PressureFeedback"))
    double Experimental_PressureFeedback;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Trace Mesh Is Also Interaction Volume", NinjaOriginalName = "TraceMeshIsAlsoInteractionVolume"))
    bool TraceMeshIsAlsoInteractionVolume;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 0", NinjaOriginalName = "TempArray0"))
    TArray<FName> TempArray0;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 1", NinjaOriginalName = "TempArray1"))
    TArray<FName> TempArray1;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 2", NinjaOriginalName = "TempArray2"))
    TArray<FName> TempArray2;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 3", NinjaOriginalName = "TempArray3"))
    TArray<FName> TempArray3;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 4", NinjaOriginalName = "TempArray4"))
    TArray<FName> TempArray4;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 5", NinjaOriginalName = "TempArray5"))
    TArray<FName> TempArray5;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 6", NinjaOriginalName = "TempArray6"))
    TArray<FName> TempArray6;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 7", NinjaOriginalName = "TempArray7"))
    TArray<FName> TempArray7;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 8", NinjaOriginalName = "TempArray8"))
    TArray<FName> TempArray8;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 9", NinjaOriginalName = "TempArray9"))
    TArray<FName> TempArray9;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 10", NinjaOriginalName = "TempArray10"))
    TArray<FName> TempArray10;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 11", NinjaOriginalName = "TempArray11"))
    TArray<FName> TempArray11;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 12", NinjaOriginalName = "TempArray12"))
    TArray<FName> TempArray12;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 13", NinjaOriginalName = "TempArray13"))
    TArray<FName> TempArray13;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 14", NinjaOriginalName = "TempArray14"))
    TArray<FName> TempArray14;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 15", NinjaOriginalName = "TempArray15"))
    TArray<FName> TempArray15;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 16", NinjaOriginalName = "TempArray16"))
    TArray<FName> TempArray16;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 17", NinjaOriginalName = "TempArray17"))
    TArray<FName> TempArray17;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 18", NinjaOriginalName = "TempArray18"))
    TArray<FName> TempArray18;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 19", NinjaOriginalName = "TempArray19"))
    TArray<FName> TempArray19;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 20", NinjaOriginalName = "TempArray20"))
    TArray<FName> TempArray20;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 21", NinjaOriginalName = "TempArray21"))
    TArray<FName> TempArray21;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 22", NinjaOriginalName = "TempArray22"))
    TArray<FName> TempArray22;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 23", NinjaOriginalName = "TempArray23"))
    TArray<FName> TempArray23;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 24", NinjaOriginalName = "TempArray24"))
    TArray<FName> TempArray24;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 25", NinjaOriginalName = "TempArray25"))
    TArray<FName> TempArray25;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 26", NinjaOriginalName = "TempArray26"))
    TArray<FName> TempArray26;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 27", NinjaOriginalName = "TempArray27"))
    TArray<FName> TempArray27;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 28", NinjaOriginalName = "TempArray28"))
    TArray<FName> TempArray28;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 29", NinjaOriginalName = "TempArray29"))
    TArray<FName> TempArray29;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 30", NinjaOriginalName = "TempArray30"))
    TArray<FName> TempArray30;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 31", NinjaOriginalName = "TempArray31"))
    TArray<FName> TempArray31;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 32", NinjaOriginalName = "TempArray32"))
    TArray<FName> TempArray32;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 33", NinjaOriginalName = "TempArray33"))
    TArray<FName> TempArray33;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 34", NinjaOriginalName = "TempArray34"))
    TArray<FName> TempArray34;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 35", NinjaOriginalName = "TempArray35"))
    TArray<FName> TempArray35;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 36", NinjaOriginalName = "TempArray36"))
    TArray<FName> TempArray36;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 37", NinjaOriginalName = "TempArray37"))
    TArray<FName> TempArray37;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 38", NinjaOriginalName = "TempArray38"))
    TArray<FName> TempArray38;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveInteraction", meta = (DisplayName = "Temp Array 39", NinjaOriginalName = "TempArray39"))
    TArray<FName> TempArray39;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Brush Settings", meta = (tooltip = "Range: 0-1 --- By default, Brush is \"Alaws ON\" until a target overlaps --- Using this THRESHOLD VALUE, we can FADE or KILL brush below a given velocity --- Example1: a pawn walks in a fluid, and we do NOT want to generate waves or turbulence when the pawn stands - set value to 0.01 --- Example2: we would like to scale/fade the brush with velocity continuously - set value to 1 ------- ZERO means the brush is always on, and not scaled by velocity", UIMin = "0", UIMax = "1", ClampMax = "1", ClampMin = "0", DisplayName = "Dampen Brush Below This Velocity", NinjaOriginalName = "DampenBrushBelowThisVelocity"))
    double DampenBrushBelowThisVelocity;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Brush Settings", meta = (tooltip = "IF overlapping Component is StaticMesh: do NOT kill brush density --- in case the \"DampenBrushBelowThisVelocity\" feature is ON (is non-zero). Use when you'd like to exclude static object from \"velocity based filtering\" - and make them interact despite their zero velocity", DisplayName = "Dampen Ignores Static Meshes", NinjaOriginalName = "DampenIgnoresStaticMeshes"))
    bool DampenIgnoresStaticMeshes;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Brush Settings", meta = (tooltip = "Range: 0-9 --- This value influences how target velocity scales brush density --- Near-zero values mean: even the smallest velocity causes MAX brush density --- Large values mean: only the highest velocity values scale up brush density", UIMin = "0", ClampMin = "0", UIMax = "9", ClampMax = "9", DisplayName = "Dampen Brush Factor", NinjaOriginalName = "DampenBrushFactor"))
    double DampenBrushFactor;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Brush Settings", meta = (tooltip = "Range: 0.1 - 9 --- Control how raw brush velocity is being forwarded to the sim --- n=1 means no change, n>1 mean lower velocity values get killed, n<1 means lower velocity values get scaled up", UIMin = "0.1", ClampMin = "0.1", UIMax = "2", ClampMax = "2", DisplayName = "Brush Velocity Pow", NinjaOriginalName = "BrushVelocityPow"))
    double BrushVelocityPow;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Brush Settings", meta = (UIMin = "0", UIMax = "10", ClampMin = "0", ClampMax = "10", tooltip = "Clamps negative and positive velocity values", DisplayName = "Brush Velocity Clamp", NinjaOriginalName = "BrushVelocityClamp"))
    double BrushVelocityClamp;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Brush Settings", meta = (tooltip = "The Z component of sim area motion (perpendicular to TraceMesh) multiplies PUNCTURE", DisplayName = "Sim Area Motion Effects Brush Puncture", NinjaOriginalName = "SimAreaMotionEffectsBrushPuncture"))
    double SimAreaMotionEffectsBrushPuncture;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLivePerformance", meta = (DisplayName = "LODlevel", NinjaOriginalName = "LODlevel"))
    int32 LODlevel;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "Absolute ZERO black density input is causing visual artefacts when used as input for Parallax Occusion Mapping --- For this reason, Ninja uses \"very dark gray\" as density bottom. By flagging this option, 0-black could be forced", DisplayName = "Allow Absolute Black Density", NinjaOriginalName = "AllowAbsoluteBlackDensity"))
    bool AllowAbsoluteBlackDensity;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive System", meta = (MultiLine = "true", DisplayName = "Trace Mesh Pos", NinjaOriginalName = "TraceMeshPos"))
    FVector TraceMeshPos;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive System", meta = (MultiLine = "true", DisplayName = "Trace Mesh Last Pos", NinjaOriginalName = "TraceMeshLastPos"))
    FVector TraceMeshLastPos;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (tooltip = "Range 0-1 --- When n>0, forces the pressure-buffer values to zero near the sim edges. Useful when pressure projected on a larger surface - eg. when making local ripples on a global water-surface", UIMin = "0", ClampMin = "0", UIMax = "1", ClampMax = "1", DisplayName = "Pressure Edge Masking", NinjaOriginalName = "PressureEdgeMasking"))
    double PressureEdgeMasking;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (MultiLine = "true", tooltip = "This array references ALL core simulation materials. You could optionally replace them, in case you are experimenting with own core material versions.", DisplayName = "Core Sim Materials", NinjaOriginalName = "CoreSimMaterials"))
    TArray<UMaterialInterface*> CoreSimMaterials;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive System", meta = (MultiLine = "true", DisplayName = "Trace Mesh Delta Pos", NinjaOriginalName = "TraceMeshDeltaPos"))
    FVector TraceMeshDeltaPos;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive System", meta = (MultiLine = "true", DisplayName = "Null Vector", NinjaOriginalName = "NullVector"))
    FVector NullVector;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive System", meta = (MultiLine = "true", DisplayName = "Trace Mesh Pos Initial Local", NinjaOriginalName = "TraceMeshPosInitialLocal"))
    FVector TraceMeshPosInitialLocal;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive System", meta = (MultiLine = "true", DisplayName = "Trace Mesh Pos Initial Fractional Part", NinjaOriginalName = "TraceMeshPosInitialFractionalPart"))
    FVector TraceMeshPosInitialFractionalPart;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive System", meta = (MultiLine = "true", DisplayName = "Trace Mesh Pos Initial World", NinjaOriginalName = "TraceMeshPosInitialWorld"))
    FVector TraceMeshPosInitialWorld;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive System", meta = (MultiLine = "true", DisplayName = "Trace Mesh Parent Pos", NinjaOriginalName = "TraceMeshParentPos"))
    FVector TraceMeshParentPos;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive System", meta = (MultiLine = "true", DisplayName = "Trace Mesh Parent Last Pos", NinjaOriginalName = "TraceMeshParentLastPos"))
    FVector TraceMeshParentLastPos;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Secondary Materials Present", NinjaOriginalName = "SecondaryMaterialsPresent"))
    bool SecondaryMaterialsPresent;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "SingleTargetMode has become OBSOLETE: Live 1.9 comes with a new tracker/painter (v2) able to draw trajectories for MULTIPLE objects (not just a single object). Enable at: NinjaLiveComponent /LiveInteraction /UsePainter_V2_ToTrackObjects - AND - PV2_Connect_TrackpointsWithLines -------------------- NOTE: SingleTargetMode (if enabled) forcibly switches OFF Painter-V2 -------------------- Original Tooltip: STM is a special mode of ninja, optimized to draw the motion trajectory of very fast objects, by interpolating between available position samples.--- See LEVEL 2 / STAGE 3.--- LIMITATION: only a single primitive / single bone could be tracked", DisplayName = "Single Target Mode LEGACY", NinjaOriginalName = "SingleTargetMode_LEGACY"))
    bool SingleTargetMode_LEGACY;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "Define the TYPE of the tracked object! ---- How to define EXACTLY which object to track? (A) in case \"Continuous Interaction\" is ON: \"ContinuousInteractionInclusiveObjType\" AND \"SingleTargetType\" should match + users are required to fill the component/bone \"Names Exact\" fields ---- (B) in case \"Continuous Interaction\" is OFF: use the TAG or CLASS filters at NinjaLive ACTOR Details Panel /LiveInteraction - for SkeletalMeshes, also filling the \"BoneNameExact\" field!", DisplayName = "Single Target Type LEGACY", NinjaOriginalName = "SingleTargetType_LEGACY"))
    EFluidNinjaSingleObjectType_Enum SingleTargetType_LEGACY;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (UIMin = "0", UIMax = "100", ClampMin = "0", ClampMax = "100", tooltip = "In case an Actor contains multiple SkeletalMeshes, users can select which one to track --- (To specify a given bone, use the first row of \"ContinuousInteractionBoneNamesExact\" array)", DisplayName = "Single Target Mode Skeletal Mesh Index LEGACY", NinjaOriginalName = "SingleTargetModeSkeletalMeshIndex_LEGACY"))
    int32 SingleTargetModeSkeletalMeshIndex_LEGACY;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "A bullet-time like \"time dilation effect\" could be achieved: the moving speed of the single target influences fluidsim play speed--- See LEVEL 2 / STAGE 5", DisplayName = "Single Target Mode Set Sim Speed LEGACY", NinjaOriginalName = "SingleTargetModeSetSimSpeed_LEGACY"))
    bool SingleTargetModeSetSimSpeed_LEGACY;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (UIMin = "0", UIMax = "1", ClampMin = "0", ClampMax = "1", tooltip = "Blend between normal sim speed and \"time dilation effect\" defined speed. ---0 = 100% normal speed, 1 = 100% dilated speed", DisplayName = "Single Target Mode Speed Influence Factor LEGACY", NinjaOriginalName = "SingleTargetMode_SpeedInfluenceFactor_LEGACY"))
    double SingleTargetMode_SpeedInfluenceFactor_LEGACY;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "Ninja by default uses a SINLGE paintbuffer to accumulate paintstrokes. We need to enable a second paintbuffer if (1) we would like to offset the PaintBuffer in WorldSpace (eg a character moves in the world, leaving footprints) or (2) we are using Painter v2 ----- NOTE: PAINTER v2 (if enabled) ENFORCES DOUBLEBUFFERING ----- NOTE2: this param was originally called \"EnablePaintBufferWorldSpaceOffset\"", DisplayName = "Enable Painter Double Buffering", NinjaOriginalName = "EnablePainterDoubleBuffering"))
    bool EnablePainterDoubleBuffering;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "Until Live 1.6, the default CameraFacing mode was \"Look at the screen center\". New default: \"Keep parallel with the near plane\"", DisplayName = "Use Legacy Camera Facing", NinjaOriginalName = "UseLegacyCameraFacing"))
    bool UseLegacyCameraFacing;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Interaction", meta = (tooltip = "A. In case you’d like to prioritize a translucent tracemesh against other translucent objects:NinjaLiveComponent /LiveInteraction /TraceMeshTranslucentSortPrio - set prio here.--- B. In case you’d like to force translucent TraceMesh in front of everything, including opaque objects: you need to modify an Output-Base-Material property. Go to /FluidNinjaLive/OutputMaterials/BaseMaterials , pick the related basemat, enter mat.editor, in the mat. properties panel (on the right) find: \"Disable Depth Test\". --- Note: in the Material Instance (using the given base.mat), the \"Depth Fade Switch\"must be OFF!", DisplayName = "Trace Mesh Translucent Sort Prio", NinjaOriginalName = "TraceMeshTranslucentSortPrio"))
    int32 TraceMeshTranslucentSortPrio;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveComponents", meta = (MultiLine = "true", DisplayName = "Interaction Volume", NinjaOriginalName = "InteractionVolume"))
    UBoxComponent* InteractionVolume;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Niagara Systems Present", NinjaOriginalName = "NiagaraSystemsPresent"))
    bool NiagaraSystemsPresent;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (MultiLine = "true", DisplayName = "Niagara Systems to Drive", NinjaOriginalName = "NiagaraSystemsToDrive"))
    TArray<UNiagaraComponent*> NiagaraSystemsToDrive;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Performance", meta = (tooltip = "Controls ONLY the pressure feedback on the RED channel", UIMin = "0", UIMax = "9", ClampMin = "0", ClampMax = "9", DisplayName = "Exp Pressure Feedback Component", NinjaOriginalName = "Exp_PressureFeedbackComponent"))
    double Exp_PressureFeedbackComponent;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Performance", meta = (tooltip = "Controls ONLY the divergence feedback on the GREEN channel", UIMin = "0", UIMax = "9", ClampMin = "0", ClampMax = "9", DisplayName = "Exp Divergence Feedback Component", NinjaOriginalName = "Exp_DivergenceFeedbackComponent"))
    double Exp_DivergenceFeedbackComponent;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Performance", meta = (tooltip = "NinjaLive has the potential to track objects, detect collisions and write the data to a RenderTarget - this is what we call \"Collision Painter\". --- SimplePainterMode (a) discouples Collision Painter from the rest of the system and (b) disables NinjaLive fluidsim functions--- The result is a minimal system using only 1 RenderTarget, keeping GPU load on a very low level. Combined with the regular \"User Editable Output Materials\" feat, SimplePainter could be used efficiently for certain VFX types.--- See 6.4 in the Manual / Help.uasset-- See LEVEL 7", DisplayName = "Force 8bit Simple Painter Buffers", NinjaOriginalName = "Force8bitSimplePainterBuffers"))
    bool Force8bitSimplePainterBuffers;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Performance", meta = (tooltip = "NinjaLive has the potential to track objects, detect collisions and write the data to a RenderTarget - this is what we call \"Collision Painter\". --- SimplePainterMode (a) discouples Collision Painter from the rest of the system and (b) disables NinjaLive fluidsim functions--- The result is a minimal system using only 1 RenderTarget, keeping GPU load on a very low level. Combined with the regular \"User Editable Output Materials\" feat, SimplePainter could be used efficiently for certain VFX types.--- See 6.4 in the Manual / Help.uasset-- See LEVEL 7", DisplayName = "Force 8bit Output Buffer", NinjaOriginalName = "Force8bitOutputBuffer"))
    bool Force8bitOutputBuffer;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (MultiLine = "true", DisplayName = "Single Target", NinjaOriginalName = "SingleTarget"))
    UPrimitiveComponent* SingleTarget;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (MultiLine = "true", DisplayName = "UE5EAFLAG", NinjaOriginalName = "UE5EAFLAG"))
    bool UE5EAFLAG;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Performance", meta = (tooltip = "", DisplayName = "Force 2x Resolution Output Buffer", NinjaOriginalName = "Force2xResolutionOutputBuffer"))
    bool Force2xResolutionOutputBuffer;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Performance", meta = (tooltip = "", DisplayName = "Force Max Sampling FPS-To Niagara", NinjaOriginalName = "ForceMaxSamplingFPS-ToNiagara"))
    bool ForceMaxSamplingFPS_ToNiagara;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Material Collection Present", NinjaOriginalName = "MaterialCollectionPresent"))
    bool MaterialCollectionPresent;

    UPROPERTY(BlueprintReadWrite, BlueprintCallable, EditDefaultsOnly, BlueprintAssignable, Category = "Default", meta = (MultiLine = "true", DisplayName = "World Space Offset", NinjaOriginalName = "WorldSpaceOffset"))
    FFluidNinjaOriginalWorldSpaceOffset WorldSpaceOffset;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Tertiary Materials Present", NinjaOriginalName = "TertiaryMaterialsPresent"))
    bool TertiaryMaterialsPresent;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Compatibility", meta = (tooltip = "UE 5.1 seems to SMEAR (blur) fluidsim textures mapped on OPAQUE surfaces --- the issue is caused by TemporalSuperResolution (TSR) antialiasing --- by switching off the heuristic luma-flickering-detection (using console commands), the glitch could be eliminated --- See MODULE097 in the Blueprint", DisplayName = "Supress UE51Texture Smearing", NinjaOriginalName = "SupressUE51TextureSmearing"))
    bool SupressUE51TextureSmearing;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Live Memory Management", meta = (MultiLine = "true", DisplayName = "Memory Pool Manager", NinjaOriginalName = "Memory Pool Manager"))
    AActor* Memory_Pool_Manager;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive19", meta = (DisplayName = "Niagara Based Painter", NinjaOriginalName = "NiagaraBasedPainter"))
    UNiagaraComponent* NiagaraBasedPainter;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive19", meta = (DisplayName = "Position Array", NinjaOriginalName = "PositionArray"))
    TArray<FVector2D> PositionArray;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive19", meta = (DisplayName = "Last Position Array", NinjaOriginalName = "LastPositionArray"))
    TArray<FVector2D> LastPositionArray;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive19", meta = (DisplayName = "Velocity Array", NinjaOriginalName = "VelocityArray"))
    TArray<FLinearColor> VelocityArray;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Generic", meta = (DisplayName = "Core Niagara Systems", NinjaOriginalName = "CoreNiagaraSystems"))
    TArray<UNiagaraSystem*> CoreNiagaraSystems;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive19", meta = (DisplayName = "Brush Size Array", NinjaOriginalName = "BrushSizeArray"))
    TArray<double> BrushSizeArray;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Brush Settings", meta = (tooltip = "Amplifies brush stength -- IF -- Painter v2 is enabled at NinjaLiveComponent /LiveInteraction /UsePainter_V2_ToTrackObjects", DisplayName = "Adjust Painter V2 Brush Strength", NinjaOriginalName = "AdjustPainter_V2_BrushStrength"))
    float AdjustPainter_V2_BrushStrength;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLiveSystem", meta = (DisplayName = "Overlap Counter Atomic", NinjaOriginalName = "OverlapCounterAtomic"))
    int32 OverlapCounterAtomic;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive19", meta = (DisplayName = "Primitives Array", NinjaOriginalName = "PrimitivesArray"))
    TArray<UPrimitiveComponent*> PrimitivesArray;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive19", meta = (DisplayName = "Last Primitives Array", NinjaOriginalName = "LastPrimitivesArray"))
    TArray<UPrimitiveComponent*> LastPrimitivesArray;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive19", meta = (DisplayName = "User Bonenames Array Initially Empty", NinjaOriginalName = "UserBonenamesArrayInitiallyEmpty"))
    bool UserBonenamesArrayInitiallyEmpty;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive19", meta = (DisplayName = "SKmeshes Array", NinjaOriginalName = "SKmeshesArray"))
    TArray<UPrimitiveComponent*> SKmeshesArray;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive19", meta = (DisplayName = "Last SKmeshes Array", NinjaOriginalName = "LastSKmeshesArray"))
    TArray<UPrimitiveComponent*> LastSKmeshesArray;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Brush Settings", meta = (tooltip = "Amplifies or weakens Edge Mask -- IF -- Painter v2 is enabled at NinjaLiveComponent /LiveInteraction /UsePainter_V2_ToTrackObjects", ClampMin = "0", ClampMax = "1", DisplayName = "Adjust Painter V2 Edge Mask", NinjaOriginalName = "AdjustPainter_V2_EdgeMask"))
    float AdjustPainter_V2_EdgeMask;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive19", meta = (DisplayName = "Hit Valid", NinjaOriginalName = "HitValid"))
    bool HitValid;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Brush Settings", meta = (tooltip = "Amplifies brush velocity -- IF -- Painter v2 is enabled at NinjaLiveComponent /LiveInteraction /UsePainter_V2_ToTrackObjects", DisplayName = "Adjust Painter V2 Brush Velo Noise", NinjaOriginalName = "AdjustPainter_V2_BrushVeloNoise"))
    float AdjustPainter_V2_BrushVeloNoise;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Brush Settings", meta = (MultiLine = "true", tooltip = "This map is used as velocity noise on the radial brush-strokes in Painter V2", DisplayName = "Painter V2 Brush Velo Noise Texture", NinjaOriginalName = "Painter_V2_BrushVeloNoiseTexture"))
    UTexture* Painter_V2_BrushVeloNoiseTexture;

    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "NONPUBLICLive19", meta = (DisplayName = "Niagara Variable Set Safety Delay", NinjaOriginalName = "NiagaraVariableSetSafetyDelay"))
    double NiagaraVariableSetSafetyDelay;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Compatibility", meta = (tooltip = "LWC (Large World Coordinates) is an Unreal Engine method that allows users to extend scenes beyond the original (UE4) 10 kilometers radius. UE uses double precision data types (floats, vectors) in large worlds. By ENABLING this flag, we are forcing ninja to handle position data via Double Precision Vectors - and forward these Double Vectors to Materials ------ NOTE: we need to switch on LWC support on the MATERIAL side too - by setting the \"LWC support\" flag to TRUE in Output Material Instances", DisplayName = "LWCSupport", NinjaOriginalName = "LWCSupport"))
    bool LWCSupport;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Live Compatibility", meta = (tooltip = "Skip sending LWC position data to Niagara using a regular vector variable (TraceMeshPos) - to avoid Warnings", DisplayName = "LWCAvoid Niagara Warnings", NinjaOriginalName = "LWCAvoidNiagaraWarnings"))
    bool LWCAvoidNiagaraWarnings;

};
