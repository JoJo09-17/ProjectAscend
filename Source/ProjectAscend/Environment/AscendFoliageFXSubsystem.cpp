#include "Environment/AscendFoliageFXSubsystem.h"
#include "Environment/AscendFoliageFXProfile.h"
#include "Environment/AscendFoliageCutSubsystem.h"
#include "Environment/AscendFoliageCutProfile.h"
#include "World/SkyCity/AscendSkyCityDungeon.h"
#include "World/SkyCity/AscendSkyCityComposition.h"
#include "World/SkyCity/AscendSkyCityParticleSurface.h"
#include "AscendWindFieldComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"

bool UAscendFoliageFXSubsystem::DoesSupportWorldType(EWorldType::Type Type) const
{ return Type == EWorldType::Game || Type == EWorldType::PIE; }

int32 UAscendFoliageFXSubsystem::GetClippingBurstCount() const
{
 int32 Count = 0;
 for (const auto& B : Bursts)
  if (B.Component.IsValid() && B.Component->ComponentHasTag(TEXT("SkyCityGrassClippings"))) ++Count;
 return Count;
}

void UAscendFoliageFXSubsystem::OnWorldBeginPlay(UWorld& World)
{
 Super::OnWorldBeginPlay(World);
 if (auto* Cuts = World.GetSubsystem<UAscendFoliageCutSubsystem>())
  CutHandle = Cuts->OnFoliageCut.AddUObject(this, &UAscendFoliageFXSubsystem::HandleCut);
}

void UAscendFoliageFXSubsystem::ReleaseAll()
{
 for (UNiagaraComponent* C : OwnedComponents) if (IsValid(C)) C->DestroyComponent();
 OwnedComponents.Reset(); TreeEmitters.Reset(); Bursts.Reset(); Trees.Reset();
 KnownSurfaceTexture.Reset();
}

void UAscendFoliageFXSubsystem::Deinitialize()
{
 if (GetWorld()) if (auto* Cuts = GetWorld()->GetSubsystem<UAscendFoliageCutSubsystem>()) Cuts->OnFoliageCut.Remove(CutHandle);
 ReleaseAll(); Dungeon.Reset(); Wind.Reset(); Profile = nullptr;
 Super::Deinitialize();
}

int32 UAscendFoliageFXSubsystem::RoomAt(const FVector& Position) const
{
 if (!Dungeon.IsValid()) return INDEX_NONE;
 const FVector P = Position - Dungeon->GetActorLocation();
 double Best = 2200.; int32 Result = INDEX_NONE;
 for (const auto& R : Dungeon->Rooms)
 {
  const FVector2D Q = FVector2D(P) - R.PlanarCenter;
  if (!FAscendSkyCityLayout::ContainsPoint(R,Q)) continue;
  const double Dz = FMath::Abs(P.Z - (R.Elevation + FAscendSkyCityComposition::Height(R,Q)));
  if (Dz < Best) { Best = Dz; Result = R.Id; }
 }
 return Result;
}

