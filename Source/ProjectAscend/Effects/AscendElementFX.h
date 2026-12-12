#pragma once
#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Components/ActorComponent.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Combat/Elements/AscendElementTypes.h"
#include "Effects/AscendNinjaNiagaraNotify.h"
#include "Effects/AscendWeaponNiagaraNotify.h"
#include "Effects/AscendNinjaParameterNotify.h"
#include "AscendElementFX.generated.h"

UENUM(BlueprintType)
enum class EAscendFXOverride : uint8 { Inherit, Replace, Disabled };

/** Inline configurations reuse the existing authoring fields and playback drivers. */
USTRUCT(BlueprintType)
struct FAscendElementFXCue
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) EAscendFXOverride Mode = EAscendFXOverride::Replace;
    UPROPERTY(EditAnywhere, Instanced, BlueprintReadWrite) TArray<TObjectPtr<UAscendNinjaNiagaraNotify>> Bursts;
    UPROPERTY(EditAnywhere, Instanced, BlueprintReadWrite) TArray<TObjectPtr<UAscendWeaponNiagaraNotify>> WeaponTrails;
    UPROPERTY(EditAnywhere, Instanced, BlueprintReadWrite) TArray<TObjectPtr<UAscendNinjaParameterNotify>> CanvasParameters;
};

UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendElementFXProfile : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TMap<FName,FAscendElementFXCue> Cues;
};

UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendElementFXSet : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UAscendElementFXProfile> DefaultProfile;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TMap<EAscendElement,TObjectPtr<UAscendElementFXProfile>> Elements;
    /** Used only in animation editor previews; never overrides a gameplay character. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Preview") EAscendElement PreviewElement = EAscendElement::Fire;
    const FAscendElementFXCue* Resolve(FName Cue, EAscendElement Element) const;
    EAscendElement ElementFor(const USkeletalMeshComponent* Mesh) const;
    /** In-place, idempotent conversion. Preserves notify times, GUIDs and all non-FX events. */
    UFUNCTION(BlueprintCallable, Category="Element FX|Editor")
    int32 MigrateMontage(UAnimMontage* Montage, UAscendElementFXProfile* FireProfile, FName Action);
};

UCLASS(meta=(DisplayName="Element FX Event"))
class PROJECTASCEND_API UAscendElementFXNotify : public UAnimNotify
{
    GENERATED_BODY()
public:
    UAscendElementFXNotify();
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UAscendElementFXSet> Set;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName Cue;
    virtual FString GetNotifyName_Implementation() const override { return Cue.ToString(); }
    virtual void BranchingPointNotify(FBranchingPointNotifyPayload& Payload) override;
    virtual void Notify(USkeletalMeshComponent* Mesh,UAnimSequenceBase* Animation,const FAnimNotifyEventReference& Reference) override;
};

UCLASS(meta=(DisplayName="Element FX Window"))
class PROJECTASCEND_API UAscendElementFXWindow : public UAnimNotifyState
{
    GENERATED_BODY()
public:
    UAscendElementFXWindow();
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UAscendElementFXSet> Set;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FName Cue;
    virtual FString GetNotifyName_Implementation() const override { return Cue.ToString(); }
    virtual void BranchingPointNotifyBegin(FBranchingPointNotifyPayload& Payload) override;
    virtual void BranchingPointNotifyEnd(FBranchingPointNotifyPayload& Payload) override;
    virtual void NotifyBegin(USkeletalMeshComponent* Mesh,UAnimSequenceBase* Animation,float Duration,const FAnimNotifyEventReference& Reference) override;
    virtual void NotifyTick(USkeletalMeshComponent* Mesh,UAnimSequenceBase* Animation,float DeltaTime,const FAnimNotifyEventReference& Reference) override;
    virtual void NotifyEnd(USkeletalMeshComponent* Mesh,UAnimSequenceBase* Animation,const FAnimNotifyEventReference& Reference) override;
};

USTRUCT()
struct FAscendElementFXPlayback
{
    GENERATED_BODY()
    UPROPERTY() TObjectPtr<UAscendElementFXSet> Set;
    UPROPERTY() TArray<TObjectPtr<UAnimNotifyState>> States;
    TWeakObjectPtr<UObject> Marker;
    TWeakObjectPtr<USkeletalMeshComponent> Mesh;
    TWeakObjectPtr<UAnimSequenceBase> Animation;
    TWeakObjectPtr<UAnimInstance> Anim;
    TArray<TWeakObjectPtr<UNiagaraComponent>> Bursts;
    FAnimNotifyEvent Event;
    int32 InstanceID=INDEX_NONE;
    bool bEnded=false, bPreview=false;
    float PreviewIdle=0.f;
};

/** Resolves once per event; each actor/montage instance owns its own lifecycle. */
UCLASS()
class PROJECTASCEND_API UAscendElementFXComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UAscendElementFXComponent();
    static UAscendElementFXComponent* Get(USkeletalMeshComponent* Mesh);
    void Begin(UObject* Marker,UAscendElementFXSet* Set,FName Cue,FBranchingPointNotifyPayload& Payload,bool bWindow);
    void End(UObject* Marker,FBranchingPointNotifyPayload& Payload);
    void Touch(UObject* Marker);
    UFUNCTION(BlueprintPure) int32 GetPlaybackCount() const { return Playbacks.Num(); }
    UFUNCTION(BlueprintPure) int32 GetResolvedEventCount() const { return ResolvedEventCount; }
    virtual void TickComponent(float DeltaTime,ELevelTick Type,FActorComponentTickFunction* Tick) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    UPROPERTY(Transient) TArray<FAscendElementFXPlayback> Playbacks;
    int32 ResolvedEventCount=0;
    void Stop(FAscendElementFXPlayback& P,bool bNaturalEnd);
};
