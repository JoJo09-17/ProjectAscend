#include "Combat/CharacterConfig/AscendCharacterProfile.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Character/Player/AscendPlayerCharacter.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendCharacterWindComponent.h"
#include "Combat/AscendCharacterWindProfile.h"
#include "Combat/AscendPlayer3CComponent.h"
#include "Combat/AscendPlayer3CProfile.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Combat/Elements/AscendElementProfile.h"
#include "Combat/Dragon/AscendElementalDragon.h"
#include "Combat/Emissary/AscendElementalEmissary.h"
#include "AbilitySystem/Data/AscendAbilitySet.h"
#include "Energy/AscendEnergyProfile.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "InputMappingContext.h"

void AAscendCharacterBase::PreInitializeComponents()
{
    ApplyCharacterProfile(); // Before component BeginPlay caches profiles or creates weapons.
    Super::PreInitializeComponents();
}

void AAscendCharacterBase::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    ApplyCharacterProfile();
}

UAscendCharacterProfile* AAscendCharacterBase::GetResolvedCharacterProfile() const { return CharacterProfile; }

TArray<UClass*> UAscendCharacterProfile::GetDisallowedCombatClasses() const
{
    if (IsA<UAscendPlayerCharacterProfile>())
    {
        return {UAscendDragonProfile::StaticClass(), UAscendEmissaryProfile::StaticClass()};
    }
    return {};
}

UAscendCharacterProfile* AAscendPlayerCharacter::GetResolvedCharacterProfile() const
{
    auto* Profile=PlayerProfile ? PlayerProfile.Get() : Cast<UAscendPlayerCharacterProfile>(CharacterProfile);
    if (Profile && Profile->CombatProfile)
    {
        for (auto* Disallowed : Profile->GetDisallowedCombatClasses())
        {
            if (Profile->CombatProfile->IsA(Disallowed)) { return nullptr; }
        }
    }
    return Profile;
}

UAscendCharacterProfile* AAscendEnemyCharacter::GetResolvedCharacterProfile() const
{
    return EnemyProfile ? EnemyProfile.Get() : Cast<UAscendEnemyCharacterProfile>(CharacterProfile);
}

bool AAscendCharacterBase::ApplyCharacterProfile()
{
    if (HasActorBegunPlay()) { return false; }
    Energy=Elements;
    const auto* Resolved=GetResolvedCharacterProfile();
    if (!Resolved) { return false; }
    const auto& P=*Resolved;
    AbilitySet=P.AbilitySet; DefaultAttributes=P.DefaultAttributes; DeathAbilityTag=P.DeathAbilityTag;
    MeleeCombat->Profile=P.CombatProfile;
    WindOutput->Profile=P.WindProfile;
    Elements->Profile=P.ElementProfile; Elements->InitialElement=P.InitialElement;
    Elements->EnergyProfile=P.EnergyProfile;
    Elements->bCanAbsorbEnergy=P.bCanAbsorbEnergy; Elements->bDropsEnergyOnDeath=P.bDropsEnergyOnDeath;
    CombatFeedback->HitLanded=P.HitLanded; CombatFeedback->FinisherHitLanded=P.FinisherHitLanded;
    CombatFeedback->DamageTaken=P.DamageTaken; CombatFeedback->Death=P.Death;
    CombatFeedback->CameraShakeScale=P.CameraShakeScale; CombatFeedback->RumbleScale=P.RumbleScale;
    auto* Move=GetCharacterMovement();
    Move->MaxWalkSpeed=P.MaxWalkSpeed; Move->MaxAcceleration=P.MaxAcceleration;
    Move->BrakingDecelerationWalking=P.BrakingDecelerationWalking; Move->GroundFriction=P.GroundFriction;
    Move->JumpZVelocity=P.JumpZVelocity; Move->AirControl=P.AirControl;
    return true;
}

bool AAscendEnemyCharacter::ApplyCharacterProfile()
{
    if (!Super::ApplyCharacterProfile()) { return false; }
    const auto& P=*CastChecked<UAscendEnemyCharacterProfile>(GetResolvedCharacterProfile());
    bGrantsCharacterRewards=P.bGrantsCharacterRewards;
    CharacterRewardKind=P.CharacterRewardKind;
    if (EnemyProfile) { CharacterProfile=nullptr; } // Retire the serialized pre-split reference.
    if (auto* Dragon=Cast<AAscendElementalDragon>(this))
    {
        Dragon->DragonProfile=P.DragonProfile;
        if (P.DragonProfile) { Elements->InitialElement=P.DragonProfile->Element; }
    }
    if (auto* Emissary=Cast<AAscendElementalEmissary>(this))
    {
        Emissary->EmissaryProfile=P.EmissaryProfile;
        if (P.EmissaryProfile) { MeleeCombat->Profile=P.EmissaryProfile; Elements->InitialElement=P.EmissaryProfile->Element; }
    }
    return true;
}

bool AAscendPlayerCharacter::ApplyCharacterProfile()
{
    if (!Super::ApplyCharacterProfile()) { return false; }
    const auto& P=*CastChecked<UAscendPlayerCharacterProfile>(GetResolvedCharacterProfile());
    if (PlayerProfile) { CharacterProfile=nullptr; }
    Player3C->Profile=P.Player3CProfile;
    IMC_Default=P.InputMapping;
    bSmoothCameraFollow=P.bSmoothCameraFollow; CameraFollowSpeed=P.CameraFollowSpeed;
    CameraFollowMaxDistance=P.CameraFollowMaxDistance;
    SpringArmComponent->TargetArmLength=P.CameraArmLength;
    SpringArmComponent->bDoCollisionTest=P.bCameraCollision;
    CameraComponent->SetFieldOfView(P.CameraFOV);
    return true;
}
