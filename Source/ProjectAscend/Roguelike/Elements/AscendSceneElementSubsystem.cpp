#include "Roguelike/Elements/AscendSceneElementSubsystem.h"
#include "Roguelike/Elements/AscendSceneElementSource.h"
#include "Character/Base/AscendCharacterBase.h"
#include "Combat/AscendCombatOcclusion.h"
#include "Engine/World.h"
#include "Environment/AscendEnvironmentSubsystem.h"
#include "Roguelike/Elements/AscendElementResourceProfile.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "NiagaraFunctionLibrary.h"
#include "AscendWindActors.h"
#include "AscendWindFieldComponent.h"
#include "AscendWindWorldSubsystem.h"

bool UAscendSceneElementSubsystem::DoesSupportWorldType(EWorldType::Type Type) const
{
    return Type==EWorldType::Game || Type==EWorldType::PIE;
}

void UAscendSceneElementSubsystem::Tick(float DeltaTime)
{
    for(int32 I=GatherTransits.Num()-1;I>=0;--I)
    {
        auto& Transit=GatherTransits[I];Transit.Age+=FMath::Max(0.f,DeltaTime);
        if(!Transit.FX || !Transit.Target.IsValid() || Transit.Age>=Transit.Duration)
        {if(Transit.FX) Transit.FX->DestroyComponent();GatherTransits.RemoveAtSwap(I);continue;}
        const float Alpha=FMath::Clamp(Transit.Age/Transit.Duration,0.f,1.f);
        const FVector End=Transit.Target->GetActorLocation()+FVector(0,0,40);
        Transit.FX->SetWorldLocation(FMath::Lerp(Transit.Start,End,Alpha)+FVector(0,0,FMath::Sin(Alpha*PI)*35.f));
    }
    EnvironmentElapsed += FMath::IsFinite(DeltaTime) ? FMath::Max(0.f,DeltaTime) : 0.f;
    if (EnvironmentElapsed >= .2f)
    {
        EnvironmentElapsed=0.f;
        Sources.RemoveAll([](const auto& Source){ return !Source.IsValid() || Source->IsActorBeingDestroyed(); });
        if(!GetWorld() || GetWorld()->GetNetMode()==NM_Client || Sources.IsEmpty()) return;
        auto* Environment=GetWorld()->GetSubsystem<UAscendEnvironmentSubsystem>();
        if(!Environment) return;
        const auto Existing=Sources; // A reaction may deplete/destroy and unregister its source.
        int32 WaterVisited=0,RemainingContacts=16;
        const int32 Start=WaterSourceCursor%Existing.Num();
        for(int32 I=0;I<Existing.Num() && WaterVisited<8 && RemainingContacts>0;++I)
        {
            const int32 Index=(Start+I)%Existing.Num();
            WaterSourceCursor=(Index+1)%Existing.Num();
            auto* Source=Existing[Index].Get();
            if(!Source || Source->GetElement()!=EAscendElement::Water || !Source->IsGatherable()) continue;
            ++WaterVisited;
            RemainingContacts-=Environment->ReactWaterSource(Source,FMath::Min(8,RemainingContacts));
        }
    }
}

void UAscendSceneElementSubsystem::Deinitialize()
{
    for(auto& Transit:GatherTransits) if(Transit.FX) Transit.FX->DestroyComponent();
    GatherTransits.Reset();
    const auto Old=Sources;
    Sources.Reset();
    for (const auto& Source:Old) if (Source.IsValid()) Source->Destroy();
    Super::Deinitialize();
}

void UAscendSceneElementSubsystem::RegisterSource(AAscendSceneElementSource* Source)
{
    if (!IsValid(Source) || Source->IsActorBeingDestroyed()) return;
    Sources.RemoveAll([](const auto& Item){return !Item.IsValid() || Item->IsActorBeingDestroyed();});
    if (Sources.Contains(Source)) return;
    if (Sources.Num()>=FMath::Clamp(MaxSources,1,256)) { Source->Destroy(); return; }
    Sources.Add(Source);
}

void UAscendSceneElementSubsystem::UnregisterSource(AAscendSceneElementSource* Source)
{
    Sources.Remove(Source);
}

int32 UAscendSceneElementSubsystem::GetSourceCount() const
{
    int32 Count=0;
    for (const auto& Source:Sources) if (Source.IsValid() && !Source->IsActorBeingDestroyed()) ++Count;
    return Count;
}

