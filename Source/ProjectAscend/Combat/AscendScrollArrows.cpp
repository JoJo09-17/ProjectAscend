#include "Combat/AscendRangedProjectile.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Combat/Elements/AscendElementComponent.h"
#include "Combat/AscendProjectileProfile.h"
#include "Combat/Magic/AscendMagicScrollComponent.h"
#include "Combat/Magic/AscendSpellbookSubsystem.h"
#include "Combat/Magic/AscendMagicScrollDefinition.h"
#include "Combat/Magic/AscendMagicField.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Engine/OverlapResult.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

namespace
{
constexpr float FieldDeliverySpeed = 2200.f;

FVector CubicBezier(const FVector& A, const FVector& B, const FVector& C, const FVector& D, double T)
{
    const FVector BC = FMath::Lerp(B, C, T);
    return FMath::Lerp(FMath::Lerp(FMath::Lerp(A, B, T), BC, T), FMath::Lerp(BC, FMath::Lerp(C, D, T), T), T);
}
}

int32 AAscendRangedProjectile::EquippedArrowRank(AActor* Hero, FName Id)
{
    auto* Magic = Hero ? Hero->FindComponentByClass<UAscendMagicScrollComponent>() : nullptr;
    if (!Magic || !Magic->IsEnabled() || Magic->GetCurrentProfession()!=EAscendScrollProfession::Archer) return 0;
    auto* Book = Magic->GetSpellbook();
    if (!Book || !Book->IsReady()) return 0;
    for (int32 Slot = 1; Slot <= 3; ++Slot)
    {
        const auto* Scroll = Book->GetPassiveScrollForSlot(Slot);
        if (Scroll && Scroll->SpellId==Id) return Book->GetScrollRank(Id);
    }
    return 0;
}

void AAscendRangedProjectile::CaptureHeavyImpactField()
{
    auto* Magic = GetOwner() ? GetOwner()->FindComponentByClass<UAscendMagicScrollComponent>() : nullptr;
    auto* Book = Magic ? Magic->GetSpellbook() : nullptr;
    if (!Book || !Magic->IsEnabled() || Magic->GetCurrentProfession() != EAscendScrollProfession::Archer) return;
    for (auto* Scroll : Book->GetEquippedPassiveScrolls())
    {
        if (Scroll->Execution == EAscendScrollExecution::HeavyImpactField && Scroll->SupportsElement(Magic->GetCurrentElement()))
        {
            HeavyImpactField = Scroll;
            HeavyImpactRank = Book->GetScrollRank(Scroll->SpellId);
            break;
        }
    }
}

