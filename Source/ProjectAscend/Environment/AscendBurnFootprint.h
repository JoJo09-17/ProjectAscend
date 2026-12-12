#pragma once
#include "CoreMinimal.h"

// Persistent, non-overlapping convex patches in world XY. Adding the same swing
// again does not grow the history or multiply its material contribution.
struct FAscendBurnFootprint
{
 using FPolygon = TArray<FVector2D>;
 TArray<FPolygon> Patches;
 // Dense wind sweeps need bounded storage: repeated curved unions can otherwise
 // fragment indefinitely. Each local tile is at most 3.125 cm wide.
 TArray<FPolygon> WindPatches;
 bool bWindFull=false;
 mutable TArray<FPolygon> WindRenderPatches;
 mutable bool bWindRenderDirty=true;
 const TArray<FPolygon>& GetWindRenderPatches() const
 {
  if(!bWindRenderDirty) return WindRenderPatches;
  bWindRenderDirty=false;WindRenderPatches.Reset();
  if(bWindFull || WindPatches.Num()!=256) {WindRenderPatches=WindPatches;return WindRenderPatches;}
  // Merge only completely covered tiles. Boundary polygons remain unchanged.
  constexpr double Step=50./16;
  bool Used[256]={};
  auto Full=[&](int32 I){return !Used[I] && Area(WindPatches[I])>=Step*Step-.001;};
  for(int32 Y=0;Y<16;++Y) for(int32 X=0;X<16;++X)
  {
   const int32 I=Y*16+X;if(Used[I] || WindPatches[I].IsEmpty()) continue;
   if(!Full(I)) {WindRenderPatches.Add(WindPatches[I]);continue;}
   int32 W=1,H=1;
   while(X+W<16 && Full(I+W)) ++W;
   while(Y+H<16)
   {
    bool Row=true;for(int32 J=0;J<W;++J) Row &= Full((Y+H)*16+X+J);
    if(!Row) break;++H;
   }
   for(int32 DY=0;DY<H;++DY) for(int32 DX=0;DX<W;++DX) Used[(Y+DY)*16+X+DX]=true;
   FBox2D Bounds(ForceInit);for(auto P:WindPatches[I]) Bounds+=P;
   const FVector2D A=Bounds.Min;
   WindRenderPatches.Add({A,A+FVector2D(W*Step,0),A+FVector2D(W*Step,H*Step),A+FVector2D(0,H*Step)});
  }
  return WindRenderPatches;
 }
 static double Side(FVector2D A,FVector2D B,FVector2D P) { return (B.X-A.X)*(P.Y-A.Y)-(B.Y-A.Y)*(P.X-A.X); }
 static double Area(const FPolygon& P)
 {
  double Sum=0; for(int32 I=1;I+1<P.Num();++I) Sum+=Side(P[0],P[I],P[I+1]); return FMath::Abs(Sum)*.5;
 }
 static FPolygon Clip(const FPolygon& P,FVector2D A,FVector2D B,bool Inside=true)
 {
  FPolygon Out; if(P.IsEmpty()) return Out;
  FVector2D Previous=P.Last(); double D0=Side(A,B,Previous)*(Inside?1:-1);
  for(const auto Current:P)
  {
   const double D1=Side(A,B,Current)*(Inside?1:-1);
   if((D0>=0)!=(D1>=0)) Out.Add(FMath::Lerp(Previous,Current,D0/(D0-D1)));
   if(D1>=0) Out.Add(Current);
   Previous=Current; D0=D1;
  }
  if(Out.Num()<3 || Area(Out)<.001) Out.Reset();
  return Out;
 }
 static FPolygon Hull(FPolygon Points)
 {
  Points.Sort([](auto A,auto B){return A.X==B.X ? A.Y<B.Y : A.X<B.X;});
  FPolygon Out;
  for(const auto P:Points) { while(Out.Num()>1 && Side(Out[Out.Num()-2],Out.Last(),P)<=0) Out.Pop(); Out.Add(P); }
  const int32 Lower=Out.Num();
  for(int32 I=Points.Num()-2;I>=0;--I) { while(Out.Num()>Lower && Side(Out[Out.Num()-2],Out.Last(),Points[I])<=0) Out.Pop(); Out.Add(Points[I]); }
  if(!Out.IsEmpty()) Out.Pop();
  if(Out.Num()<3 || Area(Out)<.001) Out.Reset();
  return Out;
 }
 bool bDenseHistory=false;
 // Keep ordinary contacts exact. Bound intermediate fragments as well as stored history.
 static constexpr int32 ExactPatchLimit=32;
 bool TryAddExact(FPolygon Polygon)
 {
  if(Polygon.Num()<3 || Area(Polygon)<.001) return true;
  if(Polygon.Num()>64) return false;
  TArray<FPolygon> Pending; Pending.Add(MoveTemp(Polygon));
  for(const auto& Existing:Patches)
  {
   TArray<FPolygon> Next;
   for(auto& Piece:Pending)
   {
    auto Intersection=Piece;
    for(int32 I=0;I<Existing.Num() && !Intersection.IsEmpty();++I)
     Intersection=Clip(Intersection,Existing[I],Existing[(I+1)%Existing.Num()]);
    // Disjoint polygons must pass through unchanged; splitting them along every
    // distant edge creates an exponential number of irrelevant fragments.
    if(Intersection.IsEmpty())
    {
     Next.Add(MoveTemp(Piece));
     if(Next.Num()>ExactPatchLimit) return false;
     continue;
    }
    for(int32 I=0;I<Existing.Num() && !Piece.IsEmpty();++I)
    {
     auto Outside=Clip(Piece,Existing[I],Existing[(I+1)%Existing.Num()],false);
     if(!Outside.IsEmpty())
     {
      if(Outside.Num()>64) return false;
      Next.Add(MoveTemp(Outside));
      if(Next.Num()>ExactPatchLimit) return false;
     }
     Piece=Clip(Piece,Existing[I],Existing[(I+1)%Existing.Num()]);
    }
   }
   Pending=MoveTemp(Next); if(Pending.IsEmpty()) return true;
  }
  if(Patches.Num()+Pending.Num()>ExactPatchLimit) return false;
  Patches.Append(MoveTemp(Pending));
  return true;
 }
 void AddAtRoot(const TArray<FPolygon>& Shapes,FVector Root)
 {
  // The old root stamp is only a local support bound now; it never expands the attack.
  const FPolygon Support={{Root.X-25,Root.Y-25},{Root.X+25,Root.Y-25},{Root.X+25,Root.Y+25},{Root.X-25,Root.Y+25}};
  for(auto Shape:Shapes)
  {
   for(int32 I=0;I<4 && !Shape.IsEmpty();++I) Shape=Clip(Shape,Support[I],Support[(I+1)%4]);
   if(Shape.IsEmpty()) continue;
   if(!bDenseHistory && TryAddExact(Shape)) continue;
   if(!bDenseHistory)
   {
    AddWindAtRoot(Patches,Root);
    Patches.Empty();
    bDenseHistory=true;
   }
   AddWindAtRoot({MoveTemp(Shape)},Root);
  }
 }
 void AddWindAtRoot(const TArray<FPolygon>& Shapes,FVector Root)
 {
  if(bWindFull) return;
  constexpr int32 N=16;
  constexpr double Step=50./N;
  const FVector2D Min(Root.X-25,Root.Y-25);
  auto Rect=[](FVector2D A,double Size) -> FPolygon {return {A,A+FVector2D(Size,0),A+FVector2D(Size,Size),A+FVector2D(0,Size)};};
  const auto Support=Rect(Min,50);
  for(auto Shape:Shapes)
  {
   for(int32 I=0;I<4 && !Shape.IsEmpty();++I) Shape=Clip(Shape,Support[I],Support[(I+1)%4]);
   if(Shape.IsEmpty()) continue;
   if(Area(Shape)>=2499.99) { WindPatches={Support};bWindFull=true;bWindRenderDirty=true;return; }
   if(WindPatches.IsEmpty()) WindPatches.SetNum(N*N);
   FBox2D Bounds(ForceInit);for(auto P:Shape) Bounds+=P;
   const int32 X0=FMath::Clamp(FMath::FloorToInt((Bounds.Min.X-Min.X)/Step),0,N-1),X1=FMath::Clamp(FMath::FloorToInt((Bounds.Max.X-Min.X)/Step),0,N-1);
   const int32 Y0=FMath::Clamp(FMath::FloorToInt((Bounds.Min.Y-Min.Y)/Step),0,N-1),Y1=FMath::Clamp(FMath::FloorToInt((Bounds.Max.Y-Min.Y)/Step),0,N-1);
   for(int32 Y=Y0;Y<=Y1;++Y) for(int32 X=X0;X<=X1;++X)
   {
    auto& Patch=WindPatches[Y*N+X];
    if(Area(Patch)>=Step*Step-.001) continue;
    const auto Tile=Rect(Min+FVector2D(X*Step,Y*Step),Step);
    auto Part=Shape;
    for(int32 I=0;I<4 && !Part.IsEmpty();++I) Part=Clip(Part,Tile[I],Tile[(I+1)%4]);
    if(Part.IsEmpty()) continue;
    Part.Append(Patch);Patch=Hull(MoveTemp(Part));bWindRenderDirty=true;
    // Approximation is confined to one tile, including long repeated attacks.
    if(Patch.Num()>16) Patch=Tile;
   }
  }
 }
};
