#include "Environment/AscendEnvironmentSubsystem.h"
#include "Environment/AscendSceneFluidActor.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Canvas.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "Misc/PackageName.h"
#include "AscendWindNinjaBridge.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "CanvasItem.h"
#include "Engine/Texture.h"
#include "Environment/AscendWindContact.h"
#include "Combat/AscendCombatOcclusion.h"
#include "Roguelike/Elements/AscendSceneElementSource.h"

bool UAscendEnvironmentSubsystem::DoesSupportWorldType(EWorldType::Type Type) const
{
 return Type == EWorldType::Game || Type == EWorldType::PIE;
}
void UAscendEnvironmentSubsystem::OnWorldBeginPlay(UWorld& World)
{
 Super::OnWorldBeginPlay(World);
 if (!Profile && FPackageName::DoesPackageExist(TEXT("/Game/Environment/DA_Environment")))
  Profile = LoadObject<UAscendEnvironmentProfile>(nullptr,TEXT("/Game/Environment/DA_Environment.DA_Environment"));
 if (!Profile) Profile = NewObject<UAscendEnvironmentProfile>(this);
 GridSize = FMath::Max(25.f, Profile->CellSize);
 Started = true;
 RefreshFoliage();
}
bool UAscendEnvironmentSubsystem::SetProfile(UAscendEnvironmentProfile* P)
{
 if (!IsValid(P) || !Cells.IsEmpty() || !Canvases.IsEmpty() || !Sources.IsEmpty()) return false;
 Profile = P; GridSize = FMath::Max(25.f, P->CellSize); return true;
}
FIntVector UAscendEnvironmentSubsystem::KeyAt(FVector P) const
{
 return FIntVector(FMath::FloorToInt(P.X/GridSize),FMath::FloorToInt(P.Y/GridSize),FMath::FloorToInt(P.Z/GridSize));
}
void UAscendEnvironmentSubsystem::RegisterFuelAt(FVector Position)
{
 if (Position.ContainsNaN()) return;
 const FIntVector Key = KeyAt(Position);
 if (!Cells.Contains(Key)) { FCell Cell; Cell.Position = Position; Cells.Add(Key, Cell); }
 ++Cells[Key].ManualOwners;
 ManualCells.Add(Key);
}
void UAscendEnvironmentSubsystem::UnregisterFuelAt(FVector Position)
{
 if (Position.ContainsNaN()) return;
 if (FCell* C = Cells.Find(KeyAt(Position)))
 {
  C->ManualOwners=FMath::Max(0,C->ManualOwners-1);
  if (C->ManualOwners==0) ManualCells.Remove(KeyAt(Position));
  if (!C->HasFuel()) { C->State.Burning=false; ActiveCells.Remove(KeyAt(Position)); }
 }
}
void UAscendEnvironmentSubsystem::ApplyElement(FVector P, float Radius, EAscendElement Element, float Exposure)
{
 if (!Profile || P.ContainsNaN() || !FMath::IsFinite(Radius) || !FMath::IsFinite(Exposure) || Radius <= 0 || Exposure <= 0) return;
 if (Element != EAscendElement::Fire && Element != EAscendElement::Water) return;
 Radius = FMath::Min(Radius, 2000.f); Exposure = FMath::Min(Exposure, 2.f);
 TArray<FAscendBurnFootprint::FPolygon> Footprints;
 if (Element==EAscendElement::Fire)
 {
  auto& Circle=Footprints.AddDefaulted_GetRef();
  for(int32 I=0;I<128;++I) { const double A=2*PI*I/128; Circle.Add(FVector2D(P.X+Radius*FMath::Cos(A),P.Y+Radius*FMath::Sin(A))); }
 }
 ApplyElementShape(FBox(P-FVector(Radius),P+FVector(Radius)),[&](FVector Root,float Height)
 {
  const FVector Nearest(Root.X,Root.Y,FMath::Clamp(P.Z,Root.Z,Root.Z+Height));
  return FVector::DistSquared(Nearest,P)<=FMath::Square(Radius);
 },Element,Exposure,Footprints);
}
void UAscendEnvironmentSubsystem::ApplyElementBoxSweep(FTransform From,FTransform To,FVector Extent,EAscendElement Element,float Exposure)
{
 TRACE_CPUPROFILER_EVENT_SCOPE(AscendEnvironment_ApplyElementBoxSweep);
 if (!Profile || From.ContainsNaN() || To.ContainsNaN() || Extent.ContainsNaN() || Extent.GetMin()<=0 ||
     Extent.GetMax()>2000 || !FMath::IsFinite(Exposure) || Exposure<=0 ||
     FVector::DistSquared(From.GetLocation(),To.GetLocation())>FMath::Square(500.f)) return;
 if (Element!=EAscendElement::Fire && Element!=EAscendElement::Water) return;
 const float Angle=From.GetRotation().AngularDistance(To.GetRotation());
 const float Travel=FVector::Distance(From.GetLocation(),To.GetLocation())+Angle*Extent.Size();
 const int32 Steps=FMath::Clamp(FMath::CeilToInt(Travel/FMath::Max(Extent.GetMin(),1.f)),1,128);
 TArray<FTransform,TInlineAllocator<129>> InversePoses;
 TArray<FAscendBurnFootprint::FPolygon> Footprints;
 FBox Bounds(ForceInit);
 for (int32 I=0;I<=Steps;++I)
 {
  const float T=float(I)/Steps;
  const FTransform Pose(FQuat::Slerp(From.GetRotation(),To.GetRotation(),T),FMath::Lerp(From.GetLocation(),To.GetLocation(),T));
  InversePoses.Add(Pose.Inverse());
  // Include intermediate orientations: endpoint bounds alone miss a rotating blade's arc.
  Bounds+=FBox(-Extent,Extent).TransformBy(Pose);
  if(Element==EAscendElement::Fire)
  {
   FAscendBurnFootprint::FPolygon Corners;
   for(int32 Z:{-1,1}) for(int32 Y:{-1,1}) for(int32 X:{-1,1})
   { const FVector P=Pose.TransformPosition(FVector(X*Extent.X,Y*Extent.Y,Z*Extent.Z)); Corners.Add(FVector2D(P.X,P.Y)); }
   Footprints.Add(FAscendBurnFootprint::Hull(MoveTemp(Corners)));
  }
 }
 ApplyElementShape(Bounds.ExpandBy(KINDA_SMALL_NUMBER),[&](FVector Root,float Height)
 {
  for (const FTransform& InversePose:InversePoses)
  {
   const FVector A=InversePose.TransformPositionNoScale(Root), B=InversePose.TransformPositionNoScale(Root+FVector(0,0,Height));
   // Segment/slab intersection against the blade box; grass is a vertical stalk at its root.
   float Enter=0,Exit=1;
   for (int32 Axis=0;Axis<3 && Enter<=Exit;++Axis)
   {
    const double D=B[Axis]-A[Axis];
    if (FMath::Abs(D)<SMALL_NUMBER) { if (FMath::Abs(A[Axis])>Extent[Axis]) Exit=-1; }
    else { const double U=(-Extent[Axis]-A[Axis])/D,V=(Extent[Axis]-A[Axis])/D;
     Enter=FMath::Max(Enter,float(FMath::Min(U,V))); Exit=FMath::Min(Exit,float(FMath::Max(U,V))); }
   }
   if (Enter<=Exit) return true;
  }
  return false;
 },Element,FMath::Min(Exposure,2.f),Footprints);
}
void UAscendEnvironmentSubsystem::ApplyElementWind(const TArray<FAscendWindMotorGPU>& Motors,EAscendElement Element,float Exposure)
{
 TRACE_CPUPROFILER_EVENT_SCOPE(AscendEnvironment_ApplyElementWind);
 if(!Profile || !FMath::IsFinite(Exposure) || Exposure<=0 || Motors.IsEmpty()) return;
 if(Element!=EAscendElement::Fire && Element!=EAscendElement::Water) return;
 TArray<FAscendWindContact> Contacts;
 TArray<FAscendBurnFootprint::FPolygon> Footprints;
 FBox Bounds(ForceInit);
 for(const auto& Motor:Motors)
 {
  if(Motor.BoxExtentType.W>=3 || Motor.DirectionStrength.W<=KINDA_SMALL_NUMBER) continue;
  auto& Contact=Contacts.Emplace_GetRef(Motor);
  Bounds+=Contact.Bounds;
  if(Element==EAscendElement::Fire) Footprints.Add(Contact.Polygon);
 }
 if(Contacts.IsEmpty()) return;
 ApplyElementShape(Bounds,[&](FVector Root,float Height)
 {
  for(const auto& Contact:Contacts) if(Contact.IntersectsStem(Root,Height)) return true;
  return false;
 },Element,FMath::Min(Exposure,2.f),Footprints,true);
}