int32 UAscendSceneElementSubsystem::GetOwnedSourceCount(AActor* Owner) const
{
    int32 Count=0;
    for (const auto& Source:Sources) if (Source.IsValid() && !Source->IsActorBeingDestroyed() && Source->GetOwner()==Owner) ++Count;
    return Count;
}

AAscendSceneElementSource* UAscendSceneElementSubsystem::SpawnSource(EAscendElement Element,FVector Position,float Quantity,float Radius,float Lifetime,AActor* Owner)
{
    if (!GetWorld() || GetWorld()->GetNetMode()==NM_Client || Position.ContainsNaN() || !FMath::IsFinite(Quantity) || Quantity<=0.f ||
        !FMath::IsFinite(Radius) || Radius<=0.f || !FMath::IsFinite(Lifetime) || Lifetime<0.f ||
        GetSourceCount()>=FMath::Clamp(MaxSources,1,256)) return nullptr;
    FActorSpawnParameters Params;
    Params.Owner=Owner;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Source=GetWorld()->SpawnActor<AAscendSceneElementSource>(AAscendSceneElementSource::StaticClass(),Position,FRotator::ZeroRotator,Params);
    // None is reserved for a crystal, configured by the caller immediately after SpawnSource.
    if (Source) Source->Initialize(Element,Quantity,Radius,Lifetime,Owner,false,Element==EAscendElement::None);
    return IsValid(Source) && !Source->IsActorBeingDestroyed() ? Source : nullptr;
}

void UAscendSceneElementSubsystem::RemoveSourcesForOwner(AActor* Owner)
{
    if (!Owner) return;
    for(int32 I=GatherTransits.Num()-1;I>=0;--I)
        if(GatherTransits[I].Target.Get()==Owner)
        {if(GatherTransits[I].FX) GatherTransits[I].FX->DestroyComponent();GatherTransits.RemoveAtSwap(I);}
    const auto Existing=Sources;
    for(const auto& Source:Existing) if(Source.IsValid() && Source->GetOwner()==Owner) Source->Destroy();
    Sources.RemoveAll([](const auto& Source){return !Source.IsValid() || Source->IsActorBeingDestroyed();});
}

void UAscendSceneElementSubsystem::PlayGatherEffect(FVector From,AActor* Target,UAscendElementResourceProfile* Profile)
{
    if(!GetWorld() || GetWorld()->GetNetMode()==NM_DedicatedServer || !Target || !Profile || From.ContainsNaN() || GatherTransits.Num()>=24) return;
    int32 Owned=0;for(const auto& Transit:GatherTransits) if(Transit.Target.Get()==Target) ++Owned;
    if(Owned>=8) return;
    auto* System=Profile->GatherNiagara.LoadSynchronous();
    if(!System) return;
    const float Scale=FMath::IsFinite(Profile->GatherVisualScale) ? FMath::Clamp(Profile->GatherVisualScale,.01f,3.f):.35f;
    auto* FX=UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(),System,From,FRotator::ZeroRotator,FVector(Scale),false,false,ENCPoolMethod::None,true);
    if(!FX) return;
    FAscendGatherTransit Transit;Transit.FX=FX;Transit.Target=Target;Transit.Start=From;
    Transit.Duration=FMath::IsFinite(Profile->GatherFXLifetime) ? FMath::Clamp(Profile->GatherFXLifetime,.1f,2.f):.55f;
    GatherTransits.Add(Transit);
    if(auto* Registry=GetWorld()->GetSubsystem<UAscendWindWorldSubsystem>())
        if(auto* Field=Registry->GetActiveField(); Field && Field->Field) Field->Field->BindNiagara(FX);
    FX->Activate(true);
}

bool UAscendSceneElementSubsystem::HasLineOfSight(FVector From,AAscendSceneElementSource* Source,AActor* Requestor) const
{
    if (!GetWorld() || From.ContainsNaN() || !IsValid(Source)) return false;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(SceneElementSight),false,Requestor);
    Query.AddIgnoredActor(Source);
    FCollisionObjectQueryParams Objects;
    Objects.AddObjectTypesToQuery(ECC_WorldStatic);
    Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
    // Ordinary sources supply matter from their center. A collector already inside
    // their radius must still test intervening cover, rather than trace to itself.
    // A natural water surface supplies matter at its actual local triangle instead.
    const FVector Contact=Source->HasSurface() ? Source->GetClosestPoint(From):Source->GetActorLocation();
    return !FAscendCombatOcclusion::IsBlocked(GetWorld(),From,Contact+FVector(0,0,5),Objects,Query);
}

