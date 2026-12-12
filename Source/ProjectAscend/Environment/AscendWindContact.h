#pragma once
#include "AscendWindTypes.h"
#include "Environment/AscendBurnFootprint.h"

/** Geometry of MotorWeight in WindField.usf, including its clamped motion projection. */
struct FAscendWindContact
{
 FAscendWindMotorGPU Motor;
 FVector Current, Previous, Segment;
 FBox Bounds = FBox(ForceInit);
 FAscendBurnFootprint::FPolygon Polygon;
 explicit FAscendWindContact(const FAscendWindMotorGPU& M) : Motor(M)
 {
  Current=FVector(M.PositionRadius.X,M.PositionRadius.Y,M.PositionRadius.Z);
  Previous=M.ShapeAndFalloff.Z>.5f ? FVector(M.AxisX.W,M.AxisY.W,M.AxisZ.W) : Current;
  Segment=Current-Previous;
  for (const FVector& Center : {Previous,Current})
  {
   if (M.ShapeAndFalloff.X<.5f)
   {
    const double R=FMath::Max(1.f,M.PositionRadius.W);
    Bounds+=FBox(Center-FVector(R),Center+FVector(R));
    for(int32 I=0;I<64;++I)
    { const double A=2*PI*I/64; Polygon.Add(FVector2D(Center.X+R*FMath::Cos(A),Center.Y+R*FMath::Sin(A))); }
   }
   else
   {
    for(int32 X:{-1,1}) for(int32 Y:{-1,1}) for(int32 Z:{-1,1})
    {
     const FVector P=Center+Axis(0)*X*Extent(0)+Axis(1)*Y*Extent(1)+Axis(2)*Z*Extent(2);
     Bounds+=P; Polygon.Add(FVector2D(P.X,P.Y));
    }
   }
  }
  Polygon=FAscendBurnFootprint::Hull(MoveTemp(Polygon));
 }
 FVector Axis(int32 I) const
 { const auto& V=I==0 ? Motor.AxisX : I==1 ? Motor.AxisY : Motor.AxisZ;return FVector(V.X,V.Y,V.Z); }
 double Extent(int32 I) const { return FMath::Max(1.f,Motor.BoxExtentType[I]); }
 bool IntersectsStem(FVector Root,float Height) const
 {
  // The nearest point on the motion segment is affine in stalk height within
  // three intervals (before, on and after the segment). Test each exactly.
  const FVector Stem(0,0,Height);
  const double Den=FMath::Max(Segment.SizeSquared(),1.e-5);
  const double A=FVector::DotProduct(Root-Previous,Segment)/Den;
  const double B=FVector::DotProduct(Stem,Segment)/Den;
  TArray<double,TInlineAllocator<4>> Cuts;Cuts.Add(0);Cuts.Add(1);
  if(FMath::Abs(B)>SMALL_NUMBER)
   for(double T:{-A/B,(1-A)/B}) if(T>0 && T<1) Cuts.Add(T);
  Cuts.Sort();
  auto Delta=[&](double T) { return Root+Stem*T-(Previous+Segment*FMath::Clamp(A+B*T,0.,1.)); };
  for(int32 I=1;I<Cuts.Num();++I)
  {
   const FVector D=Delta(Cuts[I-1]),V=Delta(Cuts[I])-D;
   if(Motor.ShapeAndFalloff.X<.5f)
   {
    const double T=FMath::Clamp(-FVector::DotProduct(D,V)/FMath::Max(V.SizeSquared(),1.e-12),0.,1.);
    if((D+V*T).SizeSquared()<FMath::Square(FMath::Max(1.f,Motor.PositionRadius.W))) return true;
   }
   else
   {
    double Enter=0,Exit=1;
    for(int32 J=0;J<3 && Enter<=Exit;++J)
    {
     const double P=FVector::DotProduct(D,Axis(J)),Q=FVector::DotProduct(V,Axis(J)),E=Extent(J);
     if(FMath::Abs(Q)<SMALL_NUMBER) { if(FMath::Abs(P)>=E) Exit=-1; }
     else { const double L=(-E-P)/Q,H=(E-P)/Q;Enter=FMath::Max(Enter,FMath::Min(L,H));Exit=FMath::Min(Exit,FMath::Max(L,H)); }
    }
    if(Enter<=Exit) return true;
   }
  }
  return false;
 }
};
