#include "Combat/AscendCombatFeedbackComponent.h"
#include "Combat/AscendCameraShake.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "TimerManager.h"

static TAutoConsoleVariable<int32> CVarFeedbackDebug(TEXT("ascend.Feedback.Debug"), 0, TEXT("Log camera shake and gamepad rumble impulses."));

UAscendCombatFeedbackComponent::UAscendCombatFeedbackComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	// A landed hit is a short, tight tick; damage taken is heavier with both motors;
	// death is the longest impulse and uses every motor channel.
	HitLanded.ShakeDuration = 0.14f;
	HitLanded.ShakeLocationAmplitude = 1.6f;
	HitLanded.ShakeRotationAmplitude = 0.45f;
	HitLanded.ShakeFrequency = 26.f;
	HitLanded.ShakeFalloff = 2.8f;
	HitLanded.KickAmplitude = 1.1f;
	HitLanded.KickRotation = 0.18f;
	HitLanded.RumbleIntensity = 0.28f;
	HitLanded.RumbleDuration = 0.08f;

	DamageTaken.ShakeDuration = 0.3f;
	DamageTaken.ShakeLocationAmplitude = 4.5f;
	DamageTaken.ShakeRotationAmplitude = 1.3f;
	DamageTaken.ShakeFrequency = 16.f;
	DamageTaken.ShakeFalloff = 2.f;
	DamageTaken.KickAmplitude = 3.5f;
	DamageTaken.KickRotation = 0.5f;
	DamageTaken.RumbleIntensity = 0.75f;
	DamageTaken.RumbleDuration = 0.22f;
	DamageTaken.bRumbleLeftLarge = true;
	DamageTaken.bRumbleRightLarge = true;

	// The finisher lands harder than a normal stage: a longer, heavier rumble on every
	// motor, plus a stronger camera punch so the last hit reads as the end of the string.
	FinisherHitLanded.ShakeDuration = 0.26f;
	FinisherHitLanded.ShakeLocationAmplitude = 4.5f;
	FinisherHitLanded.ShakeRotationAmplitude = 1.15f;
	FinisherHitLanded.ShakeFrequency = 17.f;
	FinisherHitLanded.ShakeFalloff = 2.1f;
	FinisherHitLanded.KickAmplitude = 3.2f;
	FinisherHitLanded.KickRotation = 0.45f;
	FinisherHitLanded.RumbleIntensity = 0.85f;
	FinisherHitLanded.RumbleDuration = 0.3f;
	FinisherHitLanded.bRumbleLeftLarge = true;
	FinisherHitLanded.bRumbleLeftSmall = true;
	FinisherHitLanded.bRumbleRightLarge = true;
	FinisherHitLanded.bRumbleRightSmall = true;

	Death.ShakeDuration = 0.55f;
	Death.ShakeLocationAmplitude = 8.f;
	Death.ShakeRotationAmplitude = 2.f;
	Death.ShakeFrequency = 12.f;
	Death.ShakeFalloff = 1.6f;
	Death.KickAmplitude = 5.f;
	Death.KickRotation = 0.8f;
	Death.RumbleIntensity = 1.f;
	Death.RumbleDuration = 0.45f;
	Death.bRumbleLeftLarge = true;
	Death.bRumbleRightLarge = true;
}

APlayerController* UAscendCombatFeedbackComponent::GetImpulseController() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	APlayerController* Controller = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!Controller) { return nullptr; }
	// Only the player who is actually looking through a camera may feel an impulse:
	// either a local controller, or one that owns a camera manager. A remote player's
	// controller on a listen server has neither, so it stays silent.
	return (Controller->IsLocalController() || Controller->PlayerCameraManager) ? Controller : nullptr;
}

void UAscendCombatFeedbackComponent::PlayHitLanded(const FVector& WorldDirection, float Scale)
{
	PlayImpulse(HitLanded, WorldDirection, Scale, TEXT("HitLanded"));
}

void UAscendCombatFeedbackComponent::PlayFinisherHitLanded(const FVector& WorldDirection, float Scale)
{
	PlayImpulse(FinisherHitLanded, WorldDirection, Scale, TEXT("FinisherHitLanded"));
}

void UAscendCombatFeedbackComponent::PlayDamageTaken(const FVector& WorldDirection, float Scale)
{
	PlayImpulse(DamageTaken, WorldDirection, Scale, TEXT("DamageTaken"));
}

void UAscendCombatFeedbackComponent::PlayDeath()
{
	StopLocalHitStop();
	StopSustainedContact();
	PlayImpulse(Death, FVector::ZeroVector, 1.f, TEXT("Death"));
}

