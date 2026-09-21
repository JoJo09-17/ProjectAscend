#include "FluidNinjaOriginalActorParameters.h"
#include "UObject/UnrealType.h"

AFluidNinjaOriginalActorParameters::AFluidNinjaOriginalActorParameters()
{
    // ExportText values retain original precision, arrays and asset references.
    static const struct { const TCHAR* Name; const TCHAR* Text; } Defaults[] =
    {
        { TEXT("RT_DensityPreview"), TEXT("None") },
        { TEXT("InactiveGrayMaterial"), TEXT("/Script/Engine.MaterialInstanceConstant'/Game/FluidNinjaLive/Core/Materials/MI_FluidNinjaLive_TraceMesh_Inactive.MI_FluidNinjaLive_TraceMesh_Inactive'") },
        { TEXT("DisableBlueprint"), TEXT("False") },
        { TEXT("TimeCounterForBrush"), TEXT("0.000000") },
        { TEXT("DeltaSeconds"), TEXT("0.000000") },
        { TEXT("MousePressed"), TEXT("False") },
        { TEXT("ShowTraceMeshInEditor"), TEXT("True") },
        { TEXT("TraceMeshSize"), TEXT("(X=1.000000,Y=1.000000,Z=1.000000)") },
        { TEXT("UserInputBasedInteraction"), TEXT("NewEnumerator1") },
        { TEXT("OverlapBasedInteraction"), TEXT("True") },
        { TEXT("NinjaLIVECollisionExclude"), TEXT("") },
        { TEXT("Time"), TEXT("90.000000") },
        { TEXT("SimActivatedByPawnProximity"), TEXT("False") },
        { TEXT("ShowActivationVolumeInEditor"), TEXT("False") },
        { TEXT("ActivationVolumeSize"), TEXT("(X=50.000000,Y=50.000000,Z=50.000000)") },
        { TEXT("ActivatorProximityCheckFrequency"), TEXT("0.100000") },
        { TEXT("ActivatorType"), TEXT("ECC_Pawn") },
        { TEXT("Activator"), TEXT("None") },
        { TEXT("PawnInsideActivationBounds"), TEXT("False") },
        { TEXT("InitDone"), TEXT("False") },
        { TEXT("BeginPlaySupressed"), TEXT("False") },
        { TEXT("UseTraceMeshAsInteractionVolume"), TEXT("False") },
        { TEXT("ShowInteractionVolumeInEditor"), TEXT("False") },
        { TEXT("InteractionVolumeSize"), TEXT("(X=1.000000,Y=1.000000,Z=1.000000)") },
        { TEXT("MultipleTouchLookup"), TEXT("(False,False,False,False,False,False,False,False,False,False)") },
        { TEXT("TickRateCustom"), TEXT("0.016000") },
        { TEXT("InteractionVolumeTemplate"), TEXT("None") },
        { TEXT("TrackActorPrimitiveComponentsWithTag"), TEXT("None") },
        { TEXT("TrackActorSkeletalMeshComponentsWithTag"), TEXT("None") },
        { TEXT("OverlapFilterInclusiveObjType"), TEXT("(ObjectTypeQuery1,ObjectTypeQuery2,ObjectTypeQuery3,ObjectTypeQuery4)") },
        { TEXT("OverlapFilterInclusiveBoneNameExact"), TEXT("") },
        { TEXT("OverlapFilterInclusiveBoneNamePartial"), TEXT("") },
        { TEXT("ExcludeSpecificActorsFromOverlap"), TEXT("") },
        { TEXT("AutoExcludeLargeOverlappingObjects"), TEXT("True") },
        { TEXT("OverlapFilterInclusiveCollisionType"), TEXT("((ECC_WorldStatic, ObjectTypeQuery1),(ECC_WorldDynamic, ObjectTypeQuery2),(ECC_Pawn, ObjectTypeQuery3),(ECC_PhysicsBody, ObjectTypeQuery4),(ECC_Vehicle, ObjectTypeQuery5))") },
        { TEXT("TraceMeshInactiveBehaviour"), TEXT("NewEnumerator1") },
        { TEXT("ActivationEventsDebugPrint"), TEXT("False") },
        { TEXT("SimContainerCapacityWarning"), TEXT("True") },
        { TEXT("SaveDebugTextToLog"), TEXT("False") },
        { TEXT("DebugTextLifeTimeLength"), TEXT("8.000000") },
        { TEXT("OverlappingSkeletalMesh"), TEXT("None") },
        { TEXT("BrushStrengthTemp2"), TEXT("1.000000") },
        { TEXT("InputFeedbackTemp1"), TEXT("1.000000") },
        { TEXT("DisableAndNotTickBlock"), TEXT("False") },
        { TEXT("OverlappingComponents"), TEXT("") },
        { TEXT("OverlappingActors"), TEXT("") },
        { TEXT("SkeletalMesh_TempArray_Pairs"), TEXT("()") },
        { TEXT("OverlappingActorsInitial"), TEXT("") },
        { TEXT("OverrideComponentVariables"), TEXT("False") },
        { TEXT("AutoConnectToMemoryPool_IF_Found"), TEXT("False") },
        { TEXT("OutputFilterMaterialIndex"), TEXT("0") },
        { TEXT("ShowLODdebugMessagesOnScreen"), TEXT("False") },
        { TEXT("GlobalBrushScale"), TEXT("1.000000") },
        { TEXT("LOD1_ReduceIterations"), TEXT("False") },
        { TEXT("LOD2_ReduceSamplingFPS"), TEXT("False") },
        { TEXT("LOD3_ReduceCollisionAmount"), TEXT("False") },
        { TEXT("MinSamplingFPS"), TEXT("60") },
        { TEXT("LOD_FarBound"), TEXT("5000.000000") },
        { TEXT("LOD_NearBound"), TEXT("2000.000000") },
        { TEXT("DownscaleCollisionPainterResolution"), TEXT("1") },
        { TEXT("DownscalePressureResolution"), TEXT("1") },
        { TEXT("SingleTargetMode"), TEXT("False") },
        { TEXT("InitialActorsProcessed"), TEXT("False") },
        { TEXT("SKMeshTagged"), TEXT("False") },
        { TEXT("ForceTrackObjectsWithNocollisionFlag"), TEXT("True") },
        { TEXT("ForceTrackBonesWithSimilarName"), TEXT("False") },
        { TEXT("OverlapFilterInclusiveBoneNameExactTemp"), TEXT("") },
        { TEXT("OverlapFilterInclusiveBoneNameExactTemp2"), TEXT("") },
    };
#if WITH_EDITOR
    // Restore authored metadata verbatim, including empty tooltips and editor-only numeric hints.
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("DisableBlueprint")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Disabled sim containers do not initialize"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ShowTraceMeshInEditor")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("(1) Fluid sim Output Material is mapped on TraceMesh--- (2) Line trace is performed against TraceMesh to project 3D collision data to the 2D sim"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("TraceMeshSize")))
    {
        P->SetMetaData(TEXT("ExposeOnSpawn"), TEXT("true"));
        P->SetMetaData(TEXT("tooltip"), TEXT("Default TraceMesh is a planar mesh. For this reason, when you set size, the Z component of the input field does not have any effect on the visuals and workings. --- You can replace TraceMesh with a non-planar object, and the Z-scaling factor could be used."));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("UserInputBasedInteraction")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("If disabled, mouse and touch gestures are ignored"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("OverlapBasedInteraction")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("If disabled, collision/overlapping is ignored"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("Time")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT(""));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("SimActivatedByPawnProximity")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Container \"disabled\" state is controlled by the proximity of a user defined, arbitrary object (called \"Activator\"). --- If NO Activator is defined: using actually possessed pawn --- If container is disabled while running (eg. the Activator left the activation area), state is not preserved, container shuts down, memory returned to the manager. Re-initialized by Activator proximity (by calling \"RePlay\")"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ShowActivationVolumeInEditor")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Show Activation Bounds"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ActivationVolumeSize")))
    {
        P->SetMetaData(TEXT("ExposeOnSpawn"), TEXT("true"));
        P->SetMetaData(TEXT("tooltip"), TEXT("Set Activation Bounds"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ActivatorProximityCheckFrequency")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Activation response time: the frequency of Activator proximity tracking. Default value is 0.1 second"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ActivatorType")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Activator Collision Object Type (eg. Pawn, Vehicle, Dynamic)"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("Activator")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("User defined agent, activates given container by proximity"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("UseTraceMeshAsInteractionVolume")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
        P->SetMetaData(TEXT("tooltip"), TEXT("If TRUE, simulation uses TraceMesh to detect overlap (instead of InteractionVolume) --- use it for precise surface hit detection --- also set TraceMesh \"Collision Complexity\" to: \"Use Complex Collision As Simple\""));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ShowInteractionVolumeInEditor")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Show/hide volume"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("InteractionVolumeSize")))
    {
        P->SetMetaData(TEXT("ExposeOnSpawn"), TEXT("true"));
        P->SetMetaData(TEXT("tooltip"), TEXT("InteractionVolume detects collision/overlapping. By default, its X,Y size should be the same as the TraceMesh. It is a true 3D volume, Z extension also influences behaviour. Z-scale enables the sim container to detect objects in front of and behind the TraceMesh 2D plane."));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("InteractionVolumeTemplate")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("TrackActorPrimitiveComponentsWithTag")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Tracking the pivot point of overlapping, TAGGED Actor PrimitiveComponents - BYPASSING \"Object Type\" based overlap filters ----- define TAG here"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("TrackActorSkeletalMeshComponentsWithTag")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Tracking the user defined bones of overlapping, TAGGED Actor SkeletalMeshComponents - BYPASSING \"Object Type\" based overlap filters ----- define TAG here ------ to construct a bone-name definition list, see the \"OverlapFilterInclusiveBoneNameExact\" array, below"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("OverlapFilterInclusiveObjType")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Inclusive filter for Collision Object Type: only listed classes could cause overlap events"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("OverlapFilterInclusiveBoneNameExact")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Name specific bones to inclusively track them by the overlap detection mechanism ----- WARNING: when NO bone names are defined, ALL bones are being tracked, resulting poor performance"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("OverlapFilterInclusiveBoneNamePartial")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Type strings like \"feet\" or \"hand\" to include all bones containing the given string in their name"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ExcludeSpecificActorsFromOverlap")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Name specific actors to exclude them from overlap detection"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("AutoExcludeLargeOverlappingObjects")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Ignores colliders that are larger than the sim area"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("TraceMeshInactiveBehaviour")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Visual properties of Disabled / Deactivated state"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("InitialActorsProcessed")))
    {
        P->SetMetaData(TEXT("MultiLine"), TEXT("true"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ForceTrackObjectsWithNocollisionFlag")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("In some cases, UE changes the collision state of already tracked objects to \"No Collision\" on the fly --- for example, when a Player-controlled pawn switches to RAGDOLL. If THIS \"ForceTrack\" flag is TRUE, ninja keeps tracking these objects, despite their \"No Collision\" State ---------- Note: To make ragdoll-pawns trigger ninja overlap detection WHEN ENTERING the Interaction Volume: add a second CollisionCylinder to the doll, with \"Collision Preset = Pawn\" setting!"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("ForceTrackBonesWithSimilarName")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Ninja ingnores bone-names that occure more than once in the SkeletalMeshes of a given Actor - tracking only ONE bone on a given name. Using this switch, we could force ninja to track ALL bones with similar names."));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("OverlapFilterInclusiveBoneNameExactTemp")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Added to Live 1.8.5.5"));
    }
    if (FProperty* P = FindFProperty<FProperty>(GetClass(), TEXT("OverlapFilterInclusiveBoneNameExactTemp2")))
    {
        P->SetMetaData(TEXT("tooltip"), TEXT("Added to Live 1.8.5.5"));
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
