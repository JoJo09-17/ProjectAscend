#include "UI/AscendDamageNumberSubsystem.h"
#include "UI/AscendDamageNumberWidget.h"
#include "UI/AscendElementUIProfile.h"
#include "AbilitySystem/Attributes/AscendAttributeTypes.h"
#include "AbilitySystemComponent.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	float SafeSetting(float Value, float Fallback, float Minimum, float Maximum)
	{
		return FMath::IsFinite(Value) ? FMath::Clamp(Value, Minimum, Maximum) : Fallback;
	}
}

float FAscendDamageNumber::GetOpacity() const
{
	return 1.f - FMath::Clamp((GetProgress() - .65f) / .35f, 0.f, 1.f);
}

float FAscendDamageNumber::GetScale() const
{
	const float Pop = 1.f - FMath::Clamp(GetProgress() / .2f, 0.f, 1.f);
	return 1.f + (PopScale - 1.f) * Pop * Pop;
}

FVector2D FAscendDamageNumber::GetOffset() const
{
	const float Progress = GetProgress();
	return FVector2D(Lane * Drift * (.4f + .6f * Progress), -Rise * FMath::InterpEaseOut(0.f, 1.f, Progress, 1.5f) - FMath::Abs(Lane) * 10.f);
}

UAscendDamageNumberSubsystem::UAscendDamageNumberSubsystem()
{
	// A hard CDO reference gives cooking a path to the profile, materials, textures and font.
	static ConstructorHelpers::FObjectFinderOptional<UAscendElementUIProfile> DefaultProfile(TEXT("/Game/UI/Elements/DA_ElementUI.DA_ElementUI"));
	Profile = DefaultProfile.Get();
}

bool UAscendDamageNumberSubsystem::DoesSupportWorldType(EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

UAscendElementUIProfile* UAscendDamageNumberSubsystem::GetUIProfile()
{
	if (!Profile) { Profile = UAscendElementUIProfile::GetDefaultProfile(); }
	return Profile;
}

void UAscendDamageNumberSubsystem::SetUIProfile(UAscendElementUIProfile* NewProfile)
{
	Profile = NewProfile ? NewProfile : UAscendElementUIProfile::GetDefaultProfile();
	const int32 Limit = FMath::Clamp(Profile->MaxDamageNumbers, 1, 128);
	if (Numbers.Num() > Limit) { Numbers.RemoveAt(0, Numbers.Num() - Limit, EAllowShrinking::No); }
	for (UAscendDamageNumberWidget* Widget : Widgets)
	{
		if (IsValid(Widget)) { Widget->SetUIProfile(Profile); }
	}
}

void UAscendDamageNumberSubsystem::NotifyHealthLoss(const FAscendAttributeSetExecutionData& ExecutionData, float ActualDamage)
{
	AActor* Target = ExecutionData.TargetActor.Get();
	UWorld* World = IsValid(Target) ? Target->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_DedicatedServer || !FMath::IsFinite(ActualDamage) || ActualDamage <= 0.f) { return; }
	UAscendDamageNumberSubsystem* Display = World->GetSubsystem<UAscendDamageNumberSubsystem>();
	if (!Display) { return; }

	// Current combat has affinity bonuses, not damage-type tags. The glyph identifies the
	// instigator's affinity for presentation only; it does not assert a reaction or a critical hit.
	const AActor* Source = ExecutionData.SourceASC ? ExecutionData.SourceASC->GetAvatarActor() : nullptr;
	if (!IsValid(Source)) { Source = ExecutionData.SourceActor.Get(); }
	if (!IsValid(Source)) { Source = ExecutionData.Context.GetEffectCauser(); }
	const UAscendElementComponent* Elements = IsValid(Source) ? Source->FindComponentByClass<UAscendElementComponent>() : nullptr;
	const float Offset = SafeSetting(Display->GetUIProfile()->DamageWorldOffset, 90.f, 0.f, 300.f);
	Display->ReportResolvedDamage(ActualDamage, Elements ? Elements->GetElement() : EAscendElement::None,
		Target->GetActorLocation() + FVector(0.f, 0.f, Offset));
}

