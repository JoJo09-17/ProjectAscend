#include "World/SkyCity/AscendSkyCityParticleSurface.h"

#include "Engine/Texture2D.h"
#include "TextureResource.h"
#include "World/SkyCity/AscendSkyCityComposition.h"

namespace SkyParticleSurface
{
double Cross(const FVector2D& A, const FVector2D& B) { return A.X * B.Y - A.Y * B.X; }
}

FVector2D FAscendSkyCityParticleSurfaceBuilder::PixelWorldPosition(const FAscendSkyParticleSurface& Surface, int32 X, int32 Y)
{
	const FVector2D PixelSize = Surface.GetPixelSize();
	return FVector2D(Surface.Origin.X, Surface.Origin.Y) + FVector2D((X + .5) * PixelSize.X, (Y + .5) * PixelSize.Y);
}

bool FAscendSkyCityParticleSurfaceBuilder::Rasterize(const TArray<FVector>& Vertices, const TArray<int32>& Indices,
	const FAscendSkyRoom& Room, const FVector& DungeonOrigin,
	FAscendSkyParticleSurface& OutSurface, TArray<FVector4f>& OutPixels, int32 Resolution)
{
	OutSurface = FAscendSkyParticleSurface();
	OutPixels.Reset();
	if (Vertices.IsEmpty() || Indices.Num() < 3 || Indices.Num() % 3 != 0 || Resolution < 8 || Resolution > 1024)
	{ return false; }

	FBox2D Bounds(ForceInit);
	for (int32 Index : Indices)
	{
		if (!Vertices.IsValidIndex(Index) || Vertices[Index].ContainsNaN()) { return false; }
		Bounds += FVector2D(Vertices[Index].X, Vertices[Index].Y);
	}
	if (Bounds.GetSize().X < UE_DOUBLE_SMALL_NUMBER || Bounds.GetSize().Y < UE_DOUBLE_SMALL_NUMBER) { return false; }
	// One empty texel on each side prevents a clamped sample from extending the island into the void.
	const FVector2D Padding = Bounds.GetSize() / (Resolution - 2);
	Bounds.Min -= Padding;
	Bounds.Max += Padding;
	OutSurface.Origin = DungeonOrigin + FVector(Bounds.Min.X, Bounds.Min.Y, Room.Elevation);
	OutSurface.Size = Bounds.GetSize();
	OutSurface.Resolution = Resolution;
	OutSurface.RoomId = Room.Id;
	OutSurface.FloorIndex = Room.FloorIndex;
	OutPixels.Init(FVector4f(NoSurfaceHeight, NoSurfaceHeight, 0.f, 0.f), Resolution * Resolution);
	const FVector2D PixelSize = OutSurface.GetPixelSize();
	bool bCovered = false;

	for (int32 I = 0; I < Indices.Num(); I += 3)
	{
		const FVector& A = Vertices[Indices[I]];
		const FVector& B = Vertices[Indices[I + 1]];
		const FVector& C = Vertices[Indices[I + 2]];
		const FVector2D A2(A.X, A.Y), B2(B.X, B.Y), C2(C.X, C.Y);
		const double Area = SkyParticleSurface::Cross(B2 - A2, C2 - A2);
		if (FMath::Abs(Area) < UE_DOUBLE_SMALL_NUMBER) { continue; }
		const FVector2D TriMin(FMath::Min3(A.X, B.X, C.X), FMath::Min3(A.Y, B.Y, C.Y));
		const FVector2D TriMax(FMath::Max3(A.X, B.X, C.X), FMath::Max3(A.Y, B.Y, C.Y));
		const int32 MinX = FMath::Clamp(FMath::CeilToInt((TriMin.X - Bounds.Min.X) / PixelSize.X - .5), 0, Resolution - 1);
		const int32 MinY = FMath::Clamp(FMath::CeilToInt((TriMin.Y - Bounds.Min.Y) / PixelSize.Y - .5), 0, Resolution - 1);
		const int32 MaxX = FMath::Clamp(FMath::FloorToInt((TriMax.X - Bounds.Min.X) / PixelSize.X - .5), 0, Resolution - 1);
		const int32 MaxY = FMath::Clamp(FMath::FloorToInt((TriMax.Y - Bounds.Min.Y) / PixelSize.Y - .5), 0, Resolution - 1);
		// Linear interpolation of these distances reproduces the polygon clipped by AddTop.
		// Sampling the analytical field at a pixel would disagree with that actual water mesh.
		const double DA = Room.bWaterGarden ? FAscendSkyCityComposition::WaterDistance(Room, A2 - Room.PlanarCenter) : 1.;
		const double DB = Room.bWaterGarden ? FAscendSkyCityComposition::WaterDistance(Room, B2 - Room.PlanarCenter) : 1.;
		const double DC = Room.bWaterGarden ? FAscendSkyCityComposition::WaterDistance(Room, C2 - Room.PlanarCenter) : 1.;
		for (int32 Y = MinY; Y <= MaxY; ++Y)
		{
			for (int32 X = MinX; X <= MaxX; ++X)
			{
				const FVector2D P = Bounds.Min + FVector2D((X + .5) * PixelSize.X, (Y + .5) * PixelSize.Y);
				const double WA = SkyParticleSurface::Cross(B2 - P, C2 - P) / Area;
				const double WB = SkyParticleSurface::Cross(C2 - P, A2 - P) / Area;
				const double WC = 1. - WA - WB;
				if (WA < -1.e-9 || WB < -1.e-9 || WC < -1.e-9) { continue; }
				const float Height = static_cast<float>(WA * A.Z + WB * B.Z + WC * C.Z - Room.Elevation);
				FVector4f& Pixel = OutPixels[Y * Resolution + X];
				// Top-most source triangle wins if future authored terraces overlap in XY.
				if (Pixel.Z > .5f && Pixel.X > Height) { continue; }
				const bool bWater = Room.bWaterGarden && WA * DA + WB * DB + WC * DC <= 0.;
				Pixel = FVector4f(Height, bWater ? Room.WaterLevel : NoSurfaceHeight, 1.f, 0.f);
				bCovered = true;
			}
		}
	}
	if (!bCovered) { OutSurface = FAscendSkyParticleSurface(); OutPixels.Reset(); }
	return bCovered;
}