void AAscendRangedProjectile::SpawnHeavyImpactField(const FHitResult& Hit, UPrimitiveComponent* TargetBody)
{
    if (!HeavyImpactField) return;
    auto* Definition = HeavyImpactField.Get();
    HeavyImpactField = nullptr;

    // Non-swept and initial overlaps may have no contact point.
    FVector Impact = GetActorLocation();
    if (!Hit.bStartPenetrating && !Hit.ImpactNormal.IsNearlyZero())
        Impact = Hit.ImpactPoint;
    else if (IsValid(TargetBody))
    {
        FVector Closest;
        if (TargetBody->GetClosestPointOnCollision(Impact, Closest) > 0.f) Impact = Closest;
    }
    const FTransform Pose(FRotator::ZeroRotator, Impact);
    auto* Field = GetWorld()->SpawnActorDeferred<AAscendMagicField>(AAscendMagicField::StaticClass(),
        Pose, GetOwner(), GetInstigator(), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (Field)
    {
        Field->Initialize(Definition, Impact, Impact, Impact, HeavyImpactRank);
        Field->FinishSpawning(Pose);
    }
}

bool AAscendRangedProjectile::CanChase(AActor* Candidate) const
{
    const auto* Hero=Cast<AAscendCharacterBase>(Candidate);
    return IsValid(Hero) && !Hero->IsDead() && UAscendMeleeCombatComponent::AreHostile(GetOwner(),Hero);
}

AAscendRangedProjectile* AAscendRangedProjectile::SpawnGuided(AActor* Shooter,FVector Origin,FVector Direction,float Power,bool bCompanion,AActor* Target,AAscendMagicField* Delivery)
{
    const FTransform Pose(Direction.Rotation(), Origin);
    auto* Arrow = Shooter->GetWorld()->SpawnActorDeferred<AAscendRangedProjectile>(
        StaticClass(), Pose, Shooter, Cast<APawn>(Shooter), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!Arrow) return nullptr;
    Arrow->PendingDelivery = Delivery;
    if (Delivery) Arrow->SetActorEnableCollision(false);
    Arrow->bGuided = true;
    Arrow->bReturningCompanion = bCompanion;
    if (const auto* Combat = Shooter->FindComponentByClass<UAscendMeleeCombatComponent>(); Combat && Combat->Profile)
    {
        const auto Stage = Combat->Profile->GetRangedStage(false, 0);
        const auto& Shot = Stage.bOverrideShot ? Stage.Shot : Combat->Profile->RangedLightAttack;
        const auto* Elements = Shooter->FindComponentByClass<UAscendElementComponent>();
        Arrow->SetProjectileProfile(Stage.ProjectileProfileOverride ? Stage.ProjectileProfileOverride.Get() : Shot.ProjectileProfile.Get(),
            Elements ? Elements->GetArrowFlightEffect() : nullptr);
    }
    const float GuidedSpeed = bCompanion ? 1800.f : 1500.f;
    Arrow->InitializeProjectile(Direction, Power, Delivery ? FieldDeliverySpeed : GuidedSpeed, 5.f, false);
    Arrow->VisualMesh->SetStaticMesh(Arrow->ArrowMesh);
    Arrow->VisualMesh->SetRelativeRotation(FRotator(0,-90,0));
    Arrow->VisualMesh->SetRelativeScale3D(FVector(bCompanion ? .8 : .50));
    Arrow->FinishSpawning(Pose);
    Arrow->ProjectileMovement->Deactivate();
    const float MaxFlight = Delivery ? FVector::Dist(Origin, Delivery->GetActorLocation()) / FieldDeliverySpeed + 1.f : 2.f;
    Arrow->SetLifeSpan(bCompanion ? 30.f : MaxFlight);
    Arrow->SetActorTickEnabled(true);
    if (Target) Arrow->Chase(Target);
    UE_LOG(LogTemp, Verbose, TEXT("[ScrollArrow] Spawn %s owner=%s target=%s at %s"), *Arrow->GetName(), *GetNameSafe(Shooter), *GetNameSafe(Target), *Origin.ToCompactString());
    return Arrow;
}

void AAscendRangedProjectile::QueueCompanionAttack(AActor* Target)
{
    if (CanChase(Target)) PendingCompanionTargets.Add(Target);
}

void AAscendRangedProjectile::SelectNextCompanionTarget(bool bFromPierce)
{
    TArray<FOverlapResult> Nearby;
    const FVector Center = bFromPierce ? CurveStart : GetActorLocation();
    GetWorld()->OverlapMultiByObjectType(Nearby, Center, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
        FCollisionShape::MakeSphere(1400.f), FCollisionQueryParams(SCENE_QUERY_STAT(FreedomArrow), false, GetOwner()));
    AActor* Best = nullptr;
    int32 BestPriority = 3;
    double BestDistance = TNumericLimits<double>::Max();
    for (const FOverlapResult& Hit : Nearby)
    {
        AActor* Enemy = Hit.GetActor();
        if (!CanChase(Enemy)) continue;
        const int32 Priority = !ChainVictims.Contains(Enemy) ? 0 : (Enemy != ChaseTarget.Get() ? 1 : 2);
        const double Distance = FVector::DistSquared(Center, Enemy->GetActorLocation());
        if (Priority < BestPriority || (Priority == BestPriority && Distance < BestDistance))
        {
            Best = Enemy;
            BestPriority = Priority;
            BestDistance = Distance;
        }
    }
    ChaseTarget.Reset();
    if (Best) Chase(Best, bFromPierce);
    else RemainingHits = 0;
}

void AAscendRangedProjectile::BeginPierceExit()
{
    CurveStart = GetActorLocation();
    const FVector Incoming = GetActorForwardVector();
    FVector Forward = Incoming.GetSafeNormal2D();
    if (Forward.IsNearlyZero()) Forward = GetOwner()->GetActorForwardVector().GetSafeNormal2D();
    const FVector Side = FVector::CrossProduct(FVector::UpVector, Forward);
    // Keep the first handle on the incoming tangent, then lift away from the ground.
    CurveControl = CurveStart + Incoming * 70.;
    PierceEnd = CurveStart + Forward * 300. + Side * 105. + FVector::UpVector * 85.;
    PierceControl2 = PierceEnd - Side * 135.;
    FlightSeconds = .32f;
    TravelTime = 0.f;
    bFlyingPastHit = true;
}

void AAscendRangedProjectile::Chase(AActor* Target, bool bFromPierce)
{
    if (!CanChase(Target) || ChaseTarget.Get()==Target) return;
    ChaseTarget=Target;
    CurveStart=GetActorLocation();
    const FVector Delta=Target->GetActorLocation()-CurveStart;
    const FVector Side=FVector::CrossProduct(FVector::UpVector,Delta.GetSafeNormal()).GetSafeNormal();
    const float Bend=FMath::Clamp(float(Delta.Size())*.32f,90.f,360.f);
    CurveControl=CurveStart+Delta*.4+Side*Bend+FVector::UpVector*Bend*.7;
    bCurvedApproach = bFromPierce;
    if (bFromPierce)
    {
        const FVector ExitTangent = (PierceEnd - PierceControl2).GetSafeNormal();
        CurveControl = CurveStart + ExitTangent * Bend * 1.6;
        ApproachControlOffset = -Delta.GetSafeNormal2D() * Bend + FVector::UpVector * Bend * .45;
    }
    const float BaseTime = FMath::Clamp(float(Delta.Size()) / 1800.f, .18f, .85f);
    FlightSeconds = bFromPierce ? FMath::Max(.36f, BaseTime) : BaseTime * (1800.f / ProjectileMovement->InitialSpeed);
    TravelTime=0.f;
}

void AAscendRangedProjectile::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* Hero=Cast<AAscendCharacterBase>(GetOwner());
    if (!IsValid(Hero) || Hero->IsDead() || (bReturningCompanion && !EquippedArrowRank(Hero,TEXT("archer-freedom"))))
    { Destroy(); return; }
    if (PendingDelivery)
    {
        if (!IsValid(PendingDelivery)) { Destroy(); return; }
        const FVector Destination = PendingDelivery->GetActorLocation();
        const FVector Next = FMath::VInterpConstantTo(GetActorLocation(), Destination, Dt, FieldDeliverySpeed);
        SetActorLocation(Next);
        if (Next.Equals(Destination, .1f))
        {
            AAscendMagicField* Field = PendingDelivery;
            PendingDelivery = nullptr;
            Field->FinishSpawning(Field->GetActorTransform());
            Destroy();
        }
        return;
    }
    if (bReturningCompanion && !bFlyingPastHit && !CanChase(ChaseTarget.Get()))
    {
        if (RemainingHits > 0) SelectNextCompanionTarget();
        while (RemainingHits == 0 && !PendingCompanionTargets.IsEmpty())
        {
            AActor* First = PendingCompanionTargets[0].Get();
            PendingCompanionTargets.RemoveAt(0);
            if (!CanChase(First)) continue;
            ChainVictims.Reset();
            RemainingHits = EquippedArrowRank(Hero, TEXT("archer-freedom"));
            Chase(First);
        }
    }
    AActor* Target=ChaseTarget.Get();
    const FVector From=GetActorLocation();
    FVector Next;
    bool bArrived=false;
    if (bFlyingPastHit || CanChase(Target))
    {
        TravelTime+=Dt;
        const double T=FMath::Min(1.f,TravelTime/FlightSeconds);
        if (bFlyingPastHit) Next = CubicBezier(CurveStart, CurveControl, PierceControl2, PierceEnd, T);
        else if (bCurvedApproach)
        {
            const FVector End = Target->GetActorLocation();
            Next = CubicBezier(CurveStart, CurveControl, End + ApproachControlOffset, End, T);
        }
        else Next=FMath::Lerp(FMath::Lerp(CurveStart,CurveControl,T),FMath::Lerp(CurveControl,Target->GetActorLocation(),T),T);
        bArrived=T>=1.;
    }
    else if (bReturningCompanion)
    {
        ChaseTarget.Reset();
        const FVector Rest=Hero->GetActorLocation()+Hero->GetActorRightVector()*75.+FVector(0,0,65);
        Next=FMath::VInterpTo(From,Rest,Dt,8.f);
    }
    else Next=From+GetActorForwardVector()*ProjectileMovement->InitialSpeed*Dt;

    if (!bReturningCompanion || bFlyingPastHit || CanChase(Target))
    {
        FHitResult Wall;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(ScrollArrowFlight),false,Hero);
        Query.AddIgnoredActor(this);
        // Static overlap volumes (e.g. Ninja activation) are not solid obstacles.
        FCollisionResponseParams StaticWalls(ECR_Ignore);
        StaticWalls.CollisionResponse.SetResponse(ECC_WorldStatic, ECR_Block);
        if (GetWorld()->LineTraceSingleByChannel(Wall, From, Next, ECC_Pawn, Query, StaticWalls))
        {
            UE_LOG(LogTemp, Verbose, TEXT("[ScrollArrow] %s blocked by %s (%s)"), *GetName(), *GetNameSafe(Wall.GetActor()), *GetNameSafe(Wall.GetComponent()));
            bFlyingPastHit = false;
            RemainingHits = 0;
            ChaseTarget.Reset();
            if (!bReturningCompanion) Destroy();
            return;
        }
    }
    SetActorLocation(Next);
    if (!(Next-From).IsNearlyZero()) SetActorRotation((Next-From).Rotation());
    if (bArrived)
    {
        if (bFlyingPastHit)
        {
            bFlyingPastHit = false;
            if (RemainingHits > 0) SelectNextCompanionTarget(true);
            else ChaseTarget.Reset();
            return;
        }
        ApplyDamageTo(Target);
        if (!bReturningCompanion) { Destroy(); return; }
        ChainVictims.Add(Target);
        --RemainingHits;
        BeginPierceExit();
    }
}