void UAscendEnvironmentSubsystem::ApplyElementShape(const FBox& Bounds,TFunctionRef<bool(FVector,float)> Contains,EAscendElement Element,float Exposure,const TArray<FAscendBurnFootprint::FPolygon>& Footprints,bool bWind)
{
 TRACE_CPUPROFILER_EVENT_SCOPE(AscendEnvironment_ApplyElementShape);
 if (Element!=EAscendElement::Fire && Element!=EAscendElement::Water) return;
 auto Apply=[&](FAscendBurnState& State)
 {
  if (Element==EAscendElement::Fire) State.AddHeat(Profile->FireHeatPerSecond*Exposure);
  else State.AddWater(Profile->WaterPerSecond*Exposure);
 };
 TSet<FIntVector> HitCells;
 const FIntVector Min=KeyAt(Bounds.Min),Max=KeyAt(Bounds.Max);
 const int64 ColumnCount=(int64(Max.X)-Min.X+1)*(int64(Max.Y)-Min.Y+1);
 for (auto& Binding:Foliage)
 {
  if (!Binding.Component.IsValid() || Binding.Count!=Binding.Component->GetInstanceCount() ||
      !Binding.Bounds.IsValid || !Binding.Bounds.Intersect(Bounds)) continue;
  auto VisitColumn=[&](const TArray<int32>& Instances)
  {
   for (int32 I:Instances)
   {
    const FVector Root=Binding.Positions[I];
    const float Height=Binding.Heights[I];
    if (Root.X<Bounds.Min.X || Root.X>Bounds.Max.X || Root.Y<Bounds.Min.Y || Root.Y>Bounds.Max.Y ||
        Root.Z>Bounds.Max.Z || Root.Z+Height<Bounds.Min.Z) continue;
    if (Contains(Root,Height))
    {
     Apply(Binding.States[I]); HitCells.Add(Binding.Keys[I]);
     if(Element==EAscendElement::Fire)
     {
      bBurnMaskDirty=true;
      if(bWind) Binding.Footprints[I].AddWindAtRoot(Footprints,Root);
      else Binding.Footprints[I].AddAtRoot(Footprints,Root);
     }
    }
   }
  };
  // Bound large-area queries by the occupied columns, not the volume of empty space.
  if (ColumnCount>Binding.Columns.Num())
  {
   for (const auto& Column:Binding.Columns)
    if (Column.Key.X>=Min.X && Column.Key.X<=Max.X && Column.Key.Y>=Min.Y && Column.Key.Y<=Max.Y) VisitColumn(Column.Value);
  }
  else
  {
   for (int64 Y=Min.Y;Y<=Max.Y;++Y) for (int64 X=Min.X;X<=Max.X;++X)
    if (const auto* Instances=Binding.Columns.Find(FIntPoint(int32(X),int32(Y)))) VisitColumn(*Instances);
  }
 }
 // Manual fuel is sparse and separate from the tens of thousands of foliage cells.
 for (const auto& Key:ManualCells)
  if (const FCell* Cell=Cells.Find(Key); Cell && Bounds.IsInsideOrOn(Cell->Position) && Contains(Cell->Position,0)) HitCells.Add(Key);
 for (const auto& Key:HitCells)
  if (FCell* Cell=Cells.Find(Key)) { Apply(Cell->State); ActiveCells.Add(Key); }
}

