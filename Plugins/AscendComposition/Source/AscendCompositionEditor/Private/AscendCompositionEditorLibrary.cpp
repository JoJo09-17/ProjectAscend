#include "AscendCompositionEditorLibrary.h"
#include "AscendCompositionActor.h"
#include "AscendCompositionGenerator.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Selection.h"
#include "Engine/OverlapResult.h"
#include "EngineUtils.h"
#include "Editor.h"
#include "ScopedTransaction.h"
#include "PhysicsEngine/BodySetup.h"
#include "Framework/Docking/TabManager.h"
#include "JsonObjectConverter.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Materials/MaterialInterface.h"
#include "UObject/UnrealType.h"

namespace CompositionEditor
{
bool ValidMaterials(const TArray<TSoftObjectPtr<UMaterialInterface>>& Materials, const UStaticMesh* Mesh, FString& Error)
{
    if(!Mesh || Materials.Num()>Mesh->GetStaticMaterials().Num())
    { Error=TEXT("材质覆盖数量超出模型槽位数量。"); return false; }
    for(const auto& Material:Materials) if(!Material.IsNull()&&!Material.LoadSynchronous())
    { Error=TEXT("找不到覆盖材质：")+Material.ToString(); return false; }
    return true;
}

bool Ready(AAscendCompositionActor* Actor, FString& Message)
{
    if (!GEditor || GEditor->PlayWorld || !IsValid(Actor) || !Actor->GetWorld() || Actor->GetWorld()->WorldType != EWorldType::Editor)
    { Message = TEXT("请在编辑状态绑定一个关卡中的组合 Actor。"); return false; }
    const FRotator R = Actor->GetActorRotation();
    const FVector S = Actor->GetActorScale3D();
    if (!FMath::IsNearlyZero(R.Pitch,.01f) || !FMath::IsNearlyZero(R.Roll,.01f) || S.GetMin() <= 0 || S.ContainsNaN())
    { Message = TEXT("组合范围须保持水平（仅绕 Z 轴旋转），且各轴缩放为正。"); return false; }
    if (!Actor->Range || Actor->Range->GetRelativeScale3D().GetMin() <= 0 || !Actor->Range->GetRelativeRotation().IsNearlyZero(.01f) || Actor->GetLocalRange().GetSize().GetMin() < 1.f)
    { Message = TEXT("生成范围无效，请设置至少 1 cm 的范围尺寸。"); return false; }
    return true;
}

bool IgnoreObstacle(const UPrimitiveComponent* Component, const FAscendCompositionSettings& Settings)
{
    if (Component->ComponentHasTag(TEXT("CompositionIgnore"))) return true;
    for (const FName Tag : Settings.IgnoredObstacleComponentTags)
        if (!Tag.IsNone() && Component->ComponentHasTag(Tag)) return true;
    return false;
}

FAscendCompositionContext MakeContext(AAscendCompositionActor* Actor, const FAscendCompositionSettings& Settings)
{
    FAscendCompositionContext Context;
    Context.LocalBounds = Actor->GetLocalRange();
    const FTransform Placement = Actor->GetPlacementTransform();
    const FBox Range = Context.LocalBounds;
    const float Gap = FMath::IsFinite(Settings.Gap) ? FMath::Clamp(Settings.Gap,0.f,100000.f) : 0.f;
    const FBox SearchRange = Range.ExpandBy(FVector(Gap,Gap,0));
    const FBox WorldRange = SearchRange.TransformBy(Placement);
    TArray<FBox> Obstacles;
    for (TActorIterator<AActor> It(Actor->GetWorld()); It; ++It)
    {
        if (*It == Actor || It->IsHiddenEd() || It->ActorHasTag(TEXT("CompositionIgnore"))) continue;
        TInlineComponentArray<UStaticMeshComponent*> Components;
        It->GetComponents(Components);
        for (UStaticMeshComponent* Component : Components)
        {
            if (!Component->IsVisible() || !Component->GetStaticMesh() || IgnoreObstacle(Component,Settings) || !WorldRange.Intersect(Component->Bounds.GetBox())) continue;
            // RVT-only writer meshes reproduce terrain for texture output and do not
            // render in the scene or collide. Their aggregate bounds are not a solid.
            if (Component->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                Component->VirtualTextureRenderPassType==ERuntimeVirtualTextureMainPassType::Never &&
                !Component->RuntimeVirtualTextures.IsEmpty()) continue;
            const FBox MeshBox = Component->GetStaticMesh()->GetBoundingBox();
            auto AddBox = [&](const FTransform& Transform)
            {
                const FBox Local = MeshBox.TransformBy(Transform * Placement.Inverse());
                if (Local.Intersect(SearchRange)) Obstacles.Add(Local);
            };
            if (UInstancedStaticMeshComponent* Instances = Cast<UInstancedStaticMeshComponent>(Component))
            {
                for (int32 Index : Instances->GetInstancesOverlappingBox(WorldRange, true))
                { FTransform Transform; if (Instances->GetInstanceTransform(Index, Transform, true)) AddBox(Transform); }
            }
            else AddBox(Component->GetComponentTransform());
        }
    }
    const TWeakObjectPtr<AAscendCompositionActor> WeakActor(Actor);
    Context.GroundHeight = [WeakActor, Placement, Range, Settings](const FVector2D& Point, float& Height)
    {
        if (!WeakActor.IsValid()) return false;
        const FVector Start = Placement.TransformPosition(FVector(Point.X,Point.Y,Range.Max.Z + 1));
        const FVector End = Placement.TransformPosition(FVector(Point.X,Point.Y,Range.Min.Z - Settings.GroundHeightTolerance - 1));
        FCollisionQueryParams Query(SCENE_QUERY_STAT(CompositionGround), true, WeakActor.Get());
        FHitResult Hit;
        if (!WeakActor->GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Query)) return false;
        if (Hit.ImpactNormal.Z < Settings.MinimumGroundNormalZ) return false;
        Height = Placement.InverseTransformPosition(Hit.ImpactPoint).Z;
        // The range's base defines the ground band. A table/box hit above it is an obstacle,
        // not an implicitly discovered external support surface.
        return FMath::IsFinite(Height) && FMath::Abs(Height - Range.Min.Z) <= Settings.GroundHeightTolerance;
    };
    Context.IsBlocked = [Obstacles = MoveTemp(Obstacles), WeakActor, Placement, Gap, Settings](const FAscendCompositionItem& Item)
    {
        const FBox Bounds = FAscendCompositionGenerator::ItemBounds(Item);
        for (const FBox& Obstacle : Obstacles)
        {
            // A support's top may touch the bottom. Mesh bounds conservatively represent scene obstacles.
            if (Obstacle.Max.Z <= Bounds.Min.Z + .1f) continue;
            if (Bounds.Min.X < Obstacle.Max.X + Gap - .01f && Bounds.Max.X > Obstacle.Min.X - Gap + .01f &&
                Bounds.Min.Y < Obstacle.Max.Y + Gap - .01f && Bounds.Max.Y > Obstacle.Min.Y - Gap + .01f &&
                Bounds.Min.Z < Obstacle.Max.Z - .01f && Bounds.Max.Z > Obstacle.Min.Z + .01f) return true;
        }
        if (!WeakActor.IsValid()) return true;
        // Query collision geometry for volumes and non-mesh primitives as well. This is a
        // static overlap query only; no rigid-body simulation or Chaos settling is used.
        const FTransform WorldTransform = Item.Transform * Placement;
        FVector Half = Item.HalfExtent * Item.Transform.GetScale3D().X;
        Half.X += Gap; Half.Y += Gap; Half.Z = FMath::Max(.001,Half.Z-.1);
        const FVector Center = WorldTransform.TransformPosition(FVector(0,0,Item.HalfExtent.Z));
        FCollisionQueryParams Query(SCENE_QUERY_STAT(CompositionObstacles), false, WeakActor.Get());
        TArray<FOverlapResult> Hits;
        WeakActor->GetWorld()->OverlapMultiByObjectType(Hits,Center,WorldTransform.GetRotation(),
            FCollisionObjectQueryParams::AllObjects,FCollisionShape::MakeBox(Half),Query);
        for (const FOverlapResult& Hit : Hits)
        {
            const UPrimitiveComponent* Component=Hit.GetComponent();
            if (!Component || Cast<UStaticMeshComponent>(Component) || IgnoreObstacle(Component,Settings) || (Hit.GetActor() && Hit.GetActor()->ActorHasTag(TEXT("CompositionIgnore")))) continue;
            if (Component->GetCollisionResponseToChannel(ECC_Visibility)==ECR_Block ||
                Component->GetCollisionResponseToChannel(ECC_WorldStatic)==ECR_Block ||
                Component->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block) return true;
        }
        return false;
    };
    return Context;
}

