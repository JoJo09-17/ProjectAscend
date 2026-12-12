#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AscendCompositionTypes.generated.h"

class UStaticMesh;
class UMaterialInterface;

UENUM(BlueprintType)
enum class EAscendCompositionPlace : uint8 { Floor, Surface, Any };

// Canonical prop coordinates: Z up, XY bounds centered, lowest point at Z=0.
UCLASS(BlueprintType)
class ASCENDCOMPOSITION_API UAscendCompositionProp : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Prop") FText DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Prop") TSoftObjectPtr<UStaticMesh> Mesh;
    // Material slot overrides; null slots inherit the shared StaticMesh's material.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Prop") TArray<TSoftObjectPtr<UMaterialInterface>> MaterialOverrides;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Prop") FRotator MeshRotation = FRotator::ZeroRotator;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Prop", meta=(ClampMin="0.001")) float MeshScale = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Support") bool bCustomSupport = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Support", meta=(EditCondition="bCustomSupport")) FVector SupportCenter = FVector(0,0,100);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Support", meta=(EditCondition="bCustomSupport")) FVector2D SupportHalfSize = FVector2D(50,50);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Variation") bool bAllowRandomScale = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Variation", meta=(ClampMin="0.01")) float MinScale = .95f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Variation", meta=(ClampMin="0.01")) float MaxScale = 1.05f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Collision") bool bEnableCollision = false;
};

USTRUCT(BlueprintType)
struct ASCENDCOMPOSITION_API FAscendCompositionEntry
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UAscendCompositionProp> Prop;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bEnabled = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) EAscendCompositionPlace Place = EAscendCompositionPlace::Any;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1", ClampMax="300")) int32 Count = 5;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1", ClampMax="20")) int32 MaxLayer = 3;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bAllowSupport = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bFillSurface = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bDenseStack = false;
};

USTRUCT(BlueprintType)
struct ASCENDCOMPOSITION_API FAscendCompositionSettings
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0", ClampMax="1")) float Naturalness = .85f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0", Units="cm")) float Gap = 2.5f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="1", ClampMax="20")) int32 MaxLayers = 6;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="16", ClampMax="4096")) int32 CandidatesPerItem = 256;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="100", ClampMax="1000000")) int32 CandidateBudget = 100000;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0", Units="cm")) float GroundHeightTolerance = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(ClampMin="0.99", ClampMax="1")) float MinimumGroundNormalZ = .999f;
    // Decorative background layers may overlap this composition; solid obstacles remain checked.
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FName> IgnoredObstacleComponentTags;
};

UCLASS(BlueprintType)
class ASCENDCOMPOSITION_API UAscendCompositionPreset : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Preset") FText DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Preset") TArray<FAscendCompositionEntry> Entries;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Preset") FAscendCompositionSettings Settings;
};

USTRUCT(BlueprintType)
struct ASCENDCOMPOSITION_API FAscendCompositionItem
{
    GENERATED_BODY()
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FGuid Id;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FGuid ParentId;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TSoftObjectPtr<UAscendCompositionProp> Prop;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TSoftObjectPtr<UStaticMesh> Mesh;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TArray<TSoftObjectPtr<UMaterialInterface>> MaterialOverrides;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FString Label;
    // Canonical prop frame -> composition-local coordinates. Uniform scale only.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FTransform Transform;
    // Mesh pivot -> canonical prop frame; includes authored rotation/scale/pivot correction.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FTransform MeshLocalTransform;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FVector HalfExtent = FVector(50);
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FVector SupportCenter = FVector(0,0,100);
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FVector2D SupportHalfSize = FVector2D(50);
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 Level = 1;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 EntryIndex = 0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bAllowSupport = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bEnableCollision = false;
};

USTRUCT(BlueprintType)
struct ASCENDCOMPOSITION_API FAscendCompositionIssue
{
    GENERATED_BODY()
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FString Asset;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 Count = 0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FString Reason;
};

USTRUCT(BlueprintType)
struct ASCENDCOMPOSITION_API FAscendCompositionRecord
{
    GENERATED_BODY()
    // Derived preview cache persisted with the level; excluded from external JSON by the editor library.
    UPROPERTY() TArray<uint8> ThumbnailPng;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FGuid Id;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FString Name;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 Seed = 184206;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) float Naturalness = .85f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 Requested = 0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) int32 CandidatesTested = 0;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TArray<FAscendCompositionItem> Items;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TArray<FAscendCompositionIssue> Issues;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TArray<FAscendCompositionEntry> EntriesSnapshot;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FAscendCompositionSettings SettingsSnapshot;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) FBox RangeSnapshot = FBox(ForceInit);
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly) bool bUseRules = true;
};
