#pragma once
#include "CoreMinimal.h"
#include "FluidNinjaOriginalEnums.generated.h"

UENUM(BlueprintType)
enum class EFluidNinjaSimPrecision_Enum : uint8
{
    NewEnumerator2 = 0 UMETA(DisplayName = "16 bit"),
    NewEnumerator3 = 1 UMETA(DisplayName = "32 bit"),
    SimPrecision_MAX = 2 UMETA(Hidden, DisplayName = "Sim Precision MAX"),
};

UENUM(BlueprintType)
enum class EFluidNinjaQuantizerMode : uint8
{
    NewEnumerator0 = 0 UMETA(DisplayName = "No Quantizer - No Texture Offset"),
    NewEnumerator2 = 1 UMETA(DisplayName = "No Quantizer - Texture Offset Manually Set"),
    NewEnumerator4 = 2 UMETA(DisplayName = "No Quantizer - Texture Offset Automatic - Extremes Corrected"),
    NewEnumerator5 = 3 UMETA(DisplayName = "No Quantizer - Texture Offset Automatic"),
    NewEnumerator6 = 4 UMETA(DisplayName = "Step: 1 meter - Texture Offset Automatic"),
    NewEnumerator7 = 5 UMETA(DisplayName = "Step: 2 meters - Texture Offset Automatic"),
    NewEnumerator8 = 6 UMETA(DisplayName = "Step: 3 meters - Texture Offset Automatic"),
    NewEnumerator9 = 7 UMETA(DisplayName = "Step: 4 meters - Texture Offset Automatic"),
    NewEnumerator10 = 8 UMETA(DisplayName = "Step: 5 meters - Texture Offset Automatic"),
    NewEnumerator11 = 9 UMETA(DisplayName = "Step: 10 meters - Texture Offset Automatic"),
    NewEnumerator12 = 10 UMETA(DisplayName = "Step: 20 meters - Texture Offset Automatic"),
    NewEnumerator13 = 11 UMETA(DisplayName = "Step: 30 meters - Texture Offset Automatic"),
    NewEnumerator14 = 12 UMETA(DisplayName = "Step: 50 meters - Texture Offset Automatic"),
    NewEnumerator16 = 13 UMETA(DisplayName = "Step: 100 meters - Texture Offset Automatic"),
    NewEnumerator17 = 14 UMETA(DisplayName = "Step: 500 meters - Texture Offset Automatic"),
    QuantizerMode_MAX = 15 UMETA(Hidden, DisplayName = "Quantizer Mode MAX"),
};

UENUM(BlueprintType)
enum class EFluidNinjaQuantizerAxisIgnore : uint8
{
    NewEnumerator0 = 0 UMETA(DisplayName = "X"),
    NewEnumerator1 = 1 UMETA(DisplayName = "Y"),
    NewEnumerator2 = 2 UMETA(DisplayName = "Z"),
    NewEnumerator4 = 3 UMETA(DisplayName = "CAMERA"),
    NewEnumerator5 = 4 UMETA(DisplayName = "NONE"),
    NewEnumerator6 = 5 UMETA(DisplayName = "ALL"),
    QuantizerAxisIgnore_MAX = 6 UMETA(Hidden, DisplayName = "Quantizer Axis Ignore MAX"),
};

UENUM(BlueprintType)
enum class EFluidNinjaUserInput_Enum : uint8
{
    NewEnumerator0 = 0 UMETA(DisplayName = "No user input"),
    NewEnumerator1 = 1 UMETA(DisplayName = "Mouse single"),
    NewEnumerator2 = 2 UMETA(DisplayName = "Touch single"),
    NewEnumerator4 = 3 UMETA(DisplayName = "Touch multiple"),
    UserInput_MAX = 4 UMETA(Hidden, DisplayName = "User Input MAX"),
};

UENUM(BlueprintType)
enum class EFluidNinjaRenderTargetList : uint8
{
    NewEnumerator0 = 0 UMETA(DisplayName = "RT_VelocityDensity"),
    NewEnumerator1 = 1 UMETA(DisplayName = "RT_Divergence"),
    NewEnumerator2 = 2 UMETA(DisplayName = "RT_Pressure"),
    NewEnumerator4 = 3 UMETA(DisplayName = "RT_Painter"),
    NewEnumerator13 = 4 UMETA(DisplayName = "RT_Output"),
    RenderTargetList_MAX = 5 UMETA(Hidden, DisplayName = "Render Target List MAX"),
};

UENUM(BlueprintType)
enum class EFluidNinjaSingleObjectType_Enum : uint8
{
    NewEnumerator0 = 0 UMETA(DisplayName = "Skeletal Mesh Bone"),
    NewEnumerator1 = 1 UMETA(DisplayName = "Primitive Component"),
    SingleObjectType_MAX = 2 UMETA(Hidden, DisplayName = "Single Object Type MAX"),
};

UENUM(BlueprintType)
enum class EFluidNinjaInactiveBehaviour_Enum : uint8
{
    NewEnumerator0 = 0 UMETA(DisplayName = "Hold last frame when inactive"),
    NewEnumerator1 = 1 UMETA(DisplayName = "Gray when inactive"),
    NewEnumerator2 = 2 UMETA(DisplayName = "Hidden when inactive"),
    InactiveBehaviour_MAX = 3 UMETA(Hidden, DisplayName = "Inactive Behaviour MAX"),
};
