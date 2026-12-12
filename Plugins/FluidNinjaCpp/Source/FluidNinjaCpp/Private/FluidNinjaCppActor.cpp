#include "FluidNinjaCppActor.h"
#include "FluidNinjaTraceQuery.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "FluidNinjaCppComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/MaterialBillboardComponent.h"
#include "Components/BoxComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UObject/UnrealType.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "InputCoreTypes.h"
#include "NiagaraComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/LatentActionManager.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

AFluidNinjaCppActor::AFluidNinjaCppActor()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = 0.0125f;
    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    TraceMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TraceMesh"));
    EditorIcon = CreateDefaultSubobject<UMaterialBillboardComponent>(TEXT("EditorIcon"));
    ActivationVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("ActivationVolume"));
    InteractionVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionVolume"));
    NinjaLiveComponent = CreateDefaultSubobject<UFluidNinjaCppComponent>(TEXT("NinjaLiveComponent"));
    const struct { UObject* Object; const TCHAR* Name; const TCHAR* Value; } Defaults[] = {
        { Root, TEXT("AttachSocketName"), TEXT("None") },
        { Root, TEXT("RelativeLocation"), TEXT("(X=0.000000,Y=0.000000,Z=0.000000)") },
        { Root, TEXT("RelativeRotation"), TEXT("(Pitch=0.000000,Yaw=0.000000,Roll=0.000000)") },
        { Root, TEXT("RelativeScale3D"), TEXT("(X=1.000000,Y=1.000000,Z=1.000000)") },
        { Root, TEXT("ComponentVelocity"), TEXT("(X=0.000000,Y=0.000000,Z=0.000000)") },
        { Root, TEXT("bAbsoluteLocation"), TEXT("False") },
        { Root, TEXT("bAbsoluteRotation"), TEXT("False") },
        { Root, TEXT("bAbsoluteScale"), TEXT("False") },
        { Root, TEXT("bVisible"), TEXT("True") },
        { Root, TEXT("bShouldUpdatePhysicsVolume"), TEXT("False") },
        { Root, TEXT("bHiddenInGame"), TEXT("False") },
        { Root, TEXT("bBoundsChangeTriggersStreamingDataRebuild"), TEXT("False") },
        { Root, TEXT("bUseAttachParentBound"), TEXT("False") },
        { Root, TEXT("bComputeFastLocalBounds"), TEXT("False") },
        { Root, TEXT("bComputeBoundsOnceForGame"), TEXT("False") },
        { Root, TEXT("bComputedBoundsOnceForGame"), TEXT("False") },
        { Root, TEXT("bIsNotRenderAttachmentRoot"), TEXT("False") },
        { Root, TEXT("bVisualizeComponent"), TEXT("False") },
        { Root, TEXT("Mobility"), TEXT("Movable") },
        { Root, TEXT("DetailMode"), TEXT("DM_Low") },
        { Root, TEXT("PhysicsVolumeChangedDelegate"), TEXT("()") },
        { Root, TEXT("PrimaryComponentTick"), TEXT("(TickGroup=TG_DuringPhysics,EndTickGroup=TG_PrePhysics,bTickEvenWhenPaused=False,bCanEverTick=False,bStartWithTickEnabled=True,bAllowTickOnDedicatedServer=True,TickInterval=0.000000)") },
        { Root, TEXT("ComponentTags"), TEXT("") },
        { Root, TEXT("AssetUserData"), TEXT("") },
        { Root, TEXT("AssetUserDataEditorOnly"), TEXT("") },
        { Root, TEXT("bNetAddressable"), TEXT("False") },
        { Root, TEXT("bReplicateUsingRegisteredSubObjectList"), TEXT("False") },
        { Root, TEXT("bReplicates"), TEXT("False") },
        { Root, TEXT("bCreatedByConstructionScript"), TEXT("False") },
        { Root, TEXT("bInstanceComponent"), TEXT("False") },
        { Root, TEXT("bAutoActivate"), TEXT("False") },
        { Root, TEXT("bEditableWhenInherited"), TEXT("True") },
        { Root, TEXT("bCanEverAffectNavigation"), TEXT("False") },
        { Root, TEXT("bIsEditorOnly"), TEXT("False") },
        { Root, TEXT("bIsVisualizationComponent"), TEXT("False") },
        { Root, TEXT("bNeedsUCSSerializationIndexEvaluted"), TEXT("False") },
        { Root, TEXT("OnComponentActivated"), TEXT("()") },
        { Root, TEXT("OnComponentDeactivated"), TEXT("()") },
        { TraceMesh, TEXT("ForcedLodModel"), TEXT("0") },
        { TraceMesh, TEXT("MinLOD"), TEXT("0") },
        { TraceMesh, TEXT("SubDivisionStepSize"), TEXT("32") },
        { TraceMesh, TEXT("WireframeColorOverride"), TEXT("(B=255,G=255,R=255,A=255)") },
        { TraceMesh, TEXT("StaticMesh"), TEXT("/Script/Engine.StaticMesh'/Game/FluidNinjaLive/NinjaLiveTraceMesh.NinjaLiveTraceMesh'") },
        { TraceMesh, TEXT("WorldPositionOffsetDisableDistance"), TEXT("0") },
        { TraceMesh, TEXT("bForceNaniteForMasked"), TEXT("False") },
        { TraceMesh, TEXT("bDisallowNanite"), TEXT("False") },
        { TraceMesh, TEXT("bForceDisableNanite"), TEXT("False") },
        { TraceMesh, TEXT("bEvaluateWorldPositionOffset"), TEXT("True") },
        { TraceMesh, TEXT("bWorldPositionOffsetWritesVelocity"), TEXT("True") },
        { TraceMesh, TEXT("bEvaluateWorldPositionOffsetInRayTracing"), TEXT("False") },
        { TraceMesh, TEXT("StaticMeshImportVersion"), TEXT("1") },
        { TraceMesh, TEXT("bOverrideWireframeColor"), TEXT("False") },
        { TraceMesh, TEXT("bOverrideMinLOD"), TEXT("False") },
        { TraceMesh, TEXT("bDisallowMeshPaintPerInstance"), TEXT("False") },
        { TraceMesh, TEXT("bIgnoreInstanceForTextureStreaming"), TEXT("False") },
        { TraceMesh, TEXT("bOverrideLightMapRes"), TEXT("False") },
        { TraceMesh, TEXT("bCastDistanceFieldIndirectShadow"), TEXT("False") },
        { TraceMesh, TEXT("bOverrideDistanceFieldSelfShadowBias"), TEXT("False") },
        { TraceMesh, TEXT("bUseSubDivisions"), TEXT("True") },
        { TraceMesh, TEXT("bUseDefaultCollision"), TEXT("False") },
        { TraceMesh, TEXT("bCustomOverrideVertexColorPerLOD"), TEXT("False") },
        { TraceMesh, TEXT("bDisplayNaniteFallbackMesh"), TEXT("False") },
        { TraceMesh, TEXT("bSortTriangles"), TEXT("False") },
        { TraceMesh, TEXT("bReverseCulling"), TEXT("False") },
        { TraceMesh, TEXT("bEnableVertexColorMeshPainting"), TEXT("True") },
        { TraceMesh, TEXT("bEnableTextureColorMeshPainting"), TEXT("True") },
        { TraceMesh, TEXT("bOverrideMeshPaintTextureCoordinateIndex"), TEXT("False") },
        { TraceMesh, TEXT("bOverrideMeshPaintTextureResolution"), TEXT("False") },
        { TraceMesh, TEXT("OverriddenMeshPaintTextureCoordinateIndex"), TEXT("0") },
        { TraceMesh, TEXT("OverriddenMeshPaintTextureResolution"), TEXT("0") },
        { TraceMesh, TEXT("OverriddenLightMapRes"), TEXT("64") },
        { TraceMesh, TEXT("MeshPaintTexture"), TEXT("None") },
        { TraceMesh, TEXT("MeshPaintTextureCooked"), TEXT("None") },
        { TraceMesh, TEXT("MaterialCacheTileCount"), TEXT("(X=8,Y=8)") },
        { TraceMesh, TEXT("DistanceFieldIndirectShadowMinVisibility"), TEXT("0.100000") },
        { TraceMesh, TEXT("DistanceFieldSelfShadowBias"), TEXT("0.000000") },
        { TraceMesh, TEXT("StreamingDistanceMultiplier"), TEXT("1.000000") },
        { TraceMesh, TEXT("NanitePixelProgrammableDistance"), TEXT("0.000000") },
        { TraceMesh, TEXT("IrrelevantLights"), TEXT("") },
        { TraceMesh, TEXT("StreamingTextureData"), TEXT("") },
        { TraceMesh, TEXT("StaticMeshDerivedDataKey"), TEXT("") },
        { TraceMesh, TEXT("MaterialStreamingRelativeBoxes"), TEXT("") },
        { TraceMesh, TEXT("LightmassSettings"), TEXT("(bUseTwoSidedLighting=False,bShadowIndirectOnly=False,bUseEmissiveForStaticLighting=False,bUseVertexNormalForHemisphereGather=False,EmissiveLightFalloffExponent=8.000000,EmissiveLightExplicitInfluenceRadius=0.000000,EmissiveBoost=1.000000,DiffuseBoost=1.000000,FullyOccludedSamplesFraction=1.000000)") },
        { TraceMesh, TEXT("OverrideMaterials"), TEXT("(\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/Core/Materials/MI_FluidNinjaLive_TraceMesh_Inactive.MI_FluidNinjaLive_TraceMesh_Inactive'\")") },
        { TraceMesh, TEXT("OverlayMaterial"), TEXT("None") },
        { TraceMesh, TEXT("OverlayMaterialMaxDrawDistance"), TEXT("0.000000") },
        { TraceMesh, TEXT("MaterialSlotsOverlayMaterial"), TEXT("") },
        { TraceMesh, TEXT("bEnableMaterialParameterCaching"), TEXT("False") },
        { TraceMesh, TEXT("MinDrawDistance"), TEXT("0.000000") },
        { TraceMesh, TEXT("LDMaxDrawDistance"), TEXT("0.000000") },
        { TraceMesh, TEXT("CachedMaxDrawDistance"), TEXT("0.000000") },
        { TraceMesh, TEXT("DepthPriorityGroup"), TEXT("SDPG_World") },
        { TraceMesh, TEXT("ViewOwnerDepthPriorityGroup"), TEXT("SDPG_World") },
        { TraceMesh, TEXT("IndirectLightingCacheQuality"), TEXT("ILCQ_Point") },
        { TraceMesh, TEXT("LightmapType"), TEXT("Default") },
        { TraceMesh, TEXT("HLODBatchingPolicy"), TEXT("None") },
        { TraceMesh, TEXT("ShadowCacheInvalidationBehavior"), TEXT("Auto") },
        { TraceMesh, TEXT("bEnableAutoLODGeneration"), TEXT("True") },
        { TraceMesh, TEXT("bIsActorTextureStreamingBuiltData"), TEXT("False") },
        { TraceMesh, TEXT("bIsValidTextureStreamingBuiltData"), TEXT("False") },
        { TraceMesh, TEXT("bNeverDistanceCull"), TEXT("False") },
        { TraceMesh, TEXT("bAlwaysCreatePhysicsState"), TEXT("False") },
        { TraceMesh, TEXT("bGenerateOverlapEvents"), TEXT("False") },
        { TraceMesh, TEXT("bMultiBodyOverlap"), TEXT("False") },
        { TraceMesh, TEXT("bTraceComplexOnMove"), TEXT("False") },
        { TraceMesh, TEXT("bReturnMaterialOnMove"), TEXT("False") },
        { TraceMesh, TEXT("bUseViewOwnerDepthPriorityGroup"), TEXT("False") },
        { TraceMesh, TEXT("bAllowCullDistanceVolume"), TEXT("True") },
        { TraceMesh, TEXT("bVisibleInReflectionCaptures"), TEXT("True") },
        { TraceMesh, TEXT("bVisibleInRealTimeSkyCaptures"), TEXT("True") },
        { TraceMesh, TEXT("bVisibleInRayTracing"), TEXT("False") },
        { TraceMesh, TEXT("bRenderInMainPass"), TEXT("True") },
        { TraceMesh, TEXT("bRenderInDepthPass"), TEXT("True") },
        { TraceMesh, TEXT("bReceivesDecals"), TEXT("False") },
        { TraceMesh, TEXT("bHoldout"), TEXT("False") },
        { TraceMesh, TEXT("bOwnerNoSee"), TEXT("False") },
        { TraceMesh, TEXT("bOnlyOwnerSee"), TEXT("False") },
        { TraceMesh, TEXT("bTreatAsBackgroundForOcclusion"), TEXT("False") },
        { TraceMesh, TEXT("bUseAsOccluder"), TEXT("True") },
        { TraceMesh, TEXT("bSelectable"), TEXT("True") },
        { TraceMesh, TEXT("bWantsEditorEffects"), TEXT("False") },
        { TraceMesh, TEXT("bConsiderForActorPlacementWhenHidden"), TEXT("False") },
        { TraceMesh, TEXT("bForceMipStreaming"), TEXT("False") },
        { TraceMesh, TEXT("bHasPerInstanceHitProxies"), TEXT("False") },
        { TraceMesh, TEXT("CastShadow"), TEXT("False") },
        { TraceMesh, TEXT("bEmissiveLightSource"), TEXT("False") },
        { TraceMesh, TEXT("bAffectDynamicIndirectLighting"), TEXT("True") },
        { TraceMesh, TEXT("bAffectIndirectLightingWhileHidden"), TEXT("False") },
        { TraceMesh, TEXT("bAffectDistanceFieldLighting"), TEXT("False") },
        { TraceMesh, TEXT("bCastDynamicShadow"), TEXT("True") },
        { TraceMesh, TEXT("bCastStaticShadow"), TEXT("True") },
        { TraceMesh, TEXT("bCastVolumetricTranslucentShadow"), TEXT("False") },
        { TraceMesh, TEXT("bCastContactShadow"), TEXT("True") },
        { TraceMesh, TEXT("bSelfShadowOnly"), TEXT("False") },
        { TraceMesh, TEXT("bCastFarShadow"), TEXT("False") },
        { TraceMesh, TEXT("bCastInsetShadow"), TEXT("False") },
        { TraceMesh, TEXT("bCastCinematicShadow"), TEXT("False") },
        { TraceMesh, TEXT("bCastHiddenShadow"), TEXT("False") },
        { TraceMesh, TEXT("bCastShadowAsTwoSided"), TEXT("False") },
        { TraceMesh, TEXT("bLightAsIfStatic"), TEXT("False") },
        { TraceMesh, TEXT("bLightAttachmentsAsGroup"), TEXT("False") },
        { TraceMesh, TEXT("bExcludeFromLightAttachmentGroup"), TEXT("False") },
        { TraceMesh, TEXT("bReceiveMobileCSMShadows"), TEXT("True") },
        { TraceMesh, TEXT("bSingleSampleShadowFromStationaryLights"), TEXT("False") },
        { TraceMesh, TEXT("bIgnoreRadialImpulse"), TEXT("False") },
        { TraceMesh, TEXT("bIgnoreRadialForce"), TEXT("False") },
        { TraceMesh, TEXT("bApplyImpulseOnDamage"), TEXT("True") },
        { TraceMesh, TEXT("bReplicatePhysicsToAutonomousProxy"), TEXT("True") },
        { TraceMesh, TEXT("bFillCollisionUnderneathForNavmesh"), TEXT("False") },
        { TraceMesh, TEXT("bRasterizeAsFilledConvexVolume"), TEXT("False") },
        { TraceMesh, TEXT("AlwaysLoadOnClient"), TEXT("True") },
        { TraceMesh, TEXT("AlwaysLoadOnServer"), TEXT("True") },
        { TraceMesh, TEXT("bUseEditorCompositing"), TEXT("False") },
        { TraceMesh, TEXT("bRenderCustomDepth"), TEXT("False") },
        { TraceMesh, TEXT("bVisibleInSceneCaptureOnly"), TEXT("False") },
        { TraceMesh, TEXT("bHiddenInSceneCapture"), TEXT("False") },
        { TraceMesh, TEXT("bRayTracingFarField"), TEXT("False") },
        { TraceMesh, TEXT("bLumenHeightfield"), TEXT("False") },
        { TraceMesh, TEXT("FirstPersonPrimitiveType"), TEXT("None") },
        { TraceMesh, TEXT("bHasNoStreamableTextures"), TEXT("False") },
        { TraceMesh, TEXT("bStaticWhenNotMoveable"), TEXT("True") },
        { TraceMesh, TEXT("bHasCustomNavigableGeometry"), TEXT("Yes") },
        { TraceMesh, TEXT("HitProxyPriority"), TEXT("HPP_World") },
        { TraceMesh, TEXT("ExcludeForSpecificHLODLevels"), TEXT("") },
        { TraceMesh, TEXT("CanBeCharacterBase"), TEXT("ECB_Yes") },
        { TraceMesh, TEXT("bUseMaxLODAsImposter"), TEXT("False") },
        { TraceMesh, TEXT("bBatchImpostersAsInstances"), TEXT("False") },
        { TraceMesh, TEXT("CanCharacterStepUpOn"), TEXT("ECB_No") },
        { TraceMesh, TEXT("LightingChannels"), TEXT("(bChannel0=True,bChannel1=False,bChannel2=False)") },
        { TraceMesh, TEXT("RayTracingGroupCullingPriority"), TEXT("CP_4_DEFAULT") },
        { TraceMesh, TEXT("CustomDepthStencilWriteMask"), TEXT("ERSM_Default") },
        { TraceMesh, TEXT("ExcludeFromHLODLevels"), TEXT("0") },
        { TraceMesh, TEXT("RayTracingGroupId"), TEXT("-1") },
        { TraceMesh, TEXT("VisibilityId"), TEXT("-1") },
        { TraceMesh, TEXT("CustomDepthStencilValue"), TEXT("0") },
        { TraceMesh, TEXT("CustomPrimitiveData"), TEXT("(Data=)") },
        { TraceMesh, TEXT("TranslucencySortPriority"), TEXT("0") },
        { TraceMesh, TEXT("TranslucencySortDistanceOffset"), TEXT("0.000000") },
        { TraceMesh, TEXT("RuntimeVirtualTextures"), TEXT("") },
        { TraceMesh, TEXT("VirtualTextureLodBias"), TEXT("0") },
        { TraceMesh, TEXT("VirtualTextureCullMips"), TEXT("0") },
        { TraceMesh, TEXT("VirtualTextureMinCoverage"), TEXT("0") },
        { TraceMesh, TEXT("VirtualTextureRenderPassType"), TEXT("Exclusive") },
        { TraceMesh, TEXT("BoundsScale"), TEXT("1.000000") },
        { TraceMesh, TEXT("BodyInstance"), TEXT("(PositionSolverIterationCount=8,VelocitySolverIterationCount=2,ProjectionSolverIterationCount=1,ObjectType=ECC_WorldStatic,CollisionEnabled=QueryOnly,SleepFamily=Normal,DOFMode=Default,bUseCCD=False,bUseMACD=False,bAllowPartialIslandSleep=True,bIgnoreAnalyticCollisions=False,bNotifyRigidBodyCollision=False,bSmoothEdgeCollisions=False,bLockTranslation=True,bLockRotation=True,bLockXTranslation=False,bLockYTranslation=False,bLockZTranslation=False,bLockXRotation=False,bLockYRotation=False,bLockZRotation=False,bOverrideMaxAngularVelocity=False,bOverrideMaxDepenetrationVelocity=False,bOverrideWalkableSlopeOnInstance=False,bOverrideIterationCounts=False,bInterpolateWhenSubStepping=True,bInertiaConditioning=True,bOneWayInteraction=False,bOverrideSolverAsyncDeltaTime=False,SolverAsyncDeltaTime=0.016667,CollisionProfileName=\"Custom\",CollisionResponses=(ResponseArray=((Channel=\"WorldStatic\",Response=ECR_Ignore),(Channel=\"WorldDynamic\",Response=ECR_Ignore),(Channel=\"Pawn\",Response=ECR_Ignore),(Channel=\"PhysicsBody\",Response=ECR_Ignore),(Channel=\"Vehicle\",Response=ECR_Ignore),(Channel=\"Camera\",Response=ECR_Ignore),(Channel=\"Visibility\",Response=ECR_Ignore),(Channel=\"Destructible\",Response=ECR_Ignore),(Channel=\"FluidTrace\"))),MaxDepenetrationVelocity=0.000000,MassInKgOverride=100.000000,LinearDamping=0.010000,AngularDamping=0.000000,CustomDOFPlaneNormal=(X=0.000000,Y=0.000000,Z=0.000000),COMNudge=(X=0.000000,Y=0.000000,Z=0.000000),MassScale=1.000000,GravityGroupIndex=0,InertiaTensorScale=(X=1.000000,Y=1.000000,Z=1.000000),WalkableSlopeOverride=(WalkableSlopeBehavior=WalkableSlope_Default,WalkableSlopeAngle=0.000000),PhysMaterialOverride=None,MaxAngularVelocity=3600.000000,CustomSleepThresholdMultiplier=1.000000,StabilizationThresholdMultiplier=1.000000,PhysicsBlendWeight=0.000000,bSimulatePhysics=False,bOverrideMass=False,bEnableGravity=True,bUpdateKinematicFromSimulation=False,bGyroscopicTorqueEnabled=False,bAutoWeld=True,bStartAwake=True,bGenerateWakeEvents=False,bUpdateMassWhenScaleChanges=True)") },
        { TraceMesh, TEXT("OnComponentHit"), TEXT("()") },
        { TraceMesh, TEXT("OnComponentBeginOverlap"), TEXT("()") },
        { TraceMesh, TEXT("OnComponentEndOverlap"), TEXT("()") },
        { TraceMesh, TEXT("OnComponentWake"), TEXT("()") },
        { TraceMesh, TEXT("OnComponentSleep"), TEXT("()") },
        { TraceMesh, TEXT("OnComponentPhysicsStateChanged"), TEXT("()") },
        { TraceMesh, TEXT("OnBeginCursorOver"), TEXT("()") },
        { TraceMesh, TEXT("OnEndCursorOver"), TEXT("()") },
        { TraceMesh, TEXT("OnClicked"), TEXT("()") },
        { TraceMesh, TEXT("OnReleased"), TEXT("()") },
        { TraceMesh, TEXT("OnInputTouchBegin"), TEXT("()") },
        { TraceMesh, TEXT("OnInputTouchEnd"), TEXT("()") },
        { TraceMesh, TEXT("OnInputTouchEnter"), TEXT("()") },
        { TraceMesh, TEXT("OnInputTouchLeave"), TEXT("()") },
        { TraceMesh, TEXT("LODParentPrimitive"), TEXT("None") },
        { TraceMesh, TEXT("AttachSocketName"), TEXT("None") },
        { TraceMesh, TEXT("RelativeLocation"), TEXT("(X=0.000000,Y=0.000000,Z=0.000000)") },
        { TraceMesh, TEXT("RelativeRotation"), TEXT("(Pitch=0.000000,Yaw=0.000000,Roll=0.000000)") },
        { TraceMesh, TEXT("RelativeScale3D"), TEXT("(X=1.000000,Y=1.000000,Z=1.000000)") },
        { TraceMesh, TEXT("ComponentVelocity"), TEXT("(X=0.000000,Y=0.000000,Z=0.000000)") },
        { TraceMesh, TEXT("bAbsoluteLocation"), TEXT("False") },
        { TraceMesh, TEXT("bAbsoluteRotation"), TEXT("False") },
        { TraceMesh, TEXT("bAbsoluteScale"), TEXT("False") },
        { TraceMesh, TEXT("bVisible"), TEXT("True") },
        { TraceMesh, TEXT("bShouldUpdatePhysicsVolume"), TEXT("False") },
        { TraceMesh, TEXT("bHiddenInGame"), TEXT("False") },
        { TraceMesh, TEXT("bBoundsChangeTriggersStreamingDataRebuild"), TEXT("True") },
        { TraceMesh, TEXT("bUseAttachParentBound"), TEXT("False") },
        { TraceMesh, TEXT("bComputeFastLocalBounds"), TEXT("False") },
        { TraceMesh, TEXT("bComputeBoundsOnceForGame"), TEXT("False") },
        { TraceMesh, TEXT("bComputedBoundsOnceForGame"), TEXT("False") },
        { TraceMesh, TEXT("bIsNotRenderAttachmentRoot"), TEXT("False") },
        { TraceMesh, TEXT("bVisualizeComponent"), TEXT("False") },
        { TraceMesh, TEXT("Mobility"), TEXT("Movable") },
        { TraceMesh, TEXT("DetailMode"), TEXT("DM_Low") },
        { TraceMesh, TEXT("PhysicsVolumeChangedDelegate"), TEXT("()") },
        { TraceMesh, TEXT("PrimaryComponentTick"), TEXT("(TickGroup=TG_DuringPhysics,EndTickGroup=TG_PrePhysics,bTickEvenWhenPaused=False,bCanEverTick=False,bStartWithTickEnabled=True,bAllowTickOnDedicatedServer=True,TickInterval=0.000000)") },
        { TraceMesh, TEXT("ComponentTags"), TEXT("") },
        { TraceMesh, TEXT("AssetUserData"), TEXT("") },
        { TraceMesh, TEXT("AssetUserDataEditorOnly"), TEXT("") },
        { TraceMesh, TEXT("bNetAddressable"), TEXT("False") },
        { TraceMesh, TEXT("bReplicateUsingRegisteredSubObjectList"), TEXT("False") },
        { TraceMesh, TEXT("bReplicates"), TEXT("False") },
        { TraceMesh, TEXT("bCreatedByConstructionScript"), TEXT("False") },
        { TraceMesh, TEXT("bInstanceComponent"), TEXT("False") },
        { TraceMesh, TEXT("bAutoActivate"), TEXT("False") },
        { TraceMesh, TEXT("bEditableWhenInherited"), TEXT("True") },
        { TraceMesh, TEXT("bCanEverAffectNavigation"), TEXT("False") },
        { TraceMesh, TEXT("bIsEditorOnly"), TEXT("False") },
        { TraceMesh, TEXT("bIsVisualizationComponent"), TEXT("False") },
        { TraceMesh, TEXT("bNeedsUCSSerializationIndexEvaluted"), TEXT("False") },
        { TraceMesh, TEXT("OnComponentActivated"), TEXT("()") },
        { TraceMesh, TEXT("OnComponentDeactivated"), TEXT("()") },
        { EditorIcon, TEXT("Elements"), TEXT("((Material=\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/Core/Materials/MI_FluidNinjaLiveLogo_Red.MI_FluidNinjaLiveLogo_Red'\"))") },
        { EditorIcon, TEXT("MinDrawDistance"), TEXT("0.000000") },
        { EditorIcon, TEXT("LDMaxDrawDistance"), TEXT("0.000000") },
        { EditorIcon, TEXT("CachedMaxDrawDistance"), TEXT("0.000000") },
        { EditorIcon, TEXT("DepthPriorityGroup"), TEXT("SDPG_World") },
        { EditorIcon, TEXT("ViewOwnerDepthPriorityGroup"), TEXT("SDPG_World") },
        { EditorIcon, TEXT("IndirectLightingCacheQuality"), TEXT("ILCQ_Point") },
        { EditorIcon, TEXT("LightmapType"), TEXT("Default") },
        { EditorIcon, TEXT("HLODBatchingPolicy"), TEXT("None") },
        { EditorIcon, TEXT("ShadowCacheInvalidationBehavior"), TEXT("Auto") },
        { EditorIcon, TEXT("bEnableAutoLODGeneration"), TEXT("True") },
        { EditorIcon, TEXT("bIsActorTextureStreamingBuiltData"), TEXT("False") },
        { EditorIcon, TEXT("bIsValidTextureStreamingBuiltData"), TEXT("False") },
        { EditorIcon, TEXT("bNeverDistanceCull"), TEXT("False") },
        { EditorIcon, TEXT("bAlwaysCreatePhysicsState"), TEXT("False") },
        { EditorIcon, TEXT("bGenerateOverlapEvents"), TEXT("True") },
        { EditorIcon, TEXT("bMultiBodyOverlap"), TEXT("False") },
        { EditorIcon, TEXT("bTraceComplexOnMove"), TEXT("False") },
        { EditorIcon, TEXT("bReturnMaterialOnMove"), TEXT("False") },
        { EditorIcon, TEXT("bUseViewOwnerDepthPriorityGroup"), TEXT("False") },
        { EditorIcon, TEXT("bAllowCullDistanceVolume"), TEXT("True") },
        { EditorIcon, TEXT("bVisibleInReflectionCaptures"), TEXT("True") },
        { EditorIcon, TEXT("bVisibleInRealTimeSkyCaptures"), TEXT("True") },
        { EditorIcon, TEXT("bVisibleInRayTracing"), TEXT("True") },
        { EditorIcon, TEXT("bRenderInMainPass"), TEXT("True") },
        { EditorIcon, TEXT("bRenderInDepthPass"), TEXT("True") },
        { EditorIcon, TEXT("bReceivesDecals"), TEXT("True") },
        { EditorIcon, TEXT("bHoldout"), TEXT("False") },
        { EditorIcon, TEXT("bOwnerNoSee"), TEXT("False") },
        { EditorIcon, TEXT("bOnlyOwnerSee"), TEXT("False") },
        { EditorIcon, TEXT("bTreatAsBackgroundForOcclusion"), TEXT("False") },
        { EditorIcon, TEXT("bUseAsOccluder"), TEXT("False") },
        { EditorIcon, TEXT("bSelectable"), TEXT("True") },
        { EditorIcon, TEXT("bWantsEditorEffects"), TEXT("False") },
        { EditorIcon, TEXT("bConsiderForActorPlacementWhenHidden"), TEXT("False") },
        { EditorIcon, TEXT("bForceMipStreaming"), TEXT("False") },
        { EditorIcon, TEXT("bHasPerInstanceHitProxies"), TEXT("False") },
        { EditorIcon, TEXT("CastShadow"), TEXT("False") },
        { EditorIcon, TEXT("bEmissiveLightSource"), TEXT("False") },
        { EditorIcon, TEXT("bAffectDynamicIndirectLighting"), TEXT("True") },
        { EditorIcon, TEXT("bAffectIndirectLightingWhileHidden"), TEXT("False") },
        { EditorIcon, TEXT("bAffectDistanceFieldLighting"), TEXT("True") },
        { EditorIcon, TEXT("bCastDynamicShadow"), TEXT("True") },
        { EditorIcon, TEXT("bCastStaticShadow"), TEXT("True") },
        { EditorIcon, TEXT("bCastVolumetricTranslucentShadow"), TEXT("False") },
        { EditorIcon, TEXT("bCastContactShadow"), TEXT("True") },
        { EditorIcon, TEXT("bSelfShadowOnly"), TEXT("False") },
        { EditorIcon, TEXT("bCastFarShadow"), TEXT("False") },
        { EditorIcon, TEXT("bCastInsetShadow"), TEXT("False") },
        { EditorIcon, TEXT("bCastCinematicShadow"), TEXT("False") },
        { EditorIcon, TEXT("bCastHiddenShadow"), TEXT("False") },
        { EditorIcon, TEXT("bCastShadowAsTwoSided"), TEXT("False") },
        { EditorIcon, TEXT("bLightAsIfStatic"), TEXT("False") },
        { EditorIcon, TEXT("bLightAttachmentsAsGroup"), TEXT("False") },
        { EditorIcon, TEXT("bExcludeFromLightAttachmentGroup"), TEXT("False") },
        { EditorIcon, TEXT("bReceiveMobileCSMShadows"), TEXT("False") },
        { EditorIcon, TEXT("bSingleSampleShadowFromStationaryLights"), TEXT("False") },
        { EditorIcon, TEXT("bIgnoreRadialImpulse"), TEXT("False") },
        { EditorIcon, TEXT("bIgnoreRadialForce"), TEXT("False") },
        { EditorIcon, TEXT("bApplyImpulseOnDamage"), TEXT("True") },
        { EditorIcon, TEXT("bReplicatePhysicsToAutonomousProxy"), TEXT("True") },
        { EditorIcon, TEXT("bFillCollisionUnderneathForNavmesh"), TEXT("False") },
        { EditorIcon, TEXT("bRasterizeAsFilledConvexVolume"), TEXT("False") },
        { EditorIcon, TEXT("AlwaysLoadOnClient"), TEXT("True") },
        { EditorIcon, TEXT("AlwaysLoadOnServer"), TEXT("True") },
        { EditorIcon, TEXT("bUseEditorCompositing"), TEXT("False") },
        { EditorIcon, TEXT("bRenderCustomDepth"), TEXT("False") },
        { EditorIcon, TEXT("bVisibleInSceneCaptureOnly"), TEXT("False") },
        { EditorIcon, TEXT("bHiddenInSceneCapture"), TEXT("False") },
        { EditorIcon, TEXT("bRayTracingFarField"), TEXT("False") },
        { EditorIcon, TEXT("bLumenHeightfield"), TEXT("False") },
        { EditorIcon, TEXT("FirstPersonPrimitiveType"), TEXT("None") },
        { EditorIcon, TEXT("bHasNoStreamableTextures"), TEXT("False") },
        { EditorIcon, TEXT("bStaticWhenNotMoveable"), TEXT("True") },
        { EditorIcon, TEXT("bHasCustomNavigableGeometry"), TEXT("No") },
        { EditorIcon, TEXT("HitProxyPriority"), TEXT("HPP_World") },
        { EditorIcon, TEXT("ExcludeForSpecificHLODLevels"), TEXT("") },
        { EditorIcon, TEXT("CanBeCharacterBase"), TEXT("ECB_Yes") },
        { EditorIcon, TEXT("bUseMaxLODAsImposter"), TEXT("False") },
        { EditorIcon, TEXT("bBatchImpostersAsInstances"), TEXT("False") },
        { EditorIcon, TEXT("CanCharacterStepUpOn"), TEXT("ECB_Yes") },
        { EditorIcon, TEXT("LightingChannels"), TEXT("(bChannel0=True,bChannel1=False,bChannel2=False)") },
        { EditorIcon, TEXT("RayTracingGroupCullingPriority"), TEXT("CP_4_DEFAULT") },
        { EditorIcon, TEXT("CustomDepthStencilWriteMask"), TEXT("ERSM_Default") },
        { EditorIcon, TEXT("ExcludeFromHLODLevels"), TEXT("0") },
        { EditorIcon, TEXT("RayTracingGroupId"), TEXT("-1") },
        { EditorIcon, TEXT("VisibilityId"), TEXT("-1") },
        { EditorIcon, TEXT("CustomDepthStencilValue"), TEXT("0") },
        { EditorIcon, TEXT("CustomPrimitiveData"), TEXT("(Data=)") },
        { EditorIcon, TEXT("TranslucencySortPriority"), TEXT("0") },
        { EditorIcon, TEXT("TranslucencySortDistanceOffset"), TEXT("0.000000") },
        { EditorIcon, TEXT("RuntimeVirtualTextures"), TEXT("") },
        { EditorIcon, TEXT("VirtualTextureLodBias"), TEXT("0") },
        { EditorIcon, TEXT("VirtualTextureCullMips"), TEXT("0") },
        { EditorIcon, TEXT("VirtualTextureMinCoverage"), TEXT("0") },
        { EditorIcon, TEXT("VirtualTextureRenderPassType"), TEXT("Exclusive") },
        { EditorIcon, TEXT("BoundsScale"), TEXT("1.000000") },
        { EditorIcon, TEXT("BodyInstance"), TEXT("(PositionSolverIterationCount=8,VelocitySolverIterationCount=2,ProjectionSolverIterationCount=1,ObjectType=ECC_WorldStatic,CollisionEnabled=NoCollision,SleepFamily=Normal,DOFMode=Default,bUseCCD=False,bUseMACD=False,bAllowPartialIslandSleep=True,bIgnoreAnalyticCollisions=False,bNotifyRigidBodyCollision=False,bSmoothEdgeCollisions=False,bLockTranslation=True,bLockRotation=True,bLockXTranslation=False,bLockYTranslation=False,bLockZTranslation=False,bLockXRotation=False,bLockYRotation=False,bLockZRotation=False,bOverrideMaxAngularVelocity=False,bOverrideMaxDepenetrationVelocity=False,bOverrideWalkableSlopeOnInstance=False,bOverrideIterationCounts=False,bInterpolateWhenSubStepping=True,bInertiaConditioning=True,bOneWayInteraction=False,bOverrideSolverAsyncDeltaTime=False,SolverAsyncDeltaTime=0.016667,CollisionProfileName=\"NoCollision\",CollisionResponses=(ResponseArray=((Channel=\"Visibility\",Response=ECR_Ignore),(Channel=\"Camera\",Response=ECR_Ignore))),MaxDepenetrationVelocity=0.000000,MassInKgOverride=100.000000,LinearDamping=0.010000,AngularDamping=0.000000,CustomDOFPlaneNormal=(X=0.000000,Y=0.000000,Z=0.000000),COMNudge=(X=0.000000,Y=0.000000,Z=0.000000),MassScale=1.000000,GravityGroupIndex=0,InertiaTensorScale=(X=1.000000,Y=1.000000,Z=1.000000),WalkableSlopeOverride=(WalkableSlopeBehavior=WalkableSlope_Default,WalkableSlopeAngle=0.000000),PhysMaterialOverride=None,MaxAngularVelocity=3600.000000,CustomSleepThresholdMultiplier=1.000000,StabilizationThresholdMultiplier=1.000000,PhysicsBlendWeight=0.000000,bSimulatePhysics=False,bOverrideMass=False,bEnableGravity=True,bUpdateKinematicFromSimulation=False,bGyroscopicTorqueEnabled=False,bAutoWeld=False,bStartAwake=True,bGenerateWakeEvents=False,bUpdateMassWhenScaleChanges=True)") },
        { EditorIcon, TEXT("OnComponentHit"), TEXT("()") },
        { EditorIcon, TEXT("OnComponentBeginOverlap"), TEXT("()") },
        { EditorIcon, TEXT("OnComponentEndOverlap"), TEXT("()") },
        { EditorIcon, TEXT("OnComponentWake"), TEXT("()") },
        { EditorIcon, TEXT("OnComponentSleep"), TEXT("()") },
        { EditorIcon, TEXT("OnComponentPhysicsStateChanged"), TEXT("()") },
        { EditorIcon, TEXT("OnBeginCursorOver"), TEXT("()") },
        { EditorIcon, TEXT("OnEndCursorOver"), TEXT("()") },
        { EditorIcon, TEXT("OnClicked"), TEXT("()") },
        { EditorIcon, TEXT("OnReleased"), TEXT("()") },
        { EditorIcon, TEXT("OnInputTouchBegin"), TEXT("()") },
        { EditorIcon, TEXT("OnInputTouchEnd"), TEXT("()") },
        { EditorIcon, TEXT("OnInputTouchEnter"), TEXT("()") },
        { EditorIcon, TEXT("OnInputTouchLeave"), TEXT("()") },
        { EditorIcon, TEXT("LODParentPrimitive"), TEXT("None") },
        { EditorIcon, TEXT("AttachSocketName"), TEXT("None") },
        { EditorIcon, TEXT("RelativeLocation"), TEXT("(X=0.000000,Y=25.000000,Z=25.000000)") },
        { EditorIcon, TEXT("RelativeRotation"), TEXT("(Pitch=0.000000,Yaw=0.000000,Roll=0.000000)") },
        { EditorIcon, TEXT("RelativeScale3D"), TEXT("(X=1.000000,Y=1.000000,Z=1.000000)") },
        { EditorIcon, TEXT("ComponentVelocity"), TEXT("(X=0.000000,Y=0.000000,Z=0.000000)") },
        { EditorIcon, TEXT("bAbsoluteLocation"), TEXT("False") },
        { EditorIcon, TEXT("bAbsoluteRotation"), TEXT("False") },
        { EditorIcon, TEXT("bAbsoluteScale"), TEXT("False") },
        { EditorIcon, TEXT("bVisible"), TEXT("True") },
        { EditorIcon, TEXT("bShouldUpdatePhysicsVolume"), TEXT("False") },
        { EditorIcon, TEXT("bHiddenInGame"), TEXT("True") },
        { EditorIcon, TEXT("bBoundsChangeTriggersStreamingDataRebuild"), TEXT("False") },
        { EditorIcon, TEXT("bUseAttachParentBound"), TEXT("False") },
        { EditorIcon, TEXT("bComputeFastLocalBounds"), TEXT("False") },
        { EditorIcon, TEXT("bComputeBoundsOnceForGame"), TEXT("False") },
        { EditorIcon, TEXT("bComputedBoundsOnceForGame"), TEXT("False") },
        { EditorIcon, TEXT("bIsNotRenderAttachmentRoot"), TEXT("False") },
        { EditorIcon, TEXT("bVisualizeComponent"), TEXT("False") },
        { EditorIcon, TEXT("Mobility"), TEXT("Movable") },
        { EditorIcon, TEXT("DetailMode"), TEXT("DM_Low") },
        { EditorIcon, TEXT("PhysicsVolumeChangedDelegate"), TEXT("()") },
        { EditorIcon, TEXT("PrimaryComponentTick"), TEXT("(TickGroup=TG_DuringPhysics,EndTickGroup=TG_PrePhysics,bTickEvenWhenPaused=False,bCanEverTick=False,bStartWithTickEnabled=True,bAllowTickOnDedicatedServer=True,TickInterval=0.000000)") },
        { EditorIcon, TEXT("ComponentTags"), TEXT("") },
        { EditorIcon, TEXT("AssetUserData"), TEXT("") },
        { EditorIcon, TEXT("AssetUserDataEditorOnly"), TEXT("") },
        { EditorIcon, TEXT("bNetAddressable"), TEXT("False") },
        { EditorIcon, TEXT("bReplicateUsingRegisteredSubObjectList"), TEXT("False") },
        { EditorIcon, TEXT("bReplicates"), TEXT("False") },
        { EditorIcon, TEXT("bCreatedByConstructionScript"), TEXT("False") },
        { EditorIcon, TEXT("bInstanceComponent"), TEXT("False") },
        { EditorIcon, TEXT("bAutoActivate"), TEXT("False") },
        { EditorIcon, TEXT("bEditableWhenInherited"), TEXT("True") },
        { EditorIcon, TEXT("bCanEverAffectNavigation"), TEXT("False") },
        { EditorIcon, TEXT("bIsEditorOnly"), TEXT("False") },
        { EditorIcon, TEXT("bIsVisualizationComponent"), TEXT("False") },
        { EditorIcon, TEXT("bNeedsUCSSerializationIndexEvaluted"), TEXT("False") },
        { EditorIcon, TEXT("OnComponentActivated"), TEXT("()") },
        { EditorIcon, TEXT("OnComponentDeactivated"), TEXT("()") },
        { ActivationVolume, TEXT("BoxExtent"), TEXT("(X=50.000000,Y=50.000000,Z=50.000000)") },
        { ActivationVolume, TEXT("AreaClass"), TEXT("/Script/CoreUObject.Class'/Script/NavigationSystem.NavArea_Obstacle'") },
        { ActivationVolume, TEXT("ShapeColor"), TEXT("(B=157,G=149,R=223,A=255)") },
        { ActivationVolume, TEXT("bDrawOnlyIfSelected"), TEXT("False") },
        { ActivationVolume, TEXT("bShouldCollideWhenPlacing"), TEXT("False") },
        { ActivationVolume, TEXT("bDynamicObstacle"), TEXT("False") },
        { ActivationVolume, TEXT("bUseSystemDefaultObstacleAreaClass"), TEXT("False") },
        { ActivationVolume, TEXT("AreaClassOverride"), TEXT("/Script/CoreUObject.Class'/Script/NavigationSystem.NavArea_Obstacle'") },
        { ActivationVolume, TEXT("LineThickness"), TEXT("0.000000") },
        { ActivationVolume, TEXT("MinDrawDistance"), TEXT("0.000000") },
        { ActivationVolume, TEXT("LDMaxDrawDistance"), TEXT("0.000000") },
        { ActivationVolume, TEXT("CachedMaxDrawDistance"), TEXT("0.000000") },
        { ActivationVolume, TEXT("DepthPriorityGroup"), TEXT("SDPG_World") },
        { ActivationVolume, TEXT("ViewOwnerDepthPriorityGroup"), TEXT("SDPG_World") },
        { ActivationVolume, TEXT("IndirectLightingCacheQuality"), TEXT("ILCQ_Point") },
        { ActivationVolume, TEXT("LightmapType"), TEXT("Default") },
        { ActivationVolume, TEXT("HLODBatchingPolicy"), TEXT("None") },
        { ActivationVolume, TEXT("ShadowCacheInvalidationBehavior"), TEXT("Auto") },
        { ActivationVolume, TEXT("bEnableAutoLODGeneration"), TEXT("False") },
        { ActivationVolume, TEXT("bIsActorTextureStreamingBuiltData"), TEXT("False") },
        { ActivationVolume, TEXT("bIsValidTextureStreamingBuiltData"), TEXT("False") },
        { ActivationVolume, TEXT("bNeverDistanceCull"), TEXT("False") },
        { ActivationVolume, TEXT("bAlwaysCreatePhysicsState"), TEXT("False") },
        { ActivationVolume, TEXT("bGenerateOverlapEvents"), TEXT("False") },
        { ActivationVolume, TEXT("bMultiBodyOverlap"), TEXT("False") },
        { ActivationVolume, TEXT("bTraceComplexOnMove"), TEXT("False") },
        { ActivationVolume, TEXT("bReturnMaterialOnMove"), TEXT("False") },
        { ActivationVolume, TEXT("bUseViewOwnerDepthPriorityGroup"), TEXT("False") },
        { ActivationVolume, TEXT("bAllowCullDistanceVolume"), TEXT("True") },
        { ActivationVolume, TEXT("bVisibleInReflectionCaptures"), TEXT("False") },
        { ActivationVolume, TEXT("bVisibleInRealTimeSkyCaptures"), TEXT("True") },
        { ActivationVolume, TEXT("bVisibleInRayTracing"), TEXT("True") },
        { ActivationVolume, TEXT("bRenderInMainPass"), TEXT("False") },
        { ActivationVolume, TEXT("bRenderInDepthPass"), TEXT("True") },
        { ActivationVolume, TEXT("bReceivesDecals"), TEXT("False") },
        { ActivationVolume, TEXT("bHoldout"), TEXT("False") },
        { ActivationVolume, TEXT("bOwnerNoSee"), TEXT("False") },
        { ActivationVolume, TEXT("bOnlyOwnerSee"), TEXT("False") },
        { ActivationVolume, TEXT("bTreatAsBackgroundForOcclusion"), TEXT("False") },
        { ActivationVolume, TEXT("bUseAsOccluder"), TEXT("False") },
        { ActivationVolume, TEXT("bSelectable"), TEXT("True") },
        { ActivationVolume, TEXT("bWantsEditorEffects"), TEXT("False") },
        { ActivationVolume, TEXT("bConsiderForActorPlacementWhenHidden"), TEXT("False") },
        { ActivationVolume, TEXT("bForceMipStreaming"), TEXT("False") },
        { ActivationVolume, TEXT("bHasPerInstanceHitProxies"), TEXT("False") },
        { ActivationVolume, TEXT("CastShadow"), TEXT("False") },
        { ActivationVolume, TEXT("bEmissiveLightSource"), TEXT("False") },
        { ActivationVolume, TEXT("bAffectDynamicIndirectLighting"), TEXT("True") },
        { ActivationVolume, TEXT("bAffectIndirectLightingWhileHidden"), TEXT("False") },
        { ActivationVolume, TEXT("bAffectDistanceFieldLighting"), TEXT("True") },
        { ActivationVolume, TEXT("bCastDynamicShadow"), TEXT("False") },
        { ActivationVolume, TEXT("bCastStaticShadow"), TEXT("True") },
        { ActivationVolume, TEXT("bCastVolumetricTranslucentShadow"), TEXT("False") },
        { ActivationVolume, TEXT("bCastContactShadow"), TEXT("True") },
        { ActivationVolume, TEXT("bSelfShadowOnly"), TEXT("False") },
        { ActivationVolume, TEXT("bCastFarShadow"), TEXT("False") },
        { ActivationVolume, TEXT("bCastInsetShadow"), TEXT("False") },
        { ActivationVolume, TEXT("bCastCinematicShadow"), TEXT("False") },
        { ActivationVolume, TEXT("bCastHiddenShadow"), TEXT("False") },
        { ActivationVolume, TEXT("bCastShadowAsTwoSided"), TEXT("False") },
        { ActivationVolume, TEXT("bLightAsIfStatic"), TEXT("False") },
        { ActivationVolume, TEXT("bLightAttachmentsAsGroup"), TEXT("False") },
        { ActivationVolume, TEXT("bExcludeFromLightAttachmentGroup"), TEXT("True") },
        { ActivationVolume, TEXT("bReceiveMobileCSMShadows"), TEXT("True") },
        { ActivationVolume, TEXT("bSingleSampleShadowFromStationaryLights"), TEXT("False") },
        { ActivationVolume, TEXT("bIgnoreRadialImpulse"), TEXT("False") },
        { ActivationVolume, TEXT("bIgnoreRadialForce"), TEXT("False") },
        { ActivationVolume, TEXT("bApplyImpulseOnDamage"), TEXT("True") },
        { ActivationVolume, TEXT("bReplicatePhysicsToAutonomousProxy"), TEXT("True") },
        { ActivationVolume, TEXT("bFillCollisionUnderneathForNavmesh"), TEXT("False") },
        { ActivationVolume, TEXT("bRasterizeAsFilledConvexVolume"), TEXT("False") },
        { ActivationVolume, TEXT("AlwaysLoadOnClient"), TEXT("True") },
        { ActivationVolume, TEXT("AlwaysLoadOnServer"), TEXT("True") },
        { ActivationVolume, TEXT("bUseEditorCompositing"), TEXT("True") },
        { ActivationVolume, TEXT("bRenderCustomDepth"), TEXT("False") },
        { ActivationVolume, TEXT("bVisibleInSceneCaptureOnly"), TEXT("False") },
        { ActivationVolume, TEXT("bHiddenInSceneCapture"), TEXT("False") },
        { ActivationVolume, TEXT("bRayTracingFarField"), TEXT("False") },
        { ActivationVolume, TEXT("bLumenHeightfield"), TEXT("False") },
        { ActivationVolume, TEXT("FirstPersonPrimitiveType"), TEXT("None") },
        { ActivationVolume, TEXT("bHasNoStreamableTextures"), TEXT("False") },
        { ActivationVolume, TEXT("bStaticWhenNotMoveable"), TEXT("True") },
        { ActivationVolume, TEXT("bHasCustomNavigableGeometry"), TEXT("Yes") },
        { ActivationVolume, TEXT("HitProxyPriority"), TEXT("HPP_World") },
        { ActivationVolume, TEXT("ExcludeForSpecificHLODLevels"), TEXT("") },
        { ActivationVolume, TEXT("CanBeCharacterBase"), TEXT("ECB_Yes") },
        { ActivationVolume, TEXT("bUseMaxLODAsImposter"), TEXT("False") },
        { ActivationVolume, TEXT("bBatchImpostersAsInstances"), TEXT("False") },
        { ActivationVolume, TEXT("CanCharacterStepUpOn"), TEXT("ECB_No") },
        { ActivationVolume, TEXT("LightingChannels"), TEXT("(bChannel0=True,bChannel1=False,bChannel2=False)") },
        { ActivationVolume, TEXT("RayTracingGroupCullingPriority"), TEXT("CP_4_DEFAULT") },
        { ActivationVolume, TEXT("CustomDepthStencilWriteMask"), TEXT("ERSM_Default") },
        { ActivationVolume, TEXT("ExcludeFromHLODLevels"), TEXT("0") },
        { ActivationVolume, TEXT("RayTracingGroupId"), TEXT("-1") },
        { ActivationVolume, TEXT("VisibilityId"), TEXT("-1") },
        { ActivationVolume, TEXT("CustomDepthStencilValue"), TEXT("0") },
        { ActivationVolume, TEXT("CustomPrimitiveData"), TEXT("(Data=)") },
        { ActivationVolume, TEXT("TranslucencySortPriority"), TEXT("0") },
        { ActivationVolume, TEXT("TranslucencySortDistanceOffset"), TEXT("0.000000") },
        { ActivationVolume, TEXT("RuntimeVirtualTextures"), TEXT("") },
        { ActivationVolume, TEXT("VirtualTextureLodBias"), TEXT("0") },
        { ActivationVolume, TEXT("VirtualTextureCullMips"), TEXT("0") },
        { ActivationVolume, TEXT("VirtualTextureMinCoverage"), TEXT("0") },
        { ActivationVolume, TEXT("VirtualTextureRenderPassType"), TEXT("Exclusive") },
        { ActivationVolume, TEXT("BoundsScale"), TEXT("1.000000") },
        { ActivationVolume, TEXT("BodyInstance"), TEXT("(PositionSolverIterationCount=8,VelocitySolverIterationCount=2,ProjectionSolverIterationCount=1,ObjectType=ECC_WorldStatic,CollisionEnabled=QueryOnly,SleepFamily=Normal,DOFMode=Default,bUseCCD=False,bUseMACD=False,bAllowPartialIslandSleep=True,bIgnoreAnalyticCollisions=False,bNotifyRigidBodyCollision=False,bSmoothEdgeCollisions=False,bLockTranslation=True,bLockRotation=True,bLockXTranslation=False,bLockYTranslation=False,bLockZTranslation=False,bLockXRotation=False,bLockYRotation=False,bLockZRotation=False,bOverrideMaxAngularVelocity=False,bOverrideMaxDepenetrationVelocity=False,bOverrideWalkableSlopeOnInstance=False,bOverrideIterationCounts=False,bInterpolateWhenSubStepping=True,bInertiaConditioning=True,bOneWayInteraction=False,bOverrideSolverAsyncDeltaTime=False,SolverAsyncDeltaTime=0.016667,CollisionProfileName=\"Custom\",CollisionResponses=(ResponseArray=((Channel=\"Visibility\",Response=ECR_Ignore),(Channel=\"Camera\",Response=ECR_Ignore),(Channel=\"WorldStatic\",Response=ECR_Ignore),(Channel=\"WorldDynamic\",Response=ECR_Ignore),(Channel=\"Pawn\",Response=ECR_Ignore),(Channel=\"PhysicsBody\",Response=ECR_Ignore),(Channel=\"Vehicle\",Response=ECR_Ignore),(Channel=\"Destructible\",Response=ECR_Ignore))),MaxDepenetrationVelocity=0.000000,MassInKgOverride=100.000000,LinearDamping=0.010000,AngularDamping=0.000000,CustomDOFPlaneNormal=(X=0.000000,Y=0.000000,Z=0.000000),COMNudge=(X=0.000000,Y=0.000000,Z=0.000000),MassScale=1.000000,GravityGroupIndex=0,InertiaTensorScale=(X=1.000000,Y=1.000000,Z=1.000000),WalkableSlopeOverride=(WalkableSlopeBehavior=WalkableSlope_Default,WalkableSlopeAngle=0.000000),PhysMaterialOverride=None,MaxAngularVelocity=3600.000000,CustomSleepThresholdMultiplier=1.000000,StabilizationThresholdMultiplier=1.000000,PhysicsBlendWeight=0.000000,bSimulatePhysics=False,bOverrideMass=False,bEnableGravity=False,bUpdateKinematicFromSimulation=False,bGyroscopicTorqueEnabled=False,bAutoWeld=True,bStartAwake=True,bGenerateWakeEvents=False,bUpdateMassWhenScaleChanges=True)") },
        { ActivationVolume, TEXT("OnComponentHit"), TEXT("()") },
        { ActivationVolume, TEXT("OnComponentBeginOverlap"), TEXT("()") },
        { ActivationVolume, TEXT("OnComponentEndOverlap"), TEXT("()") },
        { ActivationVolume, TEXT("OnComponentWake"), TEXT("()") },
        { ActivationVolume, TEXT("OnComponentSleep"), TEXT("()") },
        { ActivationVolume, TEXT("OnComponentPhysicsStateChanged"), TEXT("()") },
        { ActivationVolume, TEXT("OnBeginCursorOver"), TEXT("()") },
        { ActivationVolume, TEXT("OnEndCursorOver"), TEXT("()") },
        { ActivationVolume, TEXT("OnClicked"), TEXT("()") },
        { ActivationVolume, TEXT("OnReleased"), TEXT("()") },
        { ActivationVolume, TEXT("OnInputTouchBegin"), TEXT("()") },
        { ActivationVolume, TEXT("OnInputTouchEnd"), TEXT("()") },
        { ActivationVolume, TEXT("OnInputTouchEnter"), TEXT("()") },
        { ActivationVolume, TEXT("OnInputTouchLeave"), TEXT("()") },
        { ActivationVolume, TEXT("LODParentPrimitive"), TEXT("None") },
        { ActivationVolume, TEXT("AttachSocketName"), TEXT("None") },
        { ActivationVolume, TEXT("RelativeLocation"), TEXT("(X=0.000000,Y=0.000000,Z=0.000000)") },
        { ActivationVolume, TEXT("RelativeRotation"), TEXT("(Pitch=0.000000,Yaw=0.000000,Roll=0.000000)") },
        { ActivationVolume, TEXT("RelativeScale3D"), TEXT("(X=1.000000,Y=1.000000,Z=1.000000)") },
        { ActivationVolume, TEXT("ComponentVelocity"), TEXT("(X=0.000000,Y=0.000000,Z=0.000000)") },
        { ActivationVolume, TEXT("bAbsoluteLocation"), TEXT("False") },
        { ActivationVolume, TEXT("bAbsoluteRotation"), TEXT("False") },
        { ActivationVolume, TEXT("bAbsoluteScale"), TEXT("False") },
        { ActivationVolume, TEXT("bVisible"), TEXT("True") },
        { ActivationVolume, TEXT("bShouldUpdatePhysicsVolume"), TEXT("False") },
        { ActivationVolume, TEXT("bHiddenInGame"), TEXT("True") },
        { ActivationVolume, TEXT("bBoundsChangeTriggersStreamingDataRebuild"), TEXT("False") },
        { ActivationVolume, TEXT("bUseAttachParentBound"), TEXT("False") },
        { ActivationVolume, TEXT("bComputeFastLocalBounds"), TEXT("False") },
        { ActivationVolume, TEXT("bComputeBoundsOnceForGame"), TEXT("False") },
        { ActivationVolume, TEXT("bComputedBoundsOnceForGame"), TEXT("False") },
        { ActivationVolume, TEXT("bIsNotRenderAttachmentRoot"), TEXT("False") },
        { ActivationVolume, TEXT("bVisualizeComponent"), TEXT("False") },
        { ActivationVolume, TEXT("Mobility"), TEXT("Movable") },
        { ActivationVolume, TEXT("DetailMode"), TEXT("DM_Low") },
        { ActivationVolume, TEXT("PhysicsVolumeChangedDelegate"), TEXT("()") },
        { ActivationVolume, TEXT("PrimaryComponentTick"), TEXT("(TickGroup=TG_DuringPhysics,EndTickGroup=TG_PrePhysics,bTickEvenWhenPaused=False,bCanEverTick=False,bStartWithTickEnabled=True,bAllowTickOnDedicatedServer=True,TickInterval=0.000000)") },
        { ActivationVolume, TEXT("ComponentTags"), TEXT("") },
        { ActivationVolume, TEXT("AssetUserData"), TEXT("") },
        { ActivationVolume, TEXT("AssetUserDataEditorOnly"), TEXT("") },
        { ActivationVolume, TEXT("bNetAddressable"), TEXT("False") },
        { ActivationVolume, TEXT("bReplicateUsingRegisteredSubObjectList"), TEXT("False") },
        { ActivationVolume, TEXT("bReplicates"), TEXT("False") },
        { ActivationVolume, TEXT("bCreatedByConstructionScript"), TEXT("False") },
        { ActivationVolume, TEXT("bInstanceComponent"), TEXT("False") },
        { ActivationVolume, TEXT("bAutoActivate"), TEXT("False") },
        { ActivationVolume, TEXT("bEditableWhenInherited"), TEXT("True") },
        { ActivationVolume, TEXT("bCanEverAffectNavigation"), TEXT("True") },
        { ActivationVolume, TEXT("bIsEditorOnly"), TEXT("False") },
        { ActivationVolume, TEXT("bIsVisualizationComponent"), TEXT("False") },
        { ActivationVolume, TEXT("bNeedsUCSSerializationIndexEvaluted"), TEXT("False") },
        { ActivationVolume, TEXT("OnComponentActivated"), TEXT("()") },
        { ActivationVolume, TEXT("OnComponentDeactivated"), TEXT("()") },
        { InteractionVolume, TEXT("BoxExtent"), TEXT("(X=50.000000,Y=50.000000,Z=1.000000)") },
        { InteractionVolume, TEXT("AreaClass"), TEXT("/Script/CoreUObject.Class'/Script/NavigationSystem.NavArea_Obstacle'") },
        { InteractionVolume, TEXT("ShapeColor"), TEXT("(B=157,G=149,R=223,A=255)") },
        { InteractionVolume, TEXT("bDrawOnlyIfSelected"), TEXT("False") },
        { InteractionVolume, TEXT("bShouldCollideWhenPlacing"), TEXT("False") },
        { InteractionVolume, TEXT("bDynamicObstacle"), TEXT("False") },
        { InteractionVolume, TEXT("bUseSystemDefaultObstacleAreaClass"), TEXT("False") },
        { InteractionVolume, TEXT("AreaClassOverride"), TEXT("/Script/CoreUObject.Class'/Script/NavigationSystem.NavArea_Obstacle'") },
        { InteractionVolume, TEXT("LineThickness"), TEXT("0.000000") },
        { InteractionVolume, TEXT("MinDrawDistance"), TEXT("0.000000") },
        { InteractionVolume, TEXT("LDMaxDrawDistance"), TEXT("0.000000") },
        { InteractionVolume, TEXT("CachedMaxDrawDistance"), TEXT("0.000000") },
        { InteractionVolume, TEXT("DepthPriorityGroup"), TEXT("SDPG_World") },
        { InteractionVolume, TEXT("ViewOwnerDepthPriorityGroup"), TEXT("SDPG_World") },
        { InteractionVolume, TEXT("IndirectLightingCacheQuality"), TEXT("ILCQ_Point") },
        { InteractionVolume, TEXT("LightmapType"), TEXT("Default") },
        { InteractionVolume, TEXT("HLODBatchingPolicy"), TEXT("None") },
        { InteractionVolume, TEXT("ShadowCacheInvalidationBehavior"), TEXT("Auto") },
        { InteractionVolume, TEXT("bEnableAutoLODGeneration"), TEXT("False") },
        { InteractionVolume, TEXT("bIsActorTextureStreamingBuiltData"), TEXT("False") },
        { InteractionVolume, TEXT("bIsValidTextureStreamingBuiltData"), TEXT("False") },
        { InteractionVolume, TEXT("bNeverDistanceCull"), TEXT("False") },
        { InteractionVolume, TEXT("bAlwaysCreatePhysicsState"), TEXT("False") },
        { InteractionVolume, TEXT("bGenerateOverlapEvents"), TEXT("True") },
        { InteractionVolume, TEXT("bMultiBodyOverlap"), TEXT("False") },
        { InteractionVolume, TEXT("bTraceComplexOnMove"), TEXT("False") },
        { InteractionVolume, TEXT("bReturnMaterialOnMove"), TEXT("False") },
        { InteractionVolume, TEXT("bUseViewOwnerDepthPriorityGroup"), TEXT("False") },
        { InteractionVolume, TEXT("bAllowCullDistanceVolume"), TEXT("True") },
        { InteractionVolume, TEXT("bVisibleInReflectionCaptures"), TEXT("False") },
        { InteractionVolume, TEXT("bVisibleInRealTimeSkyCaptures"), TEXT("True") },
        { InteractionVolume, TEXT("bVisibleInRayTracing"), TEXT("True") },
        { InteractionVolume, TEXT("bRenderInMainPass"), TEXT("False") },
        { InteractionVolume, TEXT("bRenderInDepthPass"), TEXT("True") },
        { InteractionVolume, TEXT("bReceivesDecals"), TEXT("False") },
        { InteractionVolume, TEXT("bHoldout"), TEXT("False") },
        { InteractionVolume, TEXT("bOwnerNoSee"), TEXT("False") },
        { InteractionVolume, TEXT("bOnlyOwnerSee"), TEXT("False") },
        { InteractionVolume, TEXT("bTreatAsBackgroundForOcclusion"), TEXT("False") },
        { InteractionVolume, TEXT("bUseAsOccluder"), TEXT("False") },
        { InteractionVolume, TEXT("bSelectable"), TEXT("True") },
        { InteractionVolume, TEXT("bWantsEditorEffects"), TEXT("False") },
        { InteractionVolume, TEXT("bConsiderForActorPlacementWhenHidden"), TEXT("False") },
        { InteractionVolume, TEXT("bForceMipStreaming"), TEXT("False") },
        { InteractionVolume, TEXT("bHasPerInstanceHitProxies"), TEXT("False") },
        { InteractionVolume, TEXT("CastShadow"), TEXT("False") },
        { InteractionVolume, TEXT("bEmissiveLightSource"), TEXT("False") },
        { InteractionVolume, TEXT("bAffectDynamicIndirectLighting"), TEXT("True") },
        { InteractionVolume, TEXT("bAffectIndirectLightingWhileHidden"), TEXT("False") },
        { InteractionVolume, TEXT("bAffectDistanceFieldLighting"), TEXT("True") },
        { InteractionVolume, TEXT("bCastDynamicShadow"), TEXT("False") },
        { InteractionVolume, TEXT("bCastStaticShadow"), TEXT("True") },
        { InteractionVolume, TEXT("bCastVolumetricTranslucentShadow"), TEXT("False") },
        { InteractionVolume, TEXT("bCastContactShadow"), TEXT("True") },
        { InteractionVolume, TEXT("bSelfShadowOnly"), TEXT("False") },
        { InteractionVolume, TEXT("bCastFarShadow"), TEXT("False") },
        { InteractionVolume, TEXT("bCastInsetShadow"), TEXT("False") },
        { InteractionVolume, TEXT("bCastCinematicShadow"), TEXT("False") },
        { InteractionVolume, TEXT("bCastHiddenShadow"), TEXT("False") },
        { InteractionVolume, TEXT("bCastShadowAsTwoSided"), TEXT("False") },
        { InteractionVolume, TEXT("bLightAsIfStatic"), TEXT("False") },
        { InteractionVolume, TEXT("bLightAttachmentsAsGroup"), TEXT("False") },
        { InteractionVolume, TEXT("bExcludeFromLightAttachmentGroup"), TEXT("True") },
        { InteractionVolume, TEXT("bReceiveMobileCSMShadows"), TEXT("True") },
        { InteractionVolume, TEXT("bSingleSampleShadowFromStationaryLights"), TEXT("False") },
        { InteractionVolume, TEXT("bIgnoreRadialImpulse"), TEXT("False") },
        { InteractionVolume, TEXT("bIgnoreRadialForce"), TEXT("False") },
        { InteractionVolume, TEXT("bApplyImpulseOnDamage"), TEXT("True") },
        { InteractionVolume, TEXT("bReplicatePhysicsToAutonomousProxy"), TEXT("True") },
        { InteractionVolume, TEXT("bFillCollisionUnderneathForNavmesh"), TEXT("False") },
        { InteractionVolume, TEXT("bRasterizeAsFilledConvexVolume"), TEXT("False") },
        { InteractionVolume, TEXT("AlwaysLoadOnClient"), TEXT("True") },
        { InteractionVolume, TEXT("AlwaysLoadOnServer"), TEXT("True") },
        { InteractionVolume, TEXT("bUseEditorCompositing"), TEXT("True") },
        { InteractionVolume, TEXT("bRenderCustomDepth"), TEXT("False") },
        { InteractionVolume, TEXT("bVisibleInSceneCaptureOnly"), TEXT("False") },
        { InteractionVolume, TEXT("bHiddenInSceneCapture"), TEXT("False") },
        { InteractionVolume, TEXT("bRayTracingFarField"), TEXT("False") },
        { InteractionVolume, TEXT("bLumenHeightfield"), TEXT("False") },
        { InteractionVolume, TEXT("FirstPersonPrimitiveType"), TEXT("None") },
        { InteractionVolume, TEXT("bHasNoStreamableTextures"), TEXT("False") },
        { InteractionVolume, TEXT("bStaticWhenNotMoveable"), TEXT("True") },
        { InteractionVolume, TEXT("bHasCustomNavigableGeometry"), TEXT("Yes") },
        { InteractionVolume, TEXT("HitProxyPriority"), TEXT("HPP_World") },
        { InteractionVolume, TEXT("ExcludeForSpecificHLODLevels"), TEXT("") },
        { InteractionVolume, TEXT("CanBeCharacterBase"), TEXT("ECB_Yes") },
        { InteractionVolume, TEXT("bUseMaxLODAsImposter"), TEXT("False") },
        { InteractionVolume, TEXT("bBatchImpostersAsInstances"), TEXT("False") },
        { InteractionVolume, TEXT("CanCharacterStepUpOn"), TEXT("ECB_No") },
        { InteractionVolume, TEXT("LightingChannels"), TEXT("(bChannel0=True,bChannel1=False,bChannel2=False)") },
        { InteractionVolume, TEXT("RayTracingGroupCullingPriority"), TEXT("CP_4_DEFAULT") },
        { InteractionVolume, TEXT("CustomDepthStencilWriteMask"), TEXT("ERSM_Default") },
        { InteractionVolume, TEXT("ExcludeFromHLODLevels"), TEXT("0") },
        { InteractionVolume, TEXT("RayTracingGroupId"), TEXT("-1") },
        { InteractionVolume, TEXT("VisibilityId"), TEXT("-1") },
        { InteractionVolume, TEXT("CustomDepthStencilValue"), TEXT("0") },
        { InteractionVolume, TEXT("CustomPrimitiveData"), TEXT("(Data=)") },
        { InteractionVolume, TEXT("TranslucencySortPriority"), TEXT("0") },
        { InteractionVolume, TEXT("TranslucencySortDistanceOffset"), TEXT("0.000000") },
        { InteractionVolume, TEXT("RuntimeVirtualTextures"), TEXT("") },
        { InteractionVolume, TEXT("VirtualTextureLodBias"), TEXT("0") },
        { InteractionVolume, TEXT("VirtualTextureCullMips"), TEXT("0") },
        { InteractionVolume, TEXT("VirtualTextureMinCoverage"), TEXT("0") },
        { InteractionVolume, TEXT("VirtualTextureRenderPassType"), TEXT("Exclusive") },
        { InteractionVolume, TEXT("BoundsScale"), TEXT("1.000000") },
        { InteractionVolume, TEXT("BodyInstance"), TEXT("(PositionSolverIterationCount=8,VelocitySolverIterationCount=2,ProjectionSolverIterationCount=1,ObjectType=ECC_WorldDynamic,CollisionEnabled=QueryAndPhysics,SleepFamily=Normal,DOFMode=Default,bUseCCD=False,bUseMACD=False,bAllowPartialIslandSleep=True,bIgnoreAnalyticCollisions=False,bNotifyRigidBodyCollision=True,bSmoothEdgeCollisions=False,bLockTranslation=True,bLockRotation=True,bLockXTranslation=False,bLockYTranslation=False,bLockZTranslation=False,bLockXRotation=False,bLockYRotation=False,bLockZRotation=False,bOverrideMaxAngularVelocity=False,bOverrideMaxDepenetrationVelocity=False,bOverrideWalkableSlopeOnInstance=False,bOverrideIterationCounts=False,bInterpolateWhenSubStepping=True,bInertiaConditioning=True,bOneWayInteraction=False,bOverrideSolverAsyncDeltaTime=False,SolverAsyncDeltaTime=0.016667,CollisionProfileName=\"Custom\",CollisionResponses=(ResponseArray=((Channel=\"Visibility\",Response=ECR_Ignore),(Channel=\"Camera\",Response=ECR_Ignore),(Channel=\"WorldStatic\",Response=ECR_Overlap),(Channel=\"WorldDynamic\",Response=ECR_Overlap),(Channel=\"Pawn\",Response=ECR_Overlap),(Channel=\"PhysicsBody\",Response=ECR_Overlap),(Channel=\"Vehicle\",Response=ECR_Overlap),(Channel=\"Destructible\",Response=ECR_Overlap))),MaxDepenetrationVelocity=0.000000,MassInKgOverride=100.000000,LinearDamping=0.010000,AngularDamping=0.000000,CustomDOFPlaneNormal=(X=0.000000,Y=0.000000,Z=0.000000),COMNudge=(X=0.000000,Y=0.000000,Z=0.000000),MassScale=1.000000,GravityGroupIndex=0,InertiaTensorScale=(X=1.000000,Y=1.000000,Z=1.000000),WalkableSlopeOverride=(WalkableSlopeBehavior=WalkableSlope_Default,WalkableSlopeAngle=0.000000),PhysMaterialOverride=None,MaxAngularVelocity=3600.000000,CustomSleepThresholdMultiplier=1.000000,StabilizationThresholdMultiplier=1.000000,PhysicsBlendWeight=0.000000,bSimulatePhysics=False,bOverrideMass=False,bEnableGravity=False,bUpdateKinematicFromSimulation=False,bGyroscopicTorqueEnabled=False,bAutoWeld=True,bStartAwake=True,bGenerateWakeEvents=False,bUpdateMassWhenScaleChanges=True)") },
        { InteractionVolume, TEXT("OnComponentHit"), TEXT("()") },
        { InteractionVolume, TEXT("OnComponentBeginOverlap"), TEXT("()") },
        { InteractionVolume, TEXT("OnComponentEndOverlap"), TEXT("()") },
        { InteractionVolume, TEXT("OnComponentWake"), TEXT("()") },
        { InteractionVolume, TEXT("OnComponentSleep"), TEXT("()") },
        { InteractionVolume, TEXT("OnComponentPhysicsStateChanged"), TEXT("()") },
        { InteractionVolume, TEXT("OnBeginCursorOver"), TEXT("()") },
        { InteractionVolume, TEXT("OnEndCursorOver"), TEXT("()") },
        { InteractionVolume, TEXT("OnClicked"), TEXT("()") },
        { InteractionVolume, TEXT("OnReleased"), TEXT("()") },
        { InteractionVolume, TEXT("OnInputTouchBegin"), TEXT("()") },
        { InteractionVolume, TEXT("OnInputTouchEnd"), TEXT("()") },
        { InteractionVolume, TEXT("OnInputTouchEnter"), TEXT("()") },
        { InteractionVolume, TEXT("OnInputTouchLeave"), TEXT("()") },
        { InteractionVolume, TEXT("LODParentPrimitive"), TEXT("None") },
        { InteractionVolume, TEXT("AttachSocketName"), TEXT("None") },
        { InteractionVolume, TEXT("RelativeLocation"), TEXT("(X=0.000000,Y=0.000000,Z=0.000000)") },
        { InteractionVolume, TEXT("RelativeRotation"), TEXT("(Pitch=0.000000,Yaw=0.000000,Roll=0.000000)") },
        { InteractionVolume, TEXT("RelativeScale3D"), TEXT("(X=1.000000,Y=1.000000,Z=1.000000)") },
        { InteractionVolume, TEXT("ComponentVelocity"), TEXT("(X=0.000000,Y=0.000000,Z=0.000000)") },
        { InteractionVolume, TEXT("bAbsoluteLocation"), TEXT("False") },
        { InteractionVolume, TEXT("bAbsoluteRotation"), TEXT("False") },
        { InteractionVolume, TEXT("bAbsoluteScale"), TEXT("False") },
        { InteractionVolume, TEXT("bVisible"), TEXT("True") },
        { InteractionVolume, TEXT("bShouldUpdatePhysicsVolume"), TEXT("False") },
        { InteractionVolume, TEXT("bHiddenInGame"), TEXT("True") },
        { InteractionVolume, TEXT("bBoundsChangeTriggersStreamingDataRebuild"), TEXT("False") },
        { InteractionVolume, TEXT("bUseAttachParentBound"), TEXT("False") },
        { InteractionVolume, TEXT("bComputeFastLocalBounds"), TEXT("False") },
        { InteractionVolume, TEXT("bComputeBoundsOnceForGame"), TEXT("False") },
        { InteractionVolume, TEXT("bComputedBoundsOnceForGame"), TEXT("False") },
        { InteractionVolume, TEXT("bIsNotRenderAttachmentRoot"), TEXT("False") },
        { InteractionVolume, TEXT("bVisualizeComponent"), TEXT("False") },
        { InteractionVolume, TEXT("Mobility"), TEXT("Movable") },
        { InteractionVolume, TEXT("DetailMode"), TEXT("DM_Low") },
        { InteractionVolume, TEXT("PhysicsVolumeChangedDelegate"), TEXT("()") },
        { InteractionVolume, TEXT("PrimaryComponentTick"), TEXT("(TickGroup=TG_DuringPhysics,EndTickGroup=TG_PrePhysics,bTickEvenWhenPaused=False,bCanEverTick=False,bStartWithTickEnabled=True,bAllowTickOnDedicatedServer=True,TickInterval=0.000000)") },
        { InteractionVolume, TEXT("ComponentTags"), TEXT("") },
        { InteractionVolume, TEXT("AssetUserData"), TEXT("") },
        { InteractionVolume, TEXT("AssetUserDataEditorOnly"), TEXT("") },
        { InteractionVolume, TEXT("bNetAddressable"), TEXT("False") },
        { InteractionVolume, TEXT("bReplicateUsingRegisteredSubObjectList"), TEXT("False") },
        { InteractionVolume, TEXT("bReplicates"), TEXT("False") },
        { InteractionVolume, TEXT("bCreatedByConstructionScript"), TEXT("False") },
        { InteractionVolume, TEXT("bInstanceComponent"), TEXT("False") },
        { InteractionVolume, TEXT("bAutoActivate"), TEXT("False") },
        { InteractionVolume, TEXT("bEditableWhenInherited"), TEXT("True") },
        { InteractionVolume, TEXT("bCanEverAffectNavigation"), TEXT("True") },
        { InteractionVolume, TEXT("bIsEditorOnly"), TEXT("False") },
        { InteractionVolume, TEXT("bIsVisualizationComponent"), TEXT("False") },
        { InteractionVolume, TEXT("bNeedsUCSSerializationIndexEvaluted"), TEXT("False") },
        { InteractionVolume, TEXT("OnComponentActivated"), TEXT("()") },
        { InteractionVolume, TEXT("OnComponentDeactivated"), TEXT("()") },
    };
    for (const auto& Entry : Defaults)
    {
        FProperty* P = FindFProperty<FProperty>(Entry.Object->GetClass(), Entry.Name);
        if (Entry.Object == TraceMesh && FCString::Strcmp(Entry.Name, TEXT("StaticMesh")) == 0)
        {
            TraceMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/FluidNinjaLive/NinjaLiveTraceMesh.NinjaLiveTraceMesh")));
            continue;
        }
        if (P && !P->ImportText_Direct(Entry.Value, P->ContainerPtrToValuePtr<void>(Entry.Object), Entry.Object, PPF_None))
            UE_LOG(LogTemp, Warning, TEXT("FluidNinja component default import failed: %s.%s"), *Entry.Object->GetName(), Entry.Name);
    }
    RootComponent = Root;
    TraceMesh->SetupAttachment(Root);
    EditorIcon->SetupAttachment(Root);
    ActivationVolume->SetupAttachment(Root);
    InteractionVolume->SetupAttachment(Root);
    NinjaLiveComponent->TraceMeshComponent = TraceMesh;
    NinjaLiveComponent->ActivationVolume = ActivationVolume;
    NinjaLiveComponent->InteractionVolume = InteractionVolume;
}

