// Effects - port of Jobs_Effects.cs
// Connected component analysis (split detection), particle component IDs, internal bubbles.

#pragma once

#include "CoreMinimal.h"
#include "SlimeTypes.h"

class FSlimeSimulation;
class FSlimeReconstruction;

class FSlimeEffects
{
public:
	TArray<SlimePBF::FComponentBlob> Components;
	TArray<SlimePBF::FBubble> Bubbles;

	void Init();

	// Flood-fill connected components over the density grid, writes Recon.GridID
	void FindConnectedComponents(FSlimeReconstruction& Recon, float Threshold);

	// Assign every particle from visible connectivity. INDEX_NONE preserves core flags for main-body selection.
	void AssignParticleIDs(FSlimeSimulation& Sim, const FSlimeReconstruction& Recon, int32 PlayerControllerIndex);

	// Visible ownership is independent of temporary solver controller IDs during fusion/recall.
	int32 FindVisibleComponentAtPosition(const FVector3f& Position, const FSlimeReconstruction& Recon) const;

	// Bubble lifecycle with Boyle expansion, surface-tension wobble, and soft pop
	void UpdateBubbles(const FSlimeSimulation& Sim, const FSlimeReconstruction& Recon, float BubbleSpeed, float Threshold, uint32 Seed);

	/** Spawn a few bubbles near a sim-space position (e.g. small object embedded in the slime). */
	void SeedBubblesAt(const FVector3f& SimPos, float RestRadius, int32 Count, uint32 Seed);

private:
	TArray<int32> BubblePool;
	TArray<bool> Visited;
	TArray<FIntVector> Stack;
};
