#include "World/Expedition/AscendExpedition.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Engine/GameInstance.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Character/Player/AscendPlayerCharacter.h"
#include "Engine/TargetPoint.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/Input/SButton.h"
#include "Framework/Application/SlateApplication.h"
#include "World/Expedition/AscendCookbook.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/SBoxPanel.h"
#include "Components/CapsuleComponent.h"
#include "Engine/TriggerBox.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SLeafWidget.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
const FString SaveSlot(TEXT("Ascend_Expedition_v1"));
const FName Meat("SaltedMeat"), MeatDish("RoastMeat");
const FName Mucus("SlimeMucus"), Stew("SlimeStew");
const FName Ration("Ration"), Berry("Berry"), Gel("Gel"), Badge("Badge"), Red("Red"), Blue("Blue"), Soup("Soup"), Roast("Roast"), Fruit("Fruit");
FString Label(FName Id)
{
    static const TMap<FName,FString> Labels={{Meat,TEXT("盐渍肉")},{MeatDish,TEXT("炙盐肉排")},{Mucus,TEXT("史莱姆粘液")},{Stew,TEXT("史莱姆浓汤")},{"Token",TEXT("旅人信物")},{Ration,TEXT("干粮")},{Berry,TEXT("野果")},{Gel,TEXT("凝露")},{Badge,TEXT("小队徽章")},{Red,TEXT("绯莓药水")},{Blue,TEXT("月露药水")},{Soup,TEXT("凝露果羹")},{Roast,TEXT("烤凝露")},{Fruit,TEXT("暖果茶")}};
    return Labels.FindRef(Id);
}
FString Cmd(const TCHAR* Verb,FName Item){return FString(Verb)+Label(Item);}
}

class SExpeditionService : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SExpeditionService) {}
        SLATE_EVENT(FSimpleDelegate,OnClose)
        SLATE_EVENT(FSimpleDelegate,OnUndo)
        SLATE_ARGUMENT(TWeakPtr<SWidget>, FinishButton)
        SLATE_DEFAULT_SLOT(FArguments,Content)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args){ Close=Args._OnClose; Undo=Args._OnUndo; FinishButton=Args._FinishButton; ChildSlot[Args._Content.Widget]; }
    FReply OnPreviewKeyDown(const FGeometry&,const FKeyEvent& E) override
    {
        if(E.GetKey()==EKeys::Escape || E.GetKey()==EKeys::Gamepad_FaceButton_Right)
        {Close.ExecuteIfBound();return FReply::Handled();}
        if (Undo.IsBound() && E.GetKey()==EKeys::Gamepad_FaceButton_Left)
        {
            if (!E.IsRepeat()) Undo.Execute();
            return FReply::Handled();
        }
        if (Undo.IsBound() && E.GetKey()==EKeys::Gamepad_FaceButton_Top)
        {
            if (auto Button=FinishButton.Pin())
                return FReply::Handled().SetUserFocus(Button.ToSharedRef(),EFocusCause::Navigation);
            return FReply::Handled();
        }
        return FReply::Unhandled();
    }
private:
    FSimpleDelegate Close, Undo;
    TWeakPtr<SWidget> FinishButton;
};

class SExpeditionRoomMap : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SExpeditionRoomMap) {}
        SLATE_ARGUMENT(TWeakObjectPtr<AAscendExpedition>, Director)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args) { Director = Args._Director; }
    FVector2D ComputeDesiredSize(float) const override { return FVector2D(218, 106); }
    int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out,
                  int32 Layer, const FWidgetStyle&, bool) const override
    {
        const auto* D = Director.Get();
        if (!D || !D->VisitedRooms.Num()) return Layer;
        FBox2D Bounds(ForceInit);
        for (const FBox& Room : D->RoomBounds)
        {
            Bounds += FVector2D(Room.Min);
            Bounds += FVector2D(Room.Max);
        }
        const FVector2D Size = G.GetLocalSize();
        const double Scale = FMath::Min((Size.X-16)/Bounds.GetSize().X, (Size.Y-16)/Bounds.GetSize().Y);
        const auto Project = [&](FVector2D World) {
            FVector2D Offset = (World - Bounds.GetCenter()) * Scale;
            return Size * .5 + FVector2D(Offset.X,-Offset.Y);
        };
        const auto Rect = [&](FVector2D P, FVector2D S, FLinearColor Color, int32 Z) {
            FSlateDrawElement::MakeBox(Out, Layer+Z, G.ToPaintGeometry(FVector2f(S), FSlateLayoutTransform(FVector2f(P))),
                FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, Color);
        };
        Rect(FVector2D::ZeroVector,Size,FLinearColor(.018,.025,.037,.88),0);
        for (const auto& Link : D->RoomLinks)
        {
            if (!D->VisitedRooms.Contains(Link.X) || !D->VisitedRooms.Contains(Link.Y)) continue;
            TArray<FVector2f> Line{FVector2f(Project(FVector2D(D->RoomBounds[Link.X].GetCenter()))),
                                   FVector2f(Project(FVector2D(D->RoomBounds[Link.Y].GetCenter())))};
            FSlateDrawElement::MakeLines(Out,Layer+1,G.ToPaintGeometry(),Line,ESlateDrawEffect::None,FLinearColor(.75,.68,.50),true,3);
        }
        for (const int32 I : D->VisitedRooms)
        {
            const FBox& Room = D->RoomBounds[I];
            const FVector2D Tile = FVector2D(Room.GetSize()) * Scale * .77;
            Rect(Project(FVector2D(Room.GetCenter())) - Tile*.5,Tile,
                 I==D->VisibleRoom ? FLinearColor(.21,.52,.56) : FLinearColor(.24,.28,.32),2);
        }
        if (const APawn* Pawn = UGameplayStatics::GetPlayerPawn(D,0))
            Rect(Project(FVector2D(Pawn->GetActorLocation()))-FVector2D(2.5,2.5), FVector2D(5,5),FLinearColor(1,.83,.37),3);
        return Layer+3;
    }