void AFluidNinjaCppActor::ApplyContainerSettings()
{
    InteractionVolumeTemplate = UseTraceMeshAsInteractionVolume ? static_cast<UPrimitiveComponent*>(TraceMesh) : InteractionVolume;
    TraceMesh->SetWorldScale3D(TraceMeshSize);
    TraceMesh->SetVisibility(GetWorld() && GetWorld()->IsGameWorld() ? true : ShowTraceMeshInEditor);
    ActivationVolume->SetRelativeScale3D(FVector::OneVector);
    ActivationVolume->SetBoxExtent(ActivationVolumeSize * 50.0, true);
    ActivationVolume->SetGenerateOverlapEvents(SimActivatedByPawnProximity);
    ActivationVolume->SetCollisionEnabled(SimActivatedByPawnProximity ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
    ActivationVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
    ActivationVolume->SetCollisionResponseToChannel(ActivatorType, ECR_Overlap);
    ActivationVolume->SetVisibility(ShowActivationVolumeInEditor);
    InteractionVolume->SetRelativeScale3D(FVector::OneVector);
    InteractionVolume->SetBoxExtent(InteractionVolumeSize * 50.0, true);
    InteractionVolume->SetVisibility(ShowInteractionVolumeInEditor);
    NinjaLiveComponent->DisableComponent = DisableBlueprint;
    NinjaLiveComponent->UserInputBasedInteraction = UserInputBasedInteraction;
    NinjaLiveComponent->OverlapBasedInteraction = OverlapBasedInteraction;
    NinjaLiveComponent->InteractionVolumeIsPresent = !UseTraceMeshAsInteractionVolume;
    NinjaLiveComponent->TraceMeshIsAlsoInteractionVolume = UseTraceMeshAsInteractionVolume;
    NinjaLiveComponent->TraceMeshComponent = TraceMesh;
    NinjaLiveComponent->InteractionVolume = InteractionVolume;
    if (OverrideComponentVariables)
    {
        NinjaLiveComponent->AutoConnectToMemoryPool_IF_Found = AutoConnectToMemoryPool_IF_Found;
        NinjaLiveComponent->OutputMaterialSelected = OutputFilterMaterialIndex;
        NinjaLiveComponent->ShowDebugMessages_LODRuntime = ShowLODdebugMessagesOnScreen;
        NinjaLiveComponent->GlobalBrushScale = GlobalBrushScale;
        NinjaLiveComponent->LOD1_ReduceSimQuality = LOD1_ReduceIterations;
        NinjaLiveComponent->LOD2_ReduceSamplingFPS = LOD2_ReduceSamplingFPS;
        NinjaLiveComponent->MinSamplingFPS = MinSamplingFPS;
        NinjaLiveComponent->LOD_NearBound = LOD_NearBound;
        NinjaLiveComponent->LOD_FarBound = LOD_FarBound;
        NinjaLiveComponent->SingleTargetMode_LEGACY = SingleTargetMode;
    }
}

void AFluidNinjaCppActor::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    ApplyContainerSettings();
}