bool ValidRecord(const FAscendCompositionRecord& Record, FString& Error)
{
    if (!Record.Id.IsValid() || Record.Items.Num() > 350 || Record.Name.Len() > 128 || !FMath::IsFinite(Record.Naturalness) || Record.Naturalness < 0 || Record.Naturalness > 1 || Record.EntriesSnapshot.Num() > 350)
    { Error = TEXT("组合记录数量、名称或参数无效。"); return false; }
    const auto& Settings=Record.SettingsSnapshot;
    if(!FMath::IsFinite(Settings.Gap)||Settings.Gap<0||Settings.Gap>100000||Settings.MaxLayers<1||Settings.MaxLayers>20||
        !FMath::IsFinite(Settings.GroundHeightTolerance)||Settings.GroundHeightTolerance<0||Settings.GroundHeightTolerance>100||
        !FMath::IsFinite(Settings.MinimumGroundNormalZ)||Settings.MinimumGroundNormalZ<.99f||Settings.MinimumGroundNormalZ>1)
    { Error=TEXT("记录中的几何约束参数无效。"); return false; }
    if (!Record.RangeSnapshot.IsValid || Record.RangeSnapshot.Min.ContainsNaN() || Record.RangeSnapshot.Max.ContainsNaN() ||
        Record.RangeSnapshot.GetSize().GetMin()<1 || Record.RangeSnapshot.Min.GetAbsMax()>1000000 || Record.RangeSnapshot.Max.GetAbsMax()>1000000)
    { Error=TEXT("记录中的生成范围无效。"); return false; }
    for (const auto& Entry:Record.EntriesSnapshot)
    {
        if(Entry.Count<1||Entry.Count>(Entry.bDenseStack?300:100)||Entry.MaxLayer<1||Entry.MaxLayer>20||
            static_cast<uint8>(Entry.Place)>static_cast<uint8>(EAscendCompositionPlace::Any)||!Entry.Prop.LoadSynchronous())
        { Error=TEXT("记录中的规则条目无效或缺少道具 DA。"); return false; }
    }
    TMap<FGuid,const FAscendCompositionItem*> Seen;
    TMap<int32,int32> Counts;
    for (const FAscendCompositionItem& Item : Record.Items)
    {
        const FVector Scale = Item.Transform.GetScale3D();
        if (!Item.Id.IsValid() || Seen.Contains(Item.Id) || Item.Transform.ContainsNaN() || Item.MeshLocalTransform.ContainsNaN() ||
            !Item.Transform.GetRotation().IsNormalized() || !Item.MeshLocalTransform.GetRotation().IsNormalized() ||
            Scale.GetMin() <= 0 || Scale.GetMax() > 100 || !FMath::IsNearlyEqual(Scale.X,Scale.Y) || !FMath::IsNearlyEqual(Scale.X,Scale.Z) ||
            Item.HalfExtent.ContainsNaN() || Item.HalfExtent.GetMin() <= 0 || Item.HalfExtent.GetMax() > 100000 ||
            Item.SupportCenter.ContainsNaN() || Item.SupportHalfSize.ContainsNaN() || Item.SupportHalfSize.GetMin() < 0 ||
            Item.Transform.GetTranslation().GetAbsMax() > 10000000 || Item.Level < 1 || Item.Level > 20 ||
            FMath::Abs(Item.Transform.Rotator().Pitch) > .01f || FMath::Abs(Item.Transform.Rotator().Roll) > .01f ||
            Item.Label.Len() > 256 || Item.Mesh.IsNull())
        { Error = TEXT("记录中存在无效的尺寸、姿态、层数或重复物体 ID。"); return false; }
        UStaticMesh* Mesh=Item.Mesh.LoadSynchronous();
        if (!Mesh) { Error = TEXT("找不到记录中的模型：") + Item.Mesh.ToString(); return false; }
        if (!ValidMaterials(Item.MaterialOverrides,Mesh,Error)) return false;
        const FVector BaseScale=Item.MeshLocalTransform.GetScale3D();
        const FBox Actual=Mesh->GetBounds().GetBox().TransformBy(Item.MeshLocalTransform);
        const FBox Declared(FVector(-Item.HalfExtent.X,-Item.HalfExtent.Y,0),FVector(Item.HalfExtent.X,Item.HalfExtent.Y,Item.HalfExtent.Z*2));
        if(BaseScale.GetMin()<=0||BaseScale.GetMax()>100||!FMath::IsNearlyEqual(BaseScale.X,BaseScale.Y)||!FMath::IsNearlyEqual(BaseScale.X,BaseScale.Z)||
            !Actual.Min.Equals(Declared.Min,.1)||!Actual.Max.Equals(Declared.Max,.1)||Item.Level>Settings.MaxLayers||
            Item.SupportHalfSize.GetMin()<=0||FMath::Abs(Item.SupportCenter.X)+Item.SupportHalfSize.X>Item.HalfExtent.X+.02||
            FMath::Abs(Item.SupportCenter.Y)+Item.SupportHalfSize.Y>Item.HalfExtent.Y+.02||Item.SupportCenter.Z<0||Item.SupportCenter.Z>Item.HalfExtent.Z*2+.02)
        { Error=TEXT("模型实际边界与记录尺寸或承托配置不一致。"); return false; }
        if(!Record.EntriesSnapshot.IsValidIndex(Item.EntryIndex)) { Error=TEXT("记录中的道具规则索引无效。"); return false; }
        const auto& Entry=Record.EntriesSnapshot[Item.EntryIndex];
        if(!Entry.bEnabled || Item.Prop!=Entry.Prop || Item.Level>Entry.MaxLayer ||
            ++Counts.FindOrAdd(Item.EntryIndex)>Entry.Count || Item.bAllowSupport!=(Record.bUseRules?Entry.bAllowSupport:true) ||
            (Record.bUseRules&&((Entry.Place==EAscendCompositionPlace::Floor&&Item.ParentId.IsValid())||
                (Entry.Place==EAscendCompositionPlace::Surface&&!Item.ParentId.IsValid()))))
        { Error=TEXT("记录中的道具不满足其规则快照。"); return false; }
        if(!FAscendCompositionGenerator::InsideRange(Item,Record.RangeSnapshot))
        { Error=TEXT("记录中的道具超出其生成范围。"); return false; }
        if(Item.ParentId.IsValid())
        {
            const auto* Parent=Seen.Find(Item.ParentId);
            if(!Parent||!FAscendCompositionGenerator::SupportedBy(Item,**Parent))
            { Error=TEXT("记录承托关系缺失或不完整。"); return false; }
        }
        else if(Item.Level!=1||FMath::Abs(Item.Transform.GetLocation().Z-Record.RangeSnapshot.Min.Z)>Settings.GroundHeightTolerance+.1f)
        { Error=TEXT("地面道具的层数或高度无效。"); return false; }
        for(const auto& Previous:Seen) if(FAscendCompositionGenerator::Overlap(Item,*Previous.Value,Settings.Gap))
        { Error=TEXT("记录中的道具重叠或间距不足。"); return false; }
        Seen.Add(Item.Id,&Item);
    }
    return true;
}