bool FAscendSkyCityParticleSurfaceBuilder::Build(UObject* Owner, const TArray<FVector>& Vertices, const TArray<int32>& Indices,
	const FAscendSkyRoom& Room, const FVector& DungeonOrigin, FAscendSkyParticleSurface& OutSurface, int32 Resolution)
{
	TArray<FVector4f> Pixels;
	if (!Owner || !Rasterize(Vertices, Indices, Room, DungeonOrigin, OutSurface, Pixels, Resolution)) { return false; }
	static_assert(sizeof(FVector4f) == sizeof(float) * 4, "Particle surface requires packed RGBA32F pixels");
	UTexture2D* Texture = UTexture2D::CreateTransient(Resolution, Resolution, PF_A32B32G32R32F);
	if (!Texture) { OutSurface = FAscendSkyParticleSurface(); return false; }
	FTexture2DMipMap& Mip = Texture->GetPlatformData()->Mips[0];
	void* Destination = Mip.BulkData.Lock(LOCK_READ_WRITE);
	FMemory::Memcpy(Destination, Pixels.GetData(), Pixels.Num() * sizeof(FVector4f));
	Mip.BulkData.Unlock();
	Texture->Rename(nullptr, Owner, REN_DontCreateRedirectors | REN_DoNotDirty);
	Texture->SetFlags(RF_Transient | RF_DuplicateTransient);
	Texture->SRGB = false;
	Texture->Filter = TF_Nearest;
	Texture->AddressX = TA_Clamp;
	Texture->AddressY = TA_Clamp;
	Texture->NeverStream = true;
	Texture->UpdateResource();
	OutSurface.Texture = Texture;
	return true;
}

bool FAscendSkyCityParticleSurfaceBuilder::SampleNearest(const FAscendSkyParticleSurface& Surface, TConstArrayView<FVector4f> Pixels,
	const FVector2D& WorldXY, FVector4f& OutSample)
{
	OutSample = FVector4f(NoSurfaceHeight, NoSurfaceHeight, 0.f, 0.f);
	if (Surface.Resolution < 1 || Surface.Size.X <= 0. || Surface.Size.Y <= 0. || Pixels.Num() != Surface.Resolution * Surface.Resolution) { return false; }
	const FVector2D UV = (WorldXY - FVector2D(Surface.Origin.X, Surface.Origin.Y)) / Surface.Size;
	if (UV.X < 0. || UV.Y < 0. || UV.X >= 1. || UV.Y >= 1.) { return false; }
	const int32 X = FMath::Min(FMath::FloorToInt(UV.X * Surface.Resolution), Surface.Resolution - 1);
	const int32 Y = FMath::Min(FMath::FloorToInt(UV.Y * Surface.Resolution), Surface.Resolution - 1);
	OutSample = Pixels[Y * Surface.Resolution + X];
	return OutSample.Z > .5f;
}
