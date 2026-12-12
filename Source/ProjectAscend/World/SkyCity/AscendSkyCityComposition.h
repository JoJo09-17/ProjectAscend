#pragma once
#include "World/SkyCity/AscendSkyCityLayout.h"

/** Shared deterministic geometry field for rendering, dressing, collision and navigation. */
struct PROJECTASCEND_API FAscendSkyCityComposition
{
	static void Generate(const UAscendSkyCityConfig& Config,TArray<FAscendSkyRoom>& Rooms,int32 Seed);
	static double SegmentDistance(FVector2D P,FVector2D A,FVector2D B);
	static FVector2D Boundary(const FAscendSkyRoom& Room,FVector2D Direction);
	static double PathDistance(const FAscendSkyRoom& Room,FVector2D P);
	static double PondDistance(const FAscendSkyRoom& Room,FVector2D P);
	static double WaterDistance(const FAscendSkyRoom& Room,FVector2D P);
	static bool DeepWater(const FAscendSkyRoom& Room,FVector2D P,float Margin=0);
	static float Height(const FAscendSkyRoom& Room,FVector2D P);
	static FVector Normal(const FAscendSkyRoom& Room,FVector2D P);
	static bool OnRoute(const FAscendSkyRoom& Room,FVector2D P,float Width);
	static FVector2D SceneryPoint(const FAscendSkyRoom& Room,FRandomStream& Random,int32 Index,float Spread);
};