private:
    TWeakObjectPtr<AAscendExpedition> Director;
};

AAscendExpedition::AAscendExpedition()
{
    PrimaryActorTick.bCanEverTick=true;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Game/Expedition/UI/M_Cookware"));
    CookpotMaterial=Material.Object;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Cel(TEXT("/Game/Expedition/UI/M_CookbookCel"));
    CookpotCel=Cel.Object;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> MeatAsset(TEXT("/Game/Expedition/Art/SaltedMeat/SM_SaltedMeat/StaticMeshes/SM_SaltedMeat"));
    SaltedMeatMesh=MeatAsset.Object;
}
bool AAscendExpedition::Store(){return UGameplayStatics::SaveGameToSlot(State,SaveSlot,0);}
bool AAscendExpedition::Add(FName Id)
{
    const int32 Limit=(Id==Ration||Id==Gel||Id==Berry||Id==Mucus||Id==Meat)?3:1;
    for(auto& S:State->Bag) if(S.Id==Id&&S.Count<Limit){++S.Count;return true;}
    if(State->Bag.Num()>=5)return false;
    auto& S=State->Bag.AddDefaulted_GetRef();S.Id=Id;S.Count=1;return true;
}
bool AAscendExpedition::Take(FName Id)
{
    int32 I=State->Bag.IndexOfByPredicate([Id](const auto& S){return S.Id==Id;});
    if(I==INDEX_NONE)return false;
    if(--State->Bag[I].Count==0)State->Bag.RemoveAt(I);
    return true;
}
void AAscendExpedition::BeginPlay()
{
    Super::BeginPlay();
    State=Cast<UAscendExpeditionSave>(UGameplayStatics::LoadGameFromSlot(SaveSlot,0));
    if(!State){State=NewObject<UAscendExpeditionSave>(this);Add(Ration);Add(Ration);Store();}
    if(bDungeon){
        TArray<int32> Available;for(int32 I=0;I<4;++I)if(!State->ReturnedTeams.Contains(I)&&State->CarriedTeam!=I)Available.Add(I);
        if(Available.Num()&&FMath::RandRange(0,3)==0)Team=Available[FMath::RandRange(0,Available.Num()-1)];
    }
    for(TActorIterator<ATargetPoint> It(GetWorld());It;++It)if(It->Tags.Num())Points.Add(It->Tags[0],It->GetActorLocation());
    if (bDungeon)
    {
        for (TActorIterator<ATriggerBox> Room(GetWorld()); Room; ++Room)
        {
            if (Room->ActorHasTag(TEXT("ExpeditionRoom")))
                RoomBounds.Add(Room->GetComponentsBoundingBox(true));
        }
        for (TActorIterator<AActor> Door(GetWorld()); Door; ++Door)
        {
            if (!Door->ActorHasTag(TEXT("ExpeditionPassage"))) continue;
            const FBox Bounds = Door->GetComponentsBoundingBox(true);
            const FVector Across = Bounds.GetSize().X < Bounds.GetSize().Y ? FVector(75,0,0) : FVector(0,75,0);
            const int32 A = RoomAt(Bounds.GetCenter()-Across);
            const int32 B = RoomAt(Bounds.GetCenter()+Across);
            if (A==INDEX_NONE || B==INDEX_NONE || A==B) continue;
            RoomLinks.Emplace(A,B);
            auto* Gate=GetWorld()->SpawnActor<AStaticMeshActor>(Bounds.GetCenter()+FVector(0,0,449),FRotator::ZeroRotator);
            if (!Gate) continue;
            Gate->Tags.Add("ExpeditionCombatGate");
            auto* Mesh=Gate->GetStaticMeshComponent();
            Mesh->SetMobility(EComponentMobility::Movable);
            Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
            if(auto* Model=Cast<AStaticMeshActor>(*Door)) Mesh->SetMaterial(0,Model->GetStaticMeshComponent()->GetMaterial(0));
            Mesh->SetCollisionProfileName(TEXT("BlockAll"));
            Gate->SetActorScale3D(FVector((Bounds.GetSize().X+44)/100,(Bounds.GetSize().Y+44)/100,9));
            Gate->SetActorHiddenInGame(true);Gate->SetActorEnableCollision(false);
            RoomDoors.FindOrAdd(A).Add(Gate);RoomDoors.FindOrAdd(B).Add(Gate);
        }
    }
    for(const auto& P:Points) if(P.Key!="Fight") SafeRooms.Add(RoomAt(P.Value));
    for (TActorIterator<ATargetPoint> It(GetWorld()); It; ++It)
    {
        if (!It->ActorHasTag("Guild") && !It->ActorHasTag("Bank") && !It->ActorHasTag("Camp")) continue;
        const FName Key=It->ActorHasTag("Guild")?FName("Guild"):It->ActorHasTag("Camp")?FName("Camp"):FName("Bank");
        auto* Prompt=NewObject<UWidgetComponent>(*It);
        Prompt->SetupAttachment(It->GetRootComponent());
        Prompt->SetRelativeLocation(FVector(0,0,170));
        Prompt->SetWidgetSpace(EWidgetSpace::Screen);
        Prompt->SetDrawAtDesiredSize(true);
        Prompt->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Prompt->RegisterComponent();
        Prompt->SetSlateWidget(SNew(SBox)[SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",13)).ShadowOffset(FVector2D(1,1)).ShadowColorAndOpacity(FLinearColor::Black).Text(FText::FromString(Key=="Camp"?TEXT("[A / F]  营地烹饪"):Key=="Bank"?TEXT("[A / F]  冒险家银行"):TEXT("[A / F]  冒险家协会")))]);
        Prompt->ComponentTags.Add(Key); ServicePrompts.Add(Prompt); Prompt->SetVisibility(false);
    }
    if(auto* View=GetWorld()->GetGameViewport()){
        if (!RoomBounds.IsEmpty())
        {
            MiniMap = SNew(SBox).HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(FMargin(14))
                [SNew(SExpeditionRoomMap).Director(this)];
            MiniMap->SetVisibility(EVisibility::HitTestInvisible);
            View->AddViewportWidgetContent(MiniMap.ToSharedRef(),6);
        }
        Overlay=SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(FMargin(0,0,0,110))
        [SNew(SBorder).Padding(9)[SNew(STextBlock).ColorAndOpacity(FLinearColor::White)
        .Text_Lambda([Weak=TWeakObjectPtr<AAscendExpedition>(this)](){return Weak.IsValid()?FText::FromString(Weak->GetDisplay()):FText::GetEmpty();})]];
        Overlay->SetVisibility(EVisibility::HitTestInvisible);View->AddViewportWidgetContent(Overlay.ToSharedRef(),5);
    }
}
void AAscendExpedition::EndPlay(const EEndPlayReason::Type Reason)
{
    CloseService();
    if(MiniMap&&GetWorld()->GetGameViewport())GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(MiniMap.ToSharedRef());
    if(Overlay&&GetWorld()->GetGameViewport())GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Overlay.ToSharedRef());
    Super::EndPlay(Reason);
}
bool AAscendExpedition::Travel()
{
    auto* Hero = Cast<AAscendPlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
    auto* ASC = Hero ? Hero->GetAbilitySystemComponent() : nullptr;
    if (!ASC || Destination.IsNull() || !Store()) return false;
    auto* Carry = GetGameInstance()->GetSubsystem<UAscendExpeditionTravelState>();
    using A = UAscendAttributeSet;
    Carry->DestinationName = Destination.GetAssetName();
    Carry->MaxHealthBase = ASC->GetNumericAttributeBase(A::GetMaxHealthAttribute());
    Carry->MaxManaBase = ASC->GetNumericAttributeBase(A::GetMaxManaAttribute());
    Carry->DamageBase = ASC->GetNumericAttributeBase(A::GetDamageAttribute());
    Carry->AttackSpeedBase = ASC->GetNumericAttributeBase(A::GetAttackSpeedAttribute());
    Carry->Health = ASC->GetNumericAttribute(A::GetHealthAttribute());
    Carry->Mana = ASC->GetNumericAttribute(A::GetManaAttribute());
    Carry->bRescued = bRescue;
    if (Hero->Elements) Hero->Elements->SaveForLevelTravel();
    UGameplayStatics::OpenLevelBySoftObjectPtr(this, Destination);
    return true;
}
TArray<FString> AAscendExpedition::Actions() const
{
    TArray<FString> A;
    if(!State)return A;
    if(bRescue){
        A.Add(TEXT("免费救回"));for(int32 I=0;I<State->Bag.Num();++I)A.Add(FString::Printf(TEXT("打捞第%d格"),I+1));
        A.Add(TEXT("整包打捞"));return A;
    }
    if(Near=="Guild"){
        if(!State->bContract)A.Add(TEXT("接受失联小队委托"));
        if(State->bLocated&&!State->bReported)A.Add(TEXT("报告小队位置"));
        if(State->bLocated&&!State->bReturnedBadge)A.Add(TEXT("交还队徽"));
    }
    if(Near=="Guild"&&State->bFoundSurvey&&!State->bDeepReport)A.Add(TEXT("提交深谷勘察"));
    if(Near=="Guild"&&State->CarriedTeam>=0)A.Add(TEXT("归还旅人信物"));
    if(Near=="Cache"&&!Used.Contains(Near))A.Add(TEXT("搜索遗迹钱袋"));
    if(Near=="Survey")A.Add(TEXT("记录深谷路标"));
    if(Near=="LostCamp"&&Team>=0&&!State->ReturnedTeams.Contains(Team)){
        A.Add(TEXT("阅读旅人手记"));
        if(State->CarriedTeam<0)A.Add(TEXT("带回旅人信物"));
    }
    if(Near=="Lift")A.Add(TEXT("乘梯下潜"));
    if(Near=="Exit")A.Add(TEXT("撤回主城"));
    if(Near=="Bank")A.Append({TEXT("全部存入"),TEXT("全部取出"),TEXT("存入1金币"),TEXT("取出1金币")});
    if(Near=="Shop"||Near=="Trader"){
        for(FName Id:{Ration,Red,Blue,Meat})A.Add(Cmd(TEXT("购买"),Id));
        if(Near=="Shop"&&!State->Recipes.Contains(Soup))A.Add(TEXT("购买果羹食谱"));
        for(FName Id:{Gel,Berry,Mucus})if(State->Bag.ContainsByPredicate([Id](const auto& S){return S.Id==Id;}))A.Add(Cmd(TEXT("出售"),Id));
    }
    if(Near=="Berry"&&!Used.Contains(Near))A.Add(TEXT("采野果"));
    if(Near=="Fight"&&bHadEncounter&&!bInCombat&&!Used.Contains(Near))A.Add(TEXT("收集凝露"));
    if(Near=="Fight"&&bHadEncounter&&!bInCombat&&!Used.Contains("SlimeHarvest"))A.Add(TEXT("收集史莱姆粘液"));
    if(Near=="Squad"&&(State->bContract||Used.Contains("RandomSquad"))){
        A.Add(TEXT("调查日志"));if(State->bLocated&&!State->bReturnedBadge&&!State->Bag.ContainsByPredicate([](const auto& S){return S.Id==Badge;}))A.Add(TEXT("带上队徽"));
    }
    if(Near=="Gate"||Near=="ReturnGate")A.Add(State->bShortcut?TEXT("通过近路"):TEXT("打开近路"));
    if(Near=="Camp"){
        for(FName Id:{Berry,Gel,Mucus,Meat})A.Add(Cmd(TEXT("投料"),Id));
        if(Ingredients.Num()){A.Append({TEXT("烹饪并装包"),TEXT("做好就吃"),TEXT("清空锅中选材")});}
        for(FName Id:{Soup,Roast,Fruit,Stew,MeatDish})if(State->Recipes.Contains(Id))A.Add(Cmd(TEXT("照谱烹饪"),Id));
    }
    TSet<FName> Listed;
    for(const auto& S:State->Bag){
        if(Listed.Contains(S.Id))continue;
        Listed.Add(S.Id);if(S.Id!=Meat&&S.Id!=Gel&&S.Id!=Mucus&&S.Id!=Badge&&S.Id!="Token")A.Add(Cmd(TEXT("使用"),S.Id));
        A.Add(Cmd(TEXT("放下一份"),S.Id));
    }
    return A;
}
int32 AAscendExpedition::ItemCount(FName Id) const
{
    int32 Count=0;
    for(const auto& Item:State->Bag) if(Item.Id==Id) Count+=Item.Count;
    return Count;
}
void AAscendExpedition::CloseService()
{
    if(!ServicePanel)return;
    if(auto* View=GetWorld()->GetGameViewport()) View->RemoveViewportWidgetContent(ServicePanel.ToSharedRef());
    ServicePanel.Reset();
    if(auto* PC=UGameplayStatics::GetPlayerController(this,0))
    {
        PC->SetIgnoreMoveInput(false);
        PC->SetInputMode(FInputModeGameOnly());
        PC->SetShowMouseCursor(false);
    }
}
void AAscendExpedition::OpenService()
{
    auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* View=GetWorld()->GetGameViewport();
    if(!View || !PC)return;
    if(ServicePanel)View->RemoveViewportWidgetContent(ServicePanel.ToSharedRef());
    else PC->SetIgnoreMoveInput(true);
    const bool Bank=Near=="Bank";
    if (Near=="Camp")
    {
        auto Book=SNew(SAscendCookbook,this);
        ServicePanel=SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)[Book];
        View->AddViewportWidgetContent(ServicePanel.ToSharedRef(),50);
        FInputModeUIOnly Mode;Mode.SetWidgetToFocus(Book);PC->SetInputMode(Mode);
        Book->FocusIngredient();
        PC->SetShowMouseCursor(true);
        return;
    }
    auto Rows=SNew(SVerticalBox);
    Rows->AddSlot().AutoHeight().Padding(0,4)[SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",27)).ColorAndOpacity(FLinearColor(1,.75,.34)).Text(FText::FromString(Bank?TEXT("冒险家银行"):TEXT("冒险家协会")))];
    const FString Summary=Bank?FString::Printf(TEXT("随身  %d 金币       存款  %d 金币"),State->Wallet,State->Bank):
        FString::Printf(TEXT("失联小队委托 · %s"),!State->bContract?TEXT("可领取"):State->bReturnedBadge?TEXT("已交还队徽"):State->bLocated?TEXT("已找到线索"):TEXT("寻找小队踪迹"));
    Rows->AddSlot().AutoHeight().Padding(0,8)[SNew(STextBlock).Text(FText::FromString(Summary))];
    if(!Message.IsEmpty()) Rows->AddSlot().AutoHeight()[SNew(STextBlock).Text(FText::FromString(Message))];
    TSharedPtr<SButton> First;
    for(const FString& Action:Actions())
    {
        if(Action.StartsWith(TEXT("使用"))||Action.StartsWith(TEXT("放下")))continue;
        TSharedPtr<SButton> Button;
        Rows->AddSlot().AutoHeight().Padding(0,3)[SAssignNew(Button,SButton).ContentPadding(FMargin(18,13)).ButtonColorAndOpacity(FLinearColor(.085,.13,.2)).Text(FText::FromString(Action)).OnClicked_Lambda([this,Action]{Perform(Action);OpenService();return FReply::Handled();})];
        if(!First) First=Button;
    }
    TSharedPtr<SButton> Back;
    Rows->AddSlot().AutoHeight().Padding(0,8)[SAssignNew(Back,SButton).Text(FText::FromString(TEXT("返回   B / Esc"))).OnClicked_Lambda([this]{CloseService();return FReply::Handled();})];
    ServicePanel=SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SExpeditionService).OnClose(FSimpleDelegate::CreateUObject(this,&AAscendExpedition::CloseService))
        [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(.025,.04,.075,1)).Padding(28)[SNew(SBox).WidthOverride(500)[Rows]]]];
    View->AddViewportWidgetContent(ServicePanel.ToSharedRef(),50);
    FInputModeUIOnly Mode;Mode.SetWidgetToFocus(First?First:Back);PC->SetInputMode(Mode);
    PC->SetShowMouseCursor(true);
}
bool AAscendExpedition::HandleStationConfirm()
{
    if (bDescending || ServicePanel) return true;
    if (!bRescue && (Near=="Bank" || Near=="Guild" || Near=="Camp")) {OpenService();return true;}
    if (Near.IsNone() && !bRescue) return false;
    const auto Options = Actions();
    if (!Options.IsValidIndex(Choice)) return false;
    Perform(Options[Choice]);
    return true;
}