bool CheckPlacement(const FAscendCompositionRecord& Record, const FAscendCompositionContext& Context, FString& Message)
{
    for (int32 I = 0; I < Record.Items.Num(); ++I)
    {
        const auto& Item = Record.Items[I];
        if (!FAscendCompositionGenerator::InsideRange(Item, Context.LocalBounds) || (Context.IsBlocked && Context.IsBlocked(Item)))
        { Message = TEXT("当前结果越界或与关卡障碍重叠，请重新生成后再烘焙。"); return false; }
        if (Item.ParentId.IsValid())
        {
            const auto* Parent = Record.Items.FindByPredicate([&](const auto& P) { return P.Id == Item.ParentId; });
            if (!Parent || !FAscendCompositionGenerator::SupportedBy(Item, *Parent))
            { Message = TEXT("当前结果的承托关系无效。"); return false; }
        }
        else
        {
            float MinHeight=MAX_flt, MaxHeight=-MAX_flt;
            for (const FVector2D& XY : {FVector2D(0,0),FVector2D(-Item.HalfExtent.X,-Item.HalfExtent.Y),FVector2D(-Item.HalfExtent.X,Item.HalfExtent.Y),FVector2D(Item.HalfExtent.X,-Item.HalfExtent.Y),FVector2D(Item.HalfExtent.X,Item.HalfExtent.Y)})
            {
                const FVector Bottom = Item.Transform.TransformPosition(FVector(XY.X, XY.Y, 0)); float Height;
                if (!Context.GroundHeight || !Context.GroundHeight(FVector2D(Bottom),Height) || FMath::Abs(Height-Bottom.Z) > Record.SettingsSnapshot.GroundHeightTolerance + .2f)
                { Message = TEXT("地面或目标位置已改变，当前结果缺少水平承托，请重新生成。"); return false; }
                MinHeight=FMath::Min(MinHeight,Height); MaxHeight=FMath::Max(MaxHeight,Height);
            }
            if(MaxHeight-MinHeight>Record.SettingsSnapshot.GroundHeightTolerance+.02f) { Message=TEXT("地面高差超出允许值，请重新生成。"); return false; }
        }
        for (int32 J=0;J<I;++J) if (FAscendCompositionGenerator::Overlap(Item,Record.Items[J],Record.SettingsSnapshot.Gap))
        { Message = TEXT("结果中存在道具重叠，请重新生成。"); return false; }
    }
    return true;
}
}

