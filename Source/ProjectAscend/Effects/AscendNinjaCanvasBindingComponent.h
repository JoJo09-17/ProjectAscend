#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AscendNinjaCanvasBindingComponent.generated.h"
class UNiagaraComponent;
/** Connects existing Niagara components to the player's shared Ninja canvas without owning playback. */
UCLASS(ClassGroup=(Effects), meta=(BlueprintSpawnableComponent))
class PROJECTASCEND_API UAscendNinjaCanvasBindingComponent : public UActorComponent
{
 GENERATED_BODY()
public:
 UAscendNinjaCanvasBindingComponent();
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ninja Canvas") bool WritingEnabled = true;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ninja Canvas") bool DiscoverOwnerComponents = true;
 /** Empty selects all compatible Niagara components owned by this actor. */
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ninja Canvas") TArray<FName> NiagaraComponentNames;
 /** Must match the emitter read by the capture Attribute Reader. */
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ninja Canvas") bool SourceParticlesLocalSpace = false;
 UFUNCTION(BlueprintCallable, Category="Ninja Canvas") bool BindNiagara(UNiagaraComponent* Niagara, bool LocalSpace = false);
 UFUNCTION(BlueprintCallable, Category="Ninja Canvas") void RefreshBindings();
 virtual void BeginPlay() override;
 virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
 virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
 TMap<TWeakObjectPtr<UNiagaraComponent>, bool> Bound;
 void UpdateNiagara(UNiagaraComponent* Niagara, bool LocalSpace);
};
