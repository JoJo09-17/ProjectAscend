#include "FluidNinjaOriginalComponentParameters.h"
#include "UObject/UnrealType.h"

UFluidNinjaOriginalComponentParameters::UFluidNinjaOriginalComponentParameters()
{
    // ExportText values retain original precision, arrays and asset references.
    static const struct { const TCHAR* Name; const TCHAR* Text; } Defaults[] =
    {
        { TEXT("ComponentActivatedByPawnProximity"), TEXT("False") },
        { TEXT("DisableComponent"), TEXT("False") },
        { TEXT("BeginPlaySupressed"), TEXT("False") },
        { TEXT("InitDone"), TEXT("False") },
        { TEXT("MaterialInstacesDone"), TEXT("False") },
        { TEXT("AutoConnectToMemoryPool_IF_Found"), TEXT("False") },
        { TEXT("MemPoolManagerDetected"), TEXT("False") },
        { TEXT("PoolManagerOverridesLocalSettings"), TEXT("True") },
        { TEXT("ResolutionX"), TEXT("256") },
        { TEXT("ResolutionY"), TEXT("256") },
        { TEXT("PreferredTraceChannelName"), TEXT("FluidTrace") },
        { TEXT("TraceChannel"), TEXT("TraceTypeQuery3") },
        { TEXT("CollisionChannel"), TEXT("ECC_GameTraceChannel1") },
        { TEXT("TraceChannelsSet"), TEXT("False") },
        { TEXT("SimPrecision"), TEXT("NewEnumerator2") },
        { TEXT("UsePressureSolver1__DefaultIs2_"), TEXT("False") },
        { TEXT("PressureSolver1_MaxIterations"), TEXT("5") },
        { TEXT("PressureSolver2_MaxIterations"), TEXT("1") },
        { TEXT("PressureSolver2_KernelReduction"), TEXT("1.000000") },
        { TEXT("MaxSamplingFPS"), TEXT("60") },
        { TEXT("MinSamplingFPS"), TEXT("30") },
        { TEXT("HalfResPressureAndDivergenceBuffers"), TEXT("False") },
        { TEXT("ShowDebugMessages_TraceChannels"), TEXT("True") },
        { TEXT("ShowDebugMessages_MemoryManagement"), TEXT("False") },
        { TEXT("ShowDebugMessages_CollisionAndTracing"), TEXT("False") },
        { TEXT("ShowDebugMessages_LODInitial"), TEXT("False") },
        { TEXT("ShowDebugMessages_LODRuntime"), TEXT("False") },
        { TEXT("ShowDebugMessages_InterfaceControl"), TEXT("False") },
        { TEXT("ShowDebugMessages_RenderTargetExport"), TEXT("False") },
        { TEXT("ShowDebugMessages_NumberOfTrackedObjects"), TEXT("False") },
        { TEXT("ShowWarning_NumberOfBonesToTrack"), TEXT("True") },
        { TEXT("VisualizeCustomTraceSource"), TEXT("False") },
        { TEXT("SaveDebugMessagesToDefaultLog"), TEXT("False") },
        { TEXT("DebugMessagesLifetime"), TEXT("4.000000") },
        { TEXT("TraceMeshComponent"), TEXT("None") },
        { TEXT("SamplingFPS"), TEXT("80") },
        { TEXT("TickRateCustom"), TEXT("0.016000") },
        { TEXT("LOD1_ReduceSimQuality"), TEXT("False") },
        { TEXT("LOD2_ReduceSamplingFPS"), TEXT("False") },
        { TEXT("LOD_NearBound"), TEXT("2000.000000") },
        { TEXT("LOD_FarBound"), TEXT("5000.000000") },
        { TEXT("LOD_Steps"), TEXT("5") },
        { TEXT("LOD_StepRange"), TEXT("300.000000") },
        { TEXT("LOD_StepsArray"), TEXT("") },
        { TEXT("SimPrecisionIndex"), TEXT("0") },
        { TEXT("MemConsumption"), TEXT("0.000000") },
        { TEXT("MapLengthTmp"), TEXT("0") },
        { TEXT("InactiveGrayMaterial"), TEXT("/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/Core/Materials/MI_FluidNinjaLive_TraceMesh_Inactive.MI_FluidNinjaLive_TraceMesh_Inactive'") },
        { TEXT("PawnInsideActivationBounds"), TEXT("False") },
        { TEXT("LoadedDataTable"), TEXT("None") },
        { TEXT("LoadedDataTablePath"), TEXT("") },
        { TEXT("PresetMap"), TEXT("()") },
        { TEXT("ActualPreset"), TEXT("") },
        { TEXT("DefaultPreset"), TEXT("None") },
        { TEXT("PresetSearchPaths"), TEXT("(\"/Game/FluidNinjaLive\")") },
        { TEXT("PresetNameFilterCriteria"), TEXT("NinjaLive") },
        { TEXT("TraceMeshInvisible"), TEXT("False") },
        { TEXT("OutputMaterialSelected"), TEXT("1") },
        { TEXT("OutputMaterials"), TEXT("(\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/OutputMaterials/Instance_Buffers/MI_DensityBuffer_Red.MI_DensityBuffer_Red'\",\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/OutputMaterials/Instance_Buffers/MI_DensityBuffer_Translucent.MI_DensityBuffer_Translucent'\",\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/OutputMaterials/Instance_Buffers/MI_VelocityBuffer.MI_VelocityBuffer'\",\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/OutputMaterials/Instance_Buffers/MI_PressureBuffer.MI_PressureBuffer'\",\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/OutputMaterials/Instance_Buffers/MI_PaintDensityBuffer.MI_PaintDensityBuffer'\",\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/OutputMaterials/Instance_Buffers/MI_PaintVelocityBuffer.MI_PaintVelocityBuffer'\",\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/OutputMaterials/Instance_Buffers/MI_DensityBuffer_RndColors_v1.MI_DensityBuffer_RndColors_v1'\",\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/OutputMaterials/Instance_Buffers/MI_DensityBuffer_RndColors_Translucent_v1.MI_DensityBuffer_RndColors_Translucent_v1'\",\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/OutputMaterials/Instance_Buffers/MI_DivergenceBuffer.MI_DivergenceBuffer'\")") },
        { TEXT("ForceAutoLoadPreset"), TEXT("True") },
        { TEXT("RenderTargetsList"), TEXT("(\"RT_Composite\",\"RT_Advection\",\"RT_Painter\",\"RT_PressureDivergence\",\"RT_PressureDivergenceTemp\",\"RT_DensityInputMaterial\",\"RT_Output\")") },
        { TEXT("RenderTargetsMap"), TEXT("()") },
        { TEXT("MI_Advection"), TEXT("None") },
        { TEXT("MI_Divergence"), TEXT("None") },
        { TEXT("MI_PressureCycle1"), TEXT("None") },
        { TEXT("MI_PressureCycle2"), TEXT("None") },
        { TEXT("VeloStrength"), TEXT("1.000000") },
        { TEXT("VeloOffsetX"), TEXT("0.000000") },
        { TEXT("VeloOffsetY"), TEXT("0.000000") },
        { TEXT("VeloRotate"), TEXT("0.000000") },
        { TEXT("VeloAmpNoise"), TEXT("1.000000") },
        { TEXT("VeloDirNoise"), TEXT("1.000000") },
        { TEXT("Speed"), TEXT("1.000000") },
        { TEXT("Apply1stOutMatToActorsWithTag"), TEXT("None") },
        { TEXT("Apply1stOutMatToComponentsWithTag"), TEXT("None") },
        { TEXT("FeedTaggedActorNiagaraComponent"), TEXT("None") },
        { TEXT("Make1stOutputAvailableFor2ndOutput"), TEXT("False") },
        { TEXT("Make1stOutputAvailableForNiagara"), TEXT("False") },
        { TEXT("MakePressureAvailableForNiagara"), TEXT("False") },
        { TEXT("SecondaryOutputMaterialSelected"), TEXT("0") },
        { TEXT("SecondaryOutputMaterials"), TEXT("") },
        { TEXT("Apply2ndOutMatToActorsWithTag"), TEXT("None") },
        { TEXT("Apply2ndOutMatToComponentsWithTag"), TEXT("None") },
        { TEXT("TertiaryOutputMaterialSelected"), TEXT("0") },
        { TEXT("TertiaryOutputMaterials"), TEXT("") },
        { TEXT("Apply3rdOutMatToActorsWithTag"), TEXT("None") },
        { TEXT("Apply3rdOutMatToComponentsWithTag"), TEXT("None") },
        { TEXT("UseRenderTargetAsInput"), TEXT("False") },
        { TEXT("InputRenderTarget"), TEXT("None") },
        { TEXT("RGB_InputMaterial"), TEXT("False") },
        { TEXT("InputMaterialClamp"), TEXT("True") },
        { TEXT("InputMaterialSelected"), TEXT("0") },
        { TEXT("InputMaterials"), TEXT("") },
        { TEXT("SimAreaClamp"), TEXT("True") },
        { TEXT("ShowMouseCursor"), TEXT("True") },
        { TEXT("Divergence"), TEXT("1.000000") },
        { TEXT("InputFeedback"), TEXT("0.200000") },
        { TEXT("FlowFeedback"), TEXT("0.500000") },
        { TEXT("VeloFromSimAreaMotion"), TEXT("0.000000") },
        { TEXT("OffsetFromSimAreaMotion"), TEXT("1.000000") },
        { TEXT("VeloFromBrushMotion"), TEXT("1.000000") },
        { TEXT("BrushSize"), TEXT("0.100000") },
        { TEXT("BrushStrength"), TEXT("0.500000") },
        { TEXT("BrushStrengthTemp1"), TEXT("0.000000") },
        { TEXT("EraserMode"), TEXT("False") },
        { TEXT("BrushHardness"), TEXT("0.000000") },
        { TEXT("ParticleTemplate"), TEXT("") },
        { TEXT("DensityTemplate"), TEXT("") },
        { TEXT("VelocityTemplate"), TEXT("") },
        { TEXT("MetaData"), TEXT("") },
        { TEXT("BrushPuncture"), TEXT("0.100000") },
        { TEXT("MI_CollisionPainterDot"), TEXT("None") },
        { TEXT("MI_CollisionPainterLine"), TEXT("None") },
        { TEXT("MI_CollisionPainterOffset"), TEXT("None") },
        { TEXT("MI_CompositeAndGradient"), TEXT("None") },
        { TEXT("MI_Output"), TEXT("None") },
        { TEXT("MI_SecondaryOutput"), TEXT("None") },
        { TEXT("MI_TertiaryOutput"), TEXT("None") },
        { TEXT("MI_Null"), TEXT("None") },
        { TEXT("NullMaterial"), TEXT("/Script/Engine.Material'/Game/FluidNinjaLive/OutputMaterials/BaseMaterials/M_Null.M_Null'") },
        { TEXT("NullName"), TEXT("None") },
        { TEXT("NullString"), TEXT("") },
        { TEXT("VelocityInput"), TEXT("/Script/Engine.Texture2D'/Game/FluidNinjaLive/Core/Assets/T_VelocityNull.T_VelocityNull'") },
        { TEXT("DensityInput"), TEXT("/Script/Engine.Texture2D'/Game/FluidNinjaLive/Core/Assets/T_Black.T_Black'") },
        { TEXT("FlipRenderTargetsForMobile"), TEXT("False") },
        { TEXT("SelfService_IF_PoolEmpty"), TEXT("True") },
        { TEXT("ActivationVolume"), TEXT("None") },
        { TEXT("AutonomousMode"), TEXT("True") },
        { TEXT("AbsPathForVelocityTemplate"), TEXT("False") },
        { TEXT("AbsPathForDensityTemplate"), TEXT("False") },
        { TEXT("SkeletalMesh_TempArray_Pairs"), TEXT("()") },
        { TEXT("OverlappingComponents"), TEXT("") },
        { TEXT("ContinuousInteractionSkeletalComponent"), TEXT("") },
        { TEXT("ListOfAvailableTempArrays"), TEXT("(True,True,True,True,True,True,True,True,True,True,True,True,True,True,True,True,True,True,True,True,True,True,True,True,True,True,True,True,True,True,True,True,True,True,True,True,True,True,True,True)") },
        { TEXT("OverlappingSkeletalMesh"), TEXT("None") },
        { TEXT("OverlappingBone"), TEXT("None") },
        { TEXT("Position1_3D"), TEXT("(X=0.000000,Y=0.000000,Z=0.000000)") },
        { TEXT("LastPosition1_3D"), TEXT("(X=0.000000,Y=0.000000,Z=0.000000)") },
        { TEXT("TraceMeshSizeCoeff"), TEXT("1.000000") },
        { TEXT("OverlappingMeshSizeCoeff"), TEXT("1.000000") },
        { TEXT("OverlappingComponent"), TEXT("None") },
        { TEXT("TouchLookupIndex"), TEXT("0") },
        { TEXT("LastPosition3_2D"), TEXT("((R=0.000000,G=0.000000,B=0.000000,A=0.000000),(R=0.000000,G=0.000000,B=0.000000,A=0.000000),(R=0.000000,G=0.000000,B=0.000000,A=0.000000),(R=0.000000,G=0.000000,B=0.000000,A=0.000000),(R=0.000000,G=0.000000,B=0.000000,A=0.000000),(R=0.000000,G=0.000000,B=0.000000,A=0.000000),(R=0.000000,G=0.000000,B=0.000000,A=0.000000),(R=0.000000,G=0.000000,B=0.000000,A=0.000000),(R=0.000000,G=0.000000,B=0.000000,A=0.000000),(R=0.000000,G=0.000000,B=0.000000,A=0.000000))") },
        { TEXT("LastPosition2_2D"), TEXT("(R=0.000000,G=0.000000,B=0.000000,A=0.000000)") },
        { TEXT("MousePass"), TEXT("False") },
        { TEXT("Position2_2D"), TEXT("(R=0.000000,G=0.000000,B=0.000000,A=0.000000)") },
        { TEXT("Position3_2D"), TEXT("((R=0.000000,G=0.000000,B=0.000000,A=0.000000),(R=0.000000,G=0.000000,B=0.000000,A=0.000000),(R=0.000000,G=0.000000,B=0.000000,A=0.000000),(R=0.000000,G=0.000000,B=0.000000,A=0.000000),(R=0.000000,G=0.000000,B=0.000000,A=0.000000),(R=0.000000,G=0.000000,B=0.000000,A=0.000000),(R=0.000000,G=0.000000,B=0.000000,A=0.000000),(R=0.000000,G=0.000000,B=0.000000,A=0.000000),(R=0.000000,G=0.000000,B=0.000000,A=0.000000),(R=0.000000,G=0.000000,B=0.000000,A=0.000000))") },
        { TEXT("PosDataType"), TEXT("0") },
        { TEXT("ShowVelocityDebugCone"), TEXT("False") },
        { TEXT("IgnoreInterfaceCommands"), TEXT("False") },
        { TEXT("DisableAndNotTickBlock"), TEXT("False") },
        { TEXT("InputFeedbackInterface"), TEXT("1.000000") },
        { TEXT("BrushStrengthTemp2"), TEXT("1.000000") },
        { TEXT("TickBlocker"), TEXT("False") },
        { TEXT("FluidSolver1Iterations"), TEXT("5") },
        { TEXT("NinjaLIVETraceExclude"), TEXT("") },
        { TEXT("DeltaSeconds"), TEXT("0.000000") },
        { TEXT("UseUnrealNativeEventTick"), TEXT("False") },
        { TEXT("SingleInput"), TEXT("True") },
        { TEXT("Touch"), TEXT("False") },
        { TEXT("LOD_CheckFrequency"), TEXT("0.500000") },
        { TEXT("PauseSimWhenNotVisible"), TEXT("True") },
        { TEXT("WaitBeforePause"), TEXT("0.200000") },
        { TEXT("MousePressed"), TEXT("False") },
        { TEXT("ContinuousInteractionWithOwnerActor"), TEXT("False") },
        { TEXT("ContinuousInteractionInclusiveObjType"), TEXT("(ObjectTypeQuery3,ObjectTypeQuery1,ObjectTypeQuery2)") },
        { TEXT("ContinuousInteractionComponentNamesExact"), TEXT("") },
        { TEXT("ContinuousInteractionBoneNamesExact"), TEXT("") },
        { TEXT("ContinuousInteractionBoneNamesExactTemp"), TEXT("") },
        { TEXT("ContinuousInteractionBoneNamesExactTemp2"), TEXT("") },
        { TEXT("UsePAINTER_V2_ToTrackObjects"), TEXT("True") },
        { TEXT("PV2_Connect_TrackpointsWithLines"), TEXT("False") },
        { TEXT("PV2_Interpolation"), TEXT("False") },
        { TEXT("PV2_GenerateVelocity"), TEXT("True") },
        { TEXT("PV2_LineDrawingFailCooldownTime"), TEXT("0.010000") },
        { TEXT("PV2_StopLineDrawingAboveThisVelocity"), TEXT("500.000000") },
        { TEXT("SimplePainterMode"), TEXT("False") },
        { TEXT("CameraFacingTraceMesh"), TEXT("False") },
        { TEXT("CameraFacing_LockY_Axis"), TEXT("False") },
        { TEXT("UseCustomTraceSource"), TEXT("False") },
        { TEXT("CustomTraceSourcePosition"), TEXT("(X=0.000000,Y=0.000000,Z=5000.000000)") },
        { TEXT("TraceMeshMovingInWorldSpace"), TEXT("NewEnumerator5") },
        { TEXT("MovementNotQuantizedToStepsOnAxis"), TEXT("NewEnumerator2") },
        { TEXT("MovementIsLockedOnThisAxis"), TEXT("NewEnumerator5") },
        { TEXT("ForceTraceMeshToCustomVerticalPos"), TEXT("False") },
        { TEXT("ForceTraceMeshVerticalPosition"), TEXT("0.000000") },
        { TEXT("InteractionVolumeIsPresent"), TEXT("False") },
        { TEXT("QuantizerStepSize"), TEXT("0") },
        { TEXT("Position1_2D"), TEXT("(R=0.000000,G=0.000000,B=0.000000,A=0.000000)") },
        { TEXT("TimeSinceLastClick"), TEXT("99.000000") },
        { TEXT("Position1_3D_Static"), TEXT("False") },
        { TEXT("TimeSinceLastCollision"), TEXT("99.000000") },
        { TEXT("TimeCounter"), TEXT("0.000000") },
        { TEXT("Overlap1"), TEXT("False") },
        { TEXT("OverlapBasedInteraction"), TEXT("True") },
        { TEXT("UserInputBasedInteraction"), TEXT("NewEnumerator1") },
        { TEXT("BrushScaledInverselyByTraceMeshSize"), TEXT("True") },
        { TEXT("BrushScaledByInteractingObjSize"), TEXT("False") },
        { TEXT("UseObjBoundsInsteadOfSize"), TEXT("False") },
        { TEXT("GlobalBrushScale"), TEXT("1.000000") },
        { TEXT("UserInputBrushScale"), TEXT("1.000000") },
        { TEXT("PrimitiveObjBrushScale"), TEXT("1.000000") },
        { TEXT("SkeletalMeshBrushScale"), TEXT("1.000000") },
        { TEXT("TraceMeshQueryCounter"), TEXT("0") },
        { TEXT("LimitUnrealNativeEventTick"), TEXT("120.000000") },
        { TEXT("GlobalVeloTempCondition"), TEXT("False") },
        { TEXT("TracePositionTemp"), TEXT("(X=0.000000,Y=0.000000,Z=0.000000)") },
        { TEXT("LastTracePositionTemp"), TEXT("(X=0.000000,Y=0.000000,Z=0.000000)") },
        { TEXT("SimEdgeBouncyness"), TEXT("0.500000") },
        { TEXT("FadeDensityAtSimEdge"), TEXT("0.000000") },
        { TEXT("EdgeMaskWidth"), TEXT("0.250000") },
        { TEXT("VeloDirNoiseSize"), TEXT("1.000000") },
        { TEXT("VeloDirNoiseSpeed"), TEXT("1.000000") },
        { TEXT("UseInputMaterials"), TEXT("False") },
        { TEXT("DensityTxtScale"), TEXT("0.000000") },
        { TEXT("DensityTxtOffsetX"), TEXT("0.000000") },
        { TEXT("DensityTxtOffsetY"), TEXT("0.000000") },
        { TEXT("BrushNoise"), TEXT("0.000000") },
        { TEXT("BrushNoiseInWorldSpace"), TEXT("False") },
        { TEXT("BrushDensityNoiseScale"), TEXT("1.000000") },
        { TEXT("BrushDensityNoiseFreq"), TEXT("40.000000") },
        { TEXT("BrushVelocityNoiseScale"), TEXT("1.000000") },
        { TEXT("BrushVelocityNoiseFreq"), TEXT("0.100000") },
        { TEXT("TraceMeshInitialRotation"), TEXT("(Pitch=0.000000,Yaw=0.000000,Roll=0.000000)") },
        { TEXT("EnableRayMarching"), TEXT("False") },
        { TEXT("LightDirectionProvider"), TEXT("None") },
        { TEXT("LightDirectionSourceIsRotation_NOT_Pos"), TEXT("True") },
        { TEXT("DistanceBasedLightAttenuation"), TEXT("False") },
        { TEXT("AttenuationPower"), TEXT("1.000000") },
        { TEXT("PointLightMovementMultiplier"), TEXT("1.000000") },
        { TEXT("TwoSidedShading"), TEXT("False") },
        { TEXT("TwoSideBlendPow"), TEXT("0.250000") },
        { TEXT("Facing"), TEXT("1.000000") },
        { TEXT("OffsetLightVector"), TEXT("(X=0.000000,Y=0.000000,Z=0.000000)") },
        { TEXT("ForceManualSunPosition"), TEXT("False") },
        { TEXT("SunLatitude"), TEXT("0.000000") },
        { TEXT("SunLongitude"), TEXT("0.000000") },
        { TEXT("SunHeight"), TEXT("0.000000") },
        { TEXT("ShowLightDirectionVector__Yellow_"), TEXT("False") },
        { TEXT("ShowNiagaraSysUpvector__Red_"), TEXT("False") },
        { TEXT("ShowFacingPlane"), TEXT("False") },
        { TEXT("PrintFacing"), TEXT("False") },
        { TEXT("VeloInputTile"), TEXT("0.000000") },
        { TEXT("VeloInputOffsetSpeed"), TEXT("0.000000") },
        { TEXT("DensityTxtMult"), TEXT("1.000000") },
        { TEXT("DensityInputNoiseAmp"), TEXT("0.000000") },
        { TEXT("DensityInputNoiseOffset"), TEXT("0.000000") },
        { TEXT("DensityInputNoiseTile"), TEXT("0.000000") },
        { TEXT("SetInternalParamsToMaterialParamCollection"), TEXT("None") },
        { TEXT("DrawInternalRenderTargetToExternal"), TEXT("False") },
        { TEXT("InternalRenderTargetsToExport"), TEXT("(NewEnumerator0)") },
        { TEXT("ExternalRenderTargets"), TEXT("") },
        { TEXT("CollisionMask"), TEXT("/Script/Engine.Texture2D'/Game/FluidNinjaLive/Core/Assets/T_maskframe_256.T_maskframe_256'") },
        { TEXT("CollisionMaskIsNonDefault"), TEXT("False") },
        { TEXT("InputSceneCaptureCamera"), TEXT("None") },
        { TEXT("InputMediaPlayer"), TEXT("None") },
        { TEXT("MediaTexture"), TEXT("/Script/MediaAssets.MediaTexture'/Game/FluidNinjaLive/Core/MediaPlayer/T_Live_MediaTexture.T_Live_MediaTexture'") },
        { TEXT("InputMediaSource"), TEXT("None") },
        { TEXT("InputMediaLoopLength"), TEXT("9.000000") },
        { TEXT("RandomizeNoiseOffsets"), TEXT("False") },
        { TEXT("OverlapCounter"), TEXT("0") },
        { TEXT("RandomizeDensityTextureOffset"), TEXT("False") },
        { TEXT("OverwritePresetDensityInput"), TEXT("None") },
        { TEXT("OverwritePresetVelocityInput"), TEXT("None") },
        { TEXT("BrushRnd"), TEXT("0.000000") },
        { TEXT("SimSpeedAdjustmentLatency"), TEXT("0.100000") },
        { TEXT("SpeedTemp"), TEXT("1.000000") },
        { TEXT("StopUsingPainterCanvasWhenIdle"), TEXT("True") },
        { TEXT("Experimental_PSolver2KernelIndexOffset"), TEXT("0") },
        { TEXT("Experimental_PressureFeedback"), TEXT("0.999000") },
        { TEXT("TraceMeshIsAlsoInteractionVolume"), TEXT("False") },
        { TEXT("TempArray0"), TEXT("") },
        { TEXT("TempArray1"), TEXT("") },
        { TEXT("TempArray2"), TEXT("") },
        { TEXT("TempArray3"), TEXT("") },
        { TEXT("TempArray4"), TEXT("") },
        { TEXT("TempArray5"), TEXT("") },
        { TEXT("TempArray6"), TEXT("") },
        { TEXT("TempArray7"), TEXT("") },
        { TEXT("TempArray8"), TEXT("") },
        { TEXT("TempArray9"), TEXT("") },
        { TEXT("TempArray10"), TEXT("") },
        { TEXT("TempArray11"), TEXT("") },
        { TEXT("TempArray12"), TEXT("") },
        { TEXT("TempArray13"), TEXT("") },
        { TEXT("TempArray14"), TEXT("") },
        { TEXT("TempArray15"), TEXT("") },
        { TEXT("TempArray16"), TEXT("") },
        { TEXT("TempArray17"), TEXT("") },
        { TEXT("TempArray18"), TEXT("") },
        { TEXT("TempArray19"), TEXT("") },
        { TEXT("TempArray20"), TEXT("") },
        { TEXT("TempArray21"), TEXT("") },
        { TEXT("TempArray22"), TEXT("") },
        { TEXT("TempArray23"), TEXT("") },
        { TEXT("TempArray24"), TEXT("") },
        { TEXT("TempArray25"), TEXT("") },
        { TEXT("TempArray26"), TEXT("") },
        { TEXT("TempArray27"), TEXT("") },
        { TEXT("TempArray28"), TEXT("") },
        { TEXT("TempArray29"), TEXT("") },
        { TEXT("TempArray30"), TEXT("") },
        { TEXT("TempArray31"), TEXT("") },
        { TEXT("TempArray32"), TEXT("") },
        { TEXT("TempArray33"), TEXT("") },
        { TEXT("TempArray34"), TEXT("") },
        { TEXT("TempArray35"), TEXT("") },
        { TEXT("TempArray36"), TEXT("") },
        { TEXT("TempArray37"), TEXT("") },
        { TEXT("TempArray38"), TEXT("") },
        { TEXT("TempArray39"), TEXT("") },
        { TEXT("DampenBrushBelowThisVelocity"), TEXT("0.000000") },
        { TEXT("DampenIgnoresStaticMeshes"), TEXT("False") },
        { TEXT("DampenBrushFactor"), TEXT("0.500000") },
        { TEXT("BrushVelocityPow"), TEXT("1.600000") },
        { TEXT("BrushVelocityClamp"), TEXT("1.000000") },
        { TEXT("SimAreaMotionEffectsBrushPuncture"), TEXT("0.000000") },
        { TEXT("LODlevel"), TEXT("5") },
        { TEXT("AllowAbsoluteBlackDensity"), TEXT("False") },
        { TEXT("TraceMeshPos"), TEXT("(X=0.000000,Y=0.000000,Z=0.000000)") },
        { TEXT("TraceMeshLastPos"), TEXT("(X=0.000000,Y=0.000000,Z=0.000000)") },
        { TEXT("PressureEdgeMasking"), TEXT("0.000000") },
        { TEXT("CoreSimMaterials"), TEXT("(\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/Core/FluidSim/MI_Float/MI_CollisionPainter_Dot.MI_CollisionPainter_Dot'\",\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/Core/FluidSim/MI_Float/MI_CollisionPainter_Line.MI_CollisionPainter_Line'\",\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/Core/FluidSim/MI_Float/MI_CompositeAndGradient.MI_CompositeAndGradient'\",\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/Core/FluidSim/MI_Float_UVflip/MI_CompositeAndGradient_UVY.MI_CompositeAndGradient_UVY'\",\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/Core/FluidSim/MI_Float/MI_Advection.MI_Advection'\",\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/Core/FluidSim/MI_Float_UVflip/MI_Advection_UVY.MI_Advection_UVY'\",\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/Core/FluidSim/MI_Float/MI_Divergence.MI_Divergence'\",\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/Core/FluidSim/MI_Float_UVflip/MI_Divergence_UVY.MI_Divergence_UVY'\",\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/Core/FluidSim/MI_Float/MI_Pressure_Solver2_Step1.MI_Pressure_Solver2_Step1'\",\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/Core/FluidSim/MI_Float/MI_Pressure_Solver1.MI_Pressure_Solver1'\",\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/Core/FluidSim/MI_Float_UVflip/MI_Pressure_Solver2_Step1_RedCh_UVY.MI_Pressure_Solver2_Step1_RedCh_UVY'\",\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/Core/FluidSim/MI_Float_UVflip/MI_Pressure_Solver1_UVY.MI_Pressure_Solver1_UVY'\",\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/Core/FluidSim/MI_Float/MI_Pressure_Solver2_Step2.MI_Pressure_Solver2_Step2'\",\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/Core/FluidSim/MI_Float/MI_Pressure_Solver1.MI_Pressure_Solver1'\",\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/Core/FluidSim/MI_Float_UVflip/MI_Pressure_Solver2_Step2_GreenCh_UVY.MI_Pressure_Solver2_Step2_GreenCh_UVY'\",\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/Core/FluidSim/MI_Float_UVflip/MI_Pressure_Solver1_UVY.MI_Pressure_Solver1_UVY'\",\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/Core/FluidSim/MI_Float/MI_CollisionPainterOffset.MI_CollisionPainterOffset'\",\"/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/Core/FluidSim/MI_Float_UVflip/MI_CollisionPainterOffset_UVY.MI_CollisionPainterOffset_UVY'\")") },
        { TEXT("TraceMeshDeltaPos"), TEXT("(X=0.000000,Y=0.000000,Z=0.000000)") },
        { TEXT("NullVector"), TEXT("(X=0.000000,Y=0.000000,Z=0.000000)") },
        { TEXT("TraceMeshPosInitialLocal"), TEXT("(X=0.000000,Y=0.000000,Z=0.000000)") },
        { TEXT("TraceMeshPosInitialFractionalPart"), TEXT("(X=0.000000,Y=0.000000,Z=0.000000)") },
        { TEXT("TraceMeshPosInitialWorld"), TEXT("(X=0.000000,Y=0.000000,Z=0.000000)") },
        { TEXT("TraceMeshParentPos"), TEXT("(X=0.000000,Y=0.000000,Z=0.000000)") },
        { TEXT("TraceMeshParentLastPos"), TEXT("(X=0.000000,Y=0.000000,Z=0.000000)") },
        { TEXT("SecondaryMaterialsPresent"), TEXT("False") },
        { TEXT("SingleTargetMode_LEGACY"), TEXT("False") },
        { TEXT("SingleTargetType_LEGACY"), TEXT("NewEnumerator1") },
        { TEXT("SingleTargetModeSkeletalMeshIndex_LEGACY"), TEXT("0") },
        { TEXT("SingleTargetModeSetSimSpeed_LEGACY"), TEXT("False") },
        { TEXT("SingleTargetMode_SpeedInfluenceFactor_LEGACY"), TEXT("0.500000") },
        { TEXT("EnablePainterDoubleBuffering"), TEXT("False") },
        { TEXT("UseLegacyCameraFacing"), TEXT("False") },
        { TEXT("TraceMeshTranslucentSortPrio"), TEXT("0") },
        { TEXT("InteractionVolume"), TEXT("None") },
        { TEXT("NiagaraSystemsPresent"), TEXT("False") },
        { TEXT("NiagaraSystemsToDrive"), TEXT("") },
        { TEXT("Exp_PressureFeedbackComponent"), TEXT("1.000000") },
        { TEXT("Exp_DivergenceFeedbackComponent"), TEXT("1.000000") },
        { TEXT("Force8bitSimplePainterBuffers"), TEXT("False") },
        { TEXT("Force8bitOutputBuffer"), TEXT("False") },
        { TEXT("SingleTarget"), TEXT("None") },
        { TEXT("UE5EAFLAG"), TEXT("True") },
        { TEXT("Force2xResolutionOutputBuffer"), TEXT("False") },
        { TEXT("ForceMaxSamplingFPS_ToNiagara"), TEXT("True") },
        { TEXT("MaterialCollectionPresent"), TEXT("False") },
        { TEXT("TertiaryMaterialsPresent"), TEXT("False") },
        { TEXT("SupressUE51TextureSmearing"), TEXT("True") },
        { TEXT("Memory_Pool_Manager"), TEXT("None") },
        { TEXT("NiagaraBasedPainter"), TEXT("None") },
        { TEXT("PositionArray"), TEXT("") },
        { TEXT("LastPositionArray"), TEXT("") },
        { TEXT("VelocityArray"), TEXT("") },
        { TEXT("CoreNiagaraSystems"), TEXT("(\"/Script/Niagara.NiagaraSystem'/Game/FluidNinjaLive/Core/Niagara/Systems/NS_Painter_v2_Dot.NS_Painter_v2_Dot'\",\"/Script/Niagara.NiagaraSystem'/Game/FluidNinjaLive/Core/Niagara/Systems/NS_Painter_v2_Line.NS_Painter_v2_Line'\")") },
        { TEXT("BrushSizeArray"), TEXT("") },
        { TEXT("AdjustPainter_V2_BrushStrength"), TEXT("1.400000") },
        { TEXT("OverlapCounterAtomic"), TEXT("0") },
        { TEXT("PrimitivesArray"), TEXT("") },
        { TEXT("LastPrimitivesArray"), TEXT("") },
        { TEXT("UserBonenamesArrayInitiallyEmpty"), TEXT("False") },
        { TEXT("SKmeshesArray"), TEXT("") },
        { TEXT("LastSKmeshesArray"), TEXT("") },
        { TEXT("AdjustPainter_V2_EdgeMask"), TEXT("1.000000") },
        { TEXT("HitValid"), TEXT("False") },
        { TEXT("AdjustPainter_V2_BrushVeloNoise"), TEXT("1.000000") },
        { TEXT("Painter_V2_BrushVeloNoiseTexture"), TEXT("/Script/Engine.Texture2D'/Game/FluidNinjaLive/Core/Assets/T_NoiseTemplate2_blur.T_NoiseTemplate2_blur'") },
        { TEXT("NiagaraVariableSetSafetyDelay"), TEXT("0.100000") },
        { TEXT("LWCSupport"), TEXT("True") },
        { TEXT("LWCAvoidNiagaraWarnings"), TEXT("True") },
    };
#if WITH_EDITOR
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("TraceMeshMovingInWorldSpace")))
        P->SetMetaData(TEXT("tooltip"), TEXT("Starting with LIVE 1.5, ninja sim containers could be embedded OR attached to moving agents to produce trails: the emitted fluid/smoke is being left behind as the sim moves in WorldSpace. The original method (A) required the users to MANUALLY tweak offset (using the \"AllFieldsOffsetBySimAreaMotion'' param on the PresetManager UI) --- and (B) performed offset every tick (causing information-loss, as a consequence of repeated bilinear filtering) --------- LIVE 1.7 features AUTOMATIC offset - that could happen every tick (Quantizer OFF) or IN STEPS (Quantizer ON) --- The QUANTIZER divides WorldSpace to cells: as the sim container moves in WorldSpace, the sim buffers and the TraceMesh is keeping up in DISCRETE STEPS, as we cross cell boundaries. Quantizer is optimal for managing LARGE SCALE sim areas (eg. snow covered field, footsteps preserved - or a large meadow with low lying fog) ------- Note: for small, fast moving sim areas (eg. torch-flame with 0.5 meter sim area) the Manual-offset + No-Quantizer combo gives better results - see Usecase Level 10"));
