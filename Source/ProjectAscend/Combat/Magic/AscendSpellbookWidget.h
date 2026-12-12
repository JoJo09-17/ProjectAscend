#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Combat/Elements/AscendElementTypes.h"
#include "AscendSpellbookWidget.generated.h"

class UAscendMagicScrollComponent;
class UAscendMagicScrollDefinition;
class UAscendSpellbookSubsystem;
class SVerticalBox;
class SScrollBox;

/** Three active slots and three passive slots, showing only the character's selected element. */
UCLASS()
class PROJECTASCEND_API UAscendSpellbookWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UPROPERTY(Transient) TObjectPtr<UAscendMagicScrollComponent> Magic;
    void ReleaseInput();
    UFUNCTION() void Refresh();
    UFUNCTION(BlueprintPure, Category="Magic|UI") TArray<FName> GetVisibleScrollIds() const;
    UFUNCTION(BlueprintPure, Category="Magic|UI") FName GetSelectedScrollId() const;
    UFUNCTION(BlueprintPure, Category="Magic|UI") bool IsSelectingPassives() const { return bSelectingPassives; }
    UFUNCTION(BlueprintPure, Category="Magic|UI") int32 GetSelectedSlotIndex() const { return SelectedSlot; }
    UFUNCTION(BlueprintPure, Category="Magic|UI") EAscendElement GetSelectedElement() const;
protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual void ReleaseSlateResources(bool bReleaseChildren) override;
    virtual FReply NativeOnPreviewKeyDown(const FGeometry&, const FKeyEvent&) override;
    virtual FReply NativeOnKeyUp(const FGeometry&, const FKeyEvent&) override;
    virtual FReply NativeOnAnalogValueChanged(const FGeometry&, const FAnalogInputEvent&) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry&, const FPointerEvent&) override;
    virtual FReply NativeOnMouseButtonUp(const FGeometry&, const FPointerEvent&) override;
private:
    void CaptureInput();
    void MoveSelection(int32 Direction);
    void ChangeSlot(int32 Direction);
    UFUNCTION() void HandleElementChanged();
    FReply ToggleSlotGroup();
    FReply SelectSlotGroup(bool bPassive);
    FReply SelectGroupSlot(int32 Slot, bool bPassive);
    void RebuildDetails();
    void ClearActionInput() const;
    FReply SelectScroll(int32 Index);
    FReply SelectSlot(int32 Slot);
    FReply EquipSelected();
    FReply ClearSlot();
    FReply Close();
    FText SlotLabel(int32 Slot, bool bPassive) const;
    FSlateColor SlotColor(int32 Slot, bool bPassive) const;
    FSlateColor GroupColor(bool bPassive) const;
    FText FilterSummary() const;
    FText CurrentElementText() const;
    FSlateColor ScrollColor(int32 Index) const;
    FText AvailabilityText() const;
    FText CollectionText() const;
    FText EquipLabel() const;
    FText ScrollLabel(int32 Index) const;
    bool CanEquipSelected() const;
    bool CanClearSlot() const;
    UAscendMagicScrollDefinition* SelectedScroll() const;
    UAscendMagicScrollDefinition* SelectedSlotScroll() const;
    UAscendSpellbookSubsystem* Book() const;

    UPROPERTY(Transient) TArray<TObjectPtr<UAscendMagicScrollDefinition>> VisibleScrolls;
    UPROPERTY(Transient) TObjectPtr<UAscendSpellbookSubsystem> BoundBook;
    TSharedPtr<SVerticalBox> ScrollList;
    TSharedPtr<SVerticalBox> Details;
    TSharedPtr<SScrollBox> ScrollView;
    TArray<TSharedPtr<SWidget>> ScrollRows;
    TWeakPtr<SWidget> PreviousFocus;
    TWeakObjectPtr<APlayerController> LockedController;
    FText Status;
    int32 SelectedIndex = 0;
    int32 SelectedSlot = 1;
    bool bSelectingPassives = false;
    double AcceptAfter = 0.;
    double NextAnalogAt = 0.;
    bool bInputCaptured = false;
    bool bPreviousCursor = false;
    bool bPreviousPaused = false;
};