void UAscendFoliageFXSubsystem::Discover()
{
 if (GetWorld()->GetNetMode() == NM_DedicatedServer) return;
 AAscendSkyCityDungeon* Found = nullptr;
 for (TActorIterator<AAscendSkyCityDungeon> It(GetWorld()); It; ++It)
  if (It->Config && !It->Rooms.IsEmpty()) { Found = *It; break; }
 if (!Found) { if (Dungeon.IsValid() || !OwnedComponents.IsEmpty()) ReleaseAll(); Dungeon.Reset(); return; }
 if (!Wind.IsValid())
  for (TActorIterator<AActor> It(GetWorld()); It; ++It)
   if (auto* C = It->FindComponentByClass<UAscendWindFieldComponent>()) { Wind = C; break; }
 UTexture2D* SurfaceTexture = nullptr;
 for (const auto& Surface : Found->GetParticleSurfaces())
  if (IsValid(Surface.Texture.Get())) { SurfaceTexture = Surface.Texture.Get(); break; }
 // Regenerating with the same seed replaces terrain textures and foliage instances.
 // The live texture identity distinguishes that rebuild from an unchanged dungeon.
 if (Dungeon == Found && KnownSeed == Found->RunSeed && SurfaceTexture &&
     KnownSurfaceTexture.Get() == SurfaceTexture && !Trees.IsEmpty()) return;
 ReleaseAll(); Dungeon = Found; KnownSeed = Found->RunSeed; KnownSurfaceTexture = SurfaceTexture;
 if (!SurfaceTexture) { Profile = nullptr; return; }
 Profile = Found->Config->FoliageFXProfile.LoadSynchronous();
 if (!Profile) return;
 if (auto* Cuts=GetWorld()->GetSubsystem<UAscendFoliageCutSubsystem>())
  if (auto* P=Profile->CutProfile.LoadSynchronous()) Cuts->Profile=P;
 TArray<UInstancedStaticMeshComponent*> Groups; Found->GetComponents(Groups);
 for (auto* G : Groups)
 {
  if (!G->ComponentHasTag(TEXT("SkyCityTrees")) || !G->GetStaticMesh()) continue;
  const auto B = G->GetStaticMesh()->GetBounds();
  for (int32 I=0; I<G->GetInstanceCount(); ++I)
  {
   FTransform T; if (!G->GetInstanceTransform(I,T,true)) continue;
   const FVector Base = T.TransformPosition(FVector(B.Origin.X,B.Origin.Y,B.Origin.Z-B.BoxExtent.Z));
   const int32 Room = RoomAt(Base); if (Room == INDEX_NONE) continue;
   const FVector S = T.GetScale3D().GetAbs();
   const FVector Crown = T.TransformPosition(B.Origin + FVector(0,0,B.BoxExtent.Z*.72));
   // The leaf module samples an outer canopy annulus. Interior sources remain
   // hidden by the tree from the gameplay camera until they enter the grass.
   const FVector Extent(FMath::Clamp(B.BoxExtent.X*S.X*1.05,70.,450.),FMath::Clamp(B.BoxExtent.Y*S.Y*1.05,70.,450.),35.);
   Trees.Add({Crown,Extent,Room,Trees.Num()});
  }
 }
}

