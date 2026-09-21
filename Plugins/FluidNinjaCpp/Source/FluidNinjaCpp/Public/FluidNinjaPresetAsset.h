#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "FluidNinjaPresetAsset.generated.h"

class UDataTable;
class UTexture2D;

/** Typed runtime preset. Original tables remain untouched for Blueprint compatibility. */
UCLASS(BlueprintType)
class FLUIDNINJACPP_API UFluidNinjaPresetAsset : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Velocity")
    double VeloOffsetX = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Velocity")
    double VeloOffsetY = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Velocity")
    double VeloFromBrushMotion = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Velocity")
    double VeloStrength = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Velocity")
    double VeloRotate = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Velocity")
    double VeloAmpNoise = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Simulation")
    double InputFeedback = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Simulation")
    double FlowFeedback = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Simulation")
    double Divergence = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Brush")
    double BrushSize = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Brush")
    double BrushStrength = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Brush")
    double BrushHardness = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Density")
    double DensityTxtMult = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Brush")
    double BrushPuncture = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Velocity")
    double VeloDirNoise = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Simulation")
    double Speed = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Velocity")
    double VeloFromSimAreaMotion = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Simulation")
    double SimEdgeBouncyness = 0.5;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Simulation")
    double FadeDensityAtSimEdge = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Velocity")
    double VeloDirNoiseSize = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Velocity")
    double VeloDirNoiseSpeed = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Simulation")
    double EdgeMaskWidth = 0.25;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Density")
    double DensityTxtScale = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Density")
    double DensityTxtOffsetX = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Density")
    double DensityTxtOffsetY = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Brush")
    double BrushNoise = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Velocity")
    double VeloInputTile = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Velocity")
    double VeloInputOffsetSpeed = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Density")
    double DensityInputNoiseAmp = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Density")
    double DensityInputNoiseOffset = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Density")
    double DensityInputNoiseTile = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Brush")
    double BrushRnd = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Simulation")
    double OffsetFromSimAreaMotion = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Brush")
    bool EraserMode = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset", meta=(MultiLine=true))
    FString MetaData;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Textures")
    TObjectPtr<UTexture2D> DensityTexture;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Textures")
    TObjectPtr<UTexture2D> VelocityTexture;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Preset|Legacy Extras")
    TMap<FString,FString> AdditionalValues;
    // Strings only: migration provenance does not load or reference a DataTable asset.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Migration")
    FString SourceTablePath;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Migration")
    FString SourceDirectory;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Migration")
    TMap<FString,FString> OriginalRows;

    UFUNCTION(BlueprintCallable, Category="Fluid Preset|Migration")
    bool ImportFromDataTable(UDataTable* Table);
    UFUNCTION(BlueprintPure, Category="Fluid Preset")
    TMap<FString,FString> GetPresetValues() const;
};