FString AAscendExpedition::GetDisplay() const
{
    if(!State)return {};
    FString Bag;for(const auto& S:State->Bag)Bag+=FString::Printf(TEXT("%s×%d  "),*Label(S.Id),S.Count);
    const auto A=Actions();const FString Current=A.IsValidIndex(Choice)?A[Choice]:TEXT("探索附近地点");
    FString Extra;
    if(Near=="Guild")Extra=State->bSeenSlime?TEXT("预计遭遇：史莱姆"):TEXT("预计遭遇：？");
    if(Near=="Camp"){Extra=TEXT("笔记：凝露与野果可炖成果羹。锅中：");for(FName I:Ingredients)Extra+=Label(I)+TEXT(" ");}
    if(bRescue)Extra=FString::Printf(TEXT("协会救援 · 单格 %d / 整包 %d 金币"),RescuePrice(),RescuePrice()*3);
    return FString::Printf(TEXT("%s  ·  钱包 %d 金币\n行囊 %d/5　%s\n%s\n[左右方向键 / 十字键] 选择　[F / %s] %s\n%s"),bDungeon?TEXT("天穹庭"):TEXT("天空主城"),State->Wallet,State->Bag.Num(),*Bag,*Extra,Near.IsNone() && !bRescue ? TEXT("十字键上") : TEXT("A"),*Current,*Message);
}
void AAscendExpedition::RefreshMenu(){Choice=0;Ingredients.Reset();}
int32 AAscendExpedition::RescuePrice() const{return Used.Contains("Deep")?10:5;}
bool AAscendExpedition::Perform(FString Action)
{
    if(bDescending || !Actions().Contains(Action))return false;
    auto* Hero=Cast<AAscendPlayerCharacter>(UGameplayStatics::GetPlayerPawn(this,0));
    if(!Hero)return false;
    auto Fail=[this](const TCHAR* Why){Message=Why;return false;};
    auto Charge=[this](int32 Price,bool BankAllowed){
        if(State->Wallet+(BankAllowed?State->Bank:0)<Price)return false;
        const int32 Paid=FMath::Min(Price,State->Wallet);State->Wallet-=Paid;State->Bank-=Price-Paid;return true;};
    auto Eat=[this](FName Item){
        State->Food=FMath::Min(100.f,State->Food+(Item==Berry?5:Item==Ration?12:42));
        if(Item==MeatDish||Item==Stew||Item==Soup||Item==Roast||Item==Fruit){State->MealBonus=Item;State->BonusSeconds=180;}
    };
    if(bRescue){
        int32 Price=0;
        const bool All=Action==TEXT("整包打捞");int32 Index=INDEX_NONE;
        if(All)Price=RescuePrice()*3;
        else if(Action!=TEXT("免费救回")){Index=Actions().IndexOfByKey(Action)-1;Price=RescuePrice();}
        if(!Charge(Price,true))return Fail(TEXT("救援费用不足"));
        if(!All){TArray<FExpeditionItem> Kept;if(State->Bag.IsValidIndex(Index))Kept.Add(State->Bag[Index]);State->Bag=MoveTemp(Kept);}
        if(!State->Bag.ContainsByPredicate([](const auto& S){return S.Id=="Token";}))State->CarriedTeam=-1;
        State->Wallet=0;State->MealBonus=NAME_None;State->BonusSeconds=0;Add(Ration);return Travel();
    }
    if (Action==TEXT("乘梯下潜"))
    {
        auto* PC = Cast<APlayerController>(Hero->GetController());
        if (bDungeon || !PC || Destination.IsNull() || !Points.Contains("Lift") || !Points.Contains("LiftLanding") || !Store()) return false;
        for (TActorIterator<AActor> It(GetWorld()); It; ++It)
        {
            if (!It->ActorHasTag("ExpeditionCage")) continue;
            LiftParts.Add(*It);
            LiftStartLocations.Add(It->GetActorLocation());
        }
        bDescending = true;
        Hero->GetCharacterMovement()->StopMovementImmediately();
        Hero->GetCharacterMovement()->DisableMovement();
        PC->SetIgnoreMoveInput(true);
        Near = NAME_None;
        Message = TEXT("升降梯下行中");
        return true;
    }
    if(Action==TEXT("撤回主城")){return Travel();}
    if(Action==TEXT("接受失联小队委托"))State->bContract=true;
    else if(Action==TEXT("搜索遗迹钱袋")){State->Wallet+=FMath::RandRange(1,3);Used.Add(Near);}
    else if(Action==TEXT("记录深谷路标"))State->bFoundSurvey=true;
    else if(Action==TEXT("提交深谷勘察")){State->bDeepReport=true;State->Wallet+=32;}
    else if(Action==TEXT("阅读旅人手记")){Message=TEXT("营地的手记：过狭桥后留心远处的敌人。");return true;}
    else if(Action==TEXT("带回旅人信物")){if(!Add("Token"))return Fail(TEXT("行囊已满"));State->CarriedTeam=Team;}
    else if(Action==TEXT("归还旅人信物")){if(!Take("Token"))return Fail(TEXT("需要旅人信物"));State->ReturnedTeams.Add(State->CarriedTeam);State->CarriedTeam=-1;State->Wallet+=18;}
    else if(Action==TEXT("报告小队位置")){State->bReported=true;State->Wallet+=18;}
    else if(Action==TEXT("交还队徽")){if(!Take(Badge))return Fail(TEXT("需要带回队徽"));State->bReturnedBadge=true;State->Wallet+=25;Message=TEXT("协会接过队徽：谢谢你把他们的名字带回家。");Store();return true;}
    else if(Near=="Bank"&&(Action.Contains(TEXT("存入"))||Action.Contains(TEXT("取出")))){
        int32& From=Action.Contains(TEXT("存入"))?State->Wallet:State->Bank;
        int32& To=Action.Contains(TEXT("存入"))?State->Bank:State->Wallet;
        const int32 Amount=Action.StartsWith(TEXT("全部"))?From:FMath::Min(From,1);From-=Amount;To+=Amount;
    }
    else if(Action==TEXT("购买果羹食谱")){if(!Charge(8,true))return Fail(TEXT("金币不足"));State->Recipes.Add(Soup);}
    else if(Action.StartsWith(TEXT("购买"))){
        for(FName Id:{Ration,Red,Blue,Meat})if(Action==Cmd(TEXT("购买"),Id)){
            const int32 Price=Id==Ration?2:5;if(State->Wallet+(Near=="Shop"?State->Bank:0)<Price)return Fail(TEXT("金币不足"));
            if(!Add(Id))return Fail(TEXT("行囊已满"));Charge(Price,Near=="Shop");}
    }
    else if(Action.StartsWith(TEXT("出售"))){for(FName Id:{Gel,Berry,Mucus})if(Action==Cmd(TEXT("出售"),Id)&&Take(Id))State->Wallet+=Id==Gel?6:2;}
    else if(Action==TEXT("收集史莱姆粘液")){if(!Add(Mucus))return Fail(TEXT("行囊已满"));Used.Add("SlimeHarvest");}
    else if(Action==TEXT("采野果")||Action==TEXT("收集凝露")){if(!Add(Near=="Berry"?Berry:Gel))return Fail(TEXT("行囊已满"));Used.Add(Near);}
    else if(Action==TEXT("调查日志")){State->bLocated=true;Message=TEXT("日志：小队留在旧厨房，回程闩门就在屋后。");Store();return true;}
    else if(Action==TEXT("带上队徽")){if(!Add(Badge))return Fail(TEXT("行囊已满"));}
    else if(Action==TEXT("打开近路")){if(Near!="Gate")return Fail(TEXT("闩门在旧厨房一侧"));State->bShortcut=true;}
    else if(Action==TEXT("通过近路")){const FVector* Dest=Points.Find(Near=="Gate"?FName("ReturnGate"):FName("Gate"));if(Dest)Hero->TeleportTo(*Dest+FVector(0,0,105),Hero->GetActorRotation());}
    else if(Action.StartsWith(TEXT("投料"))){
        const FName Id=Action==Cmd(TEXT("投料"),Meat)?Meat:Action==Cmd(TEXT("投料"),Mucus)?Mucus:Action==Cmd(TEXT("投料"),Berry)?Berry:Gel;int32 Available=0;
        for(const auto& S:State->Bag)if(S.Id==Id)Available+=S.Count;
        if(Ingredients.Num()>=3||(Id==Mucus&&Ingredients.Contains(Mucus))||Ingredients.FilterByPredicate([Id](FName V){return V==Id;}).Num()>=Available)return Fail(TEXT("材料不足或锅已满"));
        Ingredients.Add(Id);
    }
    else if(Action==TEXT("清空锅中选材"))Ingredients.Reset();
    else if(Action==TEXT("做好就吃")||Action==TEXT("烹饪并装包")||Action.StartsWith(TEXT("照谱烹饪"))){
        TArray<FName> Selected=Ingredients;
        if(Action.StartsWith(TEXT("照谱烹饪"))){Selected.Reset();if(Action==Cmd(TEXT("照谱烹饪"),MeatDish))Selected.Add(Meat);else if(Action==Cmd(TEXT("照谱烹饪"),Stew))Selected.Add(Mucus);else {if(Action!=Cmd(TEXT("照谱烹饪"),Roast))Selected.Add(Berry);if(Action!=Cmd(TEXT("照谱烹饪"),Fruit))Selected.Add(Gel);}}
        const auto Before=State->Bag;for(FName Id:Selected)if(!Take(Id)){State->Bag=Before;return Fail(TEXT("材料不足"));}
        const FName Meal=Selected.Contains(Meat)?MeatDish:Selected.Contains(Mucus)?Stew:Selected.Contains(Gel)?(Selected.Contains(Berry)?Soup:Roast):Fruit;
        if(Action==TEXT("做好就吃"))Eat(Meal);else if(!Add(Meal)){State->Bag=Before;return Fail(TEXT("成菜需要一个空格，可选做好就吃"));}
        State->Recipes.Add(Meal);Ingredients.Reset();
    }
    else{
        const auto Items=State->Bag;
        for(const auto& S:Items){
            if(Action==Cmd(TEXT("放下一份"),S.Id)){Take(S.Id);if(S.Id=="Token")State->CarriedTeam=-1;break;}
            if(Action!=Cmd(TEXT("使用"),S.Id))continue;
            if(S.Id==Red||S.Id==Blue){
                auto* ASC=UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Hero);if(!ASC)return false;
                auto Attr=S.Id==Red?UAscendAttributeSet::GetHealthAttribute():UAscendAttributeSet::GetManaAttribute();
                const float Max=ASC->GetNumericAttribute(S.Id==Red?UAscendAttributeSet::GetMaxHealthAttribute():UAscendAttributeSet::GetMaxManaAttribute());
                const float Delta=FMath::Min(35.f,Max-ASC->GetNumericAttribute(Attr));if(Delta<=0)return Fail(TEXT("已满"));
                ASC->ApplyModToAttribute(Attr,EGameplayModOp::Additive,Delta);
            }else Eat(S.Id);
            Take(S.Id);break;
        }
    }
    Message=Action;Choice=0;Store();return true;
}
int32 AAscendExpedition::RoomAt(const FVector& Position) const
{
    return RoomBounds.IndexOfByPredicate([&Position](const FBox& Box)
    {
        return Position.X >= Box.Min.X && Position.X < Box.Max.X &&
               Position.Y >= Box.Min.Y && Position.Y < Box.Max.Y;
    });
}

