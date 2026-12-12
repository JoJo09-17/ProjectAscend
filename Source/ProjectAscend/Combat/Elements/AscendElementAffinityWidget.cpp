#include "Combat/Elements/AscendElementAffinityWidget.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "UI/AscendElementUIProfile.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Texture2D.h"
#include "Engine/Font.h"
#include "Misc/PackageName.h"
#include "UObject/ConstructorHelpers.h"
#include "GameFramework/Pawn.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Images/SImage.h"

#define LOCTEXT_NAMESPACE "AscendElementAffinity"

UAscendElementAffinityWidget::UAscendElementAffinityWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	if (FPackageName::DoesPackageExist(TEXT("/Game/UI/Elements/DA_ElementUI")))
	{
		static ConstructorHelpers::FObjectFinder<UAscendElementUIProfile> Profile(TEXT("/Game/UI/Elements/DA_ElementUI"));
		VisualProfile = Profile.Object;
	}
}

bool UAscendElementAffinityWidget::IsSelected(EAscendElement Element) const
{
	const auto* Pawn = GetOwningPlayerPawn();
	const auto* Elements = Pawn ? Pawn->FindComponentByClass<UAscendElementComponent>() : nullptr;
	return Elements && Elements->GetElement() == Element;
}

float UAscendElementAffinityWidget::GetAffinityValue(EAscendElement Element) const
{
	const APawn* Pawn = GetOwningPlayerPawn();
	const auto* Elements = Pawn ? Pawn->FindComponentByClass<UAscendElementComponent>() : nullptr;
	return Elements ? Elements->GetAffinity(Element) : 0.f;
}

FText UAscendElementAffinityWidget::GetAffinityText(EAscendElement Element) const
{
	const float Value = GetAffinityValue(Element);
	FNumberFormattingOptions Format;
	Format.MinimumFractionalDigits = 0;
	Format.MaximumFractionalDigits = 2;
	return FText::AsPercent(Value / 100.f, &Format);
}

FText UAscendElementAffinityWidget::GetDisplayedAffinityText(EAscendElement Element) const
{
	const auto* Label = ValueLabels.Find(Element);
	return Label && Label->IsValid() ? (*Label)->GetText() : FText::GetEmpty();
}

TSharedRef<SWidget> UAscendElementAffinityWidget::RebuildWidget()
{
	ValueLabels.Empty();
	GlyphBrushes.Empty();
	GlyphBrushes.Reserve(5);
	GlyphMaterials.Empty();
	if (!VisualProfile) { VisualProfile = UAscendElementUIProfile::GetDefaultProfile(); }
	const float IconSize = FMath::Clamp(VisualProfile->AffinityIconSize, 16.f, 64.f);
	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	Rows->AddSlot().AutoHeight().Padding(0, 0, 0, 9)
	[
		SNew(STextBlock).Text(LOCTEXT("Title", "五象 · 元素亲和"))
		.Font(FCoreStyle::GetDefaultFontStyle("Bold", 13))
		.ColorAndOpacity(FLinearColor(.94f, .95f, 1.f))
	];
	struct FRow { EAscendElement Element; FText Name; FText Stat; };
	const FRow Definitions[] = {
		{EAscendElement::Wind, LOCTEXT("Wind", "风"), LOCTEXT("AttackSpeed", "攻速")},
		{EAscendElement::Thunder, LOCTEXT("Thunder", "雷"), LOCTEXT("MovementSpeed", "移速")},
		{EAscendElement::Water, LOCTEXT("Water", "水"), LOCTEXT("MaxEnergy", "元素力上限")},
		{EAscendElement::Fire, LOCTEXT("Fire", "火"), LOCTEXT("Attack", "攻击")},
		{EAscendElement::Earth, LOCTEXT("Earth", "土"), LOCTEXT("Defense", "防御")}
	};
	for (const FRow& Row : Definitions)
	{
		const auto& Style = VisualProfile->GetStyle(Row.Element);
		FSlateBrush Brush;
		Brush.ImageSize = FVector2D(IconSize);
		if (Style.IconMaterial)
		{
			auto* Material = UMaterialInstanceDynamic::Create(Style.IconMaterial, this);
			Material->SetVectorParameterValue(TEXT("ElementColor"), Style.Color);
			GlyphMaterials.Add(Material);
			Brush.SetResourceObject(Material);
		}
		else { Brush.SetResourceObject(Style.IconTexture); Brush.TintColor = Style.Color; }
		GlyphBrushes.Add(Row.Element, Brush);
		FSlateFontInfo ValueFont = VisualProfile->DamageFont
			? FSlateFontInfo(VisualProfile->DamageFont, 17, TEXT("Regular"))
			: FCoreStyle::GetDefaultFontStyle("Bold", 13);
		TSharedPtr<STextBlock> Value;
		Rows->AddSlot().AutoHeight().Padding(0, 3)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor_Lambda([this, Element=Row.Element]() {
				return IsSelected(Element) ? FLinearColor(.08f,.105f,.12f,.8f) : FLinearColor::Transparent;
			}).Padding(FMargin(5,3))
			[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,9,0)
			[SNew(SBox).WidthOverride(IconSize).HeightOverride(IconSize)
				[SNew(SImage).Image(&GlyphBrushes[Row.Element]).ColorAndOpacity_Lambda([this, Element=Row.Element]() {
					return FLinearColor(1,1,1,IsSelected(Element) ? 1.f : FMath::Clamp(VisualProfile->InactiveOpacity,0.f,1.f));
				})]]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0,0,10,0)
			[SNew(STextBlock).Text(Style.DisplayName.IsEmpty() ? Row.Name : Style.DisplayName)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold",12)).ColorAndOpacity(Style.Color)]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[SNew(STextBlock).Text(Row.Stat).Font(FCoreStyle::GetDefaultFontStyle("Regular",10)).ColorAndOpacity(FLinearColor(.68f,.73f,.79f))]
			+ SHorizontalBox::Slot().AutoWidth().HAlign(HAlign_Right)
			[SAssignNew(Value,STextBlock).Text_UObject(this,&ThisClass::GetAffinityText,Row.Element)
				.Font(ValueFont).ColorAndOpacity(Style.Color)]
			]
		];
		ValueLabels.Add(Row.Element, Value);
	}
	return SNew(SBox).WidthOverride(268.f)
	[
		SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(.022f,.03f,.045f,.86f)).Padding(FMargin(16,13))
		[Rows]
	];
}

void UAscendElementAffinityWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	ValueLabels.Empty();
	GlyphBrushes.Empty();
	GlyphMaterials.Empty();
}

#undef LOCTEXT_NAMESPACE
