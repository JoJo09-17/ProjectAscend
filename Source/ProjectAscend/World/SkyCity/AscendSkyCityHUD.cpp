#include "World/SkyCity/AscendSkyCityHUD.h"
#include "World/SkyCity/AscendSkyCityDungeon.h"
#include "World/SkyCity/AscendSkyCityLayout.h"
#include "World/SkyCity/AscendSkyCityPortal.h"
#include "Roguelike/AscendRoguelikeRunComponent.h"
#include "Roguelike/AscendBuildComponent.h"
#include "Roguelike/AscendBuildDefinition.h"
#include "Roguelike/Elements/AscendElementResourceComponent.h"
#include "Roguelike/Elements/AscendElementResourceProfile.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/Magic/AscendMagicScrollComponent.h"
#include "Character/Base/AscendCharacterBase.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "UI/AscendCombatHUDData.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Layout/Clipping.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SSpacer.h"
#include "EngineUtils.h"

namespace
{
	bool IsKnownRoom(const FAscendSkyRoom& Room, int32 FloorIndex) { return Room.FloorIndex == FloorIndex && (Room.bVisited || Room.bDiscovered); }
	bool IsKnownConnection(const FAscendSkyRoom& A, const FAscendSkyRoom& B, int32 FloorIndex)
	{
		return IsKnownRoom(A, FloorIndex) && IsKnownRoom(B, FloorIndex) && (A.bVisited || B.bVisited);
	}
	EAscendSkyPortalKind RoomKind(const FAscendSkyRoom& Room)
	{
		switch(Room.Kind)
		{
		case EAscendSkyRoomKind::Elite:return EAscendSkyPortalKind::Elite;
		case EAscendSkyRoomKind::Rest:return EAscendSkyPortalKind::Rest;
		case EAscendSkyRoomKind::Boss:return EAscendSkyPortalKind::Boss;
		case EAscendSkyRoomKind::Start:return EAscendSkyPortalKind::Start;
		default:return EAscendSkyPortalKind::Combat;
		}
	}
	FLinearColor KindColor(EAscendSkyPortalKind Kind)
	{
		switch(Kind)
		{
		case EAscendSkyPortalKind::Elite:return FLinearColor(1,.65,.16);
		case EAscendSkyPortalKind::Boss:return FLinearColor(1,.24,.20);
		case EAscendSkyPortalKind::Rest:return FLinearColor(.38,.86,.50);
		case EAscendSkyPortalKind::Return:return FLinearColor(.8,.74,.48);
		default:return FLinearColor(.2,.78,.90);
		}
	}

}

TSharedRef<SWidget> UAscendSkyCityHUD::RebuildWidget() { return SNew(SSpacer); }

void UAscendSkyCityHUD::NativeConstruct()
{
	Super::NativeConstruct();
	SetIsFocusable(false);
	SetVisibility(ESlateVisibility::HitTestInvisible);
	// Pawn, camera and encounter state change without UMG property bindings.
	ForceVolatile(true);
}

void UAscendSkyCityHUD::ToggleExpandedMap()
{
	bExpandedMap = !bExpandedMap;
	SetIsFocusable(false);
	SetVisibility(ESlateVisibility::HitTestInvisible);
	InvalidateLayoutAndVolatility();
}

FText UAscendSkyCityHUD::GetBuildHintText() const
{
	const auto* Flow = IsValid(Dungeon) ? Dungeon->RoguelikeRun.Get() : nullptr;
	const auto* Build = Flow && Flow->IsHandlingRun() ? Flow->GetPlayerBuild() : nullptr;
	const auto* Definition = Build ? Build->GetActiveDefinition() : nullptr;
	if (!Definition) { return FText::GetEmpty(); }
	FString Text = Definition->DisplayName.ToString() + TEXT("\n") + Definition->Description.ToString();
	const FText Resources = GetResourceHintText();
	if (!Resources.IsEmpty()) { Text += TEXT("\n") + Resources.ToString(); }
	if (Build->GetRuntime())
	{
		const FText State = Build->GetRuntime()->GetSummaryText();
		if (!State.IsEmpty()) { Text += TEXT("\n") + State.ToString(); }
	}
	return FText::FromString(Text + TEXT("\n[I] / [Menu] 查看构筑"));
}