void AFluidNinjaCppActor::BeginPlay()
{
    ApplyContainerSettings();
    PawnInsideActivationBounds = !SimActivatedByPawnProximity;
    NinjaLiveComponent->PawnInsideActivationBounds = PawnInsideActivationBounds;
    NinjaLiveComponent->ComponentActivatedByPawnProximity = SimActivatedByPawnProximity;
    BeginPlaySupressed = SimActivatedByPawnProximity;
    if (TraceMeshInactiveBehaviour == EFluidNinjaInactiveBehaviour_Enum::NewEnumerator2) TraceMesh->SetVisibility(false);
    else TraceMesh->SetMaterial(0, InactiveGrayMaterial);
    Super::BeginPlay();
    EditorIcon->SetHiddenInGame(true);
    if (!SimActivatedByPawnProximity) CaptureInitialOverlaps();
}

void AFluidNinjaCppActor::CaptureInitialOverlaps()
{
    if (InitialOverlapQueried || InitialOverlapPending) return;
    if (!NinjaLiveComponent->TraceChannelsSet)
    {
        InitialOverlapPending = true;
        UKismetSystemLibrary::Delay(this, 0.01f, FLatentActionInfo(0, 12003, TEXT("CompleteInitialOverlapQuery"), this));
        return;
    }
    InteractionVolumeTemplate = UseTraceMeshAsInteractionVolume ? static_cast<UPrimitiveComponent*>(TraceMesh) : InteractionVolume;
    UPrimitiveComponent* Volume = InteractionVolumeTemplate;
    // Replay excludes sibling simulation actors before the physics query, not
    // only while consuming its results. Preserve the authored tagged-first pass.
    TArray<AActor*> SimulationActors;
    UGameplayStatics::GetAllActorsOfClass(this, AFluidNinjaCppActor::StaticClass(), SimulationActors);
    SimulationActors.Remove(this);
    TArray<AActor*> IgnoredActors = ExcludeSpecificActorsFromOverlap;
    for (AActor* Actor : SimulationActors) IgnoredActors.AddUnique(Actor);
    TArray<UPrimitiveComponent*> Current;
    Volume->GetOverlappingComponents(Current);
    for (UPrimitiveComponent* Part : Current)
        if (Part && Part->ComponentHasTag(TrackActorPrimitiveComponentsWithTag)) OrderedOverlapComponents.AddUnique(Part);
    TArray<UPrimitiveComponent*> Initial;
    UKismetSystemLibrary::ComponentOverlapComponents(Volume, Volume->GetComponentTransform(), OverlapFilterInclusiveObjType, nullptr, IgnoredActors, Initial);
    Initial.Remove(ActivationVolume);
    Initial.Remove(TraceMesh);
    if (FParse::Param(FCommandLine::Get(), TEXT("FluidNinjaStartupTimeline")))
    {
        FString Objects;
        for (UPrimitiveComponent* Part : Initial)
            if (Part) Objects += GetNameSafe(Part->GetOwner()) + TEXT("/") + Part->GetName() + TEXT(";");
        UE_LOG(LogTemp, Display, TEXT("NATIVE INITIAL QUERY time=%.6f sim=%s channels=%d objects=%s"), GetWorld()->GetTimeSeconds(), *GetName(), NinjaLiveComponent->TraceChannelsSet, *Objects);
    }
    for (UPrimitiveComponent* Part : Initial)
        if (Part)
        {
            OrderedOverlapComponents.AddUnique(Part);
            if (!Part->GetGenerateOverlapEvents()) InitialNonEventOverlaps.Add(Part);
        }
    InitialOverlapQueried = true;
    if (BoundInteractionVolume.IsValid() && BoundInteractionVolume.Get() != Volume)
    {
        BoundInteractionVolume->OnComponentBeginOverlap.RemoveDynamic(this, &AFluidNinjaCppActor::BeginInteractionOverlap);
        BoundInteractionVolume->OnComponentEndOverlap.RemoveDynamic(this, &AFluidNinjaCppActor::EndInteractionOverlap);
    }
    BoundInteractionVolume = Volume;
    Volume->OnComponentBeginOverlap.AddUniqueDynamic(this, &AFluidNinjaCppActor::BeginInteractionOverlap);
    Volume->OnComponentEndOverlap.AddUniqueDynamic(this, &AFluidNinjaCppActor::EndInteractionOverlap);
    ConfigureInteractionCollision(0);
}