FAscendBurnState UAscendEnvironmentSubsystem::GetBurnState(FVector P) const
{
 const FCell* C = P.ContainsNaN() ? nullptr : Cells.Find(KeyAt(P));
 return C ? C->State : FAscendBurnState();
}
float UAscendEnvironmentSubsystem::HarvestFire(FVector Position,float Radius,float MaxUnits,AActor* Collector,bool bRequireLineOfSight,int32 MaxCells)
{
 LastFireHarvestPosition=Position;
 TRACE_CPUPROFILER_EVENT_SCOPE(AscendEnvironment_HarvestFire);
 if(!Profile || !GetWorld() || GetWorld()->GetNetMode()==NM_Client || Position.ContainsNaN() || !FMath::IsFinite(Radius) || Radius<=0.f ||
    !FMath::IsFinite(MaxUnits) || MaxUnits<=0.f) return 0.f;
 Radius=FMath::Clamp(Radius,1.f,2000.f); MaxUnits=FMath::Min(MaxUnits,1000.f); MaxCells=FMath::Clamp(MaxCells,1,32);
 // Cell fuel and the foliage states are two representations of the same matter. Harvest
 // a cell once and debit both, so a clump of hundreds of blades cannot duplicate its fuel.
 TArray<FIntVector> Nearby;
 for(const FIntVector& Key:ActiveCells)
  if(const FCell* Cell=Cells.Find(Key); Cell && Cell->HasFuel() && Cell->State.Burning && Cell->State.Fuel>0.f &&
     FVector::DistSquared(Position,Cell->Position)<=FMath::Square(Radius)) Nearby.Add(Key);
 Nearby.Sort([&](const FIntVector& A,const FIntVector& B)
 {return FVector::DistSquared(Position,Cells[A].Position)<FVector::DistSquared(Position,Cells[B].Position);});
 float Taken=0.f;
 int32 Visited=0;
 for(const FIntVector& Key:Nearby)
 {
  if(Visited>=MaxCells || Taken>=MaxUnits-KINDA_SMALL_NUMBER) break;
  FCell* Cell=Cells.Find(Key);
  if(!Cell) continue;
  if(bRequireLineOfSight)
  {
   FCollisionQueryParams Query(SCENE_QUERY_STAT(HarvestFireSight),false,Collector);
   // The fuel's own foliage must not occlude its flame. Walls and room floors still do.
   for(const auto& Binding:Foliage) if(Binding.Component.IsValid()) Query.AddIgnoredComponent(Binding.Component.Get());
   FCollisionObjectQueryParams Objects;
   Objects.AddObjectTypesToQuery(ECC_WorldStatic); Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
   if(FAscendCombatOcclusion::IsBlocked(GetWorld(),Position,Cell->Position+FVector(0,0,15),Objects,Query)) continue;
  }
  ++Visited;
  constexpr float UnitsPerFullFuel=3.f;
  const float Units=FMath::Min(MaxUnits-Taken,Cell->State.Fuel*UnitsPerFullFuel);
  const float FuelCost=Units/UnitsPerFullFuel;
  auto Debit=[&](FAscendBurnState& State)
  {
   State.Fuel=FMath::Max(0.f,State.Fuel-FuelCost);
   State.Heat=FMath::Max(0.f,State.Heat-FuelCost*FMath::Max(.01f,Profile->IgnitionHeat));
   if(State.Fuel<=0.f || State.Heat<Profile->IgnitionHeat) State.Burning=false;
  };
  Debit(Cell->State);
  for(auto& Binding:Foliage)
  {
   if(!Binding.Component.IsValid()) continue;
   if(const auto* Indices=Binding.Columns.Find(FIntPoint(Key.X,Key.Y)))
    for(int32 I:*Indices) if(Binding.Keys[I]==Key) Debit(Binding.States[I]);
  }
  if(Taken<=0.f) LastFireHarvestPosition=Cell->Position+FVector(0,0,25);
  Taken+=Units;
  bBurnMaskDirty=true;
 }
 if(Taken>0.f) UpdateFoliage();
 return Taken;
}

