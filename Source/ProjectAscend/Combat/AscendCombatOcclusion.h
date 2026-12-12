#pragma once

#include "CollisionQueryParams.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"

/** Object-type filtering keeps projectiles out; Visibility decides whether a hit is solid cover. */
struct FAscendCombatOcclusion
{
	static bool IsBlocked(UWorld* World, const FVector& Start, const FVector& End,
		const FCollisionObjectQueryParams& ObjectTypes, FCollisionQueryParams Query, FHitResult* OutCover = nullptr)
	{
		if (!World) { return false; }
		for (int32 Skipped = 0; Skipped < 64; ++Skipped)
		{
			FHitResult Hit;
			if (!World->LineTraceSingleByObjectType(Hit, Start, End, ObjectTypes, Query)) { return false; }
			UPrimitiveComponent* Component = Hit.GetComponent();
			if (!Component || Component->GetCollisionResponseToChannel(ECC_Visibility) == ECR_Block)
			{
				if (OutCover) *OutCover = Hit;
				return true;
			}
			// Fluid/NinjaLive trace meshes are queryable WorldStatic surfaces but
			// explicitly ignore Visibility. Ignore only this component and continue
			// so a real wall behind the effect still occludes the target.
			Query.AddIgnoredComponent(Component);
		}
		if (OutCover) OutCover->Location = Start;
		return true; // Conservatively stop on malformed stacks of visual surfaces.
	}
};