void AFluidNinjaCppActor::ConfigureInteractionCollision(int32 Linkage)
{
    // InitialOverlapCheck waits for the component's channel discovery before
    // BeginOverlapDetection applies this UE5 filter. Replays are synchronous.
    if (!NinjaLiveComponent->TraceChannelsSet)
    {
        UKismetSystemLibrary::Delay(this, 0.01f, FLatentActionInfo(0, 12002, TEXT("ConfigureInteractionCollision"), this));
        return;
    }
    ApplyInteractionCollisionResponses();
}

void AFluidNinjaCppActor::CompleteInitialOverlapQuery(int32 Linkage)
{
    InitialOverlapPending = false;
    CaptureInitialOverlaps();
}

void AFluidNinjaCppActor::ApplyInteractionCollisionResponses()
{
    if (!InteractionVolumeTemplate || !NinjaLiveComponent ||
        (NinjaLiveComponent->QuantizerStepSize <= 0 && int32(NinjaLiveComponent->MovementIsLockedOnThisAxis) == 4)) return;
    // Preserve the original execution order and leave included/custom channels
    // untouched. This is not a reset to a synthesized collision profile.
    const ECollisionChannel Channels[] = {ECC_Destructible, ECC_Vehicle, ECC_PhysicsBody, ECC_Pawn, ECC_WorldDynamic, ECC_WorldStatic};
    for (ECollisionChannel Channel : Channels)
        if (!OverlapFilterInclusiveObjType.Contains(UEngineTypes::ConvertToObjectType(Channel)))
            InteractionVolumeTemplate->SetCollisionResponseToChannel(Channel, ECR_Ignore);
}