void UAscendCompositionEditorLibrary::OpenWorkbench()
{ FGlobalTabmanager::Get()->TryInvokeTab(FName(TEXT("AscendCompositionWorkbench"))); }

AAscendCompositionActor* UAscendCompositionEditorLibrary::CreateComposition()
{
    if (!GEditor || GEditor->PlayWorld) return nullptr;
    UWorld* World = GEditor->GetEditorWorldContext().World(); if (!World) return nullptr;
    const FScopedTransaction Transaction(NSLOCTEXT("Composition","Create","创建道具组合"));
    FActorSpawnParameters Params; Params.ObjectFlags |= RF_Transactional;
    AAscendCompositionActor* Actor = World->SpawnActor<AAscendCompositionActor>(FVector::ZeroVector,FRotator::ZeroRotator,Params);
    if (Actor)
    {
        Actor->SetActorLabel(TEXT("Composition Maker"));
        Actor->Preset = LoadObject<UAscendCompositionPreset>(nullptr,TEXT("/Game/Composition/Presets/DA_Composition_Desk.DA_Composition_Desk"));
        GEditor->SelectNone(false,true); GEditor->SelectActor(Actor,true,true);
        Actor->MarkPackageDirty();
    }
    return Actor;
}

bool UAscendCompositionEditorLibrary::Generate(AAscendCompositionActor* Actor, FString& Message)
{
    if (!CompositionEditor::Ready(Actor,Message)) return false;
    if (!Actor->Preset) { Message=TEXT("请先选择一个组合预设 DA。"); return false; }
    int32 Existing=0; for(const auto& Record:Actor->Records) Existing+=Record.Items.Num();
    if(Actor->Records.Num()>=50 || Existing>=5000) { Message=TEXT("记录已达 50 组或 5000 个道具上限，请导出或删除部分记录。"); return false; }
    const int32 Seed=Actor->bLockSeed?Actor->Seed:static_cast<int32>(FPlatformTime::Cycles());
    const float Nature=Actor->bOverrideNaturalness?Actor->Naturalness:Actor->Preset->Settings.Naturalness;
    auto Record=FAscendCompositionGenerator::Generate(*Actor->Preset,Seed,Nature,Actor->bUseRules,CompositionEditor::MakeContext(Actor,Actor->Preset->Settings));
    if(Existing+Record.Items.Num()>5000) { Message=TEXT("生成后记录总量将超过 5000，请删除部分记录。"); return false; }
    if(Record.Requested==0) { Message=TEXT("请先勾选至少一种道具。"); return false; }
    const FScopedTransaction Transaction(NSLOCTEXT("Composition","Generate","生成组合")); Actor->Modify();
    Record.Id=FGuid::NewGuid(); Record.Name=FString::Printf(TEXT("Composition_%02d"),Actor->NextRecordNumber++);
    Actor->Seed=Seed;
    Message=FString::Printf(TEXT("已生成 %d / %d 个物体 · %d 次候选检查"),Record.Items.Num(),Record.Requested,Record.CandidatesTested);
    for(const auto& Issue:Record.Issues) Message+=FString::Printf(TEXT("\n%s ×%d：%s"),*Issue.Asset,Issue.Count,*Issue.Reason);
    Actor->Records.Add(MoveTemp(Record)); Actor->ActiveRecord=Actor->Records.Num()-1; Actor->bShowWorldPreview=true;
    Actor->RebuildPreview(); Actor->MarkPackageDirty(); GEditor->RedrawLevelEditingViewports(); return true;
}

