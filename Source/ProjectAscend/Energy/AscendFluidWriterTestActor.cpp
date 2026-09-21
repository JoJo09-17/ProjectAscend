#include "Energy/AscendFluidWriterTestActor.h"

#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "NiagaraComponent.h"
#include "NiagaraEmitter.h"
#include "NiagaraSystem.h"

namespace
{
	/**
	 * `ascend.FluidWriter.Spawn <systemPath> [x y z]` — spawn a capture writer in the running world.
	 *
	 * Script cannot spawn an actor into PIE (the editor-level spawn helpers act on the editor world),
	 * so this console command is how a capture system gets exercised without placement in a level.
	 * It records the spawn so a test can measure the render target afterwards.
	 */
	AAscendFluidWriterTestActor* GLastSpawnedWriter = nullptr;

	FAutoConsoleCommandWithWorldAndArgs GSpawnFluidWriter(
		TEXT("ascend.FluidWriter.Spawn"),
		TEXT("Spawn an AAscendFluidWriterTestActor. Usage: ascend.FluidWriter.Spawn <system> [x y z]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(
			[](const TArray<FString>& Args, UWorld* World)
			{
				if (!World || Args.Num() == 0)
				{
					UE_LOG(LogTemp, Warning, TEXT("[FluidWriter] usage: ascend.FluidWriter.Spawn <system> [x y z]"));
					return;
				}
				UNiagaraSystem* System = LoadObject<UNiagaraSystem>(nullptr, *Args[0]);
				if (!System)
				{
					UE_LOG(LogTemp, Warning, TEXT("[FluidWriter] system not found: %s"), *Args[0]);
					return;
				}
				FVector Location(2090.f, 2250.f, 230.f);
				if (Args.Num() >= 4)
				{
					Location = FVector(FCString::Atof(*Args[1]), FCString::Atof(*Args[2]), FCString::Atof(*Args[3]));
				}
				FActorSpawnParameters Params;
				Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				AAscendFluidWriterTestActor* Writer = World->SpawnActor<AAscendFluidWriterTestActor>(
					AAscendFluidWriterTestActor::StaticClass(), Location, FRotator::ZeroRotator, Params);
				if (!Writer)
				{
					UE_LOG(LogTemp, Warning, TEXT("[FluidWriter] spawn failed."));
					return;
				}
				Writer->System = System;
				Writer->ApplyParameters();
				GLastSpawnedWriter = Writer;
				UE_LOG(LogTemp, Display, TEXT("[FluidWriter] spawned %s with %s at %s"),
					*Writer->GetName(), *System->GetName(), *Location.ToString());
			}));
}

AAscendFluidWriterTestActor::AAscendFluidWriterTestActor()
{
	PrimaryActorTick.bCanEverTick = false;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Capture = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Capture"));
	Capture->SetupAttachment(Root);
	// Parameters must be in place before the first tick: the capture modules read them at spawn.
	Capture->SetAutoActivate(false);
}

UTextureRenderTarget2D* AAscendFluidWriterTestActor::GetActiveRenderTarget() const
{
	if (RenderTarget)
	{
		return RenderTarget;
	}
	return RuntimeRenderTarget;
}

void AAscendFluidWriterTestActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (Capture && System)
	{
		Capture->SetAsset(System);
	}
}

void AAscendFluidWriterTestActor::BeginPlay()
{
	Super::BeginPlay();
	ApplyParameters();
}

void AAscendFluidWriterTestActor::ApplyParameters()
{
	if (!Capture)
	{
		return;
	}
	if (System)
	{
		Capture->SetAsset(System);
	}
	UTextureRenderTarget2D* Target = GetActiveRenderTarget();
	if (!Target)
	{
		// A test actor has to work without a hand-made asset, so it makes its own target.
		Target = NewObject<UTextureRenderTarget2D>(this, TEXT("RuntimeRenderTarget"));
		Target->RenderTargetFormat = RTF_RGBA16f;
		Target->ClearColor = FLinearColor::Transparent;
		Target->InitAutoFormat(256, 256);
		Target->UpdateResourceImmediate(true);
		RuntimeRenderTarget = Target;
	}
	if (!Target)
	{
		return;
	}

	// Every parameter the capture system reads is host-supplied; a missing one silently writes
	// nothing, which is exactly the failure this actor exists to rule out.
	Capture->SetVariableTextureRenderTarget(TEXT("TextureRenderTarget"), Target);
	Capture->SetVariableVec2(TEXT("WorldGridExtents"), WorldGridExtents);
	Capture->SetVariableInt(TEXT("NumCellsX"), NumCellsX);
	Capture->SetVariableInt(TEXT("NumCellsY"), NumCellsY);
	Capture->SetVariableFloat(TEXT("ResolutionMult"), ResolutionMult);
	Capture->SetVariableFloat(TEXT("ParticleScale"), ParticleScale);
	Capture->SetVariableFloat(TEXT("GradientScale"), GradientScale);
	Capture->SetVariableBool(TEXT("AutoSpriteSize"), bAutoSpriteSize);
	Capture->SetVariableFloat(TEXT("DepthScale"), DepthScale);
	Capture->SetVariableFloat(TEXT("VelocityScale"), VelocityScale);
	Capture->SetVariableBool(TEXT("ClampVelocity"), bClampVelocity);

	Capture->ReinitializeSystem();
	Capture->Activate(true);

	// A capture system that runs but writes nothing looks identical to one that never ran, so the
	// resolved target and grid are logged once per ApplyParameters call.
	UE_LOG(LogTemp, Display,
		TEXT("[FluidWriter] %s system=%s rt=%s %dx%d clear=%s extents=%s cells=%dx%d"),
		*GetName(), *GetNameSafe(Capture->GetAsset()), *Target->GetName(), Target->SizeX, Target->SizeY,
		*Target->ClearColor.ToString(), *WorldGridExtents.ToString(), NumCellsX, NumCellsY);
}
