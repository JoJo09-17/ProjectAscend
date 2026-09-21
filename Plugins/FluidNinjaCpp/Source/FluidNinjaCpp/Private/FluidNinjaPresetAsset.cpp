#include "FluidNinjaPresetAsset.h"
#include "Engine/DataTable.h"
#include "Engine/Texture2D.h"
#include "Misc/PackageName.h"
#include "UObject/UnrealType.h"

namespace {
const FName NumericNames[] = {TEXT("VeloOffsetX"),TEXT("VeloOffsetY"),TEXT("VeloFromBrushMotion"),TEXT("VeloStrength"),TEXT("VeloRotate"),TEXT("VeloAmpNoise"),TEXT("InputFeedback"),TEXT("FlowFeedback"),TEXT("Divergence"),TEXT("BrushSize"),TEXT("BrushStrength"),TEXT("BrushHardness"),TEXT("DensityTxtMult"),TEXT("BrushPuncture"),TEXT("VeloDirNoise"),TEXT("Speed"),TEXT("VeloFromSimAreaMotion"),TEXT("SimEdgeBouncyness"),TEXT("FadeDensityAtSimEdge"),TEXT("VeloDirNoiseSize"),TEXT("VeloDirNoiseSpeed"),TEXT("EdgeMaskWidth"),TEXT("DensityTxtScale"),TEXT("DensityTxtOffsetX"),TEXT("DensityTxtOffsetY"),TEXT("BrushNoise"),TEXT("VeloInputTile"),TEXT("VeloInputOffsetSpeed"),TEXT("DensityInputNoiseAmp"),TEXT("DensityInputNoiseOffset"),TEXT("DensityInputNoiseTile"),TEXT("BrushRnd"),TEXT("OffsetFromSimAreaMotion")};
UTexture2D* ResolveTexture(const FString& Text, const FString& Directory)
{
    if (Text.IsEmpty() || Text.Equals(TEXT("None"), ESearchCase::IgnoreCase)) return nullptr;
    const FString Path = Text.StartsWith(TEXT("/")) ? Text : Directory / Text;
    return LoadObject<UTexture2D>(nullptr, *Path);
}
}

bool UFluidNinjaPresetAsset::ImportFromDataTable(UDataTable* Table)
{
    if (!Table || !Table->GetRowStruct()) return false;
    const FStrProperty* Source = nullptr;
    for (TFieldIterator<FProperty> It(Table->GetRowStruct()); It; ++It)
        if (Table->GetRowStruct()->GetAuthoredNameForField(*It) == TEXT("SourceString"))
            Source = CastField<FStrProperty>(*It);
    if (!Source) return false;
    OriginalRows.Reset(); AdditionalValues.Reset();
    SourceTablePath = Table->GetPathName();
    SourceDirectory = FPackageName::GetLongPackagePath(Table->GetOutermost()->GetName());
    for (const auto& Row : Table->GetRowMap())
        OriginalRows.Add(Row.Key.ToString(), Source->GetPropertyValue_InContainer(Row.Value));
    AdditionalValues = OriginalRows;
    const UFluidNinjaPresetAsset* Defaults = GetDefault<UFluidNinjaPresetAsset>();
    for (FName Name : NumericNames)
    {
        const FDoubleProperty* P = FindFProperty<FDoubleProperty>(StaticClass(), Name);
        const FString* Text = OriginalRows.Find(Name.ToString());
        P->SetPropertyValue_InContainer(this, Text ? FCString::Atod(**Text) : P->GetPropertyValue_InContainer(Defaults));
        AdditionalValues.Remove(Name.ToString());
    }
    EraserMode = FCString::Atod(*OriginalRows.FindRef(TEXT("EraserMode"))) > 0;
    MetaData = OriginalRows.FindRef(TEXT("MetaData"));
    DensityTexture = ResolveTexture(OriginalRows.FindRef(TEXT("DensityTemplate")), SourceDirectory);
    VelocityTexture = ResolveTexture(OriginalRows.FindRef(TEXT("VelocityTemplate")), SourceDirectory);
    for (const TCHAR* Key : {TEXT("EraserMode"),TEXT("MetaData"),TEXT("DensityTemplate"),TEXT("VelocityTemplate")})
        AdditionalValues.Remove(Key);
    return true;
}

TMap<FString,FString> UFluidNinjaPresetAsset::GetPresetValues() const
{
    TMap<FString,FString> Values = OriginalRows;
    // Unknown legacy rows remain editable, without silently dropping source data.
    for (const auto& Row : AdditionalValues) Values.Add(Row.Key, Row.Value);
    const UFluidNinjaPresetAsset* Defaults = GetDefault<UFluidNinjaPresetAsset>();
    for (FName Name : NumericNames)
    {
        const FDoubleProperty* P = FindFProperty<FDoubleProperty>(StaticClass(), Name);
        const double Value = P->GetPropertyValue_InContainer(this);
        const FString Key = Name.ToString();
        const FString* Old = OriginalRows.Find(Key);
        const double Previous = Old ? FCString::Atod(**Old) : P->GetPropertyValue_InContainer(Defaults);
        // Preserve exact legacy strings and missing-key behavior when unedited.
        if (Value != Previous) Values.Add(Key, FString::Printf(TEXT("%.17g"), Value));
    }
    if (EraserMode != (FCString::Atod(*OriginalRows.FindRef(TEXT("EraserMode"))) > 0))
        Values.Add(TEXT("EraserMode"), EraserMode ? TEXT("1") : TEXT("0"));
    if (MetaData != OriginalRows.FindRef(TEXT("MetaData"))) Values.Add(TEXT("MetaData"), MetaData);
    return Values;
}

