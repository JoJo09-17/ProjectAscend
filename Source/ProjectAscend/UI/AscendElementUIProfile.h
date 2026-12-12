#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Combat/Elements/AscendElementTypes.h"
#include "AscendElementUIProfile.generated.h"

class UFont;
class UFontFace;
class UTexture2D;
class UMaterialInterface;

USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendElementUIStyle
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Identity") FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Identity") FLinearColor Color = FLinearColor::White;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Identity") TObjectPtr<UTexture2D> IconTexture;
	/** UI-domain glyph material; the ElementColor parameter follows Color at widget creation. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Identity") TObjectPtr<UMaterialInterface> IconMaterial;
};

/** Presentation only. Never changes combat attributes, reactions or input timing. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendElementUIProfile : public UDataAsset
{
	GENERATED_BODY()
public:
	UAscendElementUIProfile();
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Identity") TMap<EAscendElement, FAscendElementUIStyle> Styles;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Identity") FAscendElementUIStyle NeutralStyle;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damage") TObjectPtr<UFont> DamageFont;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damage", meta=(ClampMin="8",ClampMax="96")) int32 DamageFontSize = 30;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damage", meta=(ClampMin="0.1",ClampMax="4")) float DamageLifetime = .85f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damage", meta=(ClampMin="0",ClampMax="300")) float DamageRise = 64.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damage", meta=(ClampMin="0",ClampMax="200")) float DamageDrift = 28.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damage", meta=(ClampMin="1",ClampMax="2")) float DamagePopScale = 1.22f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damage", meta=(ClampMin="1",ClampMax="128")) int32 MaxDamageNumbers = 40;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damage", meta=(ClampMin="0",ClampMax="300")) float DamageWorldOffset = 90.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Damage", meta=(ClampMin="0",ClampMax="6")) int32 DamageOutlineSize = 2;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="HUD", meta=(ClampMin="16",ClampMax="64")) float AffinityIconSize = 28.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="HUD", meta=(ClampMin="0",ClampMax="1")) float InactiveOpacity = .42f;
	const FAscendElementUIStyle& GetStyle(EAscendElement Element) const;
	UFUNCTION(BlueprintPure, Category="Elements|UI") static UAscendElementUIProfile* GetDefaultProfile();
	/** Editor import bridge for an embedded runtime font, retaining a cookable font-face reference. */
	UFUNCTION(BlueprintCallable, Category="Elements|UI") static bool ConfigureFontAsset(UFont* Font, UFontFace* Face);
};