void UAscendCombatFeedbackComponent::SetSustainedContact(bool bContact, const FAscendFeedbackImpulse& Settings)
{
	APlayerController* Controller = GetImpulseController();
	if (!bContact || !Controller) { StopSustainedContact(); return; }
	if (SustainedController.Get() != Controller) { StopSustainedContact(); }
	SustainedController = Controller;
	if (CameraShakeScale > 0.f && Controller->PlayerCameraManager)
	{
		if (!SustainedShake.IsValid())
		{
			SustainedShake = Cast<UAscendCombatCameraShake>(Controller->PlayerCameraManager->StartCameraShake(UAscendSustainedCombatCameraShake::StaticClass()));
		}
		if (auto* Shake = SustainedShake.Get())
		{
			if (auto* Pattern = Shake->GetImpulsePattern())
			{
				Pattern->bSustained = true;
				Pattern->LocationAmplitude = Settings.ShakeLocationAmplitude * CameraShakeScale;
				Pattern->RotationAmplitude = Settings.ShakeRotationAmplitude * CameraShakeScale;
				Pattern->Frequency = Settings.ShakeFrequency;
			}
		}
	}
	else if (SustainedShake.IsValid() && Controller->PlayerCameraManager)
	{ Controller->PlayerCameraManager->StopCameraShake(SustainedShake.Get(), true); SustainedShake.Reset(); }
	const float Intensity = FMath::Clamp(Settings.RumbleIntensity * RumbleScale, 0.f, 1.f);
	if (Intensity > 0.f)
	{
		SustainedRumbleHandle = Controller->PlayDynamicForceFeedback(Intensity, -1.f,
			Settings.bRumbleLeftLarge, Settings.bRumbleLeftSmall, Settings.bRumbleRightLarge, Settings.bRumbleRightSmall,
			SustainedRumbleHandle ? EDynamicForceFeedbackAction::Update : EDynamicForceFeedbackAction::Start, SustainedRumbleHandle);
	}
	else if (SustainedRumbleHandle)
	{ Controller->PlayDynamicForceFeedback(0,0,false,false,false,false,EDynamicForceFeedbackAction::Stop,SustainedRumbleHandle); SustainedRumbleHandle=0; }
}

void UAscendCombatFeedbackComponent::StopSustainedContact()
{
	if (auto* Controller = SustainedController.Get())
	{
		if (Controller->PlayerCameraManager && SustainedShake.IsValid()) { Controller->PlayerCameraManager->StopCameraShake(SustainedShake.Get(),true); }
		if (SustainedRumbleHandle) { Controller->PlayDynamicForceFeedback(0,0,false,false,false,false,EDynamicForceFeedbackAction::Stop,SustainedRumbleHandle); }
	}
	SustainedShake.Reset(); SustainedRumbleHandle=0; SustainedController.Reset();
}

void UAscendCombatFeedbackComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	StopLocalHitStop();
	StopSustainedContact();
	Super::EndPlay(Reason);
}

void UAscendCombatFeedbackComponent::PlayLocalHitStop(float Seconds)
{
    if (!GetWorld() || !GetOwner() || !FMath::IsFinite(Seconds) || Seconds <= 0.f) { return; }
    if (!bHitStopActive) { PreviousHitStopDilation = GetOwner()->CustomTimeDilation; bHitStopActive = true; }
    GetOwner()->CustomTimeDilation = PreviousHitStopDilation * .05f;
    const float Remaining = GetWorld()->GetTimerManager().GetTimerRemaining(HitStopTimer);
    GetWorld()->GetTimerManager().SetTimer(HitStopTimer,this,&ThisClass::StopLocalHitStop,FMath::Max(Remaining,FMath::Clamp(Seconds,.001f,.1f)),false);
}

void UAscendCombatFeedbackComponent::StopLocalHitStop()
{
    if (GetWorld()) { GetWorld()->GetTimerManager().ClearTimer(HitStopTimer); }
    if (bHitStopActive && GetOwner() && FMath::IsNearlyEqual(GetOwner()->CustomTimeDilation,PreviousHitStopDilation*.05f))
        GetOwner()->CustomTimeDilation = PreviousHitStopDilation;
    bHitStopActive = false;
}

