#include "AscendCompositionActor.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"

namespace
{
    const FName PreviewTag(TEXT("AscendCompositionPreview"));
}

AAscendCompositionActor::AAscendCompositionActor()
{
    PrimaryActorTick.bCanEverTick = false;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    Range = CreateDefaultSubobject<UBoxComponent>(TEXT("GenerationRange"));
    Range->SetupAttachment(RootComponent);
    Range->SetBoxExtent(FVector(300, 300, 150));
    Range->SetRelativeLocation(FVector(0, 0, 150));
    Range->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Range->SetGenerateOverlapEvents(false);
    Range->SetCanEverAffectNavigation(false);
    Range->SetHiddenInGame(true);
    Range->ShapeColor = FColor(255, 174, 71);
    Range->SetLineThickness(1.5f);
}

FTransform AAscendCompositionActor::GetPlacementTransform() const
{
    return FTransform(GetActorQuat(), GetActorLocation(), FVector::OneVector);
}

FBox AAscendCompositionActor::GetLocalRange() const
{
    FBox Bounds(ForceInit);
    if (!Range) { return Bounds; }
    const FVector Extent = Range->GetUnscaledBoxExtent();
    const FTransform Placement = GetPlacementTransform();
    for (int32 X : {-1, 1}) { for (int32 Y : {-1, 1}) { for (int32 Z : {-1, 1})
    {
        const FVector World = Range->GetComponentTransform().TransformPosition(Extent * FVector(X, Y, Z));
        Bounds += Placement.InverseTransformPosition(World);
    } } }
    return Bounds;
}

FAscendCompositionRecord* AAscendCompositionActor::GetActiveRecord()
{
    return Records.IsValidIndex(ActiveRecord) ? &Records[ActiveRecord] : nullptr;
}

const FAscendCompositionRecord* AAscendCompositionActor::GetActiveRecord() const
{
    return Records.IsValidIndex(ActiveRecord) ? &Records[ActiveRecord] : nullptr;
}

void AAscendCompositionActor::RebuildPreview()
{
    if (bRebuildingPreview || IsTemplate()) { return; }
    TGuardValue<bool> Guard(bRebuildingPreview, true);
    TArray<UStaticMeshComponent*> Existing;
    GetComponents(Existing);
    for (UStaticMeshComponent* Component : Existing)
    {
        if (IsValid(Component) && (PreviewComponents.Contains(Component) || Component->ComponentHasTag(PreviewTag)))
        { RemoveInstanceComponent(Component); Component->DestroyComponent(); }
    }
    PreviewComponents.Reset();
    const FAscendCompositionRecord* Record = GetActiveRecord();
    if (!bShowWorldPreview || !Record || !GetWorld() || GetWorld()->IsGameWorld()) { return; }
    const FTransform Placement = GetPlacementTransform();
    for (const FAscendCompositionItem& Item : Record->Items)
    {
        UStaticMesh* Mesh = Item.Mesh.LoadSynchronous();
        if (!Mesh) { continue; }
        auto* Component = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient | RF_DuplicateTransient | RF_TextExportTransient);
        Component->ComponentTags.Add(PreviewTag);
        Component->SetupAttachment(RootComponent);
        // Authored prop scale is independent of the placement actor's range scale.
        Component->SetAbsolute(false, false, true);
        Component->SetMobility(EComponentMobility::Movable);
        Component->SetStaticMesh(Mesh);
        for (int32 Slot=0; Slot<Item.MaterialOverrides.Num(); ++Slot)
            if (!Item.MaterialOverrides[Slot].IsNull()) Component->SetMaterial(Slot,Item.MaterialOverrides[Slot].LoadSynchronous());
        Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Component->SetGenerateOverlapEvents(false);
        Component->SetCanEverAffectNavigation(false);
        AddInstanceComponent(Component);
        Component->RegisterComponent();
        Component->SetWorldTransform(Item.MeshLocalTransform * Item.Transform * Placement);
        PreviewComponents.Add(Component);
    }
}

void AAscendCompositionActor::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    RebuildPreview();
}

void AAscendCompositionActor::PostRegisterAllComponents()
{
    Super::PostRegisterAllComponents();
    // Loaded native actors do not necessarily rerun construction. Their persisted records
    // recreate only transient editor components after the root/range have registered.
    RebuildPreview();
}

#if WITH_EDITOR
void AAscendCompositionActor::PostEditUndo()
{
    Super::PostEditUndo();
    RebuildPreview();
}

void AAscendCompositionActor::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
    Super::PostEditChangeProperty(Event);
    RebuildPreview();
}
#endif
