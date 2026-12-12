#pragma once

#include "CoreMinimal.h"
#include "EditorUndoClient.h"
#include "Widgets/SCompoundWidget.h"
#include "AscendCompositionTypes.h"
#include "UObject/StrongObjectPtr.h"

class AAscendCompositionActor;
class SCompositionViewport;
class SVerticalBox;
class SHorizontalBox;
class SScrollBox;
class SBox;
class FAssetThumbnail;
class FAssetThumbnailPool;
class FScopedTransaction;
struct FAssetData;

/** The HTML workbench's collection / viewport / inspector workflow, backed by UE assets. */
class SCompositionWorkbench final : public SCompoundWidget, public FEditorUndoClient
{
public:
    SLATE_BEGIN_ARGS(SCompositionWorkbench) {} SLATE_END_ARGS()
    void Construct(const FArguments& InArgs);
    virtual ~SCompositionWorkbench() override;
    virtual bool SupportsKeyboardFocus() const override { return true; }
    virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    virtual void Tick(const FGeometry& Geometry, double CurrentTime, float DeltaTime) override;
    virtual void PostUndo(bool bSuccess) override;
    virtual void PostRedo(bool bSuccess) override { PostUndo(bSuccess); }

private:
    struct FPresetBaseline
    {
        TArray<FAscendCompositionEntry> Entries;
        FAscendCompositionSettings Settings;
    };
    TWeakObjectPtr<AAscendCompositionActor> BoundActor;
    int32 SelectedEntry = 0;
    TSharedPtr<SCompositionViewport> Viewport;
    TSharedPtr<SVerticalBox> AssetList;
    TSharedPtr<SBox> InspectorBody;
    TSharedPtr<SHorizontalBox> RecordList;
    TSharedPtr<SScrollBox> RecordScroll;
    TSharedPtr<FAssetThumbnailPool> ThumbnailPool;
    TArray<TSharedPtr<FAssetThumbnail>> AssetThumbnails;
    // Only transient copies receive per-prop material assignments. Source mesh assets are never edited.
    TMap<FString, TStrongObjectPtr<UStaticMesh>> MaterialThumbnailMeshes;
    TMap<FGuid, TSharedPtr<FSlateBrush>> RecordThumbnails;
    TMap<FSoftObjectPath, FPresetBaseline> Baselines;
    TUniquePtr<FScopedTransaction> SliderTransaction;
    FDelegateHandle SelectionHandle;
    FDelegateHandle PropertyHandle;
    FDelegateHandle MapHandle;
    FString Status = TEXT("等待生成");
    FString Toast;
    double ToastUntil = 0;
    int32 ThumbnailFrames = 0;
    bool bRefreshPending = false;
    bool bLibraryRefreshPending = false;
    bool bTopView = false;
    bool bBounds = false;
    bool bGrid = true;

    TSharedRef<SWidget> BuildHeader();
    TSharedRef<SWidget> BuildLibrary();
    TSharedRef<SWidget> BuildWorkspace();
    TSharedRef<SWidget> BuildInspector();
    TSharedRef<SWidget> BuildRules();
    TSharedRef<SWidget> BuildExportMenu();
    UStaticMesh* ResolveThumbnailMesh(UAscendCompositionProp* Prop);
    TSharedRef<SWidget> MeshThumbnail(UAscendCompositionProp* Prop, int32 Size);
    void RebuildLibrary();
    void RebuildRecords();
    void Refresh(bool bFocus = false);
    void BindActor(AAscendCompositionActor* Actor);
    void DiscoverActor();
    void RememberPreset();
    void OnSelectionChanged(UObject* Object);
    void OnObjectChanged(UObject* Object, FPropertyChangedEvent& Event);
    void SetPreset(const FAssetData& Asset);
    void SelectEntry(int32 Index);
    void SelectViewportItem(int32 Index);
    bool CanEdit() const;
    UAscendCompositionPreset* Preset() const;
    FAscendCompositionEntry* Entry() const;
    const FAscendCompositionRecord* Record() const;
    float Naturalness() const;
    FString Tags() const;
    FString Dimensions() const;
    void EditPreset(const FText& Description, TFunctionRef<void(UAscendCompositionPreset&)> Edit);
    void EditEntry(const FText& Description, TFunctionRef<void(FAscendCompositionEntry&)> Edit);
    void EditActor(const FText& Description, TFunctionRef<void(AAscendCompositionActor&)> Edit);
    void BeginSlider(bool bActor);
    void EndSlider();
    void SetNaturalness(float Value);
    void Notify(const FString& Message);
    FReply BindOrCreate();
    FReply ResetPreset();
    FReply Generate();
    FReply Randomize();
    FReply Bake();
    FReply Undo();
    FReply DeleteRecord();
    FReply SelectRecord(int32 Index);
    FReply CopyTags();
    FReply Help();
    void ExportJson();
    void ImportJson();
    void ExportPng();
    bool ChooseFile(bool bSave, const FString& Title, const FString& DefaultName, const FString& Filter, FString& Out);
};