void AAscendRangedProjectile::BurstAt(AActor* Victim)
{
    const FVector Center=Victim->GetActorLocation();
    TArray<FOverlapResult> Hits;
    GetWorld()->OverlapMultiByObjectType(Hits,Center,FQuat::Identity,FCollisionObjectQueryParams(ECC_Pawn),
        FCollisionShape::MakeSphere(1400.f),FCollisionQueryParams(SCENE_QUERY_STAT(BurstArrows),false,GetOwner()));
    TArray<AActor*> Targets;
    for (const auto& Hit:Hits)
        if (CanChase(Hit.GetActor()) && Hit.GetActor()!=Victim) Targets.AddUnique(Hit.GetActor());
    Targets.Sort([Center](const AActor& A,const AActor& B)
    { return FVector::DistSquared(Center,A.GetActorLocation())<FVector::DistSquared(Center,B.GetActorLocation()); });
    const float FragmentDamage=Damage*.4f;
    for (AActor* Enemy : Targets)
    {
        if (FVector::DistSquared(Center,Enemy->GetActorLocation())>FMath::Square(160.f)) break;
        TGuardValue<float> BlastDamage(Damage,FragmentDamage);
        ApplyDamageTo(Enemy);
    }
    Targets.RemoveAll([this](AActor* Enemy){ return !CanChase(Enemy); });
    if (Targets.IsEmpty() && CanChase(Victim)) Targets.Add(Victim);
    if (auto* FX=LoadObject<UNiagaraSystem>(nullptr,TEXT("/Game/Combat/FX/NS_EnemyImpact_Default.NS_EnemyImpact_Default")))
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,FX,Center);
    for (int32 I=0; I<3; ++I)
    {
        const FVector Dir=GetActorForwardVector().RotateAngleAxis((I-1)*45.f,FVector::UpVector);
        SpawnGuided(GetOwner(),Center+Dir*35.,Dir,FragmentDamage,false,Targets.IsEmpty()?nullptr:Targets[I%Targets.Num()]);
    }
}
