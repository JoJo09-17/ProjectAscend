#include "Combat/Magic/AscendWaterMirage.h"
#include "Combat/Magic/AscendMagicScrollDefinition.h"
#include "Combat/Magic/AscendMagicPulseVisual.h"
#include "AI/AscendEnemyAIController.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "AbilitySystem/AscendAbilitySystemComponent.h"
#include "AbilitySystem/Attributes/AscendAttributeSet.h"
#include "Combat/AscendCrowdControlComponent.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/StaticMeshComponent.h"

AAscendWaterMirage::AAscendWaterMirage()
{
    AbilitySystemComponent = CreateDefaultSubobject<UAscendAbilitySystemComponent>(TEXT("MirageASC"));
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = .15f;
    GetCharacterMovement()->DefaultLandMovementMode = MOVE_None;
}

void AAscendWaterMirage::Place(AAscendCharacterBase* Caster, UAscendMagicScrollDefinition* Spell, FVector Ground, int32 Rank)
{
    const auto* Capsule = Caster->GetCapsuleComponent();
    FTransform Pose(Caster->GetActorRotation(), Ground + FVector::UpVector * Capsule->GetScaledCapsuleHalfHeight());
    auto* Mirage = Caster->GetWorld()->SpawnActorDeferred<AAscendWaterMirage>(StaticClass(), Pose, Caster, Caster,
        ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!Mirage) return;
    Mirage->Definition = Spell;
    Mirage->CastRank = Rank;
    Mirage->GetCapsuleComponent()->SetCapsuleSize(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight());
    Mirage->FinishSpawning(Pose);
    Mirage->GetCharacterMovement()->DisableMovement();
    auto* ASC = Mirage->AbilitySystemComponent.Get();
    ASC->AddAttributeSetSubobject(NewObject<UAscendAttributeSet>(Mirage));
    ASC->SetNumericAttributeBase(UAscendAttributeSet::GetMaxHealthAttribute(),1.f);
    ASC->SetNumericAttributeBase(UAscendAttributeSet::GetHealthAttribute(),1.f);
    auto* Mat = UMaterialInstanceDynamic::Create(Spell->SpellMaterial,Mirage);
    Mat->SetVectorParameterValue(TEXT("Color"),Spell->Tint);
    Mat->SetScalarParameterValue(TEXT("Opacity"),.70f);
    auto copyPose = [&](USkeletalMeshComponent* Source)
    {
        if (!Source || !Source->GetSkeletalMeshAsset()) return;
        auto* Copy = NewObject<UPoseableMeshComponent>(Mirage);
        Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Copy->SetCanEverAffectNavigation(false);
        Copy->SetupAttachment(Mirage->GetRootComponent());
        Copy->SetRelativeTransform(Source->GetComponentTransform().GetRelativeTransform(Caster->GetActorTransform()));
        Copy->SetSkinnedAssetAndUpdate(Source->GetSkeletalMeshAsset());
        Copy->RegisterComponent();
        Copy->CopyPoseFromSkeletalComponent(Source);
        for (int32 I=0; I<Copy->GetNumMaterials(); ++I) Copy->SetMaterial(I,Mat);
    };
    copyPose(Caster->GetMesh());
    if (Caster->MeleeCombat) copyPose(Cast<USkeletalMeshComponent>(Caster->MeleeCombat->GetWeaponVisual()));
    Mirage->SetLifeSpan(Spell->MirageLifetime);
    Mirage->Tick(0.f);
}

void AAscendWaterMirage::Tick(float Dt)
{
    Super::Tick(Dt);
    const auto* Hero = Cast<AAscendCharacterBase>(GetOwner());
    if (!IsValid(Hero) || Hero->IsDead() || !Definition) { Destroy(); return; }
    TArray<FOverlapResult> Hits;
    GetWorld()->OverlapMultiByObjectType(Hits, GetActorLocation(), FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
        FCollisionShape::MakeSphere(Definition->LureRadius), FCollisionQueryParams(SCENE_QUERY_STAT(MirageLure), false, this));
    for (const auto& Hit : Hits)
        if (auto* Enemy = Cast<AAscendEnemyCharacter>(Hit.GetActor()); Enemy && !Enemy->IsDead())
            if (auto* AI = Cast<AAscendEnemyAIController>(Enemy->GetController()); AI && AI->LineOfSightTo(this))
            {
                AI->LureTo(this);
                Lured.Add(AI);
            }
}

void AAscendWaterMirage::HandleOutOfHealth(const FAscendAttributeSetExecutionData& Data)
{
    if (bBurst || !Definition) return;
    bBurst = true;
    if (CastRank >= 2)
    {
        TArray<FOverlapResult> Hits;
        GetWorld()->OverlapMultiByObjectType(Hits,GetActorLocation(),FQuat::Identity,FCollisionObjectQueryParams(ECC_Pawn),
            FCollisionShape::MakeSphere(Definition->Radius),FCollisionQueryParams(SCENE_QUERY_STAT(MirageBurst),false,this));
        for (const auto& Hit : Hits)
            if (auto* Enemy = Cast<AAscendEnemyCharacter>(Hit.GetActor()); Enemy && !Enemy->IsDead() && Enemy->CrowdControl)
                Enemy->CrowdControl->ApplyMirageSlow(Definition->MirageSpeedScale,Definition->MirageSlowSeconds);
        AAscendMagicPulseVisual::Spawn(GetWorld(),Definition, GetActorLocation()-FVector::UpVector*GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    }
    Destroy();
}

void AAscendWaterMirage::EndPlay(EEndPlayReason::Type Reason)
{
    for (const auto& Weak : Lured) if (auto* AI = Weak.Get()) AI->ForgetMirage(this);
    Super::EndPlay(Reason);
}
