#include "Combat/AscendCameraShake.h"

void UAscendCameraShakePattern::GetShakePatternInfoImpl(FCameraShakeInfo& OutInfo) const
{
	// The duration is decided per impulse when the shake starts, so report a custom
	// duration: IsFinishedImpl() owns when this pattern ends.
	OutInfo.Duration = FCameraShakeDuration::Custom();
	OutInfo.BlendIn = 0.f;
	OutInfo.BlendOut = BlendOutTime;
}

void UAscendCameraShakePattern::StartShakePatternImpl(const FCameraShakePatternStartParams& Params)
{
	Elapsed = 0.f;
	NoiseOffset = FVector(FMath::FRandRange(0.f, 512.f), FMath::FRandRange(0.f, 512.f), FMath::FRandRange(0.f, 512.f));
}

void UAscendCameraShakePattern::UpdateShakePatternImpl(const FCameraShakePatternUpdateParams& Params, FCameraShakePatternUpdateResult& OutResult)
{
	Elapsed += Params.DeltaTime;
	const float SafeDuration = FMath::Max(Duration, KINDA_SMALL_NUMBER);
	const float Alpha = FMath::Clamp(Elapsed / SafeDuration, 0.f, 1.f);
	// Both envelopes reach exactly zero at the end of the impulse, so the camera never
	// snaps back from a non-zero offset.
	const float Envelope = bSustained ? 1.f : FMath::Pow(1.f - Alpha, FMath::Max(Falloff, 0.1f));
	const float KickEnvelope = bSustained ? 0.f : FMath::Pow(1.f - Alpha, FMath::Max(Falloff * 1.6f, 0.1f));
	const float Time = Elapsed * Frequency;

	// Decorrelated noise per axis; the multipliers keep the axes from moving in lockstep.
	const FVector Noise(
		FMath::PerlinNoise1D(Time + NoiseOffset.X),
		FMath::PerlinNoise1D(Time * 1.13f + NoiseOffset.Y),
		FMath::PerlinNoise1D(Time * 0.91f + NoiseOffset.Z));

	const FVector Kick = KickDirection.GetSafeNormal() * (KickAmplitude * KickEnvelope);
	OutResult.Location = Noise * (LocationAmplitude * Envelope) + Kick;
	OutResult.Rotation = FRotator(
		Noise.X * RotationAmplitude * Envelope,
		Noise.Y * RotationAmplitude * Envelope,
		Noise.Z * RotationAmplitude * Envelope);
	// A lateral or vertical hit also tips the camera, which reads as impact direction.
	OutResult.Rotation.Pitch += KickRotation * KickEnvelope * -KickDirection.Z;
	OutResult.Rotation.Yaw += KickRotation * KickEnvelope * KickDirection.Y;
}

bool UAscendCameraShakePattern::IsFinishedImpl() const
{
	return !bSustained && Elapsed >= Duration;
}

UAscendCombatCameraShake::UAscendCombatCameraShake(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UAscendCameraShakePattern>(TEXT("RootShakePattern")))
{
	// A new hit refreshes the running impulse instead of stacking a second one.
	bSingleInstance = true;
}

UAscendCameraShakePattern* UAscendCombatCameraShake::GetImpulsePattern() const
{
	return Cast<UAscendCameraShakePattern>(GetRootShakePattern());
}