#endif
#if WITH_EDITOR
    // Restore authored metadata verbatim, including empty tooltips and editor-only numeric hints.
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("DisableComponent")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("If NinjaLiveComponent is embedded in NinjaLive actor, this switch is overridden by Actor level disable. --- In case you embed LiveComponent to your custom class, use this to disable the system."));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("AutoConnectToMemoryPool_IF_Found")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Search for Memory Manager and connect when found"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ResolutionX")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Sim horizontal resolution --- Important: in case the container acquires RenderTargets from the MemoryManager, the local resolution settings are OVERRIDDEN by mem.manager resolution settings!"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ResolutionY")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Sim vertical resolution --- Important: in case the container acquires RenderTargets from the MemoryManager, the local resolution settings are OVERRIDDEN by mem.manager resolution settings!"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("PreferredTraceChannelName")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
        P->SetMetaData(TEXT("tooltip"), TEXT("User defined Line-Trace Channel for a given container --- the container automatically tries to find the defined channel using the Project settings. In case AUTOFIND fails, the container uses \"Fallback\" TraceChannel and CollisionChannels."));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("TraceChannel")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
        P->SetMetaData(TEXT("tooltip"), TEXT("Fallback values - In case Trace Channel AUTOFIND fails. Should be the same as \"PreferredTraceChannelName\"!"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("CollisionChannel")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
        P->SetMetaData(TEXT("tooltip"), TEXT("Fallback values - In case Trace Channel AUTOFIND fails. Should be the same as \"PreferredTraceChannelName\"!"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("TraceChannelsSet")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Safety flag: OWNER will access TraceChannel dataIF \"TraceChannelsSet\" is TRUE"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("SimPrecision")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Fluid sim data precision bit depth: 8/10/16/32"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("UsePressureSolver1__DefaultIs2_")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Writing RenderTargets is a performance bottleneck in UE --- Pressure Solver1 is performing calculations using many RenderTarget writes --- Pressure Solver2 is optimized to keep the number of RT-writes low ------ Until the sim.resolution is below 2K pixel, Solver 2 is superior. Above 2K, Solver 1 starts to perform better."));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("PressureSolver1_MaxIterations")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Range: 1-32 --- Default is 5 --- Pressure Solver 1 visual quality could be improved by performing more iterations (more RenderTarget writes)"));
        P->SetMetaData(TEXT("UIMin"), TEXT("1"));
        P->SetMetaData(TEXT("UIMax"), TEXT("32"));
        P->SetMetaData(TEXT("ClampMin"), TEXT("1"));
        P->SetMetaData(TEXT("ClampMax"), TEXT("32"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("PressureSolver2_MaxIterations")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Range: 1-4 --- Default is 1 --- Pressure Solver 2 is optimized to keep RT-writes low. More iterations result slightly more details - but (1) SUBOPTIMAL and (2) sensitive to Divergence Overdriving --- use only for CINEMATIC rendering --- See LEVEL 2B for visual tests"));
        P->SetMetaData(TEXT("UIMin"), TEXT("1"));
        P->SetMetaData(TEXT("UIMax"), TEXT("4"));
        P->SetMetaData(TEXT("ClampMin"), TEXT("1"));
        P->SetMetaData(TEXT("ClampMax"), TEXT("4"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("PressureSolver2_KernelReduction")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Pressure Solver 2 checks large neighborhood areas around a given texel to calculate average values. By reducing \"Kernel size\", the number of examined neighbours could be crunched --- increasing performance, but and altering visual quality"));
        P->SetMetaData(TEXT("UIMin"), TEXT("0"));
        P->SetMetaData(TEXT("UIMax"), TEXT("1"));
        P->SetMetaData(TEXT("ClampMin"), TEXT("0"));
        P->SetMetaData(TEXT("ClampMax"), TEXT("1"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("MaxSamplingFPS")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("The maximum number of fluidsim cycles per second. ---LOD scales fluidsim between min/max sample ranges.--- The value also constrains \"CollisionPainter\" temporal sampling: lower sampling causes fast moving objects painting \"discrete points\" instead of continuous lines - this could be avoided by switching on \"Single Target Mode\" (STM) at NinjaLiveComponent Details /Live Interaction.STM is drawing lines between sparse sample-points"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("MinSamplingFPS")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("The minimum number of fluidsim cycles per second. ---LOD scales fluidsim between min/max sample ranges."));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("HalfResPressureAndDivergenceBuffers")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Calculating pressure on lower resolution is optimal, but the method is sensitive to simulation SPEED adjustment: in case we increase sim speed above 1 (while HalfRes is ON) visual glitches emerge --- Note: in case a given container is receiving sim buffers (RenderTargets) from the Memory Pool, the Memory Manager RESOLUTION settings overwrite local values (including the HalfRes flag)"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ShowDebugMessages_TraceChannels")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Enable on-screen debug messages for render buffer exporting"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ShowDebugMessages_MemoryManagement")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Enable on-screen debug messages for mem.management"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ShowDebugMessages_CollisionAndTracing")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Enable on-screen debug messages for collision and line tracing"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ShowDebugMessages_LODInitial")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Enable initial on-screen debug messages for LOD"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ShowDebugMessages_LODRuntime")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Enable continuous on-screen debug messages for LOD"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ShowDebugMessages_InterfaceControl")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Enable on-screen debug messages for NinjaLive Interface events"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ShowDebugMessages_RenderTargetExport")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Enable on-screen debug messages for render buffer exporting"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ShowDebugMessages_NumberOfTrackedObjects")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Enable on-screen debug message, showing the number of tracked Primitives and/or Bones"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ShowWarning_NumberOfBonesToTrack")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Show warning when the number of tracked bones exceeds optimal value"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("VisualizeCustomTraceSource")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Custom Line Trace Source could be enabled under LiveInteraction --- a USER defined point - instead of Camera position"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("SaveDebugMessagesToDefaultLog")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Saves all debug messages to UE default log text file"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("DebugMessagesLifetime")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Define lifetime of on screen debug msgs"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("LOD1_ReduceSimQuality")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Allow view-distance based reduction of fluidsim pressure-solver quality"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("LOD2_ReduceSamplingFPS")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Allow view-distance based reduction of fluidsim cycles per second ---Min-Max ranges are defined by \"Min/Max SamplingFPS\" params"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("LOD_NearBound")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Set LOD min distance: within this area the HIGHEST sampling values are used ---Note: this setting is NOT related to activation volume size"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("LOD_FarBound")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Set LOD max distance: outside this area the LOWEST sampling values are used ---Note: this setting is NOT related to activation volume size"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("LOD_Steps")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Number of LOD adjustment steps between LOD Near-Far Bounds"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("DefaultPreset")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("This is where you could associate a default preset for a NinjaLiveComponent. --- This preset will be automatically loaded at sim area initialization. --- Note: in Preset Manager, you could easily load / swap presets as you develop visuals, but you have to provide DEFAULT here, at the Component Details."));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("PresetSearchPaths")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Presets for a given instance of NinjaLiveComponent are collected from a predefined folder (and its subfolders). --- Preset lookup location could be changed here. --- This could be used to separate presets. Changed in Live 1.6 from SINGLE variable to ARRAY"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("PresetNameFilterCriteria")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Presets in the lookup folder are recognized IF properly named. ---The name consists of THREE parts: [FileType]_[ModuleName]_[PresetName] --- Part 1 is fixed (DT, DataTable). ---Part 2 could be changed here - this tag could be used to make presets INCLUSIVE for a given container - so they will be displayed in Preset  Manager ONLY when this specific container is selected / they won't show up for other containers.--- Part 3 is arbitrary, displayed as a preset name on the PresetManager GUI.--- Suggestion: this method also could be used to separate hundreds of presets to groups."));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("TraceMeshInvisible")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Forces Null Material on TraceMesh: all functions work (including collision) except the TraceMesh is not visible. Used when driving Volumetric containers with ninja - hiding 2D sim - so only the volume is visible"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("OutputMaterialSelected")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("The index of DEFAULT Material in the \"OutputMaterials\" array"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("OutputMaterials")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("An \"Output Material\" is (1) the final stage of NinjaLive Rendering pipeline, (2) mapped on the simulation TraceMesh, (3) used to COMPOSITE simulation buffers to a final visual, set colors, translucency, shading and such.--- NinjaLive rendering pipeline is a chain of RenderTargets, all accessible for \"Output Materials\". Since Output Materials are user editable, many versions could co-exist --- this array functions as a \"my favourites\" selection: users could add elements to the list --- and all these elements are listed on the Preset Manager GUI, where they could be easily swapped, compared, used to check RenderBuffers...etc. Pick output material examples from /Content/FluidninjaLive/OutputMaterials"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("Apply1stOutMatToActorsWithTag")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
        P->SetMetaData(TEXT("tooltip"), TEXT("Ninja can directly drive TAGGED external systems like VolumeSmoke, VolumeFog, VolumeClouds and large level objects (water surfaces, desert-plains, meadows). To drive these systems: (1) target actors should be tagged, (2) source ninja sim containers should be set up to access these tagged actors and (3) proper PrimaryOutputMaterials should be added to the \"OutputMaterials\" array"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("Apply1stOutMatToComponentsWithTag")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
        P->SetMetaData(TEXT("tooltip"), TEXT("In case the tagged Target Actor contains (1) multiple components and (2) we'd like to control only a SUBSET of these components (not all component), COMPONENT TAGS should be used"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("FeedTaggedActorNiagaraComponent")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
        P->SetMetaData(TEXT("tooltip"), TEXT("Ninja can directly drive a NiagaraSystemComponent in TAGGED Actors, forwarding internal sim buffers and params to the Niagara System. (1) Niagara TextureSample interface is provided with ninja sim composite as TEXTURE OBJECT, using the \"NinjaVelocityDensityBuffer\" Override Name. (2) Ninja Sim POSITION and SCALE are forwarded as VECTOR PARAMETERS, using the \"TraceMeshPos\" and \"TraceMeshSize\" Parameter Names"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("Make1stOutputAvailableFor2ndOutput")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Primary OutputMaterials are usually mapped on the TraceMesh. Using THIS bool switch we could write them to a dynamically generated, INTERNAL RenderTarget, making them available for Secondary OutputMaterials ------ In this case we could use PrimaryOutMat to add a DETAIL MAPS on top of the basic sim buffers - feeding the detail mapped sim to SecondaryOutMat - that could be used to drive Volumes and large scale level objects"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("Make1stOutputAvailableForNiagara")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Make the output of the \"Primary Output Material\" available for Niagara as TextureObject, using the \"NinjaOutputBuffer\" User Parameter --- Example case: use a raymarched output material to generate self-shadows on the fluid - and use this to generate a mass of shaded particles"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("MakePressureAvailableForNiagara")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Make Pressure Buffer available for Niagara as TextureObject, using the \"NinjaPressureDivergenceBuffer\" User Parameter --- Example case: use pressure buffer (-1)-to-(+1) values to drive particle vertical offset, to imitate objects floating on a wavy-surface"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("SecondaryOutputMaterialSelected")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("The index of DEFAULT Material in the \"SecondaryOutputMaterials\" array"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("SecondaryOutputMaterials")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Secondary Output Materials (SOM) are made to drive external systems directly from ninja. A SOM is reading the same internal sim buffers as a Primary Output Material, except it is NOT mapped on the TraceMesh - but driving EXTERNAL SYSTEMS like (1) Volumes and (2) large-scale level objects (water surfaces, desert-plains, meadows) using TAGS ---- Depending on the TARGETED external system, a specific BaseMaterial should be used: one type for VolumeSmoke, another type for VolumeFog ...etc. ---- The advantage of driving external systems DIRECTLY: (1) we could use internal sim buffers / no external RenderTargets should be used, (2) we could forward sim positional and scale information / no external blueprints needed"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("Apply2ndOutMatToActorsWithTag")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
        P->SetMetaData(TEXT("tooltip"), TEXT("Ninja can directly drive TAGGED external systems like VolumeSmoke, VolumeFog, VolumeClouds and large level objects (water surfaces, desert-plains, meadows). To drive these systems: (1) target actors should be tagged, (2) source ninja sim containers should be set up to access these tagged actors and (3) proper SecondaryOutputMaterials should be added to the \"SecondaryOutputMaterials\" array"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("Apply2ndOutMatToComponentsWithTag")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
        P->SetMetaData(TEXT("tooltip"), TEXT("In case the tagged Target Actor contains (1) multiple components and (2) we'd like to control only a SUBSET of these components (not all component), COMPONENT TAGS should be used"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("TertiaryOutputMaterialSelected")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("The index of DEFAULT Material in the \"SecondaryOutputMaterials\" array"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("TertiaryOutputMaterials")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Tertiary Output Materials (SOM) are made to drive external systems directly from ninja. A SOM is reading the same internal sim buffers as a Primary Output Material, except it is NOT mapped on the TraceMesh - but driving EXTERNAL SYSTEMS like (1) Volumes and (2) large-scale level objects (water surfaces, desert-plains, meadows) using TAGS ---- Depending on the TARGETED external system, a specific BaseMaterial should be used: one type for VolumeSmoke, another type for VolumeFog ...etc. ---- The advantage of driving external systems DIRECTLY: (1) we could use internal sim buffers / no external RenderTargets should be used, (2) we could forward sim positional and scale information / no external blueprints needed"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("Apply3rdOutMatToActorsWithTag")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
        P->SetMetaData(TEXT("tooltip"), TEXT("Ninja can directly drive TAGGED external systems like VolumeSmoke, VolumeFog, VolumeClouds and large level objects (water surfaces, desert-plains, meadows). To drive these systems: (1) target actors should be tagged, (2) source ninja sim containers should be set up to access these tagged actors and (3) proper SecondaryOutputMaterials should be added to the \"SecondaryOutputMaterials\" array"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("Apply3rdOutMatToComponentsWithTag")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
        P->SetMetaData(TEXT("tooltip"), TEXT("In case the tagged Target Actor contains (1) multiple components and (2) we'd like to control only a SUBSET of these components (not all component), COMPONENT TAGS should be used"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("UseRenderTargetAsInput")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Simulation density and velocity could be driven by user defined RenderTargets. Ninja uses texture BLUE channel for density, and RG for velocity --- Typical use: a Niagara System captures particle data on a Grid2D - writing it to a RenderTarget every frame - and the particle density and velocity is used as simulation input ---- Note: IF TRUE, the RT-input overwrites Preset-defined texture inputs"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("InputRenderTarget")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Simulation density and velocity could be driven by user defined RenderTargets. Ninja uses texture BLUE channel for density, and RG for velocity --- Typical use: a Niagara System captures particle data on a Grid2D - writing it to a RenderTarget every frame - and the particle density and velocity is used as simulation input ---- Note: IF TRUE, the RT-input overwrites Preset-defined texture inputs"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("RGB_InputMaterial")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Simulation could be driven by user defined materials. Default: using material RED channel to drive simulation density --- IF the RGB flag is TRUE, Ninja uses Material BLUE channel for density, and RG for velocity"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("InputMaterialClamp")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("IF FALSE, Input Material generated patterns could persist in world-space (when we are outside the original 0-1 UV domain)"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("InputMaterialSelected")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("The index of DEFAULT Material in the \"InputMaterials\" array"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("InputMaterials")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Simulation density could be driven by (animated/dynamic) Materials. Since Input Materials are user editable, many versions could co-exist, this array functions as a \"my favourites\" selection: users could add elements to the list --- and all these elements are listed on thePreset Manager GUI, where they could be easily swapped for testing.--- See LEVEL3 /STAGE 4-5-6 for examples--- See /Content/FluidNinjaLive/InputMaterials folder for example materials"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("SimAreaClamp")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Simulation RenderTarget handling method: Clamp or Wrap"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ShowMouseCursor")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("This setting is overridden by NinjaLive Utils, Preset Manager and other containers. (effects cursor only when a single container is placed on level, without managers)"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("OffsetFromSimAreaMotion")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
        P->SetMetaData(TEXT("tooltip"), TEXT("Legacy Variable - REMOVED from data flow in Live 1.7"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("NullMaterial")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("FlipRenderTargetsForMobile")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Android graphics drivers are flipping RenderTargets vertically. To counter this, developers need to \"pre-flip\" RenderTGs BEFORE packing the project to mobile/VR."));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("SelfService_IF_PoolEmpty")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("ON: container could manage its memory autonomously --- OFF: container relies on Memory Manager and skips initialization if pool is empty or no manager found"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ShowVelocityDebugCone")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Displays a velocity direction oriented debug wireframe arrow of the given collider"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("IgnoreInterfaceCommands")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("NinjaLive_InterfaceController commands could be ignored."));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("UseUnrealNativeEventTick")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("NinjaLive (by default) generates its own tick signal, but could be forced to use Unreal Engine ticking. --- See NinjaLiveComponent / BLOCK2 / MODULE027, 028"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("LOD_CheckFrequency")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("LOD response time (frequency of view-distance change tracking) - default value is 0.1 second."));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("PauseSimWhenNotVisible")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Pauses (freezes) sim when player is not looking at it, and continues when focus returns. State is preserved while paused (as opposed to \"Disable\", that erases state)"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("WaitBeforePause")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Time before pausing the sim (when out of player focus)"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ContinuousInteractionWithOwnerActor")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("SET TRUE, IF NINJALIVE IS USED AS COMPONENT IN NON-NINJA ACTORS --- NinjaLiveComponent does NOT have built in overlap detection functionality, interacts only with predefined (user defined) owner components (eg. Bones, Sockets, Meshes). This type of interaction is labeled \"non-overlap based\" or \"continuous\" interaction, handled by MODULE021 in the NinjaLiveComponent blueprint. "));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ContinuousInteractionInclusiveObjType")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Define which Components of the owner actor could interact with LiveComponent! Despite having 6 options (for legacy reasons), the logic distinguishes 3 cases: (A) IF \"WorldStatic\" is the only list item: StaticMeshes are allowed --- (B) IF \"Pawn\" is the only list item, SkeletalMeshes are allowed --- (C) IF multiple components are added to the list: all PrimitiveComponents are tracked. Using the \"NamesExact\" filters, the selection could be narrowed."));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ContinuousInteractionComponentNamesExact")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("User provided PrimitiveComponents - only listed components interact with FluidSim"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ContinuousInteractionBoneNamesExact")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("User provided SkeletalMesh BONES/SOCKETS list - only listed bones interact with FluidSim"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ContinuousInteractionBoneNamesExactTemp")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("User provided SkeletalMesh BONES/SOCKETS list - only listed bones interact with FluidSim"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ContinuousInteractionBoneNamesExactTemp2")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("User provided SkeletalMesh BONES/SOCKETS list - only listed bones interact with FluidSim"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("UsePAINTER_V2_ToTrackObjects")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Ninja is tracking all objects and bones entering the simulation space - representing them with a \"dot\" - a circular brush stroke, generated by a painter function. In Live 1.9 the Painter has been updated: the new version (v2) is capable to efficiently draw hundreds of dots each frame - eliminating the earlier limitation on the number of tracked objects."));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("PV2_Connect_TrackpointsWithLines")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Painter v2 could interpolate between the points that form the trajectory of a given tracked object: creating a continuous line for each tracked object. Before Live 1.9 & Painter v2, this function was limited to a single tracked object (see \"Single Target Mode\" under LiveInteraction)"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("PV2_Interpolation")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Painter v2 could interpolate between the points that form the trajectory of a given tracked object: creating a continuous line for each tracked object. Before Live 1.9 & Painter v2, this function was limited to a single tracked object (see \"Single Target Mode\" under LiveInteraction)"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("PV2_GenerateVelocity")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("(1) In UE 5.4, the GetPhysicsLinearVelocity node is broken, returns 0 ----- (2) Ninja is collecting bone and mesh velocity data using the above node ----- (3) To avoid the broken node, we could generate velocity, using (current.pos - last.pos)"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("PV2_LineDrawingFailCooldownTime")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("LineDrawing is prone to errors - resulting visual glitches. Ninja is momentarily switching back to \"dot drawing\" to avoid glitches. This TIME value (seconds) defines how long ninja \"waits\" before switching back to linedrawing"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("PV2_StopLineDrawingAboveThisVelocity")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Made to avoid sim area TELEPORT glitches --- LineDrawing in Painter v2 works by connecting last/current frame paint-marks (dots) with lines. In case the sim area moves too fast (eg. teleports), the result is a mess of long straight lines"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("SimplePainterMode")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("NinjaLive has the potential to track objects, detect collisions and write the data to a RenderTarget - this is what we call a \"Collision Painter\". --- SimplePainterMode (A) discouples Collision Painter from the rest of the system and (B) disables NinjaLive fluidsim functions --- The result is a minimal system using only 1 or 2 RenderTarget(s) - (two, in case we offset Paint-buffer in WorldSpace), keeping GPU load and memory consumption on a low level. Combined with the regular \"User Editable Output Materials\" feat, SimplePainter could be used efficiently for certain VFX types.--- See 6.4 in the Manual / Help.uasset-- See LEVEL 7"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("CameraFacingTraceMesh")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Forces the TraceMesh to continuously look towards the Player Camera. TraceMesh transform is performed by a shared, public function, stored at: /FluidNinjaLive/Core/NinjaLiveFunctions --- Important: when using NinjaLive as a component IN MOVING AGENTS (eg.: a Pawn), keep Camera Facing in the sim component switched OFF and call \"Camera Facing\" function in the owner Blueprint's Tick flow. This results in smoother rotation. Reason: the ticking of Pawn transform and the TraceMesh transform should be synchronized."));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("CameraFacing_LockY_Axis")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("TraceMesh Vertical axis locked (forced to remain vertical). Result: a \"billboard\" like camera facing."));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("UseCustomTraceSource")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Force NinjaLive to use a USER DEFINED Line Trace source POSITION - Instead Of Camera position --- The custom position is RELATIVE to NinjaLiveComponent OWNER position"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("CustomTraceSourcePosition")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
        P->SetMetaData(TEXT("tooltip"), TEXT("Force NinjaLive to use a USER DEFINED Line Trace source POSITION - Instead Of Camera position --- The custom position is RELATIVE to NinjaLiveComponent OWNER position"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("TraceMeshMovingInWorldSpace")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
        P->SetMetaData(TEXT("tooltip"), TEXT("Starting with LIVE 1.5, ninja sim containers could be embedded OR attached to moving agents to produce trails: the emitted fluid/smoke is being left behind as the sim moves in WorldSpace. The original method (A) required the users to MANUALLY tweak offset (using the \"AllFieldsOffsetBySimAreaMotion'' param on the PresetManager UI) --- and (B) performed offset every tick (causing information-loss, as a consequence of repeated bilinear filtering) --------- LIVE 1.7 features AUTOMATIC offset - that could happen every tick (Quantizer OFF) or IN STEPS (Quantizer ON) --- The QUANTIZER divides WorldSpace to cells: as the sim container moves in WorldSpace, the sim buffers and the TraceMesh is keeping up in DISCRETE STEPS, as we cross cell boundaries. Quantizer is optimal for managing LARGE SCALE sim areas (eg. snow covered field, footsteps preserved - or a large meadow with low lying fog) ------- Note: for small, fast moving sim areas (eg. torch-flame with 0.5 meter sim area) the Manual-offset + No-Quantizer combo gives better results - see Usecase Level 10"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("MovementNotQuantizedToStepsOnAxis")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
        P->SetMetaData(TEXT("tooltip"), TEXT("Quantizer (moving sim area in discrete steps) could be selectively SWITCHED OFF on a single moving axis --- eg. pawn moves uphill, and the movement-quantization is switched off on the vertical axis to ensure: the sim plane follows the pawn smoothly and always intersects the feet in the correct position"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("MovementIsLockedOnThisAxis")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
        P->SetMetaData(TEXT("tooltip"), TEXT("Attached sims follow the parent, except on the locked axis --- eg. tracking a pawn horizontally (XY) to generate footsteps, while ignoring vertical movement (Z) - so the character will NOT produce footsteps while jumping"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ForceTraceMeshToCustomVerticalPos")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Enable the forcing of TraceMesh Z-position"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ForceTraceMeshVerticalPosition")))
    {
        P->SetMetaData(TEXT("UIMin"), TEXT(""));
        P->SetMetaData(TEXT("UIMax"), TEXT(""));
        P->SetMetaData(TEXT("ClampMin"), TEXT(""));
        P->SetMetaData(TEXT("ClampMax"), TEXT(""));
        P->SetMetaData(TEXT("tooltip"), TEXT("Set TraceMesh Custom Z-position --- IF forcing is enabled"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("InteractionVolumeIsPresent")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("QuantizerStepSize")))
    {
        P->SetMetaData(TEXT("UIMin"), TEXT("0"));
        P->SetMetaData(TEXT("UIMax"), TEXT("100"));
        P->SetMetaData(TEXT("ClampMin"), TEXT("0"));
        P->SetMetaData(TEXT("ClampMax"), TEXT("100"));
        P->SetMetaData(TEXT("tooltip"), TEXT(""));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("BrushScaledInverselyByTraceMeshSize")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Brush size could be inversely scaled by canvas (TraceMesh) size. Result: a bigger canvas results in a similar brush as a small one."));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("BrushScaledByInteractingObjSize")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Brush size could be scaled by colliders: smaller object draws thinner stroke"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("UseObjBoundsInsteadOfSize")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Calculate brush size from object orthogonal BOUNING BOX - instead of world scale --- The orthogonal bounding box methods is sensitive to rotation! --- This method has been used before Live 1.7"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("GlobalBrushScale")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Scales all other setting"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("UserInputBrushScale")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Brush size modifier for user gestures"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("PrimitiveObjBrushScale")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Brush size modifier for Primitives"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("SkeletalMeshBrushScale")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Brush size modifier for SkeletalMeshes"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("LimitUnrealNativeEventTick")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Set max value for tick frequency (tick per second). This param affects NinjaLive only when \"UseUnrealNativeEventTick\" is on."));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("BrushNoiseInWorldSpace")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Use WorldSpace instead of Local UV - to map brush Density and Velocity noises on TraceMesh"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("BrushDensityNoiseScale")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Lower values means SMALLER noise features --- Sets CollisionPainter BRUSH default density noise scale"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("BrushDensityNoiseFreq")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Lower value means SLOWER noise-oscillation --- Sets CollisionPainter BRUSH default density noise anim-freq"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("BrushVelocityNoiseScale")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Lower values means SMALLER noise features --- Sets CollisionPainter BRUSH default velocity noise scale"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("BrushVelocityNoiseFreq")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Lower value means SLOWER noise-oscillation --- Sets CollisionPainter BRUSH default velocity noise anim-freq"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("EnableRayMarching")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("To set up NinjaLiveComponent for Raymarching: (1) enable this switch, (2) please make sure that you have a \"Raymarching capable\" material added to this list: LiveGeneric /OutputMaterials and (3) the material set as container DEFAULT via \"OutputMaterialSelected\" index"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("LightDirectionProvider")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Pick any object (not necessarily a light source): its transform (position OR rotation) will be used to calculate raymarched self-shadows direction."));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("LightDirectionSourceIsRotation_NOT_Pos")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("If TRUE, LightDirectionProvider's ROTATION is used to determine light direction. If FALSE, LD.Provider's relative POSITION is used as light direction"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("DistanceBasedLightAttenuation")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("If TRUE LightDirectionProvider's position is used as center, to map light strength with a radial gradient"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("AttenuationPower")))
    {
        P->SetMetaData(TEXT("UIMin"), TEXT("0"));
        P->SetMetaData(TEXT("UIMax"), TEXT("999"));
        P->SetMetaData(TEXT("ClampMin"), TEXT("0"));
        P->SetMetaData(TEXT("ClampMax"), TEXT("999"));
        P->SetMetaData(TEXT("tooltip"), TEXT("Power function applied on light attenuation gradient"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("PointLightMovementMultiplier")))
    {
        P->SetMetaData(TEXT("UIMin"), TEXT("0"));
        P->SetMetaData(TEXT("UIMax"), TEXT("999"));
        P->SetMetaData(TEXT("ClampMin"), TEXT("0"));
        P->SetMetaData(TEXT("ClampMax"), TEXT("999"));
        P->SetMetaData(TEXT("tooltip"), TEXT("Influences how WorldSpace PointLight source movement is scaled to simulation UV space"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("TwoSidedShading")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("If TRUE, the light direction angle is weighted by TraceMesh up vector"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("TwoSideBlendPow")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Influences the transition between \"light\" and \"dark\" sides of TraceMesh"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("OffsetLightVector")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Offset the direction of light vector with a constant"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ForceManualSunPosition")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("If TRUE, user provided light-source direction is used"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("SunLatitude")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("User defined light source direction, X component"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("SunLongitude")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("User defined light source direction, Y component"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("SunHeight")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("User defined light source direction, Z component"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ShowLightDirectionVector__Yellow_")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Debug feature"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ShowNiagaraSysUpvector__Red_")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Debug feature"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ShowFacingPlane")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Debug feature"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("PrintFacing")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Debug feature"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("SetInternalParamsToMaterialParamCollection")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Set \"TraceMeshSize\" and \"TraceMeshPos\" VEC3 params to a user defined \"Material Parameter Collection\" ---- USE: combined with the \"DrawInternalRenderTargetToExternal\" feature, ninja could EXPOSE ALL DATA needed to drive arbitrary external WORLD SPACE systems ---- (LOCAL SPACE systems do not need coordinate / size params)"));
        P->SetMetaData(TEXT("UIMin"), TEXT("0"));
        P->SetMetaData(TEXT("ClampMin"), TEXT("0"));
        P->SetMetaData(TEXT("UIMax"), TEXT("1"));
        P->SetMetaData(TEXT("ClampMax"), TEXT("1"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("DrawInternalRenderTargetToExternal")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Draws a selected simulation buffer to a user defined external, on disk RenderTarget uasset, per tick."));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("InternalRenderTargetsToExport")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ExternalRenderTargets")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Target file for drawing / saving"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("CollisionMask")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
        P->SetMetaData(TEXT("tooltip"), TEXT("Collision Mask is a Black-and-White texture with \"Alpha\" type encoding ------ BLACK areas repel fluid-currents and behave like an obstacle ------ Works ONLY if \"Sim-area-border-is-colliding-with-fluid\" Preset Parameter is set to 1 ------ ideal for masking static envionmental objects - eg: an altair in the middle of a fog-covered area"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("CollisionMaskIsNonDefault")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("InputSceneCaptureCamera")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Simulation density could be driven by SceneCapture Camera. IF a valid camera is provided, its input OVERRIDES Material based input. Visit LEVEL 3 / Stage 7 to see how it works!"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("InputMediaPlayer")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Simulation density could be driven by Local or Streaming Video, you could link your pre-configured media player here."));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("InputMediaSource")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Simulation density could be driven by Local or Streaming Video, you could link your media file pointer here."));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("InputMediaLoopLength")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("RandomizeNoiseOffsets")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("In case you have multiple containers placed nearby and would like to avoid visual similarity, you could randomize noises."));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("RandomizeDensityTextureOffset")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("In case you have multiple containers placed nearby and would like to avoid visual similarity, you could randomize density texture offset. Pre-requisite: tileable density texture"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("OverwritePresetDensityInput")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Preset files could refer to bitmaps as sim density and velocity inputs. The preset-reader looks up the bitmap at sim initialization. This feature enables users to easily swap input on the preset manager GUI. --- Once a VFX and the belonging preset file is final, the parsing/lookup feature is not needed anymore - we could bypass it by directly providing the input to a given sim container."));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("OverwritePresetVelocityInput")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Same as \"OverwritePresetDensityInput\""));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("SimSpeedAdjustmentLatency")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("As LOD reduces sampling FPS, the fluid would seemingly slow down. ---To counter this, we are increasing simulation RenderTG SampleOffset, so density and velocity information propagates faster.  --- At the end, sim remains normal as LOD kicks in.- Default value is 0.1 sec --- Important: when \"Bullet Time FX\" is on (\"SingleTargetMoveSetSimSpeed\"),Sim speed adjustment is controlled by collider velocity!"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("StopUsingPainterCanvasWhenIdle")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Halts collision painter RenderTarget overdraw when NO collision"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("Experimental_PSolver2KernelIndexOffset")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("NinjaLive Pressure Solver v2 uses TWO type of kernels: (A) Gaussian for the feedback blurring of Pressure Buffer and (B) Custom for the blurring of primary, raw Divergence data --- Default Kernel size is 15 --- KernelIndexOffset adjusts Gauss Kernel size, relative to the Custom Kernel size --- Eg: a \"KernelReduction\" multiplier of \"0.5\" reduces both Kernel to 7 (from 15) - and a \"KernelIndexOffset\" of \"-2\" sets the Gauss Kernel to \"two level higher\" to size \"11\" --- this param is experimental, allows us to seriously ABUSE the pressure solver - use carefully!"));
        P->SetMetaData(TEXT("UIMin"), TEXT("-6"));
        P->SetMetaData(TEXT("UIMax"), TEXT("6"));
        P->SetMetaData(TEXT("ClampMin"), TEXT("-6"));
        P->SetMetaData(TEXT("ClampMax"), TEXT("6"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("Experimental_PressureFeedback")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("There is a global feedback component in the pressure calculation. \"PressureFeedback\" is a multiplier in this process, lower values drastically kill the feedback component, resulting short lived pressure waves"));
        P->SetMetaData(TEXT("UIMin"), TEXT("0"));
        P->SetMetaData(TEXT("UIMax"), TEXT("1"));
        P->SetMetaData(TEXT("ClampMin"), TEXT("0"));
        P->SetMetaData(TEXT("ClampMax"), TEXT("1"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("DampenBrushBelowThisVelocity")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Range: 0-1 --- By default, Brush is \"Alaws ON\" until a target overlaps --- Using this THRESHOLD VALUE, we can FADE or KILL brush below a given velocity --- Example1: a pawn walks in a fluid, and we do NOT want to generate waves or turbulence when the pawn stands - set value to 0.01 --- Example2: we would like to scale/fade the brush with velocity continuously - set value to 1 ------- ZERO means the brush is always on, and not scaled by velocity"));
        P->SetMetaData(TEXT("UIMin"), TEXT("0"));
        P->SetMetaData(TEXT("UIMax"), TEXT("1"));
        P->SetMetaData(TEXT("ClampMax"), TEXT("1"));
        P->SetMetaData(TEXT("ClampMin"), TEXT("0"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("DampenIgnoresStaticMeshes")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("IF overlapping Component is StaticMesh: do NOT kill brush density --- in case the \"DampenBrushBelowThisVelocity\" feature is ON (is non-zero). Use when you'd like to exclude static object from \"velocity based filtering\" - and make them interact despite their zero velocity"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("DampenBrushFactor")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Range: 0-9 --- This value influences how target velocity scales brush density --- Near-zero values mean: even the smallest velocity causes MAX brush density --- Large values mean: only the highest velocity values scale up brush density"));
        P->SetMetaData(TEXT("UIMin"), TEXT("0"));
        P->SetMetaData(TEXT("ClampMin"), TEXT("0"));
        P->SetMetaData(TEXT("UIMax"), TEXT("9"));
        P->SetMetaData(TEXT("ClampMax"), TEXT("9"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("BrushVelocityPow")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Range: 0.1 - 9 --- Control how raw brush velocity is being forwarded to the sim --- n=1 means no change, n>1 mean lower velocity values get killed, n<1 means lower velocity values get scaled up"));
        P->SetMetaData(TEXT("UIMin"), TEXT("0.1"));
        P->SetMetaData(TEXT("ClampMin"), TEXT("0.1"));
        P->SetMetaData(TEXT("UIMax"), TEXT("2"));
        P->SetMetaData(TEXT("ClampMax"), TEXT("2"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("BrushVelocityClamp")))
    {
        P->SetMetaData(TEXT("UIMin"), TEXT("0"));
        P->SetMetaData(TEXT("UIMax"), TEXT("10"));
        P->SetMetaData(TEXT("ClampMin"), TEXT("0"));
        P->SetMetaData(TEXT("ClampMax"), TEXT("10"));
        P->SetMetaData(TEXT("tooltip"), TEXT("Clamps negative and positive velocity values"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("SimAreaMotionEffectsBrushPuncture")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("The Z component of sim area motion (perpendicular to TraceMesh) multiplies PUNCTURE"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("AllowAbsoluteBlackDensity")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Absolute ZERO black density input is causing visual artefacts when used as input for Parallax Occusion Mapping --- For this reason, Ninja uses \"very dark gray\" as density bottom. By flagging this option, 0-black could be forced"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("TraceMeshPos")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("TraceMeshLastPos")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("PressureEdgeMasking")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Range 0-1 --- When n>0, forces the pressure-buffer values to zero near the sim edges. Useful when pressure projected on a larger surface - eg. when making local ripples on a global water-surface"));
        P->SetMetaData(TEXT("UIMin"), TEXT("0"));
        P->SetMetaData(TEXT("ClampMin"), TEXT("0"));
        P->SetMetaData(TEXT("UIMax"), TEXT("1"));
        P->SetMetaData(TEXT("ClampMax"), TEXT("1"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("CoreSimMaterials")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
        P->SetMetaData(TEXT("tooltip"), TEXT("This array references ALL core simulation materials. You could optionally replace them, in case you are experimenting with own core material versions."));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("TraceMeshDeltaPos")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("NullVector")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("TraceMeshPosInitialLocal")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("TraceMeshPosInitialFractionalPart")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("TraceMeshPosInitialWorld")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("TraceMeshParentPos")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("TraceMeshParentLastPos")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("SingleTargetMode_LEGACY")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("SingleTargetMode has become OBSOLETE: Live 1.9 comes with a new tracker/painter (v2) able to draw trajectories for MULTIPLE objects (not just a single object). Enable at: NinjaLiveComponent /LiveInteraction /UsePainter_V2_ToTrackObjects - AND - PV2_Connect_TrackpointsWithLines -------------------- NOTE: SingleTargetMode (if enabled) forcibly switches OFF Painter-V2 -------------------- Original Tooltip: STM is a special mode of ninja, optimized to draw the motion trajectory of very fast objects, by interpolating between available position samples.--- See LEVEL 2 / STAGE 3.--- LIMITATION: only a single primitive / single bone could be tracked"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("SingleTargetType_LEGACY")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Define the TYPE of the tracked object! ---- How to define EXACTLY which object to track? (A) in case \"Continuous Interaction\" is ON: \"ContinuousInteractionInclusiveObjType\" AND \"SingleTargetType\" should match + users are required to fill the component/bone \"Names Exact\" fields ---- (B) in case \"Continuous Interaction\" is OFF: use the TAG or CLASS filters at NinjaLive ACTOR Details Panel /LiveInteraction - for SkeletalMeshes, also filling the \"BoneNameExact\" field!"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("SingleTargetModeSkeletalMeshIndex_LEGACY")))
    {
        P->SetMetaData(TEXT("UIMin"), TEXT("0"));
        P->SetMetaData(TEXT("UIMax"), TEXT("100"));
        P->SetMetaData(TEXT("ClampMin"), TEXT("0"));
        P->SetMetaData(TEXT("ClampMax"), TEXT("100"));
        P->SetMetaData(TEXT("tooltip"), TEXT("In case an Actor contains multiple SkeletalMeshes, users can select which one to track --- (To specify a given bone, use the first row of \"ContinuousInteractionBoneNamesExact\" array)"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("SingleTargetModeSetSimSpeed_LEGACY")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("A bullet-time like \"time dilation effect\" could be achieved: the moving speed of the single target influences fluidsim play speed--- See LEVEL 2 / STAGE 5"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("SingleTargetMode_SpeedInfluenceFactor_LEGACY")))
    {
        P->SetMetaData(TEXT("UIMin"), TEXT("0"));
        P->SetMetaData(TEXT("UIMax"), TEXT("1"));
        P->SetMetaData(TEXT("ClampMin"), TEXT("0"));
        P->SetMetaData(TEXT("ClampMax"), TEXT("1"));
        P->SetMetaData(TEXT("tooltip"), TEXT("Blend between normal sim speed and \"time dilation effect\" defined speed. ---0 = 100% normal speed, 1 = 100% dilated speed"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("EnablePainterDoubleBuffering")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Ninja by default uses a SINLGE paintbuffer to accumulate paintstrokes. We need to enable a second paintbuffer if (1) we would like to offset the PaintBuffer in WorldSpace (eg a character moves in the world, leaving footprints) or (2) we are using Painter v2 ----- NOTE: PAINTER v2 (if enabled) ENFORCES DOUBLEBUFFERING ----- NOTE2: this param was originally called \"EnablePaintBufferWorldSpaceOffset\""));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("UseLegacyCameraFacing")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Until Live 1.6, the default CameraFacing mode was \"Look at the screen center\". New default: \"Keep parallel with the near plane\""));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("TraceMeshTranslucentSortPrio")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("A. In case you’d like to prioritize a translucent tracemesh against other translucent objects:NinjaLiveComponent /LiveInteraction /TraceMeshTranslucentSortPrio - set prio here.--- B. In case you’d like to force translucent TraceMesh in front of everything, including opaque objects: you need to modify an Output-Base-Material property. Go to /FluidNinjaLive/OutputMaterials/BaseMaterials , pick the related basemat, enter mat.editor, in the mat. properties panel (on the right) find: \"Disable Depth Test\". --- Note: in the Material Instance (using the given base.mat), the \"Depth Fade Switch\"must be OFF!"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("InteractionVolume")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("NiagaraSystemsToDrive")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("Exp_PressureFeedbackComponent")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Controls ONLY the pressure feedback on the RED channel"));
        P->SetMetaData(TEXT("UIMin"), TEXT("0"));
        P->SetMetaData(TEXT("UIMax"), TEXT("9"));
        P->SetMetaData(TEXT("ClampMin"), TEXT("0"));
        P->SetMetaData(TEXT("ClampMax"), TEXT("9"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("Exp_DivergenceFeedbackComponent")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Controls ONLY the divergence feedback on the GREEN channel"));
        P->SetMetaData(TEXT("UIMin"), TEXT("0"));
        P->SetMetaData(TEXT("UIMax"), TEXT("9"));
        P->SetMetaData(TEXT("ClampMin"), TEXT("0"));
        P->SetMetaData(TEXT("ClampMax"), TEXT("9"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("Force8bitSimplePainterBuffers")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("NinjaLive has the potential to track objects, detect collisions and write the data to a RenderTarget - this is what we call \"Collision Painter\". --- SimplePainterMode (a) discouples Collision Painter from the rest of the system and (b) disables NinjaLive fluidsim functions--- The result is a minimal system using only 1 RenderTarget, keeping GPU load on a very low level. Combined with the regular \"User Editable Output Materials\" feat, SimplePainter could be used efficiently for certain VFX types.--- See 6.4 in the Manual / Help.uasset-- See LEVEL 7"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("Force8bitOutputBuffer")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("NinjaLive has the potential to track objects, detect collisions and write the data to a RenderTarget - this is what we call \"Collision Painter\". --- SimplePainterMode (a) discouples Collision Painter from the rest of the system and (b) disables NinjaLive fluidsim functions--- The result is a minimal system using only 1 RenderTarget, keeping GPU load on a very low level. Combined with the regular \"User Editable Output Materials\" feat, SimplePainter could be used efficiently for certain VFX types.--- See 6.4 in the Manual / Help.uasset-- See LEVEL 7"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("SingleTarget")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("UE5EAFLAG")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("Force2xResolutionOutputBuffer")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT(""));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ForceMaxSamplingFPS_ToNiagara")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT(""));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("WorldSpaceOffset")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("SupressUE51TextureSmearing")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("UE 5.1 seems to SMEAR (blur) fluidsim textures mapped on OPAQUE surfaces --- the issue is caused by TemporalSuperResolution (TSR) antialiasing --- by switching off the heuristic luma-flickering-detection (using console commands), the glitch could be eliminated --- See MODULE097 in the Blueprint"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("Memory_Pool_Manager")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("AdjustPainter_V2_BrushStrength")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Amplifies brush stength -- IF -- Painter v2 is enabled at NinjaLiveComponent /LiveInteraction /UsePainter_V2_ToTrackObjects"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("AdjustPainter_V2_EdgeMask")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Amplifies or weakens Edge Mask -- IF -- Painter v2 is enabled at NinjaLiveComponent /LiveInteraction /UsePainter_V2_ToTrackObjects"));
        P->SetMetaData(TEXT("ClampMin"), TEXT("0"));
        P->SetMetaData(TEXT("ClampMax"), TEXT("1"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("AdjustPainter_V2_BrushVeloNoise")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Amplifies brush velocity -- IF -- Painter v2 is enabled at NinjaLiveComponent /LiveInteraction /UsePainter_V2_ToTrackObjects"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("Painter_V2_BrushVeloNoiseTexture")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
        P->SetMetaData(TEXT("tooltip"), TEXT("This map is used as velocity noise on the radial brush-strokes in Painter V2"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("LWCSupport")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("LWC (Large World Coordinates) is an Unreal Engine method that allows users to extend scenes beyond the original (UE4) 10 kilometers radius. UE uses double precision data types (floats, vectors) in large worlds. By ENABLING this flag, we are forcing ninja to handle position data via Double Precision Vectors - and forward these Double Vectors to Materials ------ NOTE: we need to switch on LWC support on the MATERIAL side too - by setting the \"LWC support\" flag to TRUE in Output Material Instances"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("LWCAvoidNiagaraWarnings")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Skip sending LWC position data to Niagara using a regular vector variable (TraceMeshPos) - to avoid Warnings"));
    }
#endif
    for (const auto& Entry : Defaults)
    {
        FProperty* Property = FindFProperty<FProperty>(GetClass(), Entry.Name);
        if (!Property || !Property->ImportText_Direct(Entry.Text, Property->ContainerPtrToValuePtr<void>(this), this, PPF_None))
        {
            UE_LOG(LogTemp, Error, TEXT("FluidNinja original default import failed: %s.%s"), *GetClass()->GetName(), Entry.Name);
        }
    }
}