FText UAscendSkyCityHUD::GetResourceHintText() const
{
    APlayerController* PC = GetOwningPlayer();
    APawn* Pawn = PC ? PC->GetPawn() : nullptr;
    const auto* Resources = Pawn ? Pawn->FindComponentByClass<UAscendElementResourceComponent>() : nullptr;
    const auto* Profile = Resources && Resources->IsEnabled() ? Resources->GetProfile() : nullptr;
    if (!Profile) { return FText::GetEmpty(); }
    FString GatherKey = TEXT("LT");
    const auto* Local = PC->GetLocalPlayer();
    const auto* Input = Local ? Local->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
    const auto* Action = FindObject<UInputAction>(nullptr, TEXT("/Game/Input/Actions/IA_GamepadAbsorbEnergy.IA_GamepadAbsorbEnergy"));
    if (Input && Action)
    {
        for (const FKey& Key : Input->QueryKeysMappedToAction(Action))
        {
            if (Key.IsValid() && !Key.IsGamepadKey()) { GatherKey += TEXT(" / ") + Key.GetDisplayName().ToString(); break; }
        }
    }
    const TCHAR* Name = TEXT("元素");
    switch (Resources->GetElement())
    {
    case EAscendElement::Wind: Name = TEXT("风"); break;
    case EAscendElement::Thunder: Name = TEXT("电荷"); break;
    case EAscendElement::Water: Name = TEXT("水"); break;
    case EAscendElement::Fire: Name = TEXT("火"); break;
    case EAscendElement::Earth: Name = TEXT("石片"); break;
    default: break;
    }
    float Mana = 0.f;
    if (const auto* Hero = Cast<AAscendCharacterBase>(Pawn))
        if (const auto* ASC = Hero->GetAbilitySystemComponent()) { Mana = ASC->GetNumericAttribute(UAscendAttributeSet::GetManaAttribute()); }
    FString Text = FString::Printf(TEXT("%s %.1f / %.1f · 元素力 %.2f · %s 聚集%s"), Name, Resources->GetStock(), Resources->GetCapacity(), Mana,
        *GatherKey, Resources->IsGathering() ? TEXT("中") : TEXT(""));
    const auto* Combat = Pawn->FindComponentByClass<UAscendMeleeCombatComponent>();
    const auto* Magic = Pawn->FindComponentByClass<UAscendMagicScrollComponent>();
    const bool bScrollSlots = Magic && Magic->IsEnabled();
    for (int32 InputSlot = 1; (Combat || bScrollSlots) && InputSlot <= 3; ++InputSlot)
    {
        const FAscendHUDSkillState State = UAscendCombatHUDData::QuerySkill(Pawn, InputSlot);
        const FString Keys = State.GamepadLabel.IsEmpty() ? State.KeyboardLabel : State.GamepadLabel + TEXT(" / ") + State.KeyboardLabel;
        if (bScrollSlots)
        {
            if (State.bOccupied) { Text += FString::Printf(TEXT("\n[%s] %s：%.2f 元素力"), *Keys, *State.DisplayName.ToString(), State.EnergyCost); }
            continue;
        }
        const int32 SkillSlot = Combat->GetMeleeSkillSlotForInputTag(State.InputTag);
        const auto* Recipe = Profile->FindRecipe(Resources->GetElement(), SkillSlot);
        if (!Recipe) { continue; }
        Text += FString::Printf(TEXT("\n制造 [%s]：%.2f元素力 → %.0f%s"), *Keys, Recipe->ManaCost, Recipe->Units, Name);
    }
    Text += TEXT("\n元素力不足：挥剑击碎能量结晶，再聚集补充元素力。");
    return FText::FromString(Text);
}

FVector2D UAscendSkyCityHUD::ProjectToMapAxes(const FVector2D& Delta, const FVector2D& CameraForward)
{
	const FVector2D Forward = CameraForward.IsNearlyZero() ? FVector2D(1, 0) : CameraForward.GetSafeNormal();
	const FVector2D Right(-Forward.Y, Forward.X);
	return FVector2D(FVector2D::DotProduct(Delta, Right), -FVector2D::DotProduct(Delta, Forward));
}

FVector2D UAscendSkyCityHUD::ComputePanelSize(const FVector2D& ViewportSize, bool bExpanded)
{
	const double AvailableX = FMath::Max(0., ViewportSize.X - 24.);
	const double AvailableY = FMath::Max(0., ViewportSize.Y - 24.);
	if (ViewportSize.X < 280. || ViewportSize.Y < 240.)
	{
		return FVector2D(FMath::Min(220., AvailableX), FMath::Min(64., AvailableY));
	}
	const double DesiredWidth = bExpanded ? FMath::Min(600., ViewportSize.X * .64) : FMath::Clamp(ViewportSize.X * .22, 180., 280.);
	const double HeightLimit = FMath::Min(AvailableY, ViewportSize.Y * (bExpanded ? .78 : .68));
	const double Width = FMath::Min(DesiredWidth, FMath::Min(AvailableX, FMath::Max(120., HeightLimit - 88.)));
	return FVector2D(Width, FMath::Min(Width + 88., HeightLimit));
}