void AFluidNinjaCppActor::BeginInteractionOverlap(UPrimitiveComponent* Overlapped, AActor* OtherActor, UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool FromSweep, const FHitResult& Sweep)
{
    if (!OtherActor || OtherActor == this || !OtherComponent || ExcludeSpecificActorsFromOverlap.Contains(OtherActor) || OtherActor->IsA<AFluidNinjaCppActor>()) return;
    OrderedOverlapComponents.AddUnique(OtherComponent);
}

void AFluidNinjaCppActor::EndInteractionOverlap(UPrimitiveComponent* Overlapped, AActor* OtherActor, UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex)
{
    if (!OtherComponent || (ForceTrackObjectsWithNocollisionFlag && OtherComponent->GetCollisionEnabled() == ECollisionEnabled::NoCollision)) return;
    OrderedOverlapComponents.Remove(OtherComponent);
    InitialNonEventOverlaps.Remove(OtherComponent);
    if (OtherComponent->GetCollisionObjectType() == ECC_Pawn)
        for (auto It = SkeletalTracksClearedByReplay.CreateIterator(); It; ++It)
            if (!It->IsValid() || It->Get()->GetOwner() == OtherActor) It.RemoveCurrent();
}

void AFluidNinjaCppActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (BoundInteractionVolume.IsValid())
    {
        BoundInteractionVolume->OnComponentBeginOverlap.RemoveDynamic(this, &AFluidNinjaCppActor::BeginInteractionOverlap);
        BoundInteractionVolume->OnComponentEndOverlap.RemoveDynamic(this, &AFluidNinjaCppActor::EndInteractionOverlap);
    }
    BoundInteractionVolume.Reset();
    Super::EndPlay(EndPlayReason);
}

