#include "Combat/AscendArrowMovement.h"
#include "Combat/AscendRangedProjectile.h"

#include "Combat/Magic/AscendMagicScrollComponent.h"
#include "Combat/Magic/AscendWaterArrowField.h"
#include "Character/Enemy/AscendEnemyCharacter.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

bool UAscendArrowMovement::MoveUpdatedComponentImpl(const FVector& Delta, const FQuat& Rotation, bool bSweep,
    FHitResult* OutHit, ETeleportType Teleport)
{
    AActor* Arrow = GetOwner();
    AAscendWaterArrowField* First = nullptr;
    float Entry = 1.f;
    if (bSweep && UpdatedComponent && Arrow->HasAuthority() && Cast<AAscendEnemyCharacter>(Arrow->GetOwner()))
    {
        const FVector Start = UpdatedComponent->GetComponentLocation();
        for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
        {
            const APawn* Pawn = It->IsValid() ? It->Get()->GetPawn() : nullptr;
            auto* Magic = Pawn ? Pawn->FindComponentByClass<UAscendMagicScrollComponent>() : nullptr;
            auto* Screen = Magic ? Magic->GetActiveCurtain() : nullptr;
            float Time;
            const float Radius = UpdatedPrimitive ? UpdatedPrimitive->Bounds.SphereRadius : 0.f;
            if (Screen && Screen->Crosses(Start, Start+Delta, Radius, Time) && Time <= Entry)
            {
                First = Screen;
                Entry = Time;
            }
        }
    }
    FHitResult Contact;
    FHitResult* Hit = OutHit ? OutHit : &Contact;
    const bool bMoved = Super::MoveUpdatedComponentImpl(Delta*Entry, Rotation, bSweep, Hit, Teleport);
    if (IsValid(First) && !Hit->bBlockingHit && IsValid(Arrow)) First->Intercept(Arrow);
    return bMoved;
}

FVector UAscendArrowMovement::ComputeMoveDelta(const FVector& InVelocity, float DeltaTime) const
{
    const auto& Path = CastChecked<AAscendRangedProjectile>(GetOwner())->ArrowPath;
    if (!Path.Group.IsValid()) return Super::ComputeMoveDelta(InVelocity, DeltaTime);
    const FVector Here = UpdatedComponent->GetComponentLocation();
    const double Along = FVector::DotProduct(Here - Path.Origin, Path.Forward) + Path.Speed * DeltaTime;
    const double T = FMath::Clamp(Along / Path.Distance, 0., 1.);
    // Cubic Bezier with equally spaced forward controls. Only the first interior
    // control has a transverse offset. Peak displacement occurs at t = 1/3.
    const double Weight = 6.75 * T * FMath::Square(1. - T);
    return Path.Origin + Path.Forward * Along + Path.Peak * Weight - Here;
}

FVector UAscendArrowMovement::ComputeVelocity(FVector InitialVelocity, float DeltaTime) const
{
    const auto& Path = CastChecked<AAscendRangedProjectile>(GetOwner())->ArrowPath;
    if (!Path.Group.IsValid()) return Super::ComputeVelocity(InitialVelocity, DeltaTime);
    const double Along = FVector::DotProduct(UpdatedComponent->GetComponentLocation() - Path.Origin, Path.Forward);
    const double T = FMath::Clamp(Along / Path.Distance, 0., 1.);
    return Path.Speed * (Path.Forward + Path.Peak * (6.75 * (1. - T) * (1. - 3. * T) / Path.Distance));
}
