#include "Combat/Magic/AscendWaterArrowField.h"
#include "Combat/Magic/AscendMagicScrollDefinition.h"
#include "Combat/Magic/AscendMagicScrollComponent.h"
#include "Combat/Magic/AscendMagicProjectile.h"
#include "Combat/Magic/AscendMagicEffects.h"
#include "Combat/AscendCombatOcclusion.h"
#include "Combat/AscendCrowdControlComponent.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/AscendRangedProjectile.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AAscendWaterArrowField::AAscendWaterArrowField()
{
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Anchor"));
    Curtain = CreateDefaultSubobject<UBoxComponent>(TEXT("ProjectileScreen"));
    Curtain->SetupAttachment(RootComponent);
    Curtain->SetCanEverAffectNavigation(false);
    Curtain->SetGenerateOverlapEvents(true);
    Curtain->SetCollisionObjectType(ECC_WorldDynamic);
    Curtain->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Curtain->SetCollisionResponseToAllChannels(ECR_Ignore);
    Curtain->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
    Curtain->OnComponentBeginOverlap.AddDynamic(this, &ThisClass::OnContact);
    Water = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Water"));
    Water->SetupAttachment(RootComponent);
    Water->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Water->SetCanEverAffectNavigation(false);
    Water->CastShadow = false;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Drop(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    Water->SetStaticMesh(Drop.Object);
}

void AAscendWaterArrowField::Place(AActor* Shooter, UAscendMagicScrollDefinition* Definition, FVector Ground, FVector Direction, int32 InRank)
{
    const FTransform Pose(Direction.GetSafeNormal2D().Rotation(), Ground);
    auto* Field = Shooter->GetWorld()->SpawnActorDeferred<AAscendWaterArrowField>(StaticClass(), Pose, Shooter,
        Cast<APawn>(Shooter), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!Field) return;
    Field->Spell = Definition;
    Field->Rank = InRank;
    Field->FinishSpawning(Pose);
    const bool bCurtain = Definition->Execution == EAscendScrollExecution::WaterCurtain;
    if (bCurtain)
    {
        Field->Curtain->SetRelativeLocation(FVector(0,0,Definition->CurtainHeight*.5f));
        Field->Curtain->SetBoxExtent(FVector(12,Definition->Radius,Definition->CurtainHeight*.5f));
        Field->Curtain->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        if (auto* Magic = Shooter->FindComponentByClass<UAscendMagicScrollComponent>())
            Magic->RegisterCurtain(Field);
    }
    auto* Material = Field->Water->CreateDynamicMaterialInstance(0, Definition->SpellMaterial);
    if (Material)
    {
        Material->SetVectorParameterValue(TEXT("Color"), Definition->Tint);
        Material->SetScalarParameterValue(TEXT("Opacity"), bCurtain ? .52f : .82f);
    }
    if (Shooter->GetNetMode() != NM_DedicatedServer)
    {
        const int32 Count = bCurtain ? 25 : 64;
        for (int32 I=0; I<Count; ++I) Field->Water->AddInstance(FTransform::Identity);
        Field->UpdateVisual();
    }
}

bool AAscendWaterArrowField::Crosses(FVector Start, FVector End, float Radius, float& Time) const
{
    if (bMoving || !Spell) return false;
    const FTransform Pose = Curtain->GetComponentTransform();
    const FVector A = Pose.InverseTransformPosition(Start);
    const FVector B = Pose.InverseTransformPosition(End);
    const FVector Extent = Curtain->GetUnscaledBoxExtent();
    const FBox Bounds(-Extent,Extent);
    if (Bounds.ExpandBy(Radius).IsInsideOrOn(A)) { Time = 0.f; return true; }
    FVector Point, Normal;
    return FMath::LineExtentBoxIntersection(Bounds,A,B,FVector(Radius),Point,Normal,Time);
}

bool AAscendWaterArrowField::CanPush() const { return Rank >= 2 && bCharged && !bMoving; }
void AAscendWaterArrowField::Push()
{
    if (!CanPush()) return;
    bMoving = true;
    Curtain->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

bool AAscendWaterArrowField::Intercept(AActor* Projectile)
{
    if (!Spell || Spell->Execution != EAscendScrollExecution::WaterCurtain || bMoving || !IsValid(Projectile)
        || !UAscendMeleeCombatComponent::AreHostile(GetOwner(), Projectile->GetOwner())) return false;
    bCharged = true;
    Projectile->Destroy();
    return true;
}

void AAscendWaterArrowField::OnContact(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent*, int32, bool, const FHitResult&)
{
    if (Other && Other->IsA<AAscendRangedProjectile>()) Intercept(Other);
}

void AAscendWaterArrowField::RainPulse(bool bErupt)
{
    const FVector Center = GetActorLocation() + FVector::UpVector*70;
    TArray<FOverlapResult> Hits;
    GetWorld()->OverlapMultiByObjectType(Hits,Center,FQuat::Identity,FCollisionObjectQueryParams(ECC_Pawn),
        FCollisionShape::MakeSphere(Spell->Radius),FCollisionQueryParams(SCENE_QUERY_STAT(RainTargets),false,GetOwner()));
    TSet<AActor*> Seen;
    for (const auto& Hit : Hits)
    {
        auto* Target = Cast<AAscendCharacterBase>(Hit.GetActor());
        if (!IsValid(Target) || Target->IsDead() || Seen.Contains(Target) ||
            !UAscendMeleeCombatComponent::AreHostile(GetOwner(),Target)) continue;
        Seen.Add(Target);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(RainCover), false, this);
        Query.AddIgnoredActor(Target);
        if (FAscendCombatOcclusion::IsBlocked(GetWorld(), Center, Target->GetActorLocation(),
            FCollisionObjectQueryParams(ECC_WorldStatic), Query)) continue;
        FAscendMagicDamage::Apply(GetOwner(),Target,Spell,bErupt ? Spell->FinalExplosionPower : Spell->Power,FHitResult());
        if (!bErupt && Rank >= 2 && !Target->IsDead() && Target->CrowdControl)
            Target->CrowdControl->ApplyMirageSlow(Spell->RainSpeedScale, Spell->PulseInterval+.05f);
    }
}

void AAscendWaterArrowField::MoveWave(float Step)
{
    const FVector Forward = GetActorForwardVector();
    const FVector Offset = FVector::UpVector*Spell->CurtainHeight*.45f;
    const FVector Start = GetActorLocation()+Offset;
    const float Distance = FMath::Min(Spell->WaveSpeed*Step,Spell->WaveDistance-Travel);
    FVector End = Start+Forward*Distance;
    FHitResult Wall;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(WaterWave),false,this);
    Query.AddIgnoredActor(GetOwner());
    const bool bBlocked = FAscendCombatOcclusion::IsBlocked(GetWorld(), Start, End, FCollisionObjectQueryParams(ECC_WorldStatic), Query, &Wall);
    if (bBlocked) End = Wall.Location;
    TArray<FHitResult> Targets;
    GetWorld()->SweepMultiByObjectType(Targets, Start, End, GetActorQuat(), FCollisionObjectQueryParams(ECC_Pawn),
        FCollisionShape::MakeBox(FVector(14,Spell->Radius,Spell->CurtainHeight*.42f)),Query);
    for (const auto& Hit : Targets)
    {
        auto* Victim = Cast<AAscendCharacterBase>(Hit.GetActor());
        if (!IsValid(Victim) || Victim->IsDead() || Pushed.Contains(Victim) || !Victim->CrowdControl ||
            !UAscendMeleeCombatComponent::AreHostile(GetOwner(),Victim)) continue;
        Pushed.Add(Victim);
        Victim->CrowdControl->ApplyStagger(Spell->StaggerSeconds,Forward*Spell->RadialVelocity);
    }
    SetActorLocation(End-Offset);
    Travel += Distance;
    if (bBlocked || Travel >= Spell->WaveDistance) Destroy();
}