void UAscendCombatFeedbackComponent::PlayImpulse(const FAscendFeedbackImpulse& Impulse, const FVector& WorldDirection, float Scale, FName Kind)
{
	if (Scale <= 0.f) { return; }
	APlayerController* Controller = GetImpulseController();
	if (!Controller) { return; }
	ActiveImpulseKind = Kind;
	PlayShake(Controller, Impulse, WorldDirection, Scale);
	PlayRumble(Controller, Impulse, Scale);
	++PlayedImpulseCount;
	if (CVarFeedbackDebug.GetValueOnGameThread())
	{
		UE_LOG(LogTemp, Display, TEXT("[AscendFeedback] %s impulse %d (%s): shake %.3fs @ %.1fcm, rumble %.2f for %.3fs, scale %.2f."),
			*GetOwner()->GetName(), PlayedImpulseCount, *Kind.ToString(), Impulse.ShakeDuration, Impulse.ShakeLocationAmplitude,
			Impulse.RumbleIntensity, Impulse.RumbleDuration, Scale);
	}
}

void UAscendCombatFeedbackComponent::StopImpulse(FName Kind)
{
	if (ActiveImpulseKind != Kind) { return; }
	if (APlayerController* Controller = GetImpulseController())
	{
		if (Controller->PlayerCameraManager && ActiveShake.IsValid()) { Controller->PlayerCameraManager->StopCameraShake(ActiveShake.Get(), true); }
		if (ActiveRumbleHandle) { Controller->PlayDynamicForceFeedback(0,0,false,false,false,false,EDynamicForceFeedbackAction::Stop,ActiveRumbleHandle); }
	}
	ActiveRumbleHandle=0; ActiveShake.Reset(); ActiveImpulseKind=NAME_None;
}

void UAscendCombatFeedbackComponent::PlayShake(APlayerController* Controller, const FAscendFeedbackImpulse& Impulse,
	const FVector& WorldDirection, float Scale)
{
	const float ShakeScale = Scale * CameraShakeScale;
	if (ShakeScale <= 0.f || Impulse.ShakeDuration <= 0.f) { return; }
	APlayerCameraManager* CameraManager = Controller->PlayerCameraManager;
	if (!CameraManager) { return; }
	// The shake class is single-instance, so a new hit refreshes the running impulse
	// instead of stacking a second one on top of it.
	UAscendCombatCameraShake* Shake = Cast<UAscendCombatCameraShake>(CameraManager->StartCameraShake(UAscendCombatCameraShake::StaticClass()));
	if (!Shake) { return; }
	UAscendCameraShakePattern* Pattern = Shake->GetImpulsePattern();
	if (!Pattern) { return; }
	ActiveShake = Shake;
	Pattern->Duration = Impulse.ShakeDuration;
	Pattern->BlendOutTime = FMath::Min(Impulse.ShakeDuration * 0.5f, 0.1f);
	Pattern->LocationAmplitude = Impulse.ShakeLocationAmplitude * ShakeScale;
	Pattern->RotationAmplitude = Impulse.ShakeRotationAmplitude * ShakeScale;
	Pattern->Frequency = Impulse.ShakeFrequency;
	Pattern->Falloff = Impulse.ShakeFalloff;
	Pattern->KickAmplitude = Impulse.KickAmplitude * ShakeScale;
	Pattern->KickRotation = Impulse.KickRotation * ShakeScale;
	Pattern->KickDirection = ToCameraLocalDirection(CameraManager, WorldDirection);
}

void UAscendCombatFeedbackComponent::PlayRumble(APlayerController* Controller, const FAscendFeedbackImpulse& Impulse, float Scale)
{
	const float Intensity = FMath::Clamp(Impulse.RumbleIntensity * Scale * RumbleScale, 0.f, 1.f);
	if (Intensity <= 0.f || Impulse.RumbleDuration <= 0.f) { return; }
	// Restart rather than layer: a dynamic feedback keeps its own timer, so reusing the
	// handle would let an earlier, longer rumble cut the new one short.
	if (ActiveRumbleHandle != 0)
	{
		Controller->PlayDynamicForceFeedback(0.f, 0.f, false, false, false, false, EDynamicForceFeedbackAction::Stop, ActiveRumbleHandle);
		ActiveRumbleHandle = 0;
	}
	ActiveRumbleHandle = Controller->PlayDynamicForceFeedback(Intensity, Impulse.RumbleDuration,
		Impulse.bRumbleLeftLarge, Impulse.bRumbleLeftSmall, Impulse.bRumbleRightLarge, Impulse.bRumbleRightSmall);
}

FVector UAscendCombatFeedbackComponent::ToCameraLocalDirection(const APlayerCameraManager* CameraManager, const FVector& WorldDirection)
{
	if (!CameraManager || WorldDirection.IsNearlyZero()) { return FVector(0, 0, -1); }
	return CameraManager->GetCameraRotation().Quaternion().UnrotateVector(WorldDirection.GetSafeNormal());
}