UNiagaraComponent* UAscendFoliageFXSubsystem::CreateEmitter(UNiagaraSystem* System,int32 RoomId,FVector Position,bool bClipping)
{
 if (!System || !Dungeon.IsValid() || !Profile || !Wind.IsValid() || !Wind->GetWindVolume()) return nullptr;
 const auto* Surface = Dungeon->GetParticleSurface(RoomId);
 if (!Surface || !Surface->Texture) return nullptr;
 auto* C = NewObject<UNiagaraComponent>(Dungeon.Get(),NAME_None,RF_Transient|RF_DuplicateTransient);
 C->SetAutoActivate(false); C->SetAutoDestroy(false); C->SetAsset(System);
 C->SetupAttachment(Dungeon->GetRootComponent()); C->SetRelativeLocation(Position-Dungeon->GetActorLocation());
 C->ComponentTags.Add(bClipping?TEXT("SkyCityGrassClippings"):TEXT("SkyCityFallingLeaves"));
 C->ComponentTags.Add(FName(*FString::Printf(TEXT("SkyCityRoom%d"),RoomId)));
 Dungeon->AddInstanceComponent(C); C->RegisterComponent();
 C->SetVariableTexture(TEXT("User.SurfaceTexture"),Surface->Texture);
 C->SetVariableVec3(TEXT("User.SurfaceOrigin"),Surface->Origin);
 C->SetVariableVec3(TEXT("User.SurfaceSize"),FVector(Surface->Size.X,Surface->Size.Y,1));
 C->SetVariablePosition(TEXT("User.SpawnPosition"),Position);
 C->SetVariableFloat(TEXT("User.IsClipping"),bClipping?1.f:0.f);
 C->SetVariableFloat(TEXT("User.Lifetime"),bClipping?Profile->ClippingLifetime:Profile->LeafLifetime);
 C->SetVariableFloat(TEXT("User.WaterLeafLifetime"),Profile->WaterLeafLifetime);
 C->SetVariableFloat(TEXT("User.Size"),bClipping?Profile->ClippingSize:Profile->LeafSize);
 C->SetVariableFloat(TEXT("User.LiftThreshold"),bClipping?Profile->ClippingLiftWindSpeed:Profile->LiftWindSpeed);
 C->SetVariableFloat(TEXT("User.WindVelocityResponse"),Profile->ClippingWindVelocityResponse);
 C->SetVariableFloat(TEXT("User.WindForceResponse"),Profile->ClippingWindForceResponse);
 C->SetVariableFloat(TEXT("User.Gravity"),Profile->ClippingGravity);
 C->SetVariableFloat(TEXT("User.SurfaceClearance"),Profile->SurfaceClearance);
 C->SetVariableFloat(TEXT("User.SpawnRate"),bClipping?0.f:Profile->LeavesPerTreePerSecond);
 C->SetVariableInt(TEXT("User.SpawnCount"),0);
 C->SetVariableVec3(TEXT("User.InitialVelocity"),FVector::ZeroVector);
 C->SetVariableVec3(TEXT("User.SpawnExtent"),FVector::ZeroVector);
 C->SetVariableLinearColor(TEXT("User.Tint"),Profile->LeafTint);
 if (bClipping) if (auto* M = Profile->ClippingMaterial.LoadSynchronous()) C->SetVariableMaterial(TEXT("User.FragmentMaterial"),M);
 // The GPU runs world-space; fixed local bounds cover the surface and the canopy.
 const FVector RelativeOrigin = Surface->Origin-Position;
 C->SetSystemFixedBounds(FBox(RelativeOrigin-FVector(300,300,1500),RelativeOrigin+FVector(Surface->Size.X+300,Surface->Size.Y+300,2000)));
 Wind->BindNiagara(C); // Before Activate: never spend the first second with an unbound field.
 OwnedComponents.Add(C); return C;
}

void UAscendFoliageFXSubsystem::UpdateTreeEmitters()
{
 if (!Profile || !Dungeon.IsValid()) return;
 auto* Pawn = UGameplayStatics::GetPlayerPawn(GetWorld(),0); if (!Pawn) return;
 const FVector View = Pawn->GetActorLocation();
 const int32 ActiveRoom = RoomAt(View);
 if (!Dungeon->Rooms.IsValidIndex(ActiveRoom)) return;
 const int32 Floor = Dungeon->Rooms[ActiveRoom].FloorIndex;
 TArray<const FTreeSource*> Nearby;
 for (const auto& Tree : Trees)
  if (Dungeon->Rooms.IsValidIndex(Tree.RoomId) && Dungeon->Rooms[Tree.RoomId].FloorIndex==Floor &&
      FVector::DistSquared2D(View,Tree.Position)<FMath::Square(Profile->ActiveRadius)) Nearby.Add(&Tree);
 Nearby.Sort([&](const FTreeSource& A,const FTreeSource& B) { return FVector::DistSquared2D(View,A.Position)<FVector::DistSquared2D(View,B.Position); });
 if (Nearby.Num()>Profile->MaxTreeEmitters) Nearby.SetNum(Profile->MaxTreeEmitters);
 for (int32 I=TreeEmitters.Num()-1; I>=0; --I)
  if (!Nearby.ContainsByPredicate([&](const FTreeSource* T) { return T->Id==TreeEmitters[I].SourceId; }))
  {
   // Stop emission, allow existing leaves to finish naturally before reclaiming.
   if (auto* C = TreeEmitters[I].Component.Get()) { C->SetVariableFloat(TEXT("User.SpawnRate"),0); Bursts.Add({C,GetWorld()->GetTimeSeconds()+Profile->LeafLifetime*1.12f+1}); }
   TreeEmitters.RemoveAtSwap(I);
  }
 for (const auto* Tree : Nearby)
 {
  if (TreeEmitters.ContainsByPredicate([&](const FTreeEmitter& E){ return E.SourceId==Tree->Id; })) continue;
  auto* C = CreateEmitter(Profile->FallingLeaves.LoadSynchronous(),Tree->RoomId,Tree->Position,false); if (!C) continue;
  C->SetVariableVec3(TEXT("User.SpawnExtent"),Tree->Extent); C->Activate(true);
  TreeEmitters.Add({Tree->Id,Tree->RoomId,C});
 }
 // Teleporting repeatedly must not accumulate entire islands of dormant GPU systems.
 int32 Retiring=0;
 for (const auto& B:Bursts) if (B.Component.IsValid()&&B.Component->ComponentHasTag(TEXT("SkyCityFallingLeaves"))) ++Retiring;
 for (int32 I=0;Retiring>Profile->MaxTreeEmitters&&I<Bursts.Num();)
 {
  auto* C=Bursts[I].Component.Get();
  if (C&&C->ComponentHasTag(TEXT("SkyCityFallingLeaves"))) { OwnedComponents.Remove(C); C->DestroyComponent(); Bursts.RemoveAt(I); --Retiring; }
  else ++I;
 }
}