void AFluidNinjaCppActor::UpdateProximity(int32 Linkage)
{
    AActor* Target = Activator ? Activator : UGameplayStatics::GetPlayerPawn(this, 0);
    const bool Inside = !SimActivatedByPawnProximity || (Target && ActivationVolume->IsOverlappingActor(Target));
    if (Inside == PawnInsideActivationBounds) return;
    PawnInsideActivationBounds = Inside;
    NinjaLiveComponent->PawnInsideActivationBounds = Inside;
    if (Inside)
    {
        const bool ChannelsAlreadyInitialized = NinjaLiveComponent->TraceChannelsSet;
        TraceMesh->SetWorldScale3D(TraceMeshSize);
        InteractionVolume->SetBoxExtent(InteractionVolumeSize * 50.0, true);
        UserTrackHistory.Reset(); OverlapTrackIds.Reset(); InitialNonEventOverlaps.Reset(); OrderedOverlapComponents.Reset(); InitialOverlapQueried = false;
        CaptureInitialOverlaps();
        SkeletalTracksClearedByReplay.Reset();
        // On replay, InitialOverlapCheck runs synchronously if channels already
        // exist. Component RePlay then clears its TempArray bone lists AFTER
        // the actor populated them. First activation takes the delayed path and
        // populates the lists after initialization instead. Keep the registered
        // empty tracks until an actual departure/re-entry can rebuild them.
        if (ChannelsAlreadyInitialized)
            for (const TWeakObjectPtr<UPrimitiveComponent>& Part : OrderedOverlapComponents)
                if (Part.IsValid() && Part->GetOwner() && Part->GetOwner() != this)
                {
                    const bool PawnAccepted = Part->GetCollisionObjectType() == ECC_Pawn && OverlapFilterInclusiveObjType.Contains(UEngineTypes::ConvertToObjectType(ECC_Pawn));
                    TArray<USkeletalMeshComponent*> Meshes; Part->GetOwner()->GetComponents(Meshes);
                    for (USkeletalMeshComponent* Mesh : Meshes)
                        if (PawnAccepted || (!TrackActorSkeletalMeshComponentsWithTag.IsNone() && Mesh->ComponentHasTag(TrackActorSkeletalMeshComponentsWithTag))) SkeletalTracksClearedByReplay.Add(Mesh);
                }
        OwnerRePlayEvent.Broadcast();
        NinjaLiveComponent->InitializeSimulation();
        NinjaLiveComponent->ComponentRePlayEvent.Broadcast();
    }
    else
    {
        if (TraceMeshInactiveBehaviour == EFluidNinjaInactiveBehaviour_Enum::NewEnumerator0 && NinjaLiveComponent->MI_CompositeAndGradient && NinjaLiveComponent->MI_Output)
        {
            RT_DensityPreview = UKismetRenderingLibrary::CreateRenderTarget2D(this, 64, 64, RTF_RGBA16f);
            UKismetRenderingLibrary::DrawMaterialToRenderTarget(this, RT_DensityPreview, NinjaLiveComponent->MI_CompositeAndGradient);
            NinjaLiveComponent->MI_Output->SetTextureParameterValue(TEXT("DensityBuffer"), RT_DensityPreview);
        }
        NinjaLiveComponent->ComponentShutdownEvent.Broadcast();
    }
    if (TraceMeshInactiveBehaviour == EFluidNinjaInactiveBehaviour_Enum::NewEnumerator2) TraceMesh->SetVisibility(Inside);
    if (TraceMeshInactiveBehaviour == EFluidNinjaInactiveBehaviour_Enum::NewEnumerator1)
        TraceMesh->SetMaterial(0, Inside ? static_cast<UMaterialInterface*>(NinjaLiveComponent->MI_Output) : InactiveGrayMaterial);
    if (!Inside) { UserTrackHistory.Reset(); OverlapTrackIds.Reset(); InitialNonEventOverlaps.Reset(); OrderedOverlapComponents.Reset(); InitialOverlapQueried = false; }
}