bool UAscendSkyCityHUD::CanRevealRoomType(const FAscendSkyRoom& Room) { return Room.bVisited || Room.bDiscovered; }

FText UAscendSkyCityHUD::GetPortalHintText() const
{
    auto* Portal=AAscendSkyCityPortal::GetFocusedAvailablePortal(this);
    const bool bAvailable=Portal!=nullptr;
    if(!Portal) { Portal=AAscendSkyCityPortal::GetFocusedPortal(this); }
    if(!Portal) { return FText::GetEmpty(); }
    return FText::FromString(Portal->GetDestinationText().ToString()+TEXT("\n")+
        (bAvailable ? Portal->GetBlockedReason().ToString()+TEXT(" · [E] / [A] 传送"):Portal->GetBlockedReason().ToString()));
}

FBox2D UAscendSkyCityHUD::ComputeKnownBounds(const TArray<FAscendSkyRoom>& Rooms, const FVector2D& Origin, const FVector2D& CameraForward, int32 FloorIndex)
{
	FBox2D Bounds(ForceInit);
	Bounds += FVector2D::ZeroVector; // Always retain the actual player; hidden rooms never affect map scale.
	for (const FAscendSkyRoom& Room : Rooms)
	{
		if (!IsKnownRoom(Room, FloorIndex)) { continue; }
		Bounds += ProjectToMapAxes(Room.PlanarCenter - Origin, CameraForward);
		for (const FVector2D& Vertex : Room.Footprint)
		{
			Bounds += ProjectToMapAxes(Room.PlanarCenter + Vertex - Origin, CameraForward);
		}

	}
	return Bounds;
}

