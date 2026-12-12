#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "VT/RuntimeVirtualTexture.h"
#include "Tests/AutomationEditorCommon.h"
#include "AscendCompositionEditorLibrary.h"
#include "AscendCompositionActor.h"
#include "AscendCompositionTypes.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Editor.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Materials/MaterialInterface.h"
#include "Serialization/JsonSerializer.h"

namespace CompositionEditorTests
{
int32 OwnedPreviewCount(const AAscendCompositionActor* Actor)
{
    TInlineComponentArray<UStaticMeshComponent*> Components;
    Actor->GetComponents(Components);
    int32 Count=0;
    for(const UStaticMeshComponent* Component:Components)
        if(IsValid(Component)&&Component->ComponentHasTag(TEXT("AscendCompositionPreview"))) ++Count;
    return Count;
}

TArray<AStaticMeshActor*> BakedActors(UWorld* World,const AStaticMeshActor* Floor)
{
    TArray<AStaticMeshActor*> Actors;
    for(TActorIterator<AStaticMeshActor> It(World);It;++It)
        if(*It!=Floor) Actors.Add(*It);
    return Actors;
}

AStaticMeshActor* CreateFloor(UWorld* World,UStaticMesh* Cube)
{
    auto* Floor=World->SpawnActor<AStaticMeshActor>();
    Floor->GetStaticMeshComponent()->SetStaticMesh(Cube);
    Floor->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
    Floor->SetActorScale3D(FVector(20,20,.5));
    Floor->SetActorLocation(FVector(0,0,-25));
    return Floor;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCompositionEditorRoundTripTest,"Ascend.Composition.Editor.RoundTripAndBake",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCompositionEditorRoundTripTest::RunTest(const FString&)
{
    // Execute in the separate automation editor/commandlet, never on the artist's open map.
    UWorld* World=FAutomationEditorCommonUtils::CreateNewMap();
    if(!TestNotNull(TEXT("Editor test world"),World)) return false;
    UStaticMesh* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    if(!TestNotNull(TEXT("Fixture mesh"),Cube)) return false;
    auto* Floor=CompositionEditorTests::CreateFloor(World,Cube);
    auto* Prop=NewObject<UAscendCompositionProp>(GetTransientPackage()); Prop->Mesh=Cube; Prop->MeshScale=.3;
    UMaterialInterface* OverrideMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/EngineMaterials/WorldGridMaterial.WorldGridMaterial"));
    if(!TestNotNull(TEXT("Persistent material override fixture"),OverrideMaterial)) return false;
    Prop->MaterialOverrides.Add(OverrideMaterial);
    auto* Preset=NewObject<UAscendCompositionPreset>(GetTransientPackage(),NAME_None,RF_Transactional);
    FAscendCompositionEntry Entry; Entry.Prop=Prop; Entry.Count=8; Entry.Place=EAscendCompositionPlace::Floor;
    Preset->Entries.Add(Entry);
    FActorSpawnParameters Params; Params.ObjectFlags|=RF_Transactional;
    auto* Actor=World->SpawnActor<AAscendCompositionActor>(Params); Actor->Preset=Preset; Actor->bLockSeed=true;
    GEditor->ResetTransaction(FText::FromString(TEXT("Composition test fixture")));
    FString Message;
    TestTrue(TEXT("Generate on queried scene floor"),UAscendCompositionEditorLibrary::Generate(Actor,Message));
    if(!Actor->GetActiveRecord()) { AddError(Message); return false; }
    TestEqual(TEXT("All fixture props placed"),Actor->GetActiveRecord()->Items.Num(),8);
    const auto ValidateMaterialSnapshot=[&]()
    {
        for(const auto& Record:Actor->Records) for(const auto& Item:Record.Items)
        {
            TestEqual(TEXT("Record retains material slot override"),Item.MaterialOverrides.Num(),1);
            if(!Item.MaterialOverrides.IsEmpty())
                TestTrue(TEXT("Record retains original material asset"),Item.MaterialOverrides[0].LoadSynchronous()==OverrideMaterial);
        }
        for(const UStaticMeshComponent* Component:Actor->PreviewComponents)
            if(IsValid(Component)) TestTrue(TEXT("World preview applies recorded material"),Component->GetMaterial(0)==OverrideMaterial);
    };
    ValidateMaterialSnapshot();
    const auto First=Actor->GetActiveRecord()->Items;
    TestTrue(TEXT("Same locked seed generates next version"),UAscendCompositionEditorLibrary::Generate(Actor,Message));
    TestEqual(TEXT("Two separately retained versions"),Actor->Records.Num(),2);
    for(int32 I=0;I<First.Num() && I<Actor->GetActiveRecord()->Items.Num();++I)
        TestTrue(TEXT("Exact seeded initial transforms"),First[I].Transform.Equals(Actor->GetActiveRecord()->Items[I].Transform,0));
    // Changing today's DA must not rewrite materials in a retained generated version.
    Prop->MaterialOverrides.Reset();
    Actor->RebuildPreview();
    ValidateMaterialSnapshot();

    // Native actors reload by registering persisted components. Repeated registration
    // must rebuild the transient preview once, including all owned/tagged components.
    for(int32 Pass=0;Pass<2;++Pass)
    {
        Actor->UnregisterAllComponents();
        Actor->RegisterAllComponents();
        TestEqual(TEXT("Registered preview tracking count"),Actor->PreviewComponents.Num(),8);
        TestEqual(TEXT("No duplicate owned previews after registration"),CompositionEditorTests::OwnedPreviewCount(Actor),8);
        for(const UStaticMeshComponent* Component:Actor->PreviewComponents)
            TestTrue(TEXT("Restored preview is registered"),IsValid(Component)&&Component->IsRegistered());
        ValidateMaterialSnapshot();
    }

    // Actor and Box scaling author the volume; neither may stretch a prop mesh.
    const FTransform OriginalActorTransform=Actor->GetActorTransform();
    const FVector OriginalRangeScale=Actor->Range->GetRelativeScale3D();
    const FVector OriginalRangeSize=Actor->GetLocalRange().GetSize();
    const FVector ActorScale(2,3,1.5), RangeScale(1.25,.5,2);
    Actor->SetActorScale3D(ActorScale);
    Actor->SetActorRotation(FRotator(0,31,0));
    Actor->Range->SetRelativeScale3D(RangeScale);
    Actor->RebuildPreview();
    TestTrue(TEXT("Nonuniform scale expands only the authoring range"),Actor->GetLocalRange().GetSize().Equals(OriginalRangeSize*ActorScale*RangeScale,.01));
    TestTrue(TEXT("Placement frame has no inherited scale"),Actor->GetPlacementTransform().GetScale3D().Equals(FVector::OneVector));
    for(int32 I=0;I<Actor->PreviewComponents.Num()&&I<First.Num();++I)
    {
        const auto& Item=Actor->GetActiveRecord()->Items[I];
        const FTransform Expected=Item.MeshLocalTransform*Item.Transform*Actor->GetPlacementTransform();
        TestTrue(TEXT("Preview ignores range scale and keeps the canonical transform"),Actor->PreviewComponents[I]->GetComponentTransform().Equals(Expected,.01));
        TestTrue(TEXT("Preview mesh remains uniformly scaled"),Actor->PreviewComponents[I]->GetComponentScale().Equals(FVector(.3),.001));
        TestTrue(TEXT("Range editing preserves recorded placements"),Item.Transform.Equals(First[I].Transform,0));
    }
    Actor->SetActorTransform(OriginalActorTransform);
    Actor->Range->SetRelativeScale3D(OriginalRangeScale);
    Actor->RebuildPreview();
    TestTrue(TEXT("Restored range before baking"),Actor->GetLocalRange().GetSize().Equals(OriginalRangeSize,.01));

    const FString Path=FPaths::ProjectSavedDir()/TEXT("Automation/Composition/roundtrip.json");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true);
    TestTrue(TEXT("JSON export"),UAscendCompositionEditorLibrary::ExportJson(Actor,Path,Message));
    const FGuid DeletedId=Actor->GetActiveRecord()->Id;
    const int32 DeletedIndex=Actor->ActiveRecord;
    TestTrue(TEXT("Delete active version"),UAscendCompositionEditorLibrary::DeleteRecord(Actor));
    TestEqual(TEXT("One version after delete"),Actor->Records.Num(),1);
    if(!TestTrue(TEXT("Undo record deletion"),GEditor->UndoTransaction())) return false;
    TestEqual(TEXT("Undo restores both versions"),Actor->Records.Num(),2);
    TestEqual(TEXT("Undo restores active record index"),Actor->ActiveRecord,DeletedIndex);
    if(!TestNotNull(TEXT("Active record after undo"),Actor->GetActiveRecord())) return false;
    TestEqual(TEXT("Undo restores deleted record identity"),Actor->GetActiveRecord()->Id,DeletedId);
    TestEqual(TEXT("Undo rebuilds restored preview"),CompositionEditorTests::OwnedPreviewCount(Actor),8);
    ValidateMaterialSnapshot();
    if(!TestTrue(TEXT("Redo record deletion"),GEditor->RedoTransaction())) return false;
    TestEqual(TEXT("Redo removes the version again"),Actor->Records.Num(),1);
    TestEqual(TEXT("Redo has one preview per remaining item"),CompositionEditorTests::OwnedPreviewCount(Actor),8);
    if(!TestTrue(TEXT("Import restores versions"),UAscendCompositionEditorLibrary::ImportJson(Actor,Path,Message))) { AddError(Message); return false; }
    TestEqual(TEXT("Imported version count"),Actor->Records.Num(),2);
    ValidateMaterialSnapshot();
    const FString Bad=FPaths::ProjectSavedDir()/TEXT("Automation/Composition/invalid.json");
    FFileHelper::SaveStringToFile(TEXT("{\"format\":\"composition-maker-web\",\"version\":1}"),*Bad);
    TestFalse(TEXT("Reject incompatible file before mutation"),UAscendCompositionEditorLibrary::ImportJson(Actor,Bad,Message));
    TestEqual(TEXT("Rejected import preserves records"),Actor->Records.Num(),2);

    FString Json;
    TSharedPtr<FJsonObject> JsonRoot;
    if(!TestTrue(TEXT("Read exported JSON fixture"),FFileHelper::LoadFileToString(Json,*Path)&&FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),JsonRoot)&&JsonRoot.IsValid())) return false;
    const TArray<TSharedPtr<FJsonValue>>* JsonRecords=nullptr;
    if(!TestTrue(TEXT("Exported records are present"),JsonRoot->TryGetArrayField(TEXT("records"),JsonRecords)&&!JsonRecords->IsEmpty())) return false;
    const TSharedPtr<FJsonObject> FirstRecord=(*JsonRecords)[0]->AsObject();
    const TArray<TSharedPtr<FJsonValue>>* JsonItems=nullptr;
    if(!TestTrue(TEXT("Exported items are present"),FirstRecord.IsValid()&&FirstRecord->TryGetArrayField(TEXT("items"),JsonItems)&&!JsonItems->IsEmpty())) return false;
    const TArray<TSharedPtr<FJsonValue>>* JsonMaterials=nullptr;
    if(TestTrue(TEXT("JSON contains the material snapshot array"),(*JsonItems)[0]->AsObject()->TryGetArrayField(TEXT("materialOverrides"),JsonMaterials)&&JsonMaterials->Num()==1))
        TestTrue(TEXT("JSON material snapshot references the persistent asset"),(*JsonMaterials)[0]->AsString().Contains(OverrideMaterial->GetPathName()));
    (*JsonItems)[0]->AsObject()->SetNumberField(TEXT("entryIndex"),99999);
    Json.Reset();
    const FString InvalidIndexPath=FPaths::ProjectSavedDir()/TEXT("Automation/Composition/invalid_entry_index.json");
    if(!TestTrue(TEXT("Write tampered entry fixture"),FJsonSerializer::Serialize(JsonRoot.ToSharedRef(),TJsonWriterFactory<>::Create(&Json))&&FFileHelper::SaveStringToFile(Json,*InvalidIndexPath))) return false;
    const FGuid BeforeRejectedImport=Actor->GetActiveRecord()->Id;
    TestFalse(TEXT("Reject item referencing a nonexistent entry"),UAscendCompositionEditorLibrary::ImportJson(Actor,InvalidIndexPath,Message));
    TestEqual(TEXT("Invalid entry import preserves record count"),Actor->Records.Num(),2);
    if(!TestNotNull(TEXT("Active record survives rejected import"),Actor->GetActiveRecord())) return false;
    TestEqual(TEXT("Invalid entry import preserves active identity"),Actor->GetActiveRecord()->Id,BeforeRejectedImport);
    TestEqual(TEXT("Invalid entry import preserves preview"),CompositionEditorTests::OwnedPreviewCount(Actor),8);

    if(!TestTrue(TEXT("Bake static actors after restoring range scale"),UAscendCompositionEditorLibrary::Bake(Actor,Message))) { AddError(Message); return false; }
    TestFalse(TEXT("Hide duplicate world preview after bake"),Actor->bShowWorldPreview);
    TestEqual(TEXT("Bake removes world preview components"),CompositionEditorTests::OwnedPreviewCount(Actor),0);
    const auto ValidateBaked=[&]()
    {
        const auto Baked=CompositionEditorTests::BakedActors(World,Floor);
        TestEqual(TEXT("Independent baked mesh actors"),Baked.Num(),8);
        for(const AStaticMeshActor* MeshActor:Baked)
        {
            TestEqual(TEXT("Decorative collision disabled"),MeshActor->GetStaticMeshComponent()->GetCollisionEnabled(),ECollisionEnabled::NoCollision);
            TestTrue(TEXT("Baked mesh survives transactions"),MeshActor->GetStaticMeshComponent()->GetStaticMesh()==Cube);
            TestTrue(TEXT("Baked material override survives transactions"),MeshActor->GetStaticMeshComponent()->GetMaterial(0)==OverrideMaterial);
            TestTrue(TEXT("Baked mesh is not stretched by range scaling"),MeshActor->GetActorScale3D().Equals(FVector(.3),.001));
            const bool bMatches=Actor->GetActiveRecord()->Items.ContainsByPredicate([&](const FAscendCompositionItem& Item)
            { return MeshActor->GetActorTransform().Equals(Item.MeshLocalTransform*Item.Transform*Actor->GetPlacementTransform(),.01); });
            TestTrue(TEXT("Baked world transform matches the normalized record"),bMatches);
        }
    };
    ValidateBaked();
    if(!TestTrue(TEXT("Undo bake transaction"),GEditor->UndoTransaction())) return false;
    TestEqual(TEXT("Undo removes all baked actors"),CompositionEditorTests::BakedActors(World,Floor).Num(),0);
    TestTrue(TEXT("Undo restores world preview visibility"),Actor->bShowWorldPreview);
    TestEqual(TEXT("Undo bake restores one preview per item"),CompositionEditorTests::OwnedPreviewCount(Actor),8);
    ValidateMaterialSnapshot();
    if(!TestTrue(TEXT("Redo bake transaction"),GEditor->RedoTransaction())) return false;
    TestFalse(TEXT("Redo hides world preview"),Actor->bShowWorldPreview);
    TestEqual(TEXT("Redo has no duplicate preview"),CompositionEditorTests::OwnedPreviewCount(Actor),0);
    ValidateBaked();
    TestFalse(TEXT("Prevent overlapping duplicate bake"),UAscendCompositionEditorLibrary::Bake(Actor,Message));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCompositionNonMeshObstacleTest,"Ascend.Composition.Editor.NonMeshObstacleClearance",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCompositionNonMeshObstacleTest::RunTest(const FString&)
{
    UWorld* World=FAutomationEditorCommonUtils::CreateNewMap();
    if(!TestNotNull(TEXT("Obstacle test world"),World)) return false;
    UStaticMesh* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    if(!TestNotNull(TEXT("Obstacle fixture mesh"),Cube)) return false;
    CompositionEditorTests::CreateFloor(World,Cube);
    auto* Prop=NewObject<UAscendCompositionProp>(GetTransientPackage()); Prop->Mesh=Cube; Prop->MeshScale=.3;
    auto* Preset=NewObject<UAscendCompositionPreset>(GetTransientPackage());
    FAscendCompositionEntry Entry; Entry.Prop=Prop; Entry.Count=1; Entry.Place=EAscendCompositionPlace::Floor; Entry.bAllowSupport=false;
    Preset->Entries.Add(Entry); Preset->Settings.Naturalness=0; Preset->Settings.Gap=5; Preset->Settings.CandidatesPerItem=16;
    auto* Actor=World->SpawnActor<AAscendCompositionActor>(); Actor->Preset=Preset; Actor->bLockSeed=true;
    // Exactly one 30 cm footprint fits; candidates cannot evade the obstacle.
    Actor->Range->SetBoxExtent(FVector(15,15,50)); Actor->Range->SetRelativeLocation(FVector(0,0,50));
    auto* Blocker=World->SpawnActor<AActor>();
    auto* Box=NewObject<UBoxComponent>(Blocker);
    Box->SetMobility(EComponentMobility::Movable);
    Box->SetBoxExtent(FVector(1,2,15));
    Box->SetCollisionProfileName(TEXT("BlockAll"));
    Blocker->SetRootComponent(Box); Blocker->AddInstanceComponent(Box); Box->RegisterComponent();
    // This thin obstacle misses the center and all four corner ground rays.
    Blocker->SetActorLocation(FVector(10,5,15));
    FString Message;
    if(!TestTrue(TEXT("Generate with non-mesh blocking component"),UAscendCompositionEditorLibrary::Generate(Actor,Message))) { AddError(Message); return false; }
    if(!TestNotNull(TEXT("Blocked generation still records shortage"),Actor->GetActiveRecord())) return false;
    TestEqual(TEXT("Box interior cannot intersect the prop between ground samples"),Actor->GetActiveRecord()->Items.Num(),0);
    TestFalse(TEXT("Non-mesh rejection has a shortage reason"),Actor->GetActiveRecord()->Issues.IsEmpty());
    // Surface-to-surface gap is 2 cm, below the required 5 cm, without penetration.
    Blocker->SetActorLocation(FVector(18,0,15));
    if(!TestTrue(TEXT("Generate beside close non-mesh blocker"),UAscendCompositionEditorLibrary::Generate(Actor,Message))) { AddError(Message); return false; }
    TestEqual(TEXT("Non-mesh obstacle preserves authored gap"),Actor->GetActiveRecord()->Items.Num(),0);
    // Move just outside the clearance: a blocker must not disable the whole range.
    Blocker->SetActorLocation(FVector(21.5,0,15));
    if(!TestTrue(TEXT("Generate after obstacle clearance is available"),UAscendCompositionEditorLibrary::Generate(Actor,Message))) { AddError(Message); return false; }
    TestEqual(TEXT("A 5.5 cm gap permits the single fixture prop"),Actor->GetActiveRecord()->Items.Num(),1);
    Blocker->SetActorLocation(FVector(18,0,15));
    Box->ComponentTags.Add(TEXT("CompositionBackgroundLayer"));
    Preset->Settings.IgnoredObstacleComponentTags.Add(TEXT("CompositionBackgroundLayer"));
    TestTrue(TEXT("Generate with explicitly ignored background layer"),UAscendCompositionEditorLibrary::Generate(Actor,Message));
    TestEqual(TEXT("DA component filter permits decorative background overlap"),Actor->GetActiveRecord()->Items.Num(),1);
    Preset->Settings.IgnoredObstacleComponentTags.Reset();
    TestTrue(TEXT("Generate after restoring normal obstacle checks"),UAscendCompositionEditorLibrary::Generate(Actor,Message));
    TestEqual(TEXT("Unlisted component tags do not disable solid obstacle checks"),Actor->GetActiveRecord()->Items.Num(),0);
    Blocker->SetActorLocation(FVector(1000,1000,0));
    auto* Writer=World->SpawnActor<AStaticMeshActor>();
    auto* WriterComponent=Writer->GetStaticMeshComponent();
    WriterComponent->SetStaticMesh(Cube);
    WriterComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Writer->SetActorScale3D(FVector(10,10,10));
    WriterComponent->VirtualTextureRenderPassType=ERuntimeVirtualTextureMainPassType::Never;
    WriterComponent->RuntimeVirtualTextures.Add(NewObject<URuntimeVirtualTexture>(GetTransientPackage()));
    TestTrue(TEXT("Generate inside RVT-only terrain writer bounds"),UAscendCompositionEditorLibrary::Generate(Actor,Message));
    TestEqual(TEXT("RVT output helper does not block placement"),Actor->GetActiveRecord()->Items.Num(),1);
    WriterComponent->VirtualTextureRenderPassType=ERuntimeVirtualTextureMainPassType::Always;
    TestTrue(TEXT("Generate with an actual visible mesh at the same bounds"),UAscendCompositionEditorLibrary::Generate(Actor,Message));
    TestEqual(TEXT("Visible non-colliding decoration still blocks placement"),Actor->GetActiveRecord()->Items.Num(),0);
    return true;
}
#endif
