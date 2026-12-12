#pragma once
#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "UObject/StrongObjectPtr.h"
#include "World/Expedition/CookpotScene.h"

class AAscendExpedition;
class SButton;
class SAscendCookbook : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SAscendCookbook) {} SLATE_END_ARGS()
    void Construct(const FArguments&, AAscendExpedition* InDirector);
    void FocusIngredient(int32 Preferred=0);
    bool SupportsKeyboardFocus() const override { return true; }
    FReply OnPreviewKeyDown(const FGeometry&,const FKeyEvent&) override;
    FReply OnPreviewMouseButtonDown(const FGeometry&,const FPointerEvent&) override;
    FReply OnMouseMove(const FGeometry&,const FPointerEvent&) override;
    FReply OnMouseButtonUp(const FGeometry&,const FPointerEvent&) override;
    void OnMouseCaptureLost(const FCaptureLostEvent&) override;
    void Tick(const FGeometry&,double,float) override;
private:
    TWeakObjectPtr<AAscendExpedition> Director;
    TUniquePtr<FCookpotScene> Scene;
    float RenderElapsed=1;
    FSlateBrush Brush;
    TSharedPtr<SWidget> Board;
    TSharedPtr<SButton> Cards[4], Finish, Back;
    FVector Drops[3]{}, Position[2]{}, Velocity[2]{}, Hand{};
    int32 Held=INDEX_NONE;
    bool bStir=false,bMoved=false,bSky=true,bFire=true;
    float Accumulator=0;
    FVector2D Down{};
    int32 Available(int32 Id) const;
    bool CanAdd(int32 Id) const;
    void Add(int32 Id,FVector2D Point);
    FReply Undo();
    FReply Cook(FString Action);
    FVector2D BoardPoint(const FPointerEvent&) const;
    void ResetParticles(FVector Center);
    void Simulate(float Step);
};
