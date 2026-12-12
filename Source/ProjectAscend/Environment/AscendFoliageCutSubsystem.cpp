#include "Environment/AscendFoliageCutSubsystem.h"
#include "Environment/AscendFoliageCutProfile.h"
#include "Environment/AscendBurnFootprint.h"
#include "Combat/AscendMeleeCombatComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "TimerManager.h"
#include "World/SkyCity/AscendSkyCityDungeon.h"

bool UAscendFoliageCutSubsystem::DoesSupportWorldType(EWorldType::Type Type) const
{ return Type==EWorldType::Game || Type==EWorldType::PIE; }

void UAscendFoliageCutSubsystem::EnsureProfile()
{
 if(Profile) return;
 Profile=LoadObject<UAscendFoliageCutProfile>(nullptr,TEXT("/Game/Environment/DA_FoliageCut.DA_FoliageCut"),nullptr,LOAD_NoWarn);
 if(!Profile) Profile=NewObject<UAscendFoliageCutProfile>(this);
}

void UAscendFoliageCutSubsystem::OnWorldBeginPlay(UWorld& World)
{
 Super::OnWorldBeginPlay(World); EnsureProfile(); NextDiscovery=-1.;
 // Generated islands finish BeginPlay before this callback; avoid first-swing index creation.
 World.GetTimerManager().SetTimerForNextTick(this,&UAscendFoliageCutSubsystem::RefreshFoliage);
}

FIntPoint UAscendFoliageCutSubsystem::Key(FVector P) const
{ return FIntPoint(FMath::FloorToInt(P.X/IndexedCellSize),FMath::FloorToInt(P.Y/IndexedCellSize)); }

void UAscendFoliageCutSubsystem::RefreshFoliage()
{
 EnsureProfile();
 bool Changed=Bindings.RemoveAll([](const FBinding& B){return !B.Component.IsValid();})>0;
 const float CellSize=FMath::Max(50.f,Profile->SpatialCellSize);
 Changed|=!FMath::IsNearlyEqual(CellSize,IndexedCellSize); IndexedCellSize=CellSize;
 for(TActorIterator<AActor> It(GetWorld());It;++It)
 {
  TInlineComponentArray<UInstancedStaticMeshComponent*> Components(*It);
  for(auto* C:Components)
  {
   if(!C->IsRegistered() || !C->GetStaticMesh() ||
      (!C->ComponentHasTag(TEXT("SkyCityGrass")) && !C->ComponentHasTag(TEXT("SkyCityReeds")))) continue;
   FBinding* B=Bindings.FindByPredicate([C](const FBinding& Item){return Item.Component==C;});
   if(B && B->Plants.Num()==C->GetInstanceCount() && B->ComponentTransform.Equals(C->GetComponentTransform())) continue;
   if(C->NumCustomDataFloats<=CutDataSlot)
   {
    const int32 OldStride=C->NumCustomDataFloats; const TArray<float> Previous=C->PerInstanceSMCustomData;
    C->SetNumCustomDataFloats(CutDataSlot+1);
    for(int32 I=0;I<C->GetInstanceCount();++I) for(int32 J=0;J<OldStride;++J)
     if(Previous.IsValidIndex(I*OldStride+J)) C->SetCustomDataValue(I,J,Previous[I*OldStride+J],false);
    C->MarkRenderStateDirty();
   }
   if(!B) { B=&Bindings.AddDefaulted_GetRef(); B->Component=C; }
   B->ComponentTransform=C->GetComponentTransform(); B->Plants.Reset(C->GetInstanceCount());
   const FBox MeshBounds=C->GetStaticMesh()->GetBoundingBox();
   for(int32 I=0;I<C->GetInstanceCount();++I)
   {
    FTransform T; C->GetInstanceTransform(I,T,true);
    FPlant& Plant=B->Plants.AddDefaulted_GetRef();
    Plant.Root=T.TransformPosition(FVector(0,0,MeshBounds.Min.Z));
    Plant.Height=FMath::Max(0.f,float(MeshBounds.TransformBy(T).Max.Z-Plant.Root.Z));
   }
   Changed=true;
  }
 }
 if(Changed)
 {
  Columns.Reset();
  for(int32 B=0;B<Bindings.Num();++B) for(int32 I=0;I<Bindings[B].Plants.Num();++I)
   Columns.FindOrAdd(Key(Bindings[B].Plants[I].Root)).Add({B,I});
 }
 NextDiscovery=GetWorld()->GetTimeSeconds()+FMath::Max(.1f,Profile->DiscoveryInterval);
}

