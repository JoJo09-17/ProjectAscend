#include "UI/AscendDamageNumberWidget.h"
#include "UI/AscendDamageNumberSubsystem.h"
#include "UI/AscendElementUIProfile.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

UAscendDamageNumberWidget::UAscendDamageNumberWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(false);
	SetVisibility(ESlateVisibility::HitTestInvisible);
	SetClipping(EWidgetClipping::ClipToBounds);
	ForceVolatile(true);
}

void UAscendDamageNumberWidget::SetUIProfile(UAscendElementUIProfile* NewProfile)
{
	Profile = NewProfile;
	IconMaterials.Empty();
	if (Profile)
	{
		for (const auto& Pair : Profile->Styles)
		{
			if (Pair.Value.IconMaterial)
			{
				UMaterialInstanceDynamic* Icon = UMaterialInstanceDynamic::Create(Pair.Value.IconMaterial, this);
				Icon->SetVectorParameterValue(TEXT("ElementColor"), Pair.Value.Color);
				IconMaterials.Add(Pair.Key, Icon);
			}
		}
	}
	InvalidateLayoutAndVolatility();
}

int32 UAscendDamageNumberWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId,
	const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	LastPaintedNumberCount = 0;
	const APlayerController* PC = GetOwningPlayer();
	const UAscendDamageNumberSubsystem* Display = GetWorld() ? GetWorld()->GetSubsystem<UAscendDamageNumberSubsystem>() : nullptr;
	if (!PC || !Display || !Profile || !FSlateApplication::IsInitialized()) { return Layer; }
	const FVector2D ViewSize = AllottedGeometry.GetLocalSize();
	if (ViewSize.X <= 0.f || ViewSize.Y <= 0.f) { return Layer; }
	const TSharedRef<FSlateFontMeasure> FontMeasure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	for (const FAscendDamageNumber& Number : Display->GetNumbers())
	{
		FVector2D Position;
		// A failed projection is behind the camera. Reject offscreen anchors rather than
		// clamping them to the edge, which would suggest an incorrect impact location.
		if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, Number.WorldAnchor, Position, true)
			|| Position.ContainsNaN() || Position.X < 0.f || Position.Y < 0.f || Position.X > ViewSize.X || Position.Y > ViewSize.Y) { continue; }
		const FAscendElementUIStyle& Style = Profile->GetStyle(Number.Element);
		const float Opacity = Number.GetOpacity() * InWidgetStyle.GetColorAndOpacityTint().A;
		const int32 FontSize = FMath::RoundToInt(FMath::Clamp(Profile->DamageFontSize, 8, 96) * Number.GetScale());
		FSlateFontInfo Font = Profile->DamageFont ? FSlateFontInfo(Profile->DamageFont, FontSize, TEXT("Regular"))
			: FCoreStyle::GetDefaultFontStyle("Bold", FontSize);
		Font.OutlineSettings.OutlineSize = FMath::Clamp(Profile->DamageOutlineSize, 0, 6);
		Font.OutlineSettings.OutlineColor = FLinearColor(.025f, .035f, .055f, Opacity * .95f);
		const FVector2D TextSize = FontMeasure->Measure(Number.Text, Font);
		const bool bHasIcon = Number.Element != EAscendElement::None && (Style.IconMaterial || Style.IconTexture);
		const float IconSize = FontSize * .8f;
		const float IconAdvance = bHasIcon ? IconSize + 5.f : 0.f;
		Position += Number.GetOffset() - FVector2D((TextSize.X + IconAdvance) * .5f, TextSize.Y * .5f);
		if (bHasIcon)
		{
			FSlateBrush Icon;
			Icon.DrawAs = ESlateBrushDrawType::Image;
			const TObjectPtr<UMaterialInstanceDynamic>* DynamicIcon = IconMaterials.Find(Number.Element);
			Icon.SetResourceObject(DynamicIcon ? static_cast<UObject*>(DynamicIcon->Get())
				: Style.IconMaterial ? static_cast<UObject*>(Style.IconMaterial.Get()) : static_cast<UObject*>(Style.IconTexture.Get()));
			Icon.ImageSize = FVector2D(IconSize);
			FLinearColor Tint = Style.IconMaterial ? FLinearColor::White : Style.Color;
			Tint.A = Opacity;
			FSlateDrawElement::MakeBox(OutDrawElements, ++Layer,
				AllottedGeometry.ToPaintGeometry(FVector2D(IconSize), FSlateLayoutTransform(Position + FVector2D(0.f, (TextSize.Y - IconSize) * .5f))),
				&Icon, ESlateDrawEffect::None, Tint);
		}
		FLinearColor Color = Style.Color;
		Color.A = Opacity;
		FSlateDrawElement::MakeText(OutDrawElements, ++Layer,
			AllottedGeometry.ToPaintGeometry(TextSize, FSlateLayoutTransform(Position + FVector2D(IconAdvance, 0.f))),
			Number.Text, Font, ESlateDrawEffect::None, Color);
		++LastPaintedNumberCount;
	}
	return Layer;
}
