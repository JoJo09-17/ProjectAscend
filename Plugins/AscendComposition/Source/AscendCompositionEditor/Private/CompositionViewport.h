#pragma once

#include "CoreMinimal.h"
#include "SEditorViewport.h"

struct FAscendCompositionRecord;
class FCompositionPreviewScene;
class FCompositionViewportClient;

DECLARE_DELEGATE_OneParam(FOnCompositionItemSelected, int32);

/** A self-contained, centimetre/Z-up preview. It never renders or edits the level world. */
class SCompositionViewport : public SEditorViewport
{
public:
    SLATE_BEGIN_ARGS(SCompositionViewport) {}
        SLATE_EVENT(FOnCompositionItemSelected, OnItemSelected)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);
    virtual ~SCompositionViewport() override;

    void SetRecord(const FAscendCompositionRecord* Record);
    void Focus();
    void ToggleTop();
    void ToggleBounds();
    void ToggleGrid();
    bool IsTop() const;
    bool IsBounds() const;
    bool IsGrid() const;
    bool ExportPng(const FString& Path);
    /** The caller keeps this shared brush alive while using its pointer in SImage.
     * Optional PNG bytes contain the same 140 x 116 image for persistence on the record. */
    TSharedPtr<FSlateBrush> CaptureThumbnail(TArray<uint8>* OutPng = nullptr);
    /** Decode a persisted thumbnail without constructing a preview world; invalid/oversized data returns null. */
    static TSharedPtr<FSlateBrush> ThumbnailFromPng(const TArray<uint8>& Png);

protected:
    virtual TSharedRef<FEditorViewportClient> MakeEditorViewportClient() override;
    virtual void BindCommands() override;
    virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
    bool ReadPixels(TArray<FColor>& Pixels, FIntPoint& Size);

    TSharedPtr<FCompositionPreviewScene> CompositionScene;
    TSharedPtr<FCompositionViewportClient> CompositionClient;
    FOnCompositionItemSelected OnItemSelected;
};