void UAscendFoliageFXSubsystem::HandleCut(const FAscendFoliageCutBurst& Cut)
{ EmitClippings(Cut.Position,Cut.Direction,Cut.CharAmount,Cut.CutCount); }

void UAscendFoliageFXSubsystem::BindClippingMaterial(UNiagaraComponent* Component,int32 RoomId,FVector SourcePosition,float CharAmount)
{
 if (!Component || !Profile || !Dungeon.IsValid() || !Dungeon->Rooms.IsValidIndex(RoomId)) return;
 auto* Base = Profile->ClippingMaterial.LoadSynchronous(); if (!Base) return;
 auto* Fragment = UMaterialInstanceDynamic::Create(Base,Component);
 Fragment->SetScalarParameterValue(TEXT("SkyIslandRVTEnabled"),0.f);
 Fragment->SetVectorParameterValue(TEXT("FoliageSourcePosition"),FLinearColor(SourcePosition.X,SourcePosition.Y,SourcePosition.Z,1.f));
 Fragment->SetScalarParameterValue(TEXT("FoliageCharAmount"),FMath::Clamp(CharAmount,0.f,1.f));
 Fragment->SetVectorParameterValue(TEXT("FoliageCharColor"),Profile->CharTint);

 // A floor has its own transient RVT. Reuse the live grass binding rather than
 // the config template, which would sample the wrong island after tier travel.
 const FName FloorTag(*FString::Printf(TEXT("SkyCityFloor%d"),Dungeon->Rooms[RoomId].FloorIndex));
 TArray<UInstancedStaticMeshComponent*> Groups; Dungeon->GetComponents(Groups);
 bool bBound = false;
 for (const auto* Group : Groups)
 {
  if (!Group->ComponentHasTag(TEXT("SkyCityGrass")) || !Group->ComponentHasTag(FloorTag)) continue;
  for (int32 Slot=0; Slot<Group->GetNumMaterials(); ++Slot)
  {
   const auto* Grass = Group->GetMaterial(Slot); if (!Grass) continue;
   URuntimeVirtualTexture* RVT = nullptr;
   float Enabled = 0.f;
   if (!Grass->GetRuntimeVirtualTextureParameterValue(FMaterialParameterInfo(TEXT("SkyIslandGroundRVT")),RVT) || !RVT ||
       !Grass->GetScalarParameterValue(FMaterialParameterInfo(TEXT("SkyIslandRVTEnabled")),Enabled) || Enabled<=0.f) continue;
   Fragment->SetRuntimeVirtualTextureParameterValue(TEXT("SkyIslandGroundRVT"),RVT);
   Fragment->SetScalarParameterValue(TEXT("SkyIslandRVTEnabled"),FMath::Clamp(Enabled,0.f,1.f));
   for (const FName Parameter : {FName(TEXT("RVTBladeRootShade")),FName(TEXT("RVTBladeTipBrightness")),FName(TEXT("RVTBladePatternStrength"))})
   {
    float Value = 0.f;
    if (Grass->GetScalarParameterValue(FMaterialParameterInfo(Parameter),Value)) Fragment->SetScalarParameterValue(Parameter,Value);
   }
   bBound = true;
   break;
  }
  if (bBound) break;
 }
 // Niagara's parameter store owns the MID for the lifetime of this burst.
 Component->SetVariableMaterial(TEXT("User.FragmentMaterial"),Fragment);
}