bool UAscendCompositionEditorLibrary::SelectRecord(AAscendCompositionActor* Actor,int32 Index)
{
    FString Error; if(!CompositionEditor::Ready(Actor,Error)||!Actor->Records.IsValidIndex(Index)) return false;
    const FScopedTransaction Transaction(NSLOCTEXT("Composition","Select","切换组合")); Actor->Modify();
    Actor->ActiveRecord=Index; Actor->bShowWorldPreview=true; Actor->RebuildPreview(); Actor->MarkPackageDirty(); return true;
}

bool UAscendCompositionEditorLibrary::DeleteRecord(AAscendCompositionActor* Actor)
{
    FString Error; if(!CompositionEditor::Ready(Actor,Error)||!Actor->GetActiveRecord()) return false;
    const FScopedTransaction Transaction(NSLOCTEXT("Composition","Delete","删除组合记录")); Actor->Modify();
    Actor->Records.RemoveAt(Actor->ActiveRecord); Actor->ActiveRecord=Actor->Records.Num()-1; Actor->RebuildPreview(); Actor->MarkPackageDirty(); return true;
}

bool UAscendCompositionEditorLibrary::Randomize(AAscendCompositionActor* Actor,FString& Message)
{
    if(!CompositionEditor::Ready(Actor,Message)||!Actor->GetActiveRecord()) return false;
    const FScopedTransaction Transaction(NSLOCTEXT("Composition","Rotate","安全随机旋转")); Actor->Modify();
    auto& Record=*Actor->GetActiveRecord();
    const int32 Changed=FAscendCompositionGenerator::Randomize(Record,static_cast<int32>(FPlatformTime::Cycles()),CompositionEditor::MakeContext(Actor,Record.SettingsSnapshot));
    Actor->RebuildPreview(); Actor->MarkPackageDirty(); Message=FString::Printf(TEXT("%d 个道具通过旋转检查，其余保持原姿态。"),Changed); return true;
}