bool UAscendFoliageCutSubsystem::TraceGround(AActor* Source,FVector P,float Up,float Down,FHitResult& Hit) const
{
 FCollisionObjectQueryParams Objects; Objects.AddObjectTypesToQuery(ECC_WorldStatic); Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
 FCollisionQueryParams Query(SCENE_QUERY_STAT(FoliageCutGround),true,Source);
 return GetWorld()->LineTraceSingleByObjectType(Hit,P+FVector(0,0,Up),P-FVector(0,0,Down),Objects,Query) && Hit.ImpactNormal.Z>.5f;
}

int32 UAscendFoliageCutSubsystem::CutBladeSweep(AActor* Source,const FTransform& From,const FTransform& To,FVector Extent)
{
 TRACE_CPUPROFILER_EVENT_SCOPE(AscendFoliageCut_Sweep);
 LastCandidateCount=0;
 const auto* Combat=IsValid(Source)?Source->FindComponentByClass<UAscendMeleeCombatComponent>():nullptr;
 if(!Combat || Source->GetWorld()!=GetWorld() || !Combat->CanCutFoliage() || !Source->HasAuthority() || From.ContainsNaN() || To.ContainsNaN() || Extent.ContainsNaN() || Extent.GetMin()<=0 || Extent.GetMax()>1000) return 0;
 EnsureProfile();
 if(FVector::DistSquared(From.GetLocation(),To.GetLocation())>FMath::Square(Profile->MaximumSweepTravel)) return 0;
 if(GetWorld()->GetTimeSeconds()>=NextDiscovery) RefreshFoliage();
 FVector Feet=Source->GetActorLocation();
 if(const auto* Character=Cast<ACharacter>(Source)) Feet.Z-=Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
 FHitResult Ground;
 if(!TraceGround(Source,Feet,Profile->GroundContactTolerance,Profile->MaximumFeetGroundDistance,Ground) ||
    Feet.Z-Ground.ImpactPoint.Z>Profile->MaximumFeetGroundDistance) return 0;
 const double GroundZ=Ground.ImpactPoint.Z;
 if(FMath::Max(From.GetLocation().Z,To.GetLocation().Z)-GroundZ>Profile->MaximumBladeGroundHeight ||
    FVector::DistSquaredXY(From.GetLocation(),Feet)>FMath::Square(Profile->MaximumReach) ||
    FVector::DistSquaredXY(To.GetLocation(),Feet)>FMath::Square(Profile->MaximumReach)) return 0;

 const float Angle=From.GetRotation().AngularDistance(To.GetRotation());
 const float Travel=FVector::Distance(From.GetLocation(),To.GetLocation())+Angle*Extent.Size();
 const int32 Steps=FMath::Clamp(FMath::CeilToInt(Travel/FMath::Max(1.f,Profile->SweepSampleSpacing)),1,128);
 TArray<FAscendBurnFootprint::FPolygon> Polygons; FBox2D Bounds(ForceInit);
 // Consecutive projected poses form a continuous strip, including rotating blade tips.
 TArray<FVector2D> Previous;
 for(int32 Step=0;Step<=Steps;++Step)
 {
  const float A=float(Step)/Steps;
  const FTransform Pose(FQuat::Slerp(From.GetRotation(),To.GetRotation(),A),FMath::Lerp(From.GetLocation(),To.GetLocation(),A));
  TArray<FVector2D> Corners;
  for(int32 Z:{-1,1}) for(int32 Y:{-1,1}) for(int32 X:{-1,1})
  { const FVector P=Pose.TransformPosition(FVector(X*Extent.X,Y*Extent.Y,Z*Extent.Z)); Corners.Add(FVector2D(P.X,P.Y)); Bounds+=Corners.Last(); }
  TArray<FVector2D> Strip=Corners; Strip.Append(Previous); Previous=MoveTemp(Corners);
  auto Polygon=FAscendBurnFootprint::Hull(MoveTemp(Strip)); if(!Polygon.IsEmpty()) Polygons.Add(MoveTemp(Polygon));
 }
 if(Polygons.IsEmpty()) return 0;
 auto Covered=[&](FVector Root)
 {
  for(const auto& P:Polygons)
  {
   bool Inside=true;
   for(int32 I=0;I<P.Num();++I) if(FAscendBurnFootprint::Side(P[I],P[(I+1)%P.Num()],FVector2D(Root.X,Root.Y))<-.01) { Inside=false;break; }
   if(Inside) return true;
  }
  return false;
 };
 TMap<AAscendSkyCityDungeon*,int32> SourceRooms;
 FAscendFoliageCutBurst Burst; Burst.Source=Source;
 Burst.Direction=(To.GetLocation()-From.GetLocation()).GetSafeNormal();
 if(Burst.Direction.IsNearlyZero()) Burst.Direction=Source->GetActorForwardVector();
 TSet<UInstancedStaticMeshComponent*> Dirty;
 const FIntPoint Min=Key(FVector(Bounds.Min,0)),Max=Key(FVector(Bounds.Max,0));
 for(int32 Y=Min.Y;Y<=Max.Y;++Y) for(int32 X=Min.X;X<=Max.X;++X)
 {
  const auto* References=Columns.Find(FIntPoint(X,Y)); if(!References) continue;
  for(const auto& Ref:*References)
  {
   ++LastCandidateCount;
   FBinding& Binding=Bindings[Ref.Binding]; auto* C=Binding.Component.Get();
   if(!C || C->GetInstanceCount()!=Binding.Plants.Num()) continue;
   const int32 Offset=Ref.Instance*C->NumCustomDataFloats;
   if(!C->PerInstanceSMCustomData.IsValidIndex(Offset+CutDataSlot) || C->PerInstanceSMCustomData[Offset+CutDataSlot]>0) continue;
   const auto& Plant=Binding.Plants[Ref.Instance]; const FVector Root=Plant.Root;
   if(!Covered(Root) || FVector::DistSquaredXY(Root,Feet)>FMath::Square(Profile->MaximumReach) ||
      FMath::Abs(Root.Z-GroundZ)>Profile->MaximumGroundHeightDifference) continue;
   if(auto* Dungeon=Cast<AAscendSkyCityDungeon>(C->GetOwner()))
   {
    int32* RoomIndex=SourceRooms.Find(Dungeon);
    if(!RoomIndex)
    {
     int32 Found=INDEX_NONE; double Best=Profile->MaximumGroundHeightDifference;
     for(int32 I=0;I<Dungeon->Rooms.Num();++I)
     {
      const auto& R=Dungeon->Rooms[I]; const FVector2D P(FVector2D(Feet-Dungeon->GetActorLocation())-R.PlanarCenter);
      if(!FAscendSkyCityLayout::ContainsPoint(R,P)) continue;
      const double Difference=FMath::Abs(Dungeon->GetRoomSurfaceLocation(R.Id,P).Z-GroundZ);
      if(Difference<=Best) { Found=I;Best=Difference; }
     }
     RoomIndex=&SourceRooms.Add(Dungeon,Found);
    }
    if(!Dungeon->Rooms.IsValidIndex(*RoomIndex)) continue;
    const auto& R=Dungeon->Rooms[*RoomIndex]; const FVector2D P(FVector2D(Root-Dungeon->GetActorLocation())-R.PlanarCenter);
    if(!FAscendSkyCityLayout::ContainsPoint(R,P) || FMath::Abs(Dungeon->GetRoomSurfaceLocation(R.Id,P).Z-Root.Z)>Profile->GroundContactTolerance) continue;
   }
   FHitResult PlantGround;
   if(!TraceGround(Source,Root,Profile->GroundContactTolerance,Profile->GroundContactTolerance,PlantGround) ||
      FMath::Abs(PlantGround.ImpactPoint.Z-Root.Z)>Profile->GroundContactTolerance) continue;
   FCollisionObjectQueryParams Objects; Objects.AddObjectTypesToQuery(ECC_WorldStatic);Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
   FCollisionQueryParams Query(SCENE_QUERY_STAT(FoliageCutOcclusion),true,Source);
   Query.AddIgnoredComponent(C);
   if(GetWorld()->LineTraceTestByObjectType(Ground.ImpactPoint+FVector(0,0,Profile->OcclusionHeight),PlantGround.ImpactPoint+FVector(0,0,Profile->OcclusionHeight),Objects,Query)) continue;
   C->SetCustomDataValue(Ref.Instance,CutDataSlot,1.f-FMath::Clamp(Profile->RemainingHeightFraction,.05f,.95f),false);
   Dirty.Add(C); ++Burst.CutCount;
   Burst.Position+=Root+FVector(0,0,Plant.Height*FMath::Clamp(Profile->RemainingHeightFraction,.05f,.95f));
   Burst.CharAmount+=C->PerInstanceSMCustomData.IsValidIndex(Offset+6)?FMath::Clamp(C->PerInstanceSMCustomData[Offset+6],0.f,1.f):0.f;
  }
 }
 for(auto* C:Dirty) C->MarkRenderStateDirty();
 if(Burst.CutCount>0)
 {
  Burst.Position/=Burst.CutCount; Burst.CharAmount/=Burst.CutCount; TotalCutCount+=Burst.CutCount;
  OnFoliageCut.Broadcast(Burst);
 }
 return Burst.CutCount;
}

void UAscendFoliageCutSubsystem::Deinitialize()
{ OnFoliageCut.Clear(); Bindings.Reset(); Columns.Reset(); Super::Deinitialize(); }