void UAscendDamageNumberSubsystem::ReportResolvedDamage(float ActualDamage, EAscendElement Element, FVector WorldAnchor)
{
	if (!FMath::IsFinite(ActualDamage) || ActualDamage <= 0.f || WorldAnchor.ContainsNaN()
		|| !GetWorld() || GetWorld()->GetNetMode() == NM_DedicatedServer) { return; }
	UAscendElementUIProfile* Settings = GetUIProfile();
	const int32 Limit = FMath::Clamp(Settings->MaxDamageNumbers, 1, 128);
	if (Numbers.Num() >= Limit) { Numbers.RemoveAt(0, Numbers.Num() - Limit + 1, EAllowShrinking::No); }
	FAscendDamageNumber& Number = Numbers.AddDefaulted_GetRef();
	Number.Damage = ActualDamage;
	Number.Element = static_cast<uint8>(Element) <= static_cast<uint8>(EAscendElement::Earth) ? Element : EAscendElement::None;
	Number.WorldAnchor = WorldAnchor;
	Number.Lifetime = SafeSetting(Settings->DamageLifetime, .85f, .1f, 4.f);
	Number.Rise = SafeSetting(Settings->DamageRise, 64.f, 0.f, 300.f);
	Number.Drift = SafeSetting(Settings->DamageDrift, 28.f, 0.f, 200.f);
	Number.PopScale = SafeSetting(Settings->DamagePopScale, 1.22f, 1.f, 2.f);
	// A stable five-lane stagger preserves every rapid hit without random left/right flicker.
	static constexpr float Lanes[] = { 0.f, -1.f, 1.f, -.5f, .5f };
	Number.Lane = Lanes[PublishedCount % UE_ARRAY_COUNT(Lanes)];
	FNumberFormattingOptions Format;
	Format.UseGrouping = false;
	Format.MinimumFractionalDigits = 0;
	Format.MaximumFractionalDigits = 2;
	Number.Text = ActualDamage < .01f ? FText::FromString(TEXT("<0.01")) : FText::AsNumber(ActualDamage, &Format);
	LastDamage = ActualDamage;
	LastElement = Number.Element;
	LastAnchor = WorldAnchor;
	PublishedCount = PublishedCount == MAX_int32 ? 1 : PublishedCount + 1;
	EnsureLocalWidgets();
}

void UAscendDamageNumberSubsystem::EnsureLocalWidgets()
{
	if (!GetWorld() || !GetWorld()->GetGameViewport()) { return; }
	for (int32 Index = Widgets.Num() - 1; Index >= 0; --Index)
	{
		UAscendDamageNumberWidget* Widget = Widgets[Index];
		if (!IsValid(Widget) || !IsValid(Widget->GetOwningPlayer()))
		{
			if (IsValid(Widget)) { Widget->RemoveFromParent(); }
			Widgets.RemoveAt(Index);
		}
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!IsValid(PC) || !PC->IsLocalController() || !PC->GetLocalPlayer()) { continue; }
		const bool bExists = Widgets.ContainsByPredicate([PC](const UAscendDamageNumberWidget* Widget)
		{
			return IsValid(Widget) && Widget->GetOwningPlayer() == PC;
		});
		if (bExists) { continue; }
		if (UAscendDamageNumberWidget* Widget = CreateWidget<UAscendDamageNumberWidget>(PC))
		{
			Widget->SetUIProfile(GetUIProfile());
			if (Widget->AddToPlayerScreen(30)) { Widgets.Add(Widget); }
		}
	}
}

void UAscendDamageNumberSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!FMath::IsFinite(DeltaTime) || DeltaTime < 0.f) { return; }
	for (FAscendDamageNumber& Number : Numbers) { Number.Age += DeltaTime; }
	Numbers.RemoveAll([](const FAscendDamageNumber& Number) { return Number.Age >= Number.Lifetime; });
	if (!Numbers.IsEmpty()) { EnsureLocalWidgets(); }
}

TStatId UAscendDamageNumberSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UAscendDamageNumberSubsystem, STATGROUP_Tickables);
}

void UAscendDamageNumberSubsystem::Deinitialize()
{
	for (UAscendDamageNumberWidget* Widget : Widgets)
	{
		if (IsValid(Widget)) { Widget->RemoveFromParent(); }
	}
	Widgets.Empty();
	Numbers.Empty();
	Super::Deinitialize();
}