int32 UAscendEnvironmentSubsystem::FeedFire(FVector Position,float Radius,float Exposure)
{
 if(!Profile || !GetWorld() || GetWorld()->GetNetMode()==NM_Client || Position.ContainsNaN() || !FMath::IsFinite(Radius) || Radius<=0.f ||
    !FMath::IsFinite(Exposure) || Exposure<=0.f) return 0;
 Radius=FMath::Min(Radius,2000.f); Exposure=FMath::Min(Exposure,2.f);
 TSet<FIntVector> Boosted;
 for(const auto& Key:ActiveCells)
  if(FCell* Cell=Cells.Find(Key); Cell && Cell->State.Burning && Cell->State.Fuel>0.f &&
     FVector::DistSquared(Position,Cell->Position)<=FMath::Square(Radius))
  {
   Cell->State.Wetness=FMath::Max(0.f,Cell->State.Wetness-Exposure*.2f);
   Cell->State.AddHeat(Profile->FireHeatPerSecond*Exposure);
   Boosted.Add(Key);
   if(Boosted.Num()>=32) break;
  }
 if(Boosted.IsEmpty()) return 0;
 // Transfer heat only from existing fire into registered, adjacent fuel. This explicit
 // resource-driven gust works even when ambient automatic spreading is disabled.
 TSet<FIntVector> Ignited;
 FCollisionObjectQueryParams Objects;
 Objects.AddObjectTypesToQuery(ECC_WorldStatic);Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
 for(const FIntVector& Origin:Boosted)
 {
  FCell* Burning=Cells.Find(Origin);
  if(!Burning || Burning->State.Fuel<=0.f) continue;
  for(int32 Z=-1;Z<=1 && Ignited.Num()<8;++Z) for(int32 Y=-1;Y<=1 && Ignited.Num()<8;++Y) for(int32 X=-1;X<=1 && Ignited.Num()<8;++X)
  {
   const FIntVector Next=Origin+FIntVector(X,Y,Z);
   FCell* Fuel=Cells.Find(Next);
   if(!Fuel || !Fuel->HasFuel() || Fuel->State.Burning || Fuel->State.Fuel<=0.f || Fuel->State.Wetness>=.5f || Ignited.Contains(Next) ||
      FVector::DistSquared(Position,Fuel->Position)>FMath::Square(Radius)) continue;
   FCollisionQueryParams Query(SCENE_QUERY_STAT(FeedFireSpread),false);
   for(const auto& Binding:Foliage) if(Binding.Component.IsValid()) Query.AddIgnoredComponent(Binding.Component.Get());
   if(FAscendCombatOcclusion::IsBlocked(GetWorld(),Burning->Position+FVector(0,0,15),Fuel->Position+FVector(0,0,15),Objects,Query)) continue;
   const float Heat=FMath::Max(0.f,Profile->FireHeatPerSecond)*Exposure;
   if(Heat<=0.f) continue;
   const float FuelCost=FMath::Min(Burning->State.Fuel,Exposure*.03f);
   Burning->State.Fuel-=FuelCost;
   Fuel->State.AddHeat(Heat);
   ActiveCells.Add(Next);
   Ignited.Add(Next);
   for(auto& Binding:Foliage)
   {
    if(const auto* Indices=Binding.Columns.Find(FIntPoint(Origin.X,Origin.Y)))
     for(int32 I:*Indices) if(Binding.Keys[I]==Origin) Binding.States[I].Fuel=FMath::Max(0.f,Binding.States[I].Fuel-FuelCost);
    if(const auto* Indices=Binding.Columns.Find(FIntPoint(Next.X,Next.Y)))
     for(int32 I:*Indices) if(Binding.Keys[I]==Next) Binding.States[I].AddHeat(Heat);
   }
  }
  if(Ignited.Num()>=8) break;
 }
 for(auto& Binding:Foliage)
  for(const auto& Key:Boosted)
   if(const auto* Indices=Binding.Columns.Find(FIntPoint(Key.X,Key.Y)))
    for(int32 I:*Indices) if(Binding.Keys[I]==Key && Binding.States[I].Burning)
    {
     Binding.States[I].Wetness=FMath::Max(0.f,Binding.States[I].Wetness-Exposure*.2f);
     Binding.States[I].AddHeat(Profile->FireHeatPerSecond*Exposure);
    }
 // A short local updraft is presentation of the stronger existing fire, never a new resource.
 EmitSceneEffect(Position,EAscendSceneEffect::Fire,FMath::Min(Radius,200.f),1.5f,FMath::Min(Exposure+.3f,1.f),FVector(0,0,220));
 return Boosted.Num()+Ignited.Num();
}
int32 UAscendEnvironmentSubsystem::ReactWaterSource(AAscendSceneElementSource* Source,int32 MaxContacts)
{
 TRACE_CPUPROFILER_EVENT_SCOPE(AscendEnvironment_ReactWaterSource);
 if(!Profile || !GetWorld() || GetWorld()->GetNetMode()==NM_Client || !IsValid(Source) ||
    Source->GetElement()!=EAscendElement::Water || !Source->IsGatherable()) return 0;
 MaxContacts=FMath::Clamp(MaxContacts,1,8);
 const FBox Bounds=Source->GetContactBounds();
 if(!Bounds.IsValid) return 0;
 int32 Contacts=0;
 int32 Checks=0,CandidateIndex=0;
 const int32 StartContact=Source->WaterContactCursor;
 FCollisionObjectQueryParams Objects;
 Objects.AddObjectTypesToQuery(ECC_WorldStatic);Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
 auto Extinguish=[&](FAscendBurnState& State,FVector Root,float Height,UPrimitiveComponent* FuelComponent)
 {
  if(Checks>=MaxContacts || !Source->IsGatherable() || !State.Burning || State.Fuel<=0.f ||
     !FMath::IsFinite(State.Heat) || !FMath::IsFinite(State.Wetness)) return 0.f;
  if(CandidateIndex++<StartContact) return 0.f;
  ++Checks;
  Source->WaterContactCursor=CandidateIndex;
  FVector Contact;
  if(!Source->TouchesStem(Root,Height,Contact)) return 0.f;
  // A sphere's center supplies the water, so a large radius cannot wet through a wall.
  // A natural surface supplies water locally at its real triangle under this stem.
  const FVector Origin=(Source->HasSurface() ? Source->GetClosestPoint(Contact):Source->GetActorLocation())+FVector(0,0,5);
  FCollisionQueryParams Query(SCENE_QUERY_STAT(SceneWaterContact),false,Source);
  if(FuelComponent) Query.AddIgnoredComponent(FuelComponent);
  if(FAscendCombatOcclusion::IsBlocked(GetWorld(),Origin,Contact+FVector(0,0,5),Objects,Query)) return 0.f;
  const float HeatWater=FMath::Max(0.f,State.Heat)*.25f;
  const float WetWater=FMath::Max(0.f,.5f-State.Wetness);
  const float Needed=FMath::Max(.01f,FMath::Min(HeatWater,WetWater));
  // Keep a sub-threshold remainder available for collection instead of silently
  // draining it on a reaction that cannot actually put this fire out.
  if(Source->GetQuantity()+KINDA_SMALL_NUMBER<Needed) return 0.f;
  const float Taken=Source->TakeQuantity(Needed);
  if(Taken<=0.f) return 0.f;
  State.AddWater(Taken);
  if(HeatWater<=WetWater) State.Heat=0.f;
  else State.Wetness=FMath::Max(.5f,State.Wetness);
  State.Burning=false;
  ++Contacts;
  return Taken;
 };
 const FIntVector Min=KeyAt(Bounds.Min),Max=KeyAt(Bounds.Max);
 for(auto& Binding:Foliage)
 {
  if(Checks>=MaxContacts || !Source->IsGatherable()) break;
  if(!Binding.Component.IsValid() || Binding.Component->GetInstanceCount()!=Binding.Count || !Binding.Bounds.IsValid || !Binding.Bounds.Intersect(Bounds)) continue;
  auto Visit=[&](const TArray<int32>& Indices)
  {
   for(int32 I:Indices)
   {
    if(Checks>=MaxContacts || !Source->IsGatherable()) break;
    if(!Binding.States[I].Burning) continue;
    const FVector Root=Binding.Positions[I];
    if(Root.X<Bounds.Min.X || Root.X>Bounds.Max.X || Root.Y<Bounds.Min.Y || Root.Y>Bounds.Max.Y ||
       Root.Z>Bounds.Max.Z || Root.Z+Binding.Heights[I]<Bounds.Min.Z) continue;
    const float Taken=Extinguish(Binding.States[I],Binding.Positions[I],Binding.Heights[I],Binding.Component.Get());
    if(Taken>0.f)
     if(FCell* Cell=Cells.Find(Binding.Keys[I])) Cell->State.AddWater(Taken);
   }
  };
  const int64 ColumnCount=(int64(Max.X)-Min.X+1)*(int64(Max.Y)-Min.Y+1);
  if(ColumnCount>Binding.Columns.Num())
  {
   for(const auto& Column:Binding.Columns)
    if(Column.Key.X>=Min.X && Column.Key.X<=Max.X && Column.Key.Y>=Min.Y && Column.Key.Y<=Max.Y) Visit(Column.Value);
  }
  else
   for(int64 Y=Min.Y;Y<=Max.Y;++Y) for(int64 X=Min.X;X<=Max.X;++X)
    if(const auto* Indices=Binding.Columns.Find(FIntPoint(int32(X),int32(Y)))) Visit(*Indices);
 }
 // A manual fuel marker under registered foliage is its aggregate, not additional
 // matter: never bill the water twice for cooling the same physical vegetation.
 for(const FIntVector& Key:ManualCells)
 {
  if(Checks>=MaxContacts || !Source->IsGatherable()) break;
  FCell* Cell=Cells.Find(Key);
  if(!Cell || Cell->FoliageOwners>0 || !Cell->State.Burning || !Bounds.IsInsideOrOn(Cell->Position)) continue;
  Extinguish(Cell->State,Cell->Position,0.f,nullptr);
 }
 if(Checks==0 && CandidateIndex<=StartContact) Source->WaterContactCursor=0;
 if(Contacts>0) {bBurnMaskDirty=true;UpdateFoliage();}
 return Contacts;
}

