#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AscendMagicScrollLibrary.generated.h"

/** Place at a camp/safe node. Each listed scroll is copied permanently, never consumed. */
UCLASS(Blueprintable)
class PROJECTASCEND_API AAscendMagicScrollLibrary : public AActor
{
    GENERATED_BODY()
public:
    AAscendMagicScrollLibrary();
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scroll Library", meta=(ClampMin="50")) float SafeRadius = 350.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scroll Library") TArray<FName> ScrollIds;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scroll Library") FText Title;
    UFUNCTION(BlueprintPure, Category="Scroll Library") bool IsInRange(const AActor* Reader) const;
    /** Closest visible library in range and in front of the local character. */
    UFUNCTION(BlueprintPure, Category="Scroll Library", meta=(WorldContext="WorldContextObject"))
    static AAscendMagicScrollLibrary* GetFocusedLibrary(const UObject* WorldContextObject);
    /** A focused library consumes the press even when the current action prevents configuration. */
    UFUNCTION(BlueprintCallable, Category="Scroll Library", meta=(WorldContext="WorldContextObject"))
    static bool TryInteractFocusedLibrary(const UObject* WorldContextObject);
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void OnConstruction(const FTransform& Transform) override;
private:
    void RefreshLabel();
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UStaticMeshComponent> Stand;
    UPROPERTY(VisibleAnywhere) TObjectPtr<class UTextRenderComponent> Label;
};