bool UAscendCompositionEditorLibrary::Bake(AAscendCompositionActor* Actor,FString& Message)
{
    if(!CompositionEditor::Ready(Actor,Message)||!Actor->GetActiveRecord()) return false;
    const auto& Record=*Actor->GetActiveRecord();
    if(Record.Items.IsEmpty()) { Message=TEXT("当前组合没有可烘焙的物体。"); return false; }
    if(!CompositionEditor::ValidRecord(Record,Message)||!CompositionEditor::CheckPlacement(Record,CompositionEditor::MakeContext(Actor,Record.SettingsSnapshot),Message)) return false;
    for(const auto& Item:Record.Items)
    {
        UStaticMesh* Mesh=Item.Mesh.LoadSynchronous();
        if(Item.bEnableCollision && (!Mesh->GetBodySetup() || Mesh->GetBodySetup()->AggGeom.GetElementCount()==0))
        { Message=TEXT("要求简单碰撞但模型没有有效简单碰撞：")+Item.Label; return false; }
    }
    const FScopedTransaction Transaction(NSLOCTEXT("Composition","Bake","烘焙组合到关卡")); Actor->Modify();
    TArray<AStaticMeshActor*> Spawned;
    for(const auto& Item:Record.Items)
    {
        FActorSpawnParameters Params; Params.ObjectFlags|=RF_Transactional; Params.OverrideLevel=Actor->GetLevel();
        auto* Baked=Actor->GetWorld()->SpawnActor<AStaticMeshActor>(Params);
        if(!Baked) { for(auto* Previous:Spawned) Actor->GetWorld()->DestroyActor(Previous); Message=TEXT("创建物体失败，已回滚本次烘焙。"); return false; }
        Baked->Modify(); Baked->GetStaticMeshComponent()->SetStaticMesh(Item.Mesh.LoadSynchronous());
        for(int32 Slot=0;Slot<Item.MaterialOverrides.Num();++Slot)
            if(!Item.MaterialOverrides[Slot].IsNull()) Baked->GetStaticMeshComponent()->SetMaterial(Slot,Item.MaterialOverrides[Slot].LoadSynchronous());
        Baked->SetActorTransform(Item.MeshLocalTransform*Item.Transform*Actor->GetPlacementTransform());
        Baked->SetActorLabel(Item.Label); Baked->SetFolderPath(FName(*(TEXT("Composition/")+Record.Name)));
        Baked->Tags.Add(FName(*(TEXT("CompositionBake_")+Record.Id.ToString(EGuidFormats::Digits))));
        Baked->GetStaticMeshComponent()->SetCollisionProfileName(Item.bEnableCollision?TEXT("BlockAll"):TEXT("NoCollision"));
        Baked->GetStaticMeshComponent()->SetCanEverAffectNavigation(Item.bEnableCollision);
        Baked->MarkPackageDirty(); Spawned.Add(Baked);
    }
    Actor->bShowWorldPreview=false; Actor->RebuildPreview(); Actor->MarkPackageDirty();
    GEditor->RedrawLevelEditingViewports(); Message=FString::Printf(TEXT("已烘焙 %d 个独立物体，可在关卡中编辑；Ctrl+Z 可撤销。"),Spawned.Num()); return true;
}

bool UAscendCompositionEditorLibrary::RefreshMaterialOverrides(AAscendCompositionActor* Actor,FString& Message)
{
    if(!CompositionEditor::Ready(Actor,Message)) return false;
    int32 Changed=0;
    for(const auto& Record:Actor->Records) for(const auto& Item:Record.Items)
    {
        UAscendCompositionProp* Prop=Item.Prop.LoadSynchronous();
        if(!Prop) { Message=TEXT("找不到记录引用的道具 DA，外观刷新未修改任何记录。"); return false; }
        if(!CompositionEditor::ValidMaterials(Prop->MaterialOverrides,Item.Mesh.LoadSynchronous(),Message)) return false;
        Changed+=Item.MaterialOverrides!=Prop->MaterialOverrides;
    }
    if(Changed==0) { Message=TEXT("所有记录的材质已是最新配置。"); return true; }
    const FScopedTransaction Transaction(NSLOCTEXT("Composition","RefreshMaterials","刷新组合材质"));
    Actor->Modify();
    for(auto& Record:Actor->Records) for(auto& Item:Record.Items)
    {
        const auto& Materials=Item.Prop.Get()->MaterialOverrides;
        if(Item.MaterialOverrides!=Materials) { Item.MaterialOverrides=Materials; Record.ThumbnailPng.Reset(); }
    }
    Actor->RebuildPreview(); Actor->MarkPackageDirty(); GEditor->RedrawLevelEditingViewports();
    FPropertyChangedEvent Event(FindFProperty<FProperty>(Actor->GetClass(),GET_MEMBER_NAME_CHECKED(AAscendCompositionActor,Records)));
    FCoreUObjectDelegates::OnObjectPropertyChanged.Broadcast(Actor,Event);
    Message=FString::Printf(TEXT("已刷新 %d 个道具的材质，摆放保持不变。"),Changed); return true;
}