int32 UAscendEnvironmentSubsystem::GetBurningCellCount() const
{
 int32 N=0; for (const auto& K : ActiveCells) if (const FCell* C=Cells.Find(K); C && C->State.Burning) ++N; return N;
}
int32 UAscendEnvironmentSubsystem::GetSceneCanvasCount() const
{
 int32 N=0; for (const auto& C : Canvases) if (C.Actor.IsValid()) ++N; return N;
}
int32 UAscendEnvironmentSubsystem::EmitSceneEffect(FVector P, EAscendSceneEffect Type, float Radius, float Density, float Duration, FVector Velocity)
{
 if (!Profile || P.ContainsNaN() || Velocity.ContainsNaN() || !FMath::IsFinite(Radius) || !FMath::IsFinite(Density) || !FMath::IsFinite(Duration)
  || Radius <= 0 || Density <= 0 || Duration <= 0 || Sources.Num() >= FMath::Clamp(Profile->MaxSources,1,512) || NextHandle == MAX_int32) return 0;
 if (Type != EAscendSceneEffect::Fire && Type != EAscendSceneEffect::Smoke && Type != EAscendSceneEffect::Dust) return 0;
 const int32 Id=++NextHandle;
 Sources.Add(Id,{P,Velocity.GetClampedToMaxSize(5000),Type,FMath::Min(Radius,400.f),FMath::Min(Density,4.f),GetWorld()->GetTimeSeconds()+FMath::Min(Duration,60.f)});
 return Id;
}
bool UAscendEnvironmentSubsystem::UpdateSceneEffect(int32 Id, FVector P)
{
 FSource* S=Sources.Find(Id); if (!S || P.ContainsNaN()) return false; S->Position=P; return true;
}
void UAscendEnvironmentSubsystem::StopSceneEffect(int32 Id) { Sources.Remove(Id); }
void UAscendEnvironmentSubsystem::Tick(float Dt)
{
 if (!Started || !Profile || !FMath::IsFinite(Dt) || Dt <= 0) return;
 DiscoveryTime += Dt;
 if (DiscoveryTime >= 2.f) { DiscoveryTime=0; RefreshFoliage(); }
 const float StepTime=FMath::Clamp(Profile->StepSeconds,.02f,.5f);
 Accumulator=FMath::Min(Accumulator+Dt,StepTime*4.f);
 while (Accumulator >= StepTime) { Step(StepTime); Accumulator-=StepTime; }
 BurnMaskElapsed+=Dt;
 if(bBurnMaskDirty && BurnMaskElapsed>=StepTime) {UpdateBurnMask();BurnMaskElapsed=0.f;}
 UpdatePresentation();
}
void UAscendEnvironmentSubsystem::Step(float Dt)
{
 TRACE_CPUPROFILER_EVENT_SCOPE(AscendEnvironment_Step);
 TMap<FIntVector,float> Incoming;
 const TArray<FIntVector> Keys=ActiveCells.Array();
 TArray<FAscendWindMotorGPU> Motors;
 FBox Bounds(ForceInit);
 for (const auto& K : Keys) if (const FCell* C=Cells.Find(K)) Bounds+=C->Position;
 if (Profile->bEnableFireSpread && Bounds.IsValid) GatherAscendWindMotorsForCanvas(GetWorld(),Bounds.ExpandBy(GridSize),GetWorld()->GetDeltaSeconds(),Motors);
 for (const FIntVector& K : Keys)
 {
  FCell* C=Cells.Find(K); if (!C) { ActiveCells.Remove(K); continue; }
  C->State.Advance(Dt,*Profile);
  if (C->State.Burning && Profile->bEnableFireSpread)
  {
   FVector LocalWind=Profile->GameplayWind;
   // Reuse CPU motor shapes/curves, without synchronously reading the GPU wind volume.
   for (const auto& M : Motors)
   {
    const float Weight=GetAscendWindMotorWeight(M,C->Position);
    if (FMath::RoundToInt(M.BoxExtentType.W)==3) LocalWind*=1.f-Weight;
    else LocalWind+=GetAscendWindMotorAcceleration(M,C->Position)*Weight*.2f;
   }
   for (int32 Z=-1;Z<=1;++Z) for (int32 Y=-1;Y<=1;++Y) for (int32 X=-1;X<=1;++X)
   {
    if (X==0 && Y==0 && Z==0) continue;
    const FIntVector N=K+FIntVector(X,Y,Z); const FCell* Other=Cells.Find(N);
    if (!Other || !Other->HasFuel() || Other->State.Burning || Other->State.Fuel <= 0) continue;
    const FVector Delta=Other->Position-C->Position;
    if (Delta.SizeSquared() > FMath::Square(GridSize*1.8f)) continue;
    // Static occluders stop heat crossing walls; lift traces above the terrain surface.
    FCollisionObjectQueryParams Objects(ECC_WorldStatic);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(EnvironmentHeat),false);
    if (GetWorld()->LineTraceTestByObjectType(C->Position+FVector(0,0,40),Other->Position+FVector(0,0,40),Objects,Query)) continue;
    const float Wind=FMath::Clamp(1.f+float(FVector::DotProduct(LocalWind,Delta.GetSafeNormal()))/500.f,.2f,2.f);
    Incoming.FindOrAdd(N)+=FMath::Max(0.f,Profile->SpreadHeatPerSecond)*Dt*Wind;
   }
  }
  else if (C->State.Heat <= 0 && C->State.Wetness <= 0) ActiveCells.Remove(K);
 }
 // Jacobi-style update: iteration order cannot cascade a fire across the whole grid in one step.
 for (const auto& Pair : Incoming) { Cells[Pair.Key].State.AddHeat(Pair.Value); ActiveCells.Add(Pair.Key); }
 for (auto& B:Foliage) for (int32 I=0;I<B.States.Num();++I)
 {
  if (Profile->bEnableFireSpread)
   if (const FCell* C=Cells.Find(B.Keys[I]); C && C->State.Burning) B.States[I].AddHeat(Profile->IgnitionHeat);
  B.States[I].Advance(Dt,*Profile);
 }
 UpdateFoliage();
}
void UAscendEnvironmentSubsystem::RefreshFoliage()
{
 if (!Started) return;
 if(Foliage.RemoveAll([](const FFoliageBinding& B){return !B.Component.IsValid();})) bBurnMaskDirty=true;
 for (TActorIterator<AActor> It(GetWorld());It;++It)
 {
  TInlineComponentArray<UInstancedStaticMeshComponent*> Parts(*It);
  for (auto* C : Parts)
  {
   if (!C->IsRegistered() || !C->GetStaticMesh()) continue;
   // Automatic opt-in is restricted to our authored grass pack. Other assets opt in explicitly.
   if (!C->GetStaticMesh()->GetPathName().Contains(TEXT("/PainterlyGrass/")) && !C->ComponentHasTag(TEXT("AscendCombustible"))) continue;
   FFoliageBinding* Existing=Foliage.FindByPredicate([C](const FFoliageBinding& B){return B.Component==C;});
   if (Existing && Existing->Count==C->GetInstanceCount())
   {
    bool Same=true;
    for (int32 I=0;I<Existing->Count;++I)
    {
     FTransform T;
     if (!C->GetInstanceTransform(I,T,true) || !T.GetLocation().Equals(Existing->Positions[I],1.f)) { Same=false; break; }
    }
    if (Same) continue;
   }
   // Slots 6/7 belong to the opt-in burn material contract. Never resize an existing larger layout.
   bBurnMaskDirty=true;
   if (C->NumCustomDataFloats<8)
   {
    const int32 OldStride=C->NumCustomDataFloats;
    const TArray<float> Previous=C->PerInstanceSMCustomData;
    C->SetNumCustomDataFloats(8);
    for (int32 I=0;I<C->GetInstanceCount();++I) for (int32 J=0;J<OldStride;++J)
     if (Previous.IsValidIndex(I*OldStride+J)) C->SetCustomDataValue(I,J,Previous[I*OldStride+J],false);
   }
   if (!Existing)
   {
    Existing=&Foliage.AddDefaulted_GetRef(); Existing->Component=C;
    if (GetWorld()->GetNetMode()!=NM_DedicatedServer)
     for (int32 Slot=0;Slot<C->GetNumMaterials();++Slot)
      if (auto* Material=C->CreateDynamicMaterialInstance(Slot)) BurnMaterials.Add(Material);
   }
   TMap<FVector,FAscendBurnState> PreviousStates;
   TMap<FVector,FAscendBurnFootprint> PreviousFootprints;
   for(int32 I=0;I<Existing->Positions.Num();++I) PreviousFootprints.Add(Existing->Positions[I],MoveTemp(Existing->Footprints[I]));
   for (int32 I=0;I<Existing->Positions.Num();++I) PreviousStates.Add(Existing->Positions[I],Existing->States[I]);
   Existing->States.Reset(); Existing->Heights.Reset(); Existing->Columns.Reset(); Existing->Bounds=FBox(ForceInit);
   Existing->Footprints.Reset();
   Existing->Count=C->GetInstanceCount(); Existing->Keys.Reset(); Existing->Positions.Reset();
   for (int32 I=0;I<Existing->Count;++I)
   {
    FTransform T; C->GetInstanceTransform(I,T,true); const FVector P=T.GetLocation();
    const FIntVector K=KeyAt(P);
    if (!Cells.Contains(K)) { FCell Cell; Cell.Position=P; Cells.Add(K,Cell); }
    Existing->Keys.Add(K); Existing->Positions.Add(P);
    Existing->States.Add(PreviousStates.FindRef(P));
    Existing->Footprints.Add(PreviousFootprints.Contains(P) ? MoveTemp(PreviousFootprints[P]) : FAscendBurnFootprint());
    const FBox WorldBounds=C->GetStaticMesh()->GetBoundingBox().TransformBy(T);
    const float Height=FMath::Max(0.f,float(WorldBounds.Max.Z-P.Z));
    Existing->Heights.Add(Height);
    Existing->Columns.FindOrAdd(FIntPoint(K.X,K.Y)).Add(I);
    Existing->Bounds+=P; Existing->Bounds+=P+FVector(0,0,Height);
   }
  }
 }
 for (auto& Pair : Cells) Pair.Value.FoliageOwners=0;
 for (const auto& B : Foliage) if (B.Component.IsValid()) for (const auto& K : B.Keys) ++Cells[K].FoliageOwners;
 for (auto& Pair : Cells) if (!Pair.Value.HasFuel()) { Pair.Value.State.Burning=false; ActiveCells.Remove(Pair.Key); }
 UpdateFoliage();
}
void UAscendEnvironmentSubsystem::UpdateFoliage()
{
 TRACE_CPUPROFILER_EVENT_SCOPE(AscendEnvironment_UpdateFoliage);
 for (auto& B : Foliage)
 {
  auto* C=B.Component.Get(); if (!C || C->GetInstanceCount()!=B.Count) continue;
  for (int32 I=0;I<B.Count;++I)
  {
   const FCell* Cell=Cells.Find(B.Keys[I]); if (!Cell) continue;
   const auto& State=B.States[I];
   const float Char=State.Char(), Glow=State.Burning ? 1.f : FMath::Clamp(State.Heat*.2f,0.f,.2f)*Char;
   const int32 Offset=I*C->NumCustomDataFloats;
   if (!C->PerInstanceSMCustomData.IsValidIndex(Offset+7)) continue;
   if (FMath::IsNearlyEqual(C->PerInstanceSMCustomData[Offset+6],Char,.001f) && FMath::IsNearlyEqual(C->PerInstanceSMCustomData[Offset+7],Glow,.001f)) continue;
   // Instance removal can swap indices. Validate before writing and rebuild on the next scan.
   FTransform T; if (!C->GetInstanceTransform(I,T,true) || !T.GetLocation().Equals(B.Positions[I],1.f)) { B.Count=-1; break; }
   C->SetCustomDataValue(I,6,Char,false); C->SetCustomDataValue(I,7,Glow,false); bBurnMaskDirty=true;
  }
  // SetCustomDataValue already queues an incremental instance-data update in UE 5.7.
  // Recreating the proxy here invalidates the entire foliage component every burn step.
 }
}
void UAscendEnvironmentSubsystem::UpdateBurnMask()
{
 TRACE_CPUPROFILER_EVENT_SCOPE(AscendEnvironment_UpdateBurnMask);
 bBurnMaskDirty=false;
 if (GetWorld()->GetNetMode()==NM_DedicatedServer || Foliage.IsEmpty()) return;
 FBox Bounds(ForceInit);
 for (const auto& B:Foliage) if (B.Component.IsValid()) for (const auto& Footprint:B.Footprints)
  for(const auto* Patches:{&Footprint.Patches,&Footprint.GetWindRenderPatches()})
   for(const auto& Polygon:*Patches) for(const auto P:Polygon) Bounds+=FVector(P.X,P.Y,0);
 if (!Bounds.IsValid)
 {
  if(BurnMask) UKismetRenderingLibrary::ClearRenderTarget2D(this,BurnMask,FLinearColor::Transparent);
  return;
 }
 // Stable world-space mapping, rebuilt from persistent CPU state if streamed bounds change.
 const FVector Min=Bounds.Min-FVector(100), Max=Bounds.Max+FVector(100);
 BurnWorldRect=FLinearColor(Min.X,Min.Y,FMath::Max(1.,Max.X-Min.X),FMath::Max(1.,Max.Y-Min.Y));
 if (!BurnMask)
 {
  BurnMask=UKismetRenderingLibrary::CreateRenderTarget2D(this,2048,2048,RTF_RGBA16f,FLinearColor::Transparent);
  if (!BurnMask) return;
  BurnMask->AddressX=TA_Clamp; BurnMask->AddressY=TA_Clamp;
 }
 for (const auto& Material:BurnMaterials) if (Material)
 {
  Material->SetTextureParameterValue(TEXT("BurnWorldMask"),BurnMask);
  Material->SetVectorParameterValue(TEXT("BurnWorldRect"),BurnWorldRect);
 }
 UKismetRenderingLibrary::ClearRenderTarget2D(this,BurnMask,FLinearColor::Transparent);
 UCanvas* Canvas=nullptr; FVector2D Size; FDrawToRenderTargetContext Context;
 UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this,BurnMask,Canvas,Size,Context);
 if (Canvas)
 {
  const FVector2D Scale(Size.X/BurnWorldRect.B,Size.Y/BurnWorldRect.A);
  TArray<FCanvasUVTri> Triangles;
  for (const auto& B:Foliage) if (B.Component.IsValid() && B.Count==B.Component->GetInstanceCount())
   for (int32 I=0;I<B.States.Num();++I)
   {
    const auto& State=B.States[I];
    const float Char=State.Char(), Glow=State.Burning ? 1.f : FMath::Clamp(State.Heat*.2f,0.f,.2f)*Char;
    if (Char<=0 && Glow<=0) continue;
    auto Pixel=[&](FVector2D P){return FVector2D((P.X-BurnWorldRect.R)*Scale.X,(P.Y-BurnWorldRect.G)*Scale.Y);};
    for(const auto* Patches:{&B.Footprints[I].Patches,&B.Footprints[I].GetWindRenderPatches()})
    for(const auto& Polygon:*Patches) for(int32 J=1;J+1<Polygon.Num();++J)
    {
     FCanvasUVTri& T=Triangles.AddDefaulted_GetRef();
     T.V0_Pos=Pixel(Polygon[0]); T.V1_Pos=Pixel(Polygon[J]); T.V2_Pos=Pixel(Polygon[J+1]);
     T.V0_Color=T.V1_Color=T.V2_Color=FLinearColor(Char,Glow,1,1);
    }
   }
    if(!Triangles.IsEmpty())
    {
     FCanvasTriangleItem Item(Triangles,GWhiteTexture); Item.BlendMode=SE_BLEND_Additive; Canvas->DrawItem(Item);
    }
 }
 UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this,Context);
}
void UAscendEnvironmentSubsystem::UpdatePresentation()
{
 const double Now=GetWorld()->GetTimeSeconds();
 for (auto It=Sources.CreateIterator();It;++It) if (It.Value().Expires<=Now) It.RemoveCurrent();
 if (GetWorld()->GetNetMode()==NM_DedicatedServer) return;
 if (!Profile->bEnableNinjaPresentation)
 {
  for(auto& C:Canvases) if(C.Actor.IsValid()) C.Actor->Destroy();
  Canvases.Reset(); NextCanvasRetry=0;
  return;
 }
 struct FGroup { FIntVector Key; bool Smoke; FVector Center; TArray<FAscendSceneFluidSample> Samples; };
 TArray<FGroup> Groups;
 const float Size=FMath::Max(100.f,Profile->PatchSize);
 auto* Camera=UGameplayStatics::GetPlayerCameraManager(this,0);
 const FVector View=Camera ? Camera->GetCameraLocation() : FVector::ZeroVector;
 auto Add=[&](FVector P,bool Smoke,float Radius,float Density,FVector Velocity)
 {
  if (Camera && FVector::DistSquared(P,View)>FMath::Square(FMath::Max(0.f,Profile->MaxEffectDistance))) return;
  const FIntVector K(FMath::FloorToInt(P.X/Size),FMath::FloorToInt(P.Y/Size),FMath::FloorToInt(P.Z/Size));
  auto* G=Groups.FindByPredicate([&](const FGroup& V){return V.Key==K && V.Smoke==Smoke;});
  if (!G) { G=&Groups.AddDefaulted_GetRef(); G->Key=K; G->Smoke=Smoke; G->Center=FVector((K.X+.5f)*Size,(K.Y+.5f)*Size,P.Z); }
  if (G->Samples.Num()<32) G->Samples.Add({P,Velocity,Radius,Density});
 };
 // The grid shares combustion state, but visual sources belong to actual grass roots.
 // Keep a deterministic sample per cell rather than the arbitrary first registered owner.
 TSet<FIntVector> Emitted;
 for (const auto& B : Foliage) if (B.Component.IsValid() && B.Count==B.Component->GetInstanceCount())
  for (int32 I=0;I<B.Keys.Num();++I)
   if (!Emitted.Contains(B.Keys[I]))
    if (B.States[I].Burning)
    {
     Add(B.Positions[I]+FVector(0,0,18),false,GridSize*.32f,.45f,FVector(0,0,120));
     Emitted.Add(B.Keys[I]);
    }
 for (const auto& K : ActiveCells) if (!Emitted.Contains(K))
  if (const FCell* C=Cells.Find(K); C && C->ManualOwners>0 && C->State.Burning)
   Add(C->Position+FVector(0,0,18),false,GridSize*.32f,.45f,FVector(0,0,120));
 for (const auto& Pair : Sources) { const auto& S=Pair.Value; Add(S.Position,S.Type!=EAscendSceneEffect::Fire,S.Radius,S.Density,S.Velocity); }
 Groups.Sort([&](const FGroup& A,const FGroup& B){return FVector::DistSquared(A.Center,View)<FVector::DistSquared(B.Center,View);});
 const int32 Budget=FMath::Clamp(Profile->MaxCanvases,1,16);
 if (Groups.Num()>Budget) Groups.SetNum(Budget);
 for (auto It=Canvases.CreateIterator();It;++It)
 {
  auto* A=It->Actor.Get();
  const bool Needed=Groups.ContainsByPredicate([&](const FGroup& G){return G.Key==It->Key && G.Smoke==It->Smoke;});
  if (!A || (!Needed && (Now-It->LastInput>FMath::Max(0.f,Profile->TailSeconds) || Groups.Num()>=Budget)))
  { if (A) A->Destroy(); It.RemoveCurrent(); }
  else A->Samples.Reset();
 }
 for (const auto& G : Groups)
 {
  FCanvas* C=Canvases.FindByPredicate([&](const FCanvas& V){return V.Key==G.Key && V.Smoke==G.Smoke;});
  if (!C && Canvases.Num()<Budget && Now>=NextCanvasRetry)
  {
   const auto ActorClass=G.Smoke ? Profile->SmokeActorClass.LoadSynchronous() : Profile->FireActorClass.LoadSynchronous();
   if (!ActorClass || ActorClass->HasAnyClassFlags(CLASS_Abstract))
   {
    NextCanvasRetry=Now+5;
    UE_LOG(LogTemp,Warning,TEXT("Environment scene FX Blueprint class unavailable; check DA_Environment FireActorClass/SmokeActorClass."));
    continue;
   }
   auto* A=GetWorld()->SpawnActorDeferred<AAscendSceneFluidActor>(ActorClass,FTransform(G.Center),nullptr,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
   if (!A) continue;
   if (!A->Configure(Profile,G.Smoke))
   {
    A->Destroy(); NextCanvasRetry=Now+5;
    UE_LOG(LogTemp,Warning,TEXT("Environment scene FX assets unavailable; retrying in five seconds. Combustion state is retained."));
    continue;
   }
   A->FinishSpawning(FTransform(G.Center));
   C=&Canvases.AddDefaulted_GetRef(); C->Actor=A; C->Key=G.Key; C->Smoke=G.Smoke;
  }
  if (C && C->Actor.IsValid()) { C->Actor->Samples=G.Samples; C->LastInput=Now; }
 }
}
void UAscendEnvironmentSubsystem::Deinitialize()
{
 Started=false;
 BurnMaterials.Reset(); BurnMask=nullptr;
 for (auto& C : Canvases) if (C.Actor.IsValid()) C.Actor->Destroy();
 Canvases.Reset(); Sources.Reset(); Foliage.Reset(); Cells.Reset(); ManualCells.Reset(); ActiveCells.Reset();
 Super::Deinitialize();
}