void AFluidNinjaCppActor::Tick(float DeltaTime)
{
    // Original Event Tick calls a non-retriggerable Delay before latent actions tick.
    if (!DisableBlueprint && SimActivatedByPawnProximity)
        UKismetSystemLibrary::Delay(this, ActivatorProximityCheckFrequency, FLatentActionInfo(0, 12001, TEXT("UpdateProximity"), this));
    Super::Tick(DeltaTime);
    if (!GetClass()->HasAnyClassFlags(CLASS_CompiledFromBlueprint))
        GetWorld()->GetLatentActionManager().ProcessLatentActions(this, GetWorld()->GetDeltaSeconds());
}

void AFluidNinjaCppActor::GatherSimulationInputs()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(FluidNinja_GatherSimulationInputs);
    CSV_SCOPED_TIMING_STAT(FluidNinjaOptimization, GatherSimulationInputsMs);
    FFluidNinjaTraceQueryScope QueryScope(NinjaLiveComponent);
    if (DisableBlueprint || !NinjaLiveComponent) return;
    if (NinjaLiveComponent->TickBlocker) return;
    if (!NinjaLiveComponent->InitDone) return;
    if (NinjaLiveComponent->PauseSimWhenNotVisible && !WasRecentlyRendered(NinjaLiveComponent->WaitBeforePause)) return;
    NinjaLiveComponent->BeginActorInputCollection();
    // Original BrushSizeCoEff: half the preset size times inverse trace-size factor.
    const double BaseRadiusUV = NinjaLiveComponent->BrushSize * NinjaLiveComponent->TraceMeshSizeCoeff * 0.5;
    APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
    TMap<int32, FVector2D> CurrentUserTracks;
    auto PaintHit = [&](FHitResult Hit, int32 Track)
    {
        if (Hit.GetComponent() != TraceMesh) return;
        // FindCollisionUV is the source Blueprint's mapping; XY bounds assumptions
        // are wrong for rotated/flipped UVs and user-supplied trace meshes.
        FCollisionQueryParams Query(SCENE_QUERY_STAT(FluidNinjaUserInput), true);
        Query.bReturnFaceIndex = true;
        const FVector RayStart = Hit.TraceStart, RayEnd = Hit.TraceEnd;
        if (!GetWorld()->LineTraceSingleByChannel(Hit, RayStart, RayEnd, NinjaLiveComponent->CollisionChannel, Query) || Hit.GetComponent() != TraceMesh) return;
        FVector2D UV;
        if (!UGameplayStatics::FindCollisionUV(Hit, 0, UV)) return;
        const FVector2D* Last = UserTrackHistory.Find(Track);
        const double RadiusUV = NinjaLiveComponent->BrushSize * NinjaLiveComponent->TraceMeshSizeCoeff * 0.5 * NinjaLiveComponent->UserInputBrushScale;
        NinjaLiveComponent->InjectTrackedLineUV(Last ? *Last : UV, UV, RadiusUV, NinjaLiveComponent->BrushStrength, Track);
        CurrentUserTracks.Add(Track, UV);
    };
    if (PC && UserInputBasedInteraction == EFluidNinjaUserInput_Enum::NewEnumerator1 && PC->IsInputKeyDown(EKeys::LeftMouseButton))
    {
        FHitResult Hit;
        if (PC->GetHitResultUnderCursorByChannel(NinjaLiveComponent->TraceChannel, true, Hit)) PaintHit(Hit, 1);
    }
    if (PC && (UserInputBasedInteraction == EFluidNinjaUserInput_Enum::NewEnumerator2 || UserInputBasedInteraction == EFluidNinjaUserInput_Enum::NewEnumerator4))
        for (int32 Finger = 0; Finger < (UserInputBasedInteraction == EFluidNinjaUserInput_Enum::NewEnumerator4 ? 10 : 1); ++Finger)
        {
            FHitResult Hit;
            if (PC->GetHitResultUnderFingerByChannel(ETouchIndex::Type(Finger), NinjaLiveComponent->TraceChannel, true, Hit)) PaintHit(Hit, Finger + 2);
        }
    UserTrackHistory = MoveTemp(CurrentUserTracks);
    NinjaLiveComponent->HitValid = !UserTrackHistory.IsEmpty();
    if (OverlapBasedInteraction)
    {
        TArray<UPrimitiveComponent*> Overlaps;
        UPrimitiveComponent* Volume = UseTraceMeshAsInteractionVolume ? static_cast<UPrimitiveComponent*>(TraceMesh) : InteractionVolume;
        if (!InitialOverlapQueried)
        {
            CaptureInitialOverlaps();
        }
        // The source keeps an event-maintained list even between sampling ticks.
        // Rebuilding it from GetOverlappingComponents loses within-frame events
        // and removes NoCollision tracks that EndOverlap intentionally retains.
        OrderedOverlapComponents.RemoveAll([](const TWeakObjectPtr<UPrimitiveComponent>& Part) { return !Part.IsValid(); });
        for (const TWeakObjectPtr<UPrimitiveComponent>& Part : OrderedOverlapComponents) Overlaps.Add(Part.Get());
        if (ForceTrackObjectsWithNocollisionFlag)
        {
            TArray<AActor*> Actors; Volume->GetOverlappingActors(Actors);
            for (AActor* Actor : Actors)
            {
                TArray<UPrimitiveComponent*> Parts; Actor->GetComponents(Parts);
                for (UPrimitiveComponent* Part : Parts)
                    if (Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision && Part->Bounds.GetBox().Intersect(Volume->Bounds.GetBox())) Overlaps.AddUnique(Part);
            }
        }
        // Pawn-channel overlaps select the owner's skeletal components. The source
        // does not paint the pawn capsule, nor require each bone to overlap separately.
        TArray<UPrimitiveComponent*> TrackedPrimitives;
        TArray<UPrimitiveComponent*> TrackedSkeletal;
        for (UPrimitiveComponent* Part : Overlaps)
        {
            if (!Part || Part->GetOwner() == this || ExcludeSpecificActorsFromOverlap.Contains(Part->GetOwner())) continue;
            // A character may own its own canvas and still interact with this
            // world-space simulation. Only other simulation actors are excluded.
            if (Part->GetOwner()->IsA<AFluidNinjaCppActor>()) continue;
            const bool PrimitiveTagged = !TrackActorPrimitiveComponentsWithTag.IsNone() && Part->ComponentHasTag(TrackActorPrimitiveComponentsWithTag);
            TArray<USkeletalMeshComponent*> Meshes; Part->GetOwner()->GetComponents(Meshes);
            TArray<USkeletalMeshComponent*> TaggedMeshes;
            for (USkeletalMeshComponent* Mesh : Meshes)
                if (!TrackActorSkeletalMeshComponentsWithTag.IsNone() && Mesh->ComponentHasTag(TrackActorSkeletalMeshComponentsWithTag)) TaggedMeshes.Add(Mesh);
            const bool AcceptedType = OverlapFilterInclusiveObjType.Contains(UEngineTypes::ConvertToObjectType(Part->GetCollisionObjectType()));
            if (!PrimitiveTagged && (!TaggedMeshes.IsEmpty() || (AcceptedType && Part->GetCollisionObjectType() == ECC_Pawn)))
            {
                for (USkeletalMeshComponent* Mesh : TaggedMeshes.IsEmpty() ? Meshes : TaggedMeshes) TrackedSkeletal.AddUnique(Mesh);
            }
            else if ((PrimitiveTagged || AcceptedType) &&
                (!AutoExcludeLargeOverlappingObjects || Part->Bounds.BoxExtent.GetMax() < Volume->Bounds.BoxExtent.GetMax())) TrackedPrimitives.AddUnique(Part);
        }
        Overlaps = MoveTemp(TrackedPrimitives);
        for (auto It = SkeletalTracksClearedByReplay.CreateIterator(); It; ++It)
            if (!It->IsValid() || !TrackedSkeletal.Contains(It->Get())) It.RemoveCurrent();
        TrackedSkeletal.RemoveAll([&](UPrimitiveComponent* Part) { return SkeletalTracksClearedByReplay.Contains(Cast<USkeletalMeshComponent>(Part)); });
        Overlaps.Append(TrackedSkeletal);
        TMap<FString, int32> ActiveTrackIds;
        for (UPrimitiveComponent* P : Overlaps)
        {
            if (!P || P->GetOwner() == this || ExcludeSpecificActorsFromOverlap.Contains(P->GetOwner())) continue;
            USkeletalMeshComponent* Skeletal = Cast<USkeletalMeshComponent>(P);
            const bool Tagged = Skeletal ? (!TrackActorSkeletalMeshComponentsWithTag.IsNone() && P->ComponentHasTag(TrackActorSkeletalMeshComponentsWithTag)) : (!TrackActorPrimitiveComponentsWithTag.IsNone() && P->ComponentHasTag(TrackActorPrimitiveComponentsWithTag));
            if (!Skeletal && !Tagged && !OverlapFilterInclusiveObjType.Contains(UEngineTypes::ConvertToObjectType(P->GetCollisionObjectType()))) continue;
            auto Inject = [&](FName Bone, FVector Position, double ScaleCoefficient)
            {
                const FString Key = FString::FromInt(P->GetUniqueID()) + TEXT(":") + Bone.ToString();
                const int32* PreviousId = OverlapTrackIds.Find(Key);
                const int32 Id = PreviousId ? *PreviousId : NextOverlapTrackId++;
                ActiveTrackIds.Add(Key, Id);
                FVector Velocity = P->GetPhysicsLinearVelocity(Bone);
                if (Skeletal && Velocity.IsZero()) Velocity = P->GetOwner()->GetVelocity();
                const double DebugTime = GetWorld()->GetTimeSeconds();
                if (FParse::Param(FCommandLine::Get(), TEXT("FluidNinjaTraceTrackOwners")) &&
                    ((DebugTime >= 3.45 && DebugTime <= 3.55) || (DebugTime >= 9.45 && DebugTime <= 9.55)))
                    UE_LOG(LogTemp, Display, TEXT("NATIVE TRACK time=%.6f sim=%s owner=%s component=%s bone=%s position=%s velocity=%s"), DebugTime, *GetName(), *GetNameSafe(P->GetOwner()), *P->GetName(), *Bone.ToString(), *Position.ToString(), *Velocity.ToString());
                NinjaLiveComponent->InjectTrackedWorldPoint(Position, Velocity, BaseRadiusUV * ScaleCoefficient, NinjaLiveComponent->BrushStrength, Id, !Skeletal && P->GetClass() == UStaticMeshComponent::StaticClass());
            };
            if (Skeletal)
            {
                for (int32 BoneIndex = 0; BoneIndex < Skeletal->GetNumBones(); ++BoneIndex)
                {
                    const FName Bone = Skeletal->GetBoneName(BoneIndex);
                    bool Included = OverlapFilterInclusiveBoneNameExact.Contains(Bone);
                    if (OverlapFilterInclusiveBoneNameExact.IsEmpty())
                    {
                        Included = OverlapFilterInclusiveBoneNamePartial.IsEmpty();
                        for (const FString& Partial : OverlapFilterInclusiveBoneNamePartial) Included |= Bone.ToString().Contains(Partial);
                    }
                    if (!Included) continue;
                    const FVector Position = Skeletal->GetBoneLocation(Bone);
                    const double Coefficient = NinjaLiveComponent->BrushScaledByInteractingObjSize ? FVector::Distance(Position, Skeletal->GetBoneLocation(Skeletal->GetParentBone(Bone))) * 0.01 * NinjaLiveComponent->SkeletalMeshBrushScale : 1.0;
                    Inject(Bone, Position, Coefficient);
                }
            }
            else
            {
                const FVector Size = NinjaLiveComponent->UseObjBoundsInsteadOfSize ? P->Bounds.BoxExtent : P->GetComponentScale() * 50.0;
                const double Coefficient = NinjaLiveComponent->BrushScaledByInteractingObjSize ? Size.GetMin() * 0.01 * NinjaLiveComponent->PrimitiveObjBrushScale : 1.0;
                Inject(NAME_None, P->GetComponentLocation(), Coefficient);
            }
        }
        OverlapTrackIds = MoveTemp(ActiveTrackIds);
    }
}
