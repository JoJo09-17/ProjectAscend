#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Combat/Elements/AscendElementTypes.h"
#include "AscendSceneElementSource.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UTextRenderComponent;
class UMaterialInstanceDynamic;
class UInstancedStaticMeshComponent;
class UPrimitiveComponent;
class UAscendWindMotorComponent;
class UNiagaraComponent;
class UAscendElementResourceProfile;

/** Finite world quantity. Unbroken rocks/crystals require real blade contact before collection. */
UCLASS(Blueprintable)
class PROJECTASCEND_API AAscendSceneElementSource : public AActor
{
    GENERATED_BODY()
public:
    AAscendSceneElementSource();
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Tick(float DeltaSeconds) override;
    UFUNCTION(BlueprintCallable, Category="Scene Elements") void Initialize(EAscendElement InElement, float InQuantity, float InRadius, float InLifetime,
        AActor* InOwner, bool bInBreakableRock = false, bool bInEnergyCrystal = false, int32 InRoomId = -1);
    UFUNCTION(BlueprintPure, Category="Scene Elements") EAscendElement GetElement() const { return Element; }
    UFUNCTION(BlueprintPure, Category="Scene Elements") float GetQuantity() const { return Quantity; }
    UFUNCTION(BlueprintPure, Category="Scene Elements") float GetRadius() const { return Radius; }
    UFUNCTION(BlueprintPure, Category="Scene Elements") bool IsGatherable() const;
    UFUNCTION(BlueprintPure, Category="Scene Elements") bool IsBroken() const { return bBroken; }
    /** Returns actual units removed. A depleted source retires itself. */
    UFUNCTION(BlueprintCallable, Category="Scene Elements") float TakeQuantity(float Requested);
    UFUNCTION(BlueprintCallable, Category="Scene Elements") bool ApplyWeaponHit(AActor* Attacker, float Damage);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene Elements") bool bBreakableRock = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene Elements") bool bEnergyCrystal = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene Elements") int32 RoomId = INDEX_NONE;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene Elements", meta=(ClampMin="1")) float BreakHealth = 15.f;
    UFUNCTION(BlueprintPure, Category="Scene Elements") FText GetSourceLabel() const;
    /** A natural water surface uses its actual triangles, rather than an enclosing sphere. */
    UFUNCTION(BlueprintCallable, Category="Scene Elements") void ConfigureSurface(const TArray<FVector>& WorldVertices, const TArray<int32>& Triangles);
    UFUNCTION(BlueprintPure, Category="Scene Elements") FVector GetClosestPoint(FVector QueryPosition) const;
    UFUNCTION(BlueprintPure, Category="Scene Elements") bool HasSurface() const { return !SurfaceTriangles.IsEmpty(); }
    bool IsInRange(FVector QueryPosition, float QueryRadius) const;
    FBox GetContactBounds() const;
    bool TouchesStem(FVector Root, float Height, FVector& OutContact) const;
    void BindRockInstance(UInstancedStaticMeshComponent* Instances,int32 InstanceIndex,UPrimitiveComponent* RockCollision);
    void BindWindMotor(UAscendWindMotorComponent* Motor,float ActiveLifetime=30.f,bool bOwnMotor=true);
    UFUNCTION(BlueprintPure, Category="Scene Elements") UPrimitiveComponent* GetBoundRockCollision() const { return BoundRockCollision.Get(); }
    UFUNCTION(BlueprintPure, Category="Scene Elements") UInstancedStaticMeshComponent* GetBoundRockInstances() const { return BoundInstances.Get(); }
    UFUNCTION(BlueprintPure, Category="Scene Elements") int32 GetBoundRockInstanceIndex() const { return BoundInstanceIndex; }
    FBox GetWeaponBounds() const;
    bool IntersectsWeaponBox(const FTransform& Pose,FVector HalfExtent) const;
private:
    friend class UAscendEnvironmentSubsystem;
    int32 WaterContactCursor = 0;
    void UpdatePresentation();
    void UpdateThunderPresentation(float DeltaSeconds);
    UAscendElementResourceProfile* ResolvePresentationProfile();
    UPROPERTY(VisibleAnywhere) TObjectPtr<USphereComponent> Collision;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Mesh;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UTextRenderComponent> Label;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Material;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UNiagaraComponent> SourceFX;
    UPROPERTY(Transient) TObjectPtr<UAscendElementResourceProfile> PresentationProfile;
    TWeakObjectPtr<UInstancedStaticMeshComponent> BoundInstances;
    TWeakObjectPtr<UPrimitiveComponent> BoundRockCollision;
    TWeakObjectPtr<UAscendWindMotorComponent> BoundWind;
    int32 BoundInstanceIndex = INDEX_NONE;
    FTransform BoundInstanceTransform;
    FBox BoundRockBounds=FBox(ForceInit);
    bool bOwnsWind=false,bWindWaiting=false;
    float WindActiveLifetime=30.f;
    float ThunderPulseElapsed=.5f;
    UPROPERTY(VisibleInstanceOnly, Transient) EAscendElement Element = EAscendElement::None;
    UPROPERTY(VisibleInstanceOnly, Transient) float Quantity = 0.f;
    float InitialQuantity = 1.f;
    float Radius = 100.f;
    bool bBroken = false;
    TArray<FVector> SurfaceVertices;
    TArray<int32> SurfaceTriangles;
    FBox SurfaceBounds = FBox(ForceInit);
};