TArray<AAscendSceneElementSource*> UAscendSceneElementSubsystem::QuerySources(EAscendElement Element,FVector Position,float Radius,AActor* Requestor,bool bRequireLineOfSight) const
{
    TArray<AAscendSceneElementSource*> Result;
    if (Position.ContainsNaN() || !FMath::IsFinite(Radius) || Radius<=0.f || Element==EAscendElement::None) return Result;
    Radius=FMath::Clamp(Radius,1.f,2000.f);
    for (const auto& Weak:Sources)
    {
        AAscendSceneElementSource* Source=Weak.Get();
        if (!Source || Source->GetElement()!=Element || !Source->IsGatherable() || !Source->IsInRange(Position,Radius) ||
            (bRequireLineOfSight && !HasLineOfSight(Position,Source,Requestor))) continue;
        Result.Add(Source);
    }
    Result.Sort([Position](const AAscendSceneElementSource& A,const AAscendSceneElementSource& B)
    {return FVector::DistSquared(Position,A.GetClosestPoint(Position))<FVector::DistSquared(Position,B.GetClosestPoint(Position));});
    return Result;
}

void UAscendSceneElementSubsystem::ApplyWeaponSweep(AActor* Attacker,FTransform From,FTransform To,FVector Extent,float Damage)
{
    const auto* Character=Cast<AAscendCharacterBase>(Attacker);
    if (!GetWorld() || !IsValid(Attacker) || !Attacker->HasAuthority() || (Character && Character->IsDead()) || From.ContainsNaN() || To.ContainsNaN() ||
        Extent.ContainsNaN() || Extent.GetMin()<=0.f || Extent.GetMax()>2000.f || !FMath::IsFinite(Damage) || Damage<=0.f ||
        FVector::DistSquared(From.GetLocation(),To.GetLocation())>FMath::Square(500.f)) return;
    const float Travel=FVector::Distance(From.GetLocation(),To.GetLocation())+From.GetRotation().AngularDistance(To.GetRotation())*Extent.Size();
    const int32 Steps=FMath::Clamp(FMath::CeilToInt(Travel/FMath::Max(Extent.GetMin(),5.f)),1,64);
    FBox Broadphase(ForceInit);
    Broadphase+=From.GetLocation();Broadphase+=To.GetLocation();
    Broadphase=Broadphase.ExpandBy(Extent.Size()); // Covers every intermediate orientation.
    FCollisionObjectQueryParams Objects;
    Objects.AddObjectTypesToQuery(ECC_WorldStatic);
    Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
    const auto Existing=Sources;
    for (const auto& Weak:Existing)
    {
        AAscendSceneElementSource* Source=Weak.Get();
        if (!Source || Source->IsBroken() || (!Source->bBreakableRock && !Source->bEnergyCrystal)) continue;
        if(!Broadphase.Intersect(Source->GetWeaponBounds())) continue;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(SceneElementBlade),false,Attacker);
        Query.AddIgnoredActor(Source);
        if(Source->GetBoundRockCollision()) Query.AddIgnoredComponent(Source->GetBoundRockCollision());
        if(FAscendCombatOcclusion::IsBlocked(GetWorld(),Attacker->GetActorLocation()+FVector(0,0,35),Source->GetActorLocation(),Objects,Query)) continue;
        for(int32 I=0;I<=Steps;++I)
        {
            const float Alpha=float(I)/Steps;
            const FTransform Pose(FQuat::Slerp(From.GetRotation(),To.GetRotation(),Alpha),FMath::Lerp(From.GetLocation(),To.GetLocation(),Alpha));
            if(!Source->IntersectsWeaponBox(Pose,Extent)) continue;
            if(!FAscendCombatOcclusion::IsBlocked(GetWorld(),Pose.GetLocation(),Source->GetActorLocation(),Objects,Query)) Source->ApplyWeaponHit(Attacker,Damage);
            break;
        }
    }
}
