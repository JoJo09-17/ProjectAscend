#pragma once

#include "Character/Base/AscendCharacterBase.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

// The directional clip is chosen relative to the facing at takeoff.
// Preserve that frame while the dodge root-motion source moves the capsule.
inline bool IsArcherInDodgeTravel(const AAscendCharacterBase* Hero)
{
    const auto* Profile = Hero && Hero->MeleeCombat ? Hero->MeleeCombat->Profile.Get() : nullptr;
    return Profile && Profile->CombatStyle == EAscendCombatProfileStyle::Archer &&
        Hero->GetCharacterMovement()->GetRootMotionSource(TEXT("GamepadDodge")).IsValid();
}

inline FRotator ArcherTurnStep(const AAscendCharacterBase& Hero, FRotator Desired, float Dt)
{
    const float Rate = Hero.GetCharacterMovement()->RotationRate.Yaw;
    if (Rate > 0.f) { Desired.Yaw = FMath::FixedTurn(Hero.GetActorRotation().Yaw,Desired.Yaw,Rate*Dt); }
    return Desired;
}