void AAscendWaterArrowField::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* Shooter = Cast<AAscendCharacterBase>(GetOwner());
    if (!IsValid(Shooter) || Shooter->IsDead() || !Spell) { Destroy(); return; }
    Age += DeltaSeconds;
    if (Spell->Execution == EAscendScrollExecution::WaterCurtain)
    {
        if (bMoving) MoveWave(DeltaSeconds);
        else if (Age >= Spell->CurtainSeconds) Destroy();
    }
    else
    {
        while (Pulses < Spell->PulseCount && Age >= Spell->InitialDelay + Pulses*Spell->PulseInterval)
        {
            RainPulse(false);
            ++Pulses;
        }
        const float Finish = Spell->InitialDelay + Spell->PulseCount*Spell->PulseInterval;
        if (Age >= Finish && Pulses == Spell->PulseCount)
        {
            ++Pulses;
            if (Rank >= 3) RainPulse(true);
        }
        if (Age >= Finish + (Rank >= 3 ? .45f : 0.f)) Destroy();
    }
    if (!IsActorBeingDestroyed()) UpdateVisual();
}

void AAscendWaterArrowField::UpdateVisual()
{
    const int32 Count = Water->GetInstanceCount();
    for (int32 I=0; I<Count; ++I)
    {
        FVector Position, Scale;
        if (Spell->Execution == EAscendScrollExecution::WaterCurtain)
        {
            const float T = float(I)/(Count-1);
            const float H = Spell->CurtainHeight * (.92f+.08f*FMath::Sin(I*.6f+Age*5)) * (bMoving ? .6f : 1.f);
            Position = FVector(8*FMath::Sin(I*.4f+Age*3), (2*T-1)*Spell->Radius, H*.5f);
            Scale = FVector(bCharged ? .55f : .28f, Spell->Radius*3.6f/(Count*100), H/100);
        }
        else
        {
            const float Angle = 2.39996f*I;
            const float R = Spell->Radius*FMath::Sqrt((I+.5f)/Count);
            const bool bJet = Pulses > Spell->PulseCount && Rank >= 3;
            const float Phase = FMath::Frac(I*.618f+Age*1.9f);
            const float JetTime = Age-(Spell->InitialDelay + Spell->PulseCount*Spell->PulseInterval);
            const float Height = bJet ? FMath::Max(0.f,FMath::Sin(PI*JetTime/.45f))*235 : (1-Phase)*320;
            Position = FVector(R*FMath::Cos(Angle),R*FMath::Sin(Angle), bJet ? Height*.5f : Height);
            Scale = bJet ? FVector(.15,.15,FMath::Max(.01f,Height/100)) : FVector(.044,.044,.42);
        }
        Water->UpdateInstanceTransform(I,FTransform(FQuat::Identity,Position,Scale),false,I==Count-1,true);
    }
}
