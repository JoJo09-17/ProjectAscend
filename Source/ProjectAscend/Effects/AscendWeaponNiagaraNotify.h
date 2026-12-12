#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Components/ActorComponent.h"
#include "AscendWeaponNiagaraNotify.generated.h"

class UNiagaraSystem;
class UNiagaraComponent;
class UAnimInstance;
class USkeletalMesh;
class UAscendMeleeProfile;

UCLASS(EditInlineNew, meta=(DisplayName="Play Niagara on Weapon"))
class PROJECTASCEND_API UAscendWeaponNiagaraNotify : public UAnimNotifyState
{
    GENERATED_BODY()
public:
    UAscendWeaponNiagaraNotify();
    UPROPERTY(EditAnywhere, Category="Weapon Niagara") TObjectPtr<UNiagaraSystem> NiagaraSystem;
    /** Socket on the actual weapon mesh. None attaches at the weapon component origin. */
    UPROPERTY(EditAnywhere, Category="Weapon Niagara") FName SocketName = TEXT("Trail_Base");
    UPROPERTY(EditAnywhere, Category="Weapon Niagara") FVector LocationOffset = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, Category="Weapon Niagara") FRotator RotationOffset = FRotator::ZeroRotator;
    UPROPERTY(EditAnywhere, Category="Weapon Niagara") FVector Scale = FVector::OneVector;
    /** Maximum time for existing particles to fade after emission stops. */
    UPROPERTY(EditAnywhere, Category="Weapon Niagara", meta=(ClampMin="0.1", Units="s")) float TailLifetime = 3.f;
    virtual FString GetNotifyName_Implementation() const override { return TEXT("Play Niagara on Weapon"); }
    virtual void BranchingPointNotifyBegin(FBranchingPointNotifyPayload& Payload) override;
    virtual void BranchingPointNotifyEnd(FBranchingPointNotifyPayload& Payload) override;
    virtual void NotifyBegin(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Animation, float Duration, const FAnimNotifyEventReference& Reference) override;
    virtual void NotifyTick(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Animation, float DeltaTime, const FAnimNotifyEventReference& Reference) override;
    virtual void NotifyEnd(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& Reference) override;
    UFUNCTION(BlueprintCallable, Category="Weapon Niagara|Editor")
    static bool ConfigurePreviewWeapon(USkeletalMesh* Mesh, UAscendMeleeProfile* Profile);
};

/** Owns per-actor playback, including tails after notify end. Shared notify assets hold no state. */
UCLASS()
class PROJECTASCEND_API UAscendWeaponNiagaraComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UAscendWeaponNiagaraComponent();
    UNiagaraComponent* BeginWindow(UAscendWeaponNiagaraNotify* Notify, FBranchingPointNotifyPayload& Payload);
    void EndWindow(UAscendWeaponNiagaraNotify* Notify, FBranchingPointNotifyPayload& Payload);
    void TouchPreview(UAscendWeaponNiagaraNotify* Notify);
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;
private:
    struct FPlayback
    {
        TWeakObjectPtr<UAscendWeaponNiagaraNotify> Notify;
        TWeakObjectPtr<UAnimInstance> Anim;
        TWeakObjectPtr<USceneComponent> Weapon;
        TWeakObjectPtr<UNiagaraComponent> FX;
        int32 InstanceID = INDEX_NONE;
        float Start = 0.f, End = 0.f, TailRemaining = 3.f;
        bool bStopped = false;
        bool bPreview = false;
        float PreviewIdle = 0.f;
    };
    TArray<FPlayback> Playbacks;
    void Stop(FPlayback& Playback);
    void DestroyAll();
};