bool UAscendCompositionEditorLibrary::ExportJson(AAscendCompositionActor* Actor,const FString& FilePath,FString& Message)
{
    if(!CompositionEditor::Ready(Actor,Message)) return false;
    TSharedRef<FJsonObject> Root=MakeShared<FJsonObject>();
    Root->SetStringField(TEXT("format"),TEXT("ascend-composition")); Root->SetNumberField(TEXT("version"),1);
    Root->SetStringField(TEXT("units"),TEXT("centimetres")); Root->SetStringField(TEXT("upAxis"),TEXT("Z"));
    Root->SetStringField(TEXT("preset"),Actor->Preset?Actor->Preset->GetPathName():FString());
    if(Actor->Preset)
    {
        TArray<TSharedPtr<FJsonValue>> Entries;
        for(const auto& Entry:Actor->Preset->Entries) Entries.Add(MakeShared<FJsonValueObject>(FJsonObjectConverter::UStructToJsonObject(Entry)));
        Root->SetArrayField(TEXT("workingEntries"),Entries);
        Root->SetObjectField(TEXT("workingSettings"),FJsonObjectConverter::UStructToJsonObject(Actor->Preset->Settings));
    }
    Root->SetNumberField(TEXT("seed"),Actor->Seed); Root->SetBoolField(TEXT("lockSeed"),Actor->bLockSeed);
    Root->SetBoolField(TEXT("useRules"),Actor->bUseRules); Root->SetBoolField(TEXT("overrideNaturalness"),Actor->bOverrideNaturalness);
    Root->SetNumberField(TEXT("naturalness"),Actor->Naturalness); Root->SetNumberField(TEXT("activeRecord"),Actor->ActiveRecord);
    Root->SetNumberField(TEXT("nextRecordNumber"),Actor->NextRecordNumber);
    const FBox Range=Actor->GetLocalRange();
    Root->SetStringField(TEXT("rangeMin"),Range.Min.ToString()); Root->SetStringField(TEXT("rangeMax"),Range.Max.ToString());
    TArray<TSharedPtr<FJsonValue>> Records;
    for(const auto& Record:Actor->Records) { auto Object=FJsonObjectConverter::UStructToJsonObject(Record); Object->RemoveField(TEXT("thumbnailPng")); Records.Add(MakeShared<FJsonValueObject>(Object)); }
    Root->SetArrayField(TEXT("records"),Records);
    FString Json; const auto Writer=TJsonWriterFactory<>::Create(&Json);
    if(!FJsonSerializer::Serialize(Root,Writer)||!FFileHelper::SaveStringToFile(Json,*FilePath,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
    { Message=TEXT("JSON 写入失败。"); return false; }
    Message=TEXT("已导出 UE 组合文件。"); return true;
}

bool UAscendCompositionEditorLibrary::ImportJson(AAscendCompositionActor* Actor,const FString& FilePath,FString& Message)
{
    if(!CompositionEditor::Ready(Actor,Message)) return false;
    const int64 Bytes=IFileManager::Get().FileSize(*FilePath);
    if(Bytes<0||Bytes>20*1024*1024) { Message=TEXT("文件不存在或超过 20 MB。"); return false; }
    FString Json; TSharedPtr<FJsonObject> Root;
    if(!FFileHelper::LoadFileToString(Json,*FilePath)||!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),Root)||!Root.IsValid())
    { Message=TEXT("JSON 无法解析。"); return false; }
    FString Format,Units,Up,PresetPath,MinText,MaxText; double Version=0,Seed=0,Nature=0,Active=-1,Next=1;
    bool Lock=false,Rules=true,Override=false; const TArray<TSharedPtr<FJsonValue>>* Values=nullptr;
    if(!Root->TryGetStringField(TEXT("format"),Format)||Format!=TEXT("ascend-composition")||!Root->TryGetNumberField(TEXT("version"),Version)||Version!=1||
        !Root->TryGetStringField(TEXT("units"),Units)||Units!=TEXT("centimetres")||!Root->TryGetStringField(TEXT("upAxis"),Up)||Up!=TEXT("Z")||
        !Root->TryGetArrayField(TEXT("records"),Values)||Values->Num()>50||!Root->TryGetStringField(TEXT("rangeMin"),MinText)||!Root->TryGetStringField(TEXT("rangeMax"),MaxText)||
        !Root->TryGetNumberField(TEXT("seed"),Seed)||!Root->TryGetNumberField(TEXT("naturalness"),Nature)||!Root->TryGetNumberField(TEXT("activeRecord"),Active)||
        !Root->TryGetNumberField(TEXT("nextRecordNumber"),Next)||!Root->TryGetBoolField(TEXT("lockSeed"),Lock)||!Root->TryGetBoolField(TEXT("useRules"),Rules)||
        !Root->TryGetBoolField(TEXT("overrideNaturalness"),Override)||!Root->TryGetStringField(TEXT("preset"),PresetPath))
    { Message=TEXT("请选择本 UE 工作台导出的有效文件；网页 JSON 不兼容。"); return false; }
    FVector Min,Max;
    if(!Min.InitFromString(MinText)||!Max.InitFromString(MaxText)||Min.ContainsNaN()||Max.ContainsNaN()||(Max-Min).GetMin()<1||Min.GetAbsMax()>1000000||Max.GetAbsMax()>1000000||
        !FMath::IsFinite(Seed)||Seed<MIN_int32||Seed>MAX_int32||Seed!=FMath::FloorToDouble(Seed)||!FMath::IsFinite(Nature)||Nature<0||Nature>1||
        !FMath::IsFinite(Active)||Active!=FMath::FloorToDouble(Active)||Active<-1||Active>=Values->Num()||!FMath::IsFinite(Next)||Next!=FMath::FloorToDouble(Next)||Next<1||Next>1000000)
    { Message=TEXT("范围或全局参数无效。"); return false; }
    UAscendCompositionPreset* Preset=PresetPath.IsEmpty()?nullptr:LoadObject<UAscendCompositionPreset>(nullptr,*PresetPath);
    if(!PresetPath.IsEmpty()&&!Preset) { Message=TEXT("找不到文件引用的预设 DA：")+PresetPath; return false; }
    TArray<FAscendCompositionEntry> WorkingEntries; FAscendCompositionSettings WorkingSettings;
    if(Preset)
    {
        const TArray<TSharedPtr<FJsonValue>>* EntryValues=nullptr; const TSharedPtr<FJsonObject>* SettingsObject=nullptr;
        if(!Root->TryGetArrayField(TEXT("workingEntries"),EntryValues)||EntryValues->Num()>350||!Root->TryGetObjectField(TEXT("workingSettings"),SettingsObject)||
            !FJsonObjectConverter::JsonObjectToUStruct(SettingsObject->ToSharedRef(),&WorkingSettings)||!FMath::IsFinite(WorkingSettings.Naturalness)||WorkingSettings.Naturalness<0||WorkingSettings.Naturalness>1||
            !FMath::IsFinite(WorkingSettings.Gap)||WorkingSettings.Gap<0||WorkingSettings.MaxLayers<1||WorkingSettings.MaxLayers>20||WorkingSettings.CandidatesPerItem<16||WorkingSettings.CandidatesPerItem>4096||
            WorkingSettings.CandidateBudget<100||WorkingSettings.CandidateBudget>1000000||!FMath::IsFinite(WorkingSettings.GroundHeightTolerance)||WorkingSettings.GroundHeightTolerance<0||WorkingSettings.GroundHeightTolerance>100||
            !FMath::IsFinite(WorkingSettings.MinimumGroundNormalZ)||WorkingSettings.MinimumGroundNormalZ<.99||WorkingSettings.MinimumGroundNormalZ>1)
        { Message=TEXT("文件中的工作预设参数无效。"); return false; }
        for(const auto& EntryValue:*EntryValues)
        {
            const TSharedPtr<FJsonObject>* EntryObject=nullptr; FAscendCompositionEntry Entry;
            if(!EntryValue->TryGetObject(EntryObject)||!FJsonObjectConverter::JsonObjectToUStruct(EntryObject->ToSharedRef(),&Entry)||
                Entry.Count<1||Entry.Count>(Entry.bDenseStack?300:100)||Entry.MaxLayer<1||Entry.MaxLayer>20||
                static_cast<uint8>(Entry.Place)>static_cast<uint8>(EAscendCompositionPlace::Any)||!Entry.Prop.LoadSynchronous())
            { Message=TEXT("预设条目无效或缺少所引用的道具 DA。"); return false; }
            WorkingEntries.Add(MoveTemp(Entry));
        }
    }
    TArray<FAscendCompositionRecord> Records; TSet<FGuid> Ids; int32 Total=0;
    for(const auto& Value:*Values)
    {
        const TSharedPtr<FJsonObject>* Object=nullptr; FAscendCompositionRecord Record;
        if(!Value->TryGetObject(Object)||!Object||!Object->IsValid()||!FJsonObjectConverter::JsonObjectToUStruct(Object->ToSharedRef(),&Record)||!CompositionEditor::ValidRecord(Record,Message))
        { if(Message.IsEmpty()) Message=TEXT("组合记录格式无效。"); return false; }
        if(Ids.Contains(Record.Id)||(Total+=Record.Items.Num())>5000) { Message=TEXT("记录 ID 重复或物体总量超过 5000。"); return false; }
        Record.ThumbnailPng.Reset();
        Ids.Add(Record.Id); Records.Add(MoveTemp(Record));
    }
    const FScopedTransaction Transaction(NSLOCTEXT("Composition","Import","导入组合文件")); Actor->Modify(); Actor->Range->Modify();
    if(Preset) { Preset->Modify(); Preset->Entries=MoveTemp(WorkingEntries); Preset->Settings=WorkingSettings; Preset->MarkPackageDirty(); }
    // Preserve the selected target's world anchor; replace its local authoring range and records.
    const FVector ActorScale=Actor->GetActorScale3D();
    Actor->Range->SetRelativeLocation(((Min+Max)*.5)/ActorScale); Actor->Range->SetRelativeScale3D(FVector::OneVector);
    Actor->Range->SetBoxExtent(((Max-Min)*.5)/ActorScale);
    Actor->Preset=Preset; Actor->Seed=static_cast<int32>(Seed); Actor->bLockSeed=Lock; Actor->bUseRules=Rules;
    Actor->bOverrideNaturalness=Override; Actor->Naturalness=Nature; Actor->Records=MoveTemp(Records);
    Actor->ActiveRecord=static_cast<int32>(Active); Actor->NextRecordNumber=static_cast<int32>(Next); Actor->bShowWorldPreview=true;
    Actor->RebuildPreview(); Actor->MarkPackageDirty(); Message=FString::Printf(TEXT("已导入 %d 组组合。"),Actor->Records.Num()); return true;
}