void AAscendExpedition::SetDoors(int32 Room,bool bClosed)
{
    if(auto* Doors=RoomDoors.Find(Room))
        for(auto& Ref:*Doors) if(auto* Gate=Ref.Get())
        {
            Gate->SetActorHiddenInGame(!bClosed);
            Gate->SetActorEnableCollision(bClosed);
        }
}
void AAscendExpedition::UpdateEncounter(const FVector& Pos)
{
    if(EncounterRoom!=INDEX_NONE)
    {
        if(Enemies.ContainsByPredicate([](const auto& E){return E.IsValid()&&!E->IsDead();}))return;
        SetDoors(EncounterRoom,false);ClearedRooms.Add(EncounterRoom);
        EncounterRoom=INDEX_NONE;bInCombat=false;Enemies.Reset();
    }
    if(!RoomBounds.IsValidIndex(VisibleRoom)||SafeRooms.Contains(VisibleRoom)||ClearedRooms.Contains(VisibleRoom)||!EnemyClass||bRescue)return;
    const FBox& Room=RoomBounds[VisibleRoom];
    if(FMath::Min(FMath::Min(Pos.X-Room.Min.X,Room.Max.X-Pos.X),FMath::Min(Pos.Y-Room.Min.Y,Room.Max.Y-Pos.Y))<120)return;
    const FVector Center=Room.GetCenter();
    for(int32 I=0;I<12 && Enemies.Num()<2;++I)
    {
        const double Angle=2*PI*I/12;
        FVector Spawn(Center.X+FMath::Cos(Angle)*Room.GetExtent().X*.35,Center.Y+FMath::Sin(Angle)*Room.GetExtent().Y*.35,Points.FindRef("Exit").Z+110);
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
        if(auto* E=GetWorld()->SpawnActor<AAscendEnemyCharacter>(EnemyClass,Spawn,(Pos-Spawn).Rotation(),Params))
        {E->SpawnDefaultController();Enemies.Add(E);}
    }
    if(Enemies.IsEmpty())return;
    EncounterRoom=VisibleRoom;bInCombat=true;State->bSeenSlime=true;
    if(VisibleRoom==RoomAt(Points.FindRef("Fight"))) bHadEncounter=true;
    SetDoors(EncounterRoom,true);
}
void AAscendExpedition::Tick(float Delta)
{
    Super::Tick(Delta);
    auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* H=PC?Cast<AAscendPlayerCharacter>(PC->GetPawn()):nullptr;
    if(!H||!State)return;
    if (!bCheckedArrival)
    {
        auto* Carry = GetGameInstance()->GetSubsystem<UAscendExpeditionTravelState>();
        if (Carry->DestinationName == UGameplayStatics::GetCurrentLevelName(this))
        {
            auto* ASC = H->GetAbilitySystemComponent();
            using A = UAscendAttributeSet;
            if (!ASC || ASC->GetAvatarActor() != H || !ASC->HasAttributeSetForAttribute(A::GetHealthAttribute())) return;
            ASC->SetNumericAttributeBase(A::GetMaxHealthAttribute(), Carry->MaxHealthBase);
            ASC->SetNumericAttributeBase(A::GetMaxManaAttribute(), Carry->MaxManaBase);
            ASC->SetNumericAttributeBase(A::GetDamageAttribute(), Carry->DamageBase);
            ASC->SetNumericAttributeBase(A::GetAttackSpeedAttribute(), Carry->AttackSpeedBase);
            const float MaxHP = ASC->GetNumericAttribute(A::GetMaxHealthAttribute());
            ASC->SetNumericAttributeBase(A::GetHealthAttribute(), Carry->bRescued ? MaxHP : FMath::Clamp(Carry->Health, 0.f, MaxHP));
            ASC->SetNumericAttributeBase(A::GetManaAttribute(), FMath::Clamp(Carry->Mana, 0.f, ASC->GetNumericAttribute(A::GetMaxManaAttribute())));
            Carry->DestinationName.Reset();
        }
        bCheckedArrival = true;
    }
    if (bDescending)
    {
        constexpr float Duration = 12.f;
        constexpr float DockingPause = .65f;
        LiftTime += Delta;
        const FVector Start = Points.FindChecked("Lift");
        const FVector Landing = Points.FindChecked("LiftLanding");
        const float Alpha = FMath::SmoothStep(0.f, Duration, LiftTime);
        const FVector Offset = (Landing - Start) * Alpha;
        for (int32 I=0; I<LiftParts.Num(); ++I)
            if (AActor* Part=LiftParts[I].Get()) Part->SetActorLocation(LiftStartLocations[I]+Offset);
        H->SetActorLocation(Start+Offset+FVector(0,0,H->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2),false);
        if (LiftTime>=Duration+DockingPause)
        {
            bDescending = false;
            PC->SetIgnoreMoveInput(false);
            H->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
            Travel();
        }
        return;
    }
    const FVector Pos=H->GetActorLocation();float Best=340.f;FName NewNear;
    if (bDungeon)
    {
        const int32 NewRoom = RoomAt(Pos);
        if (NewRoom != INDEX_NONE && VisibleRoom != NewRoom)
        {
            VisibleRoom = NewRoom;
            VisitedRooms.Add(NewRoom);
        }
    }
    for(const auto& Pair:Points){if(VisibleRoom!=INDEX_NONE && RoomAt(Pair.Value)!=VisibleRoom)continue;const float D=FVector::Dist2D(Pos,Pair.Value);if(D<Best&&FMath::Abs(Pos.Z-Pair.Value.Z)<280){Best=D;NewNear=Pair.Key;}}
    if(NewNear!=Near){CloseService();Near=NewNear;RefreshMenu();Message.Reset();}
    for(auto& Prompt:ServicePrompts)Prompt->SetVisibility(Prompt->ComponentHasTag(Near)&&!ServicePanel);
    if(Overlay)Overlay->SetVisibility(ServicePanel||(!bRescue&&(Near=="Guild"||Near=="Bank"||Near=="Camp"))||(Near.IsNone()&&!bRescue&&GetWorld()->GetTimeSeconds()>BagMenuUntil)?EVisibility::Collapsed:EVisibility::HitTestInvisible);
    if(ServicePanel)return;
    if(!bRescue && PC->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Down)) PotionPressTime=GetWorld()->GetTimeSeconds();
    if(!bRescue && PotionPressTime>=0 && PC->WasInputKeyJustReleased(EKeys::Gamepad_DPad_Down))
    {
        Perform(Cmd(TEXT("使用"),GetWorld()->GetTimeSeconds()-PotionPressTime>=.5f?Blue:Red));
        PotionPressTime=-1;
    }
    if(!bRescue && PC->WasInputKeyJustPressed(EKeys::One))Perform(Cmd(TEXT("使用"),Red));
    if(!bRescue && PC->WasInputKeyJustPressed(EKeys::Two))Perform(Cmd(TEXT("使用"),Blue));
    if(bDungeon){
        UpdateEncounter(Pos);
        if(Near=="Squad"||Near=="Gate"||Near=="Survey")Used.Add("Deep");
        if(H->IsDead())bRescue=true;
        if(!bRescue){
            State->Food=FMath::Max(0.f,State->Food-Delta*HungerPerMinute/60*(bInCombat?CombatHungerMultiplier:1.f)*((State->MealBonus==Soup||State->MealBonus==Stew)?.5f:1.f));
            if(State->BonusSeconds>0){State->BonusSeconds-=Delta;if(State->BonusSeconds<=0)State->MealBonus=NAME_None;}
            H->ExpeditionDamageScale=(State->Food<25?.9f:1.f)*((State->MealBonus==MeatDish||State->MealBonus==Roast)?1.15f:1.f);
            H->ExpeditionSpeedScale=(State->Food<25?.92f:1.f)*(State->MealBonus==Fruit?1.12f:1.f);
        }
    }
    if(PC->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Left)||PC->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Right)||PC->WasInputKeyJustPressed(EKeys::Left)||PC->WasInputKeyJustPressed(EKeys::Right))BagMenuUntil=GetWorld()->GetTimeSeconds()+4;
    auto A=Actions();
    if(!A.Num())return;
    Choice=FMath::Clamp(Choice,0,A.Num()-1);
    if(PC->WasInputKeyJustPressed(EKeys::Right)||PC->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Right))Choice=(Choice+1)%A.Num();
    if(PC->WasInputKeyJustPressed(EKeys::Left)||PC->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Left))Choice=(Choice+A.Num()-1)%A.Num();
    if(PC->WasInputKeyJustPressed(EKeys::F)||(Near.IsNone() && !bRescue && PC->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Up))){if(!bRescue&&(Near=="Guild"||Near=="Bank"||Near=="Camp"))OpenService();else Perform(A[Choice]);}
}