bool UAscendFoliageFXSubsystem::DebugEmitClippings(FVector Position,FVector Direction,float CharAmount)
{ return EmitClippings(Position,Direction,CharAmount,12); }

bool UAscendFoliageFXSubsystem::EmitClippings(FVector Position,FVector Direction,float CharAmount,int32 Count)
{
 if (!Profile || !Dungeon.IsValid()) return false;
 const auto* Pawn = UGameplayStatics::GetPlayerPawn(GetWorld(),0);
 if (!Pawn || FVector::DistSquared(Position,Pawn->GetActorLocation())>FMath::Square(Profile->ActiveRadius)) return false;
 const int32 Room=RoomAt(Position); if (Room==INDEX_NONE) return false;
 auto* C=CreateEmitter(Profile->GrassClippings.LoadSynchronous(),Room,Position,true); if (!C) return false;
 C->SetVariableInt(TEXT("User.SpawnCount"),FMath::Min(FMath::Max(Count*5,14),FMath::Max(1,Profile->MaxFragmentsPerBurst)));
 C->SetVariableVec3(TEXT("User.SpawnExtent"),FVector(24,24,6));
 C->SetVariableVec3(TEXT("User.InitialVelocity"),Direction.GetSafeNormal2D()*Profile->ClippingHorizontalSpeed+FVector(0,0,Profile->ClippingUpSpeed));
 C->SetVariableLinearColor(TEXT("User.Tint"),FMath::Lerp(Profile->GrassTint,Profile->CharTint,FMath::Clamp(CharAmount,0.f,1.f)));
 BindClippingMaterial(C,Room,Position,CharAmount);
 // Long-lived ground litter must not suppress new sword feedback for minutes.
 // Kill the earliest-created clipping batch only after its replacement exists;
 // retiring tree leaves use this array too and must never be evicted here.
 while (GetClippingBurstCount()>=FMath::Max(1,Profile->MaxClippingBursts))
 {
  int32 Oldest=INDEX_NONE;
  for (int32 I=0;I<Bursts.Num();++I)
   if (auto* Existing=Bursts[I].Component.Get(); Existing && Existing->ComponentHasTag(TEXT("SkyCityGrassClippings")))
    if (Oldest==INDEX_NONE || Bursts[I].CreationOrder<Bursts[Oldest].CreationOrder) Oldest=I;
  if (Oldest==INDEX_NONE) break;
  auto* Existing=Bursts[Oldest].Component.Get();
  OwnedComponents.Remove(Existing); Existing->DestroyComponent(); Bursts.RemoveAtSwap(Oldest);
 }
 C->Activate(true); Bursts.Add({C,GetWorld()->GetTimeSeconds()+Profile->ClippingLifetime*1.12f+1,++TotalBursts});
 return true;
}

void UAscendFoliageFXSubsystem::Tick(float DeltaTime)
{
 if (!GetWorld() || !GetWorld()->HasBegunPlay()) return;
 const double Now=GetWorld()->GetTimeSeconds();
 for (int32 I=Bursts.Num()-1; I>=0; --I)
  if (!Bursts[I].Component.IsValid() || Now>Bursts[I].Expires)
  {
   if (auto* C=Bursts[I].Component.Get()) { OwnedComponents.Remove(C); C->DestroyComponent(); }
   Bursts.RemoveAtSwap(I);
  }
 OwnedComponents.RemoveAll([](const auto& C){return !IsValid(C);});
 DiscoveryElapsed+=DeltaTime;
 if (DiscoveryElapsed>=1.f) { DiscoveryElapsed=0; Discover(); UpdateTreeEmitters(); }
}
