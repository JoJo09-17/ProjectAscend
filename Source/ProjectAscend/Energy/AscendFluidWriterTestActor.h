#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AscendFluidWriterTestActor.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;
class UTextureRenderTarget2D;

/**
 * A self-contained host for a Ninja-style Niagara capture system.
 *
 * The capture systems in `UseCases/012_NiagaraParticleCapture` are not standalone: their render
 * target, grid size and cell count are all user parameters the owning actor has to supply, and a
 * bare NiagaraActor dropped in a level writes nothing at all. This actor supplies every one of them
 * from its own properties, which makes a capture system testable on its own — including the
 * panel-space projection experiments.
 */
UCLASS(Blueprintable)
class PROJECTASCEND_API AAscendFluidWriterTestActor : public AActor
{
	GENERATED_BODY()
public:
	AAscendFluidWriterTestActor();
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Capture system to run, e.g. NS_Bonfire. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Writer") TObjectPtr<UNiagaraSystem> System;

	/** Render target the system writes into. Created at runtime when left empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Writer") TObjectPtr<UTextureRenderTarget2D> RenderTarget;

	/** World-space size the grid covers, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Writer") FVector2D WorldGridExtents = FVector2D(1000.f, 1000.f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Writer") int32 NumCellsX = 256;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Writer") int32 NumCellsY = 256;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Writer") float ResolutionMult = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Writer") float ParticleScale = 10.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Writer") float GradientScale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Writer") bool bAutoSpriteSize = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Writer") float DepthScale = 300.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Writer") float VelocityScale = 0.01f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fluid Writer") bool bClampVelocity = true;

	/** Runtime render target when the property is empty, so a test actor needs no asset set up. */
	UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> RuntimeRenderTarget;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Fluid Writer") TObjectPtr<UNiagaraComponent> Capture;

	/** Pushes every host-supplied parameter into the component, then (re)starts it. */
	UFUNCTION(BlueprintCallable, Category="Fluid Writer") void ApplyParameters();
	/** The render target actually in use: the property, or the runtime one. */
	UFUNCTION(BlueprintPure, Category="Fluid Writer") UTextureRenderTarget2D* GetActiveRenderTarget() const;
};
