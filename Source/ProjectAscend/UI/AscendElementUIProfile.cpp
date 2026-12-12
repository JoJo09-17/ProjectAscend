#include "UI/AscendElementUIProfile.h"
#include "Engine/Font.h"
#include "Engine/FontFace.h"
#include "Fonts/CompositeFont.h"
#include "Misc/PackageName.h"

UAscendElementUIProfile::UAscendElementUIProfile()
{
	const TCHAR* Names[] = {TEXT("风"), TEXT("雷"), TEXT("水"), TEXT("火"), TEXT("土")};
	const TCHAR* Colors[] = {TEXT("77D8B0"), TEXT("B99BFF"), TEXT("70C9F1"), TEXT("FF9470"), TEXT("E3BD72")};
	for (int32 Index=0; Index<5; ++Index)
	{
		FAscendElementUIStyle Style;
		Style.DisplayName = FText::FromString(Names[Index]);
		Style.Color = FLinearColor::FromSRGBColor(FColor::FromHex(Colors[Index]));
		Styles.Add(static_cast<EAscendElement>(Index+1), Style);
	}
	NeutralStyle.DisplayName = NSLOCTEXT("AscendElementUI", "Neutral", "无元素");
	NeutralStyle.Color = FLinearColor::FromSRGBColor(FColor::FromHex(TEXT("EDE9DC")));
}

const FAscendElementUIStyle& UAscendElementUIProfile::GetStyle(EAscendElement Element) const
{
	const auto* Found = Styles.Find(Element);
	return Found ? *Found : NeutralStyle;
}

UAscendElementUIProfile* UAscendElementUIProfile::GetDefaultProfile()
{
	static TWeakObjectPtr<UAscendElementUIProfile> Cached;
	if (!Cached.IsValid() && FPackageName::DoesPackageExist(TEXT("/Game/UI/Elements/DA_ElementUI")))
	{
		Cached = LoadObject<UAscendElementUIProfile>(nullptr, TEXT("/Game/UI/Elements/DA_ElementUI.DA_ElementUI"));
	}
	return Cached.IsValid() ? Cached.Get() : GetMutableDefault<UAscendElementUIProfile>();
}

bool UAscendElementUIProfile::ConfigureFontAsset(UFont* Font, UFontFace* Face)
{
#if WITH_EDITOR
	if (!Font || !Face) { return false; }
	Font->Modify();
	Font->FontCacheType = EFontCacheType::Runtime;
	Font->RuntimeFontSource = ERuntimeFontSource::Asset;
	FCompositeFont& Composite = Font->GetMutableInternalCompositeFont();
	Composite.DefaultTypeface.Fonts.Reset();
	FTypefaceEntry& Entry = Composite.DefaultTypeface.Fonts.AddDefaulted_GetRef();
	Entry.Name = TEXT("Regular");
	Entry.Font = FFontData(Face);
	Composite.MakeDirty();
	Font->PostEditChange();
	Font->MarkPackageDirty();
	return true;
#else
	return false;
#endif
}