int32 UAscendSkyCityHUD::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull, FSlateWindowElementList& Draw, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	const int32 Base = Super::NativePaint(Args, Geometry, Cull, Draw, Layer, Style, bEnabled);
	if (!IsValid(Dungeon) || Dungeon->Rooms.IsEmpty()) { return Base; }
	const FVector2D Viewport = Geometry.GetLocalSize();
	const FVector2D PanelSize = ComputePanelSize(Viewport, bExpandedMap);
	if (PanelSize.X < 80. || PanelSize.Y < 32.) { return Base; }
	const FVector2D Panel(FMath::Max(12., Viewport.X - PanelSize.X - 12.), 12.);
	const FLinearColor Ink(.89f, .95f, .95f, 1), Muted(.52f, .64f, .68f, 1), Gold(.98f, .72f, .3f, 1);
	const FLinearColor Teal(.15f, .58f, .51f, 1), Battle(.82f, .30f, .23f, 1);
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	const FSlateResourceHandle WhiteResource = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*White);
	auto Box = [&](const FVector2D& P, const FVector2D& Size, const FLinearColor& Color, int32 Z)
	{
		FSlateDrawElement::MakeBox(Draw, Base + Z, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(P)), White, ESlateDrawEffect::None, Color);
	};
	auto Text = [&](const FVector2D& P, const FString& Value, int32 FontSize, const FLinearColor& Color, int32 Z = 8)
	{
		FSlateDrawElement::MakeText(Draw, Base + Z, Geometry.ToPaintGeometry(FVector2D(PanelSize.X, 24), FSlateLayoutTransform(P)), Value, FCoreStyle::GetDefaultFontStyle("Regular", FontSize), ESlateDrawEffect::None, Color);
	};
	auto Lines = [&](const TArray<FVector2D>& Points, const FLinearColor& Color, float Thickness, int32 Z)
	{
		if (Points.Num() < 2) { return; }
		FSlateDrawElement::MakeLines(Draw, Base + Z, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, true, Thickness);
	};
	auto Fill = [&](const TArray<FVector2D>& Perimeter, const FVector2D& Center, const FLinearColor& Color, int32 Z)
	{
		if (Perimeter.Num() < 3) { return; }
		TArray<FSlateVertex> Vertices;
		TArray<SlateIndex> Indices;
		Vertices.Reserve(Perimeter.Num() + 1);
		const FColor VertexColor = Color.ToFColor(true);
		auto AddVertex = [&](const FVector2D& P)
		{
			Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Geometry.GetAccumulatedRenderTransform(), FVector2f(P), FVector2f(0, 0), VertexColor));
		};
		AddVertex(Center);
		for (const FVector2D& P : Perimeter) { AddVertex(P); }
		for (int32 I = 0; I < Perimeter.Num(); ++I)
		{
			Indices.Add(0); Indices.Add(static_cast<SlateIndex>(I + 1)); Indices.Add(static_cast<SlateIndex>((I + 1) % Perimeter.Num() + 1));
		}
		FSlateDrawElement::MakeCustomVerts(Draw, Base + Z, WhiteResource, Vertices, Indices, nullptr, 0, 0);
	};
	Draw.PushClip(FSlateClippingZone(Geometry.ToPaintGeometry(PanelSize, FSlateLayoutTransform(Panel))));
	Box(Panel, PanelSize, FLinearColor(.018f, .035f, .048f, .91f), 1);
	Box(Panel, FVector2D(PanelSize.X, 2), Gold, 2);
	const bool bLocked = Dungeon->AreCurrentDoorsLocked();
	const FAscendSkyRoom* Current = Dungeon->Rooms.IsValidIndex(Dungeon->CurrentRoomId) ? &Dungeon->Rooms[Dungeon->CurrentRoomId] : nullptr;
	const int32 FloorIndex = Current ? Current->FloorIndex : INDEX_NONE;
	FString Status = FString::Printf(TEXT("已清 %d  ·  自由探索"), Dungeon->GetClearedRoomCount());
	if (Dungeon->bRunComplete) { Status = TEXT("已通关 · 可返回主城"); }
	else if (Current && Current->State == EAscendSkyRoomState::Failed) { Status = TEXT("生成失败 · R 重试"); }
	else if (bLocked)
	{
		Status = Current && Current->State == EAscendSkyRoomState::Preparing ? TEXT("传送封锁 · 准备战斗") : FString::Printf(TEXT("传送封锁 · 剩余 %d"), Dungeon->GetAliveEnemyCount());
	}
	Text(Panel + FVector2D(10, 9), FString::Printf(TEXT("天空城 · 第 %d 层%s"),Current ? Current->FloorIndex+1 : 1,bExpandedMap ? TEXT(" · 传送路线") : TEXT("")), 14, Ink);
	if (Current && !bLocked && !Dungeon->bRunComplete && Dungeon->IsFloorExplored(Current->FloorIndex))
	{
		Status=Current->FloorIndex+1 < (Dungeon->Config ? Dungeon->Config->FloorCount : 3)
			? TEXT("本层探索完成 · 寻找上行门") : TEXT("顶层探索完成 · 挑战守卫");
	}
	Text(Panel + FVector2D(10, 31), Status, 11, bLocked ? Gold : Muted);
	if (PanelSize.Y <= 80.) { Draw.PopClip(); return Base + 8; }

	const FVector2D MapPosition = Panel + FVector2D(10, 55);
	const FVector2D MapSize(PanelSize.X - 20., PanelSize.Y - 88.);
	Box(MapPosition, MapSize, FLinearColor(.012f, .025f, .034f, 1), 2);
	const FTransform DungeonTransform = Dungeon->GetActorTransform();
	APlayerController* PC = GetOwningPlayer();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const FVector PawnLocal = Pawn ? DungeonTransform.InverseTransformPosition(Pawn->GetActorLocation()) : FVector(Current ? Current->PlanarCenter : FVector2D::ZeroVector, 0.);
	const FVector2D PlayerPosition(PawnLocal.X, PawnLocal.Y);
	const FVector CameraWorld = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraRotation().Vector() : FVector::ForwardVector;
	const FVector CameraLocal = DungeonTransform.InverseTransformVectorNoScale(CameraWorld);
	const FVector2D CameraForward(CameraLocal.X, CameraLocal.Y);
	const double Radius = FMath::Max(1800., Dungeon->Config ? static_cast<double>(Dungeon->Config->MinimapRange) : 6500.);
	FVector2D ProjectedCenter = FVector2D::ZeroVector;
	double Scale = FMath::Min(MapSize.X, MapSize.Y) / (Radius * 2.);
	if (bExpandedMap)
	{
		const FBox2D KnownBounds = ComputeKnownBounds(Dungeon->Rooms, PlayerPosition, CameraForward, FloorIndex);
		ProjectedCenter = KnownBounds.GetCenter();
		const FVector2D Extent = KnownBounds.GetSize() + FVector2D(1000., 1000.);
		Scale = FMath::Min((MapSize.X - 16.) / FMath::Max(Extent.X, 4000.), (MapSize.Y - 16.) / FMath::Max(Extent.Y, 4000.));
	}
	auto MapPoint = [&](const FVector2D& Local)
	{
		return MapPosition + MapSize * .5 + (ProjectToMapAxes(Local - PlayerPosition, CameraForward) - ProjectedCenter) * Scale;
	};
	Draw.PushClip(FSlateClippingZone(Geometry.ToPaintGeometry(MapSize, FSlateLayoutTransform(MapPosition))));

    for (const auto& Room : Dungeon->Rooms)
    {
        if (!IsKnownRoom(Room, FloorIndex)) { continue; }
        for (int32 N : Room.Neighbours)
        {
            if (N<=Room.Id || !Dungeon->Rooms.IsValidIndex(N) || !IsKnownConnection(Room,Dungeon->Rooms[N],FloorIndex)) { continue; }
            const auto& Other=Dungeon->Rooms[N];
            const FVector2D A=MapPoint(Room.PlanarCenter),B=MapPoint(Other.PlanarCenter),Delta=B-A;
            const int32 Segments=FMath::Clamp(FMath::CeilToInt(Delta.Size()/10.),1,100);
            for (int32 I=0;I<Segments;++I) { Lines({A+Delta*(double(I)/Segments),A+Delta*((I+.5)/Segments)},Muted,1.3f,3); }
        }
    }

	for (const FAscendSkyRoom& Room : Dungeon->Rooms)
	{
		if (!IsKnownRoom(Room, FloorIndex) || Room.Footprint.Num() < 3) { continue; }
		const bool bCurrent = Room.Id == Dungeon->CurrentRoomId;
		FLinearColor Color(.055f, .085f, .11f, 1), Outline(.28f, .36f, .40f, 1);
		if (Room.bVisited)
		{
			Color = FLinearColor(.17f, .25f, .30f, 1); Outline = Muted;
			if (Room.State == EAscendSkyRoomState::Cleared) { Color = Teal * .6f; Color.A = 1; Outline = Teal; }
			else if (Room.State == EAscendSkyRoomState::Fighting || Room.State == EAscendSkyRoomState::Preparing) { Color = Battle * .6f; Color.A = 1; Outline = Gold; }
			else if (Room.State == EAscendSkyRoomState::Failed) { Outline = Gold; }
		}
		const bool bHighlightExit=Current && Room.FloorIndex==Current->FloorIndex && Room.bFloorExit && Dungeon->IsFloorExplored(Current->FloorIndex);
		if (bHighlightExit) { Outline=Gold; }
		TArray<FVector2D> Polygon;
		for (const FVector2D& Vertex : Room.Footprint) { Polygon.Add(MapPoint(Room.PlanarCenter + Vertex)); }
		Fill(Polygon, MapPoint(Room.PlanarCenter), Color, 4);
		const FVector2D FirstVertex=Polygon[0];
		Polygon.Add(FirstVertex);
		Lines(Polygon, bCurrent ? Ink : Outline, bCurrent || bHighlightExit ? 2.f : 1.f, 5);
		if (CanRevealRoomType(Room))
		{
			const FVector2D Center=MapPoint(Room.PlanarCenter);
			for(const auto& Stroke:AAscendSkyCityPortal::GetKindGlyph(RoomKind(Room)))
			{
				TArray<FVector2D> Points; for(const auto& P:Stroke) { Points.Add(Center+P*7.); }
				Lines(Points,KindColor(RoomKind(Room)),1.5f,6);
			}
			FString Glyph;
			if (Room.bFloorExit) { Glyph=TEXT("↑"); }
            if (Room.bFloorEntry && Room.FloorIndex>0) { Glyph=TEXT("↓"); }
            if (bExpandedMap) { Glyph=FString::Printf(TEXT("%dF %02d %s"),Room.FloorIndex+1,Room.Id+1,*Glyph); }
            FLinearColor GlyphColor=Room.bFloorExit ? Gold : Ink;
            if (!Glyph.IsEmpty()) { Text(MapPoint(Room.PlanarCenter)+FVector2D(bExpandedMap ? -20 : -4,-22),Glyph,10,GlyphColor,6); }
		}
		if (bCurrent && bLocked)
		{
			for (int32 DoorSlot = 0; DoorSlot < Room.Neighbours.Num(); ++DoorSlot)
			{
				if (Room.Neighbours[DoorSlot] == INDEX_NONE || !Room.GatePoints.IsValidIndex(DoorSlot)) { continue; }
				// GatePoints are already Dungeon-local; adding PlanarCenter here would offset every seal.
				const FVector2D P = MapPoint(Room.GatePoints[DoorSlot]);
				Box(P - FVector2D(3, 3), FVector2D(6, 6), Gold, 6);
			}
		}
	}
	const FVector PawnForwardLocal = DungeonTransform.InverseTransformVectorNoScale(Pawn ? Pawn->GetActorForwardVector() : CameraWorld);
	FVector2D ArrowForward = ProjectToMapAxes(FVector2D(PawnForwardLocal.X, PawnForwardLocal.Y), CameraForward).GetSafeNormal();
	if (ArrowForward.IsNearlyZero()) { ArrowForward = FVector2D(0, -1); }
	const FVector2D ArrowSide(-ArrowForward.Y, ArrowForward.X);
	const FVector2D PlayerMap = MapPoint(PlayerPosition);
	const TArray<FVector2D> Arrow = { PlayerMap + ArrowForward * 9., PlayerMap - ArrowForward * 5. + ArrowSide * 5., PlayerMap - ArrowForward * 5. - ArrowSide * 5. };
	Fill(Arrow, PlayerMap, Ink, 7);
	Lines({ Arrow[0], Arrow[1], Arrow[2], Arrow[0] }, FLinearColor(.015f, .03f, .04f, 1), 1.2f, 7);
	Draw.PopClip();
	Text(Panel + FVector2D(10, PanelSize.Y - 25.), bExpandedMap ? TEXT("M / Tab / View  收起") : TEXT("M / Tab / View  展开"), 11, Muted);
	Draw.PopClip();
	const FText BuildHint = GetBuildHintText();
	if (!BuildHint.IsEmpty() && Panel.X > 350.)
	{
		// Top left remains clear of the map and the combat HUD's bottom resource/skill panels.
		const FVector2D HintOrigin(14., 14.);
		const double HintWidth = FMath::Min(550., Panel.X - 28.);
		TArray<FString> HintLines; BuildHint.ToString().ParseIntoArrayLines(HintLines, false);
		const int32 CharsPerLine = FMath::Max(16, FMath::FloorToInt((HintWidth - 24.) / 14.));
		TArray<FString> Wrapped;
		for (int32 I = 1; I < HintLines.Num(); ++I)
		{
			for (int32 Start = 0; Start < HintLines[I].Len(); Start += CharsPerLine) { Wrapped.Add(HintLines[I].Mid(Start, CharsPerLine)); }
		}
		const int32 MaxLines = FMath::Clamp(FMath::FloorToInt((Viewport.Y * .56 - 42.) / 19.), 3, 18);
		if (Wrapped.Num() > MaxLines) { Wrapped.SetNum(MaxLines); Wrapped.Last() = TEXT("… [I] / [Menu] 查看完整构筑"); }
		const FVector2D HintSize(HintWidth, 38. + Wrapped.Num() * 19.);
		Draw.PushClip(FSlateClippingZone(Geometry.ToPaintGeometry(HintSize, FSlateLayoutTransform(HintOrigin))));
		Box(HintOrigin, HintSize, FLinearColor(.018f, .035f, .048f, .9f), 1);
		Box(HintOrigin, FVector2D(3., HintSize.Y), Gold, 2);
		auto HintText = [&](const FVector2D& Offset, const FString& Value, int32 Font, const FLinearColor& Color)
		{
			FSlateDrawElement::MakeText(Draw, Base + 8, Geometry.ToPaintGeometry(HintSize, FSlateLayoutTransform(HintOrigin + Offset)), Value, FCoreStyle::GetDefaultFontStyle("Regular", Font), ESlateDrawEffect::None, Color);
		};
		HintText(FVector2D(12., 8.), HintLines[0], 15, Gold);
		for (int32 I = 0; I < Wrapped.Num(); ++I) { HintText(FVector2D(12., 34. + I * 19.), Wrapped[I], 12, Ink); }
		Draw.PopClip();
	}
	return PaintPortalNavigation(Geometry,Draw,Base+10);
}

