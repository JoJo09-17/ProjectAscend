#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AscendFoliageFXProfile.generated.h"

class UNiagaraSystem;
class UMaterialInterface;
class UAscendFoliageCutProfile;

/** Presentation budgets are independent of persistent cut / combustion state. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendFoliageFXProfile : public UDataAsset
{
 GENERATED_BODY()
public:
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Systems") TSoftObjectPtr<UNiagaraSystem> FallingLeaves;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Systems") TSoftObjectPtr<UNiagaraSystem> GrassClippings;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Systems") TSoftObjectPtr<UMaterialInterface> ClippingMaterial;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Systems") TSoftObjectPtr<UAscendFoliageCutProfile> CutProfile;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Leaves", meta=(ClampMin="0",ClampMax="4")) float LeavesPerTreePerSecond = 1.1f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Leaves", meta=(ClampMin="1",ClampMax="24")) int32 MaxTreeEmitters = 12;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Leaves", meta=(ClampMin="5",ClampMax="90")) float LeafLifetime = 40.f;
 /** Maximum remaining lifetime after first water contact; never extends an already fading leaf. */
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Leaves", meta=(ClampMin=".5",ClampMax="20")) float WaterLeafLifetime = 6.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Leaves", meta=(ClampMin="2",ClampMax="35")) float LeafSize = 22.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Leaves") FLinearColor LeafTint = FLinearColor(.95f,.65f,.16f,1.f);
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Leaves", meta=(ClampMin="500",ClampMax="8000")) float ActiveRadius = 4800.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Clippings", meta=(ClampMin="1",ClampMax="24")) int32 MaxClippingBursts = 12;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Clippings", meta=(ClampMin="1",ClampMax="128")) int32 MaxFragmentsPerBurst = 48;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Clippings", meta=(ClampMin=".5",ClampMax="300")) float ClippingLifetime = 120.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Clippings", meta=(ClampMin="1",ClampMax="30")) float ClippingSize = 18.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Clippings") FLinearColor GrassTint = FLinearColor(.24f,.43f,.075f,1.f);
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Clippings") FLinearColor CharTint = FLinearColor(.022f,.017f,.012f,1.f);
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Clippings", meta=(ClampMin="0",ClampMax="800")) float ClippingHorizontalSpeed = 220.f;
 /** Launch the cut tips above nearby uncut grass before the shared wind carries them. */
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Clippings", meta=(ClampMin="0",ClampMax="600")) float ClippingUpSpeed = 420.f;
 /** Same velocity/force response convention as DevelopmentMap NM_ApplyWindField. */
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Clippings|Wind", meta=(ClampMin="0",ClampMax="20")) float ClippingWindVelocityResponse = 1.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Clippings|Wind", meta=(ClampMin="0",ClampMax="20")) float ClippingWindForceResponse = .5f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Clippings|Wind", meta=(ClampMin="0",ClampMax="1000")) float ClippingGravity = 260.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Clippings|Wind", meta=(ClampMin="1",ClampMax="3000",Units="cm/s")) float ClippingLiftWindSpeed = 220.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Contact", meta=(ClampMin="100",ClampMax="3000")) float LiftWindSpeed = 900.f;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Contact", meta=(ClampMin=".5",ClampMax="8")) float SurfaceClearance = 1.5f;
};
