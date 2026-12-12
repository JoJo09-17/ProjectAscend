#include "World/SkyCity/AscendSkyCityDungeon.h"

#include "Environment/AscendEnvironmentSubsystem.h"
#include "Roguelike/Elements/AscendSceneElementSource.h"
#include "Roguelike/Elements/AscendSceneElementSubsystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "AscendWindActors.h"
#include "AscendWindMotorComponent.h"
#include "AscendWindMotorProfile.h"
#include "Roguelike/Elements/AscendElementResourceProfile.h"

void AAscendSkyCityDungeon::ClearSceneElementResources()
{
    if (auto* Resources = GetWorld() ? GetWorld()->GetSubsystem<UAscendSceneElementSubsystem>() : nullptr) { Resources->RemoveSourcesForOwner(this); }
    if (auto* Environment = GetWorld() ? GetWorld()->GetSubsystem<UAscendEnvironmentSubsystem>() : nullptr)
    {
        for (const FVector& Position : SceneFuelPositions) { Environment->UnregisterFuelAt(Position); }
    }
    SceneFuelPositions.Reset();
}

void AAscendSkyCityDungeon::CreateSceneElementResources()
{
    if (!Config || !Config->bSpawnSceneElementResources || !HasAuthority() || !GetWorld() || !GetWorld()->IsGameWorld()) { return; }
    auto* Resources = GetWorld()->GetSubsystem<UAscendSceneElementSubsystem>();
    auto* Environment = GetWorld()->GetSubsystem<UAscendEnvironmentSubsystem>();
    if (!Resources) { return; }
    // Reserve 32 of the bounded 256 slots for player manufacture, return water and effects.
    Resources->MaxSources = 256;
    constexpr int32 StaticSourceBudget = 224;
    UStaticMesh* GrassMesh = nullptr;
    if (!Config->GrassMeshes.IsEmpty()) { GrassMesh = Config->GrassMeshes[0].LoadSynchronous(); }
    if (!GrassMesh) { GrassMesh = Config->GrassMesh.LoadSynchronous(); }
    UInstancedStaticMeshComponent* Grass = CreateMeshGroup(GrassMesh, false, true);
    if (Grass)
    {
        Grass->ComponentTags.Append({TEXT("SkyCityGrass"), TEXT("AscendCombustible"), TEXT("SkyCitySceneFuel")});
    }
    const auto Source = [&](const FAscendSkyRoom& Room, EAscendElement Element, FVector2D Offset, float Quantity,
        float Radius, float Height, bool bRock = false, bool bCrystal = false)->AAscendSceneElementSource*
    {
        const FVector Position = GetSafeRoomLocation(Room.Id, Room.ClearingCenter + Offset, 170.f, Height);
        if (Resources->GetSourceCount() >= StaticSourceBudget) { return nullptr; }
        FActorSpawnParameters Spawn;
        Spawn.Owner = this; Spawn.ObjectFlags = RF_Transient | RF_DuplicateTransient;
        Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        if (auto* Created = GetWorld()->SpawnActor<AAscendSceneElementSource>(Position, FRotator::ZeroRotator, Spawn))
        {
            Created->Initialize(Element, Quantity, Radius, 0.f, this, bRock, bCrystal, Room.Id);
            Created->Tags.Append({TEXT("SkyCitySceneElement"), FName(*FString::Printf(TEXT("SkyCityRoom%d"), Room.Id))});
            return Created;
        }
        return nullptr;
    };
    for (const FAscendSkyRoom& Room : Rooms)
    {
        if (Room.Kind != EAscendSkyRoomKind::Combat && Room.Kind != EAscendSkyRoomKind::Elite && Room.Kind != EAscendSkyRoomKind::Boss) { continue; }
        if (Config->bSpawnRoomEnergyCrystal)
        {
            Source(Room, EAscendElement::None, FVector2D(-250, -250), 10.f, 45.f, 65.f, false, true);
        }
        const bool bWindTheme = Room.Theme == EAscendSkyIslandTheme::WindCrag || Room.Theme == EAscendSkyIslandTheme::Meadow || Room.Theme == EAscendSkyIslandTheme::LongGrove;
        if(bWindTheme)
            if(auto* Wind=Source(Room,EAscendElement::Wind,FVector2D(290,-280),FMath::Clamp(Config->NaturalElementQuantity,1.f,100.f),300.f,85.f))
            {
                FActorSpawnParameters Spawn;Spawn.Owner=this;Spawn.ObjectFlags=RF_Transient|RF_DuplicateTransient;
                if(auto* Motor=GetWorld()->SpawnActor<AAscendWindMotorActor>(Wind->GetActorLocation(),FRotator(0,Room.EncounterSeed%360,0),Spawn))
                {
                    const auto* WindProfile=LoadObject<UAscendElementResourceProfile>(nullptr,TEXT("/Game/Roguelike/Elements/DA_Resources_Wind.DA_Resources_Wind"));
                    const float Lifetime=WindProfile && FMath::IsFinite(WindProfile->LocalWindLifetime) ? FMath::Clamp(WindProfile->LocalWindLifetime,1.f,120.f):30.f;
                    Motor->Motor->Profile=WindProfile ? WindProfile->LocalWindMotorProfile.LoadSynchronous():nullptr;
                    if(!Motor->Motor->Profile) Motor->Motor->Profile=LoadObject<UAscendWindMotorProfile>(nullptr,TEXT("/Game/Combat/Wind/Motors/DA_WindJet.DA_WindJet"));
                    Motor->Motor->bOverrideProfilePlayback=true;Motor->Motor->Duration=Lifetime;Motor->Motor->Playback=EAscendWindPlayback::Once;
                    Wind->BindWindMotor(Motor->Motor,Lifetime,true);
                    Motor->Tags.Add(TEXT("SkyCityLocalHarvestableWind"));
                }
                else Wind->Destroy();
            }
        const int32 Tufts = FMath::Clamp(Config->RoomFuelTufts, 0, 12);
        for (int32 I = 0; I < Tufts; ++I)
        {
            const FVector2D Offset(-280.f + I * 120.f, 280.f);
            const FVector Floor = GetSafeRoomLocation(Room.Id, Room.ClearingCenter + Offset, 170.f, 0.f);
            const FVector Fuel = Floor + FVector(0, 0, 35.f);
            if (Grass && Environment) { Environment->RegisterFuelAt(Fuel); SceneFuelPositions.Add(Fuel); }
            if (Grass)
            {
                AddMesh(Grass, Floor, FVector(.8f), I * 31.f);
            }
        }
    }
    if (Environment) { Environment->RefreshFoliage(); }
}
