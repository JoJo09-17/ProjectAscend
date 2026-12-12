#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AscendFireArrowField.generated.h"

class UAscendMagicScrollDefinition;
class UNiagaraComponent;
class UNiagaraSystem;

UCLASS()
class PROJECTASCEND_API AAscendFireArrowField : public AActor
{
    GENERATED_BODY()
public:
    AAscendFireArrowField();
    static AAscendFireArrowField* Place(AActor* Source, UAscendMagicScrollDefinition* Spell, FVector Point, AActor* Seed = nullptr);
    bool Matches(const UAscendMagicScrollDefinition* Spell) const;
    void Detonate();
    virtual void Tick(float DeltaSeconds) override;
private:
    UPROPERTY() TObjectPtr<UAscendMagicScrollDefinition> Scroll;
    UPROPERTY() TObjectPtr<class UAscendNinjaCanvasBindingComponent> Canvas;
    UPROPERTY() TArray<TObjectPtr<UNiagaraComponent>> Line;
    TSet<TWeakObjectPtr<AActor>> Visited;
    TMap<TWeakObjectPtr<AActor>, TWeakObjectPtr<UNiagaraComponent>> Marks;
    TWeakObjectPtr<AActor> Sender, Receiver;
    TWeakObjectPtr<UNiagaraComponent> Spark;
    float Age = 0, NextBurn = 0, NextHop = 0, LaunchTime = 0, RecallTime = -1;
    UNiagaraComponent* Write(UNiagaraSystem* System, FVector Point);
    void Mark(AActor* Target);
    void TickSeed();
    void TickLine();
};