int32 UAscendSkyCityHUD::PaintPortalNavigation(const FGeometry& Geometry,FSlateWindowElementList& Draw,int32 Layer) const
{
    auto* PC=GetOwningPlayer(); const APawn* Pawn=PC ? PC->GetPawn<APawn>():nullptr;
    if(!Pawn || !Dungeon || (Dungeon->RoguelikeRun && Dungeon->RoguelikeRun->IsBlockingProgress())) { return Layer; }
    const FVector2D Size=Geometry.GetLocalSize(); if(Size.X<400 || Size.Y<260) { return Layer; }
    const auto* White=FCoreStyle::Get().GetBrush("WhiteBrush");
    auto Line=[&](const TArray<FVector2D>& Points,FLinearColor Color,float Width=2.f)
        { if(Points.Num()>1) { FSlateDrawElement::MakeLines(Draw,Layer+1,Geometry.ToPaintGeometry(FVector2D::ZeroVector,FSlateLayoutTransform()),Points,ESlateDrawEffect::None,Color,true,Width); } };
    auto Box=[&](FVector2D Position,FVector2D Extent,FLinearColor Color)
        { FSlateDrawElement::MakeBox(Draw,Layer,Geometry.ToPaintGeometry(Extent,FSlateLayoutTransform(Position)),White,ESlateDrawEffect::None,Color); };
    auto Text=[&](FVector2D Position,const FString& Value,int32 Font,FLinearColor Color)
        { FSlateDrawElement::MakeText(Draw,Layer+2,Geometry.ToPaintGeometry(FVector2D(460,24),FSlateLayoutTransform(Position)),Value,FCoreStyle::GetDefaultFontStyle("Regular",Font),ESlateDrawEffect::None,Color); };
    auto Circle=[&](FVector2D Position,float Radius,FLinearColor Color,float Width=1.5f)
    {
        TArray<FVector2D> Points; for(int32 I=0;I<=24;++I) { const float A=I*UE_TWO_PI/24; Points.Add(Position+FVector2D(FMath::Cos(A),FMath::Sin(A))*Radius); }
        Line(Points,Color,Width);
    };
    auto Glyph=[&](AAscendSkyCityPortal* Portal,FVector2D Position,float Scale,bool bFocused)
    {
        const FLinearColor Color=Portal->GetPortalColor(); Circle(Position,Scale+5,Color,bFocused ? 3.f:1.5f);
        for(const auto& Stroke:AAscendSkyCityPortal::GetKindGlyph(Portal->GetDestinationKind()))
        { TArray<FVector2D> Points; for(const auto& P:Stroke) { Points.Add(Position+P*Scale); } Line(Points,Color,2.f); }
        if(Portal->GetVisualState()==EAscendSkyPortalState::Sealed)
        { Line({Position+FVector2D(-Scale,-Scale),Position+FVector2D(Scale,Scale)},FLinearColor(.8,.65,.88),2.f); }
        else if(Portal->GetVisualState()==EAscendSkyPortalState::Cleared)
        { Line({Position+FVector2D(Scale*.3,Scale+7),Position+FVector2D(Scale*.65,Scale+11),Position+FVector2D(Scale*1.25,Scale+3)},Color,2.f); }
        else if(Portal->GetVisualState()==EAscendSkyPortalState::Unexplored)
        { Circle(Position+FVector2D(Scale,Scale+6),3,Color,2.f); }
        if(Portal->IsAscending() || Portal->IsDescending())
        { Text(Position+FVector2D(Scale+7,-15),Portal->IsAscending()?TEXT("↑"):TEXT("↓"),14,Color); }
    };
    auto* Focused=AAscendSkyCityPortal::GetFocusedAvailablePortal(this);
    const float Range=Dungeon->Config ? Dungeon->Config->PortalEdgeRange:6500.f;
    int32 PixelX=0,PixelY=0; PC->GetViewportSize(PixelX,PixelY);
    const FVector2D Center(Size.X*.5,Size.Y*.46);
    // Reserve the build panel above and all combat/interaction panels below.
    // The icon, direction tip and distance label fit within these center limits.
    const FVector2D EdgeMin(45.,285.),EdgeMax(Size.X-45.,Size.Y-330.);
    const bool bHasEdgeSpace=EdgeMax.Y>=EdgeMin.Y;
    const FVector2D EdgeCenter=(EdgeMin+EdgeMax)*.5;
    const FVector2D MapPanelSize=ComputePanelSize(Size,bExpandedMap);
    const double EdgeWidth=FMath::Max(1.,EdgeMax.X-EdgeMin.X),EdgeHeight=FMath::Max(1.,EdgeMax.Y-EdgeMin.Y);
    const double Perimeter=2.*(EdgeWidth+EdgeHeight);
    TArray<FVector2D,TInlineAllocator<8>> UsedEdgePositions;
    auto PerimeterPoint=[&](double Distance)
    {
        Distance=FMath::Fmod(Distance+Perimeter,Perimeter);
        if(Distance<=EdgeWidth) { return EdgeMin+FVector2D(Distance,0); }
        Distance-=EdgeWidth;
        if(Distance<=EdgeHeight) { return FVector2D(EdgeMax.X,EdgeMin.Y+Distance); }
        Distance-=EdgeHeight;
        if(Distance<=EdgeWidth) { return FVector2D(EdgeMax.X-Distance,EdgeMax.Y); }
        return FVector2D(EdgeMin.X,EdgeMax.Y-(Distance-EdgeWidth));
    };
    for(TActorIterator<AAscendSkyCityPortal> It(GetWorld());It;++It)
    {
        auto* Portal=*It;
        if(!Portal->IsInCurrentRoom() || !Portal->bEnabled || FVector::DistSquared2D(Pawn->GetActorLocation(),Portal->GetActorLocation())>FMath::Square(Range)) { continue; }
        FVector2D Projected;
        const float BeaconHeight=Dungeon->Config ? Dungeon->Config->PortalBeaconHeight:180.f;
        const bool bProjected=PC->ProjectWorldLocationToScreen(Portal->GetActorLocation()+FVector(0,0,BeaconHeight+45),Projected,true);
        if(PixelX>0 && PixelY>0) { Projected*=FVector2D(Size.X/PixelX,Size.Y/PixelY); }
        const bool bOnScreen=bProjected && Projected.X>30 && Projected.Y>65 && Projected.X<Size.X-30 && Projected.Y<Size.Y-180;
        if(bOnScreen)
        {
            Glyph(Portal,Projected,Portal==Focused ? 14.f:10.f,Portal==Focused);
            if(Portal==Focused) { Text(Projected+FVector2D(-50,25),TEXT("[E] / [A] 传送"),12,Portal->GetPortalColor()); }
        }
        else
        {
            if(!bHasEdgeSpace) { continue; }
            FVector2D Direction;
            if(bProjected) { Direction=(Projected-Center).GetSafeNormal(); }
            else
            {
                const FVector Delta=Portal->GetActorLocation()-Pawn->GetActorLocation();
                const FVector CameraForward=PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraRotation().Vector():Pawn->GetActorForwardVector();
                Direction=ProjectToMapAxes(FVector2D(Delta.X,Delta.Y),FVector2D(CameraForward.X,CameraForward.Y)).GetSafeNormal();
            }
            if(Direction.IsNearlyZero()) { Direction=FVector2D(0,-1); }
            const double HorizontalDistance=(Direction.X>=0 ? EdgeMax.X-EdgeCenter.X:EdgeCenter.X-EdgeMin.X)/FMath::Max(FMath::Abs(Direction.X),.001);
            const double VerticalDistance=(Direction.Y>=0 ? EdgeMax.Y-EdgeCenter.Y:EdgeCenter.Y-EdgeMin.Y)/FMath::Max(FMath::Abs(Direction.Y),.001);
            const FVector2D BasePosition=EdgeCenter+Direction*FMath::Min(HorizontalDistance,VerticalDistance);
            double PerimeterDistance;
            if(VerticalDistance<=HorizontalDistance)
                { PerimeterDistance=Direction.Y<0 ? BasePosition.X-EdgeMin.X:EdgeWidth+EdgeHeight+EdgeMax.X-BasePosition.X; }
            else
                { PerimeterDistance=Direction.X>0 ? EdgeWidth+BasePosition.Y-EdgeMin.Y:Perimeter-BasePosition.Y+EdgeMin.Y; }
            FVector2D Position=BasePosition;
            bool bPlaced=false;
            constexpr int32 Offsets[]={0,64,-64,128,-128,192,-192,256,-256,320,-320,384,-384,448,-448,512,-512};
            for(const int32 Offset:Offsets)
            {
                const FVector2D Candidate=PerimeterPoint(PerimeterDistance+Offset);
                if(Candidate.X>Size.X-MapPanelSize.X-48. && Candidate.Y<MapPanelSize.Y+48.) { continue; }
                bool bOverlaps=false;
                for(const auto& Used:UsedEdgePositions) { if(FVector2D::DistSquared(Candidate,Used)<FMath::Square(60.)) { bOverlaps=true; break; } }
                if(!bOverlaps) { Position=Candidate; bPlaced=true; break; }
            }
            if(!bPlaced) { continue; }
            UsedEdgePositions.Add(Position);
            Glyph(Portal,Position,10,Portal==Focused);
            const FVector2D Side(-Direction.Y,Direction.X);
            Line({Position+Direction*24-Side*4,Position+Direction*30,Position+Direction*24+Side*4},Portal->GetPortalColor(),2.f);
            const double DistanceMeters=FVector::Dist2D(Pawn->GetActorLocation(),Portal->GetActorLocation())/100.;
            Text(Position+FVector2D(-29,24),FString::Printf(TEXT("%.0fm"),DistanceMeters),11,Portal->GetPortalColor());
        }
    }
    const FText Hint=GetPortalHintText();
    if(!Hint.IsEmpty())
    {
        const FVector2D Extent(FMath::Min(480.,Size.X-40.),78),Origin((Size.X-Extent.X)*.5,Size.Y-245);
        Box(Origin,Extent,FLinearColor(.018,.035,.048,.94)); Box(Origin,FVector2D(3,Extent.Y),Focused ? Focused->GetPortalColor():FLinearColor(.55,.5,.68));
        TArray<FString> Lines; Hint.ToString().ParseIntoArrayLines(Lines);
        for(int32 I=0;I<Lines.Num() && I<2;++I) { Text(Origin+FVector2D(15,12+I*28),Lines[I],I==0 ? 16:13,I==0 ? FLinearColor(.95,.93,.84):FLinearColor(.72,.85,.85)); }
    }
    return Layer+3;
}
