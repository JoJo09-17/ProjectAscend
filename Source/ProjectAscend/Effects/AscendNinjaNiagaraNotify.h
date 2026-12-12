#pragma once
#include "CoreMinimal.h"
#include "AnimNotify_PlayNiagaraEffect.h"
#include "AscendNinjaNiagaraNotify.generated.h"
class UAnimMontage;

UENUM(BlueprintType)
enum class EAscendNinjaAttachmentTarget : uint8
{
    CharacterMesh,
    PrimaryWeapon
};

/** Binds a burst to the owner character's shared player canvas before activation. */
UCLASS(const, EditInlineNew, meta=(DisplayName="Play Niagara to Ninja Canvas"))
class PROJECTASCEND_API UAscendNinjaNiagaraNotify : public UAnimNotify_PlayNiagaraEffect
{
    GENERATED_BODY()
public:
    /** Allows ordinary Niagara bursts to share the element recipe without canvas capture. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ninja Canvas") bool bBindNinjaCanvas = true;
    UFXSystemComponent* PlayConfiguredEffect(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Animation) { return SpawnEffect(Mesh, Animation); }
    /** Character Mesh preserves existing notifies. Primary Weapon uses the equipped weapon component. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ninja Canvas|Attachment")
    EAscendNinjaAttachmentTarget AttachmentTarget = EAscendNinjaAttachmentTarget::CharacterMesh;
    /** Socket on the weapon mesh (not the character skeleton). None uses the weapon origin. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ninja Canvas|Attachment", meta=(EditCondition="AttachmentTarget == EAscendNinjaAttachmentTarget::PrimaryWeapon", EditConditionHides))
    FName WeaponSocketName = NAME_None;
    /** Match the source emitter read by the capture Attribute Reader. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ninja Canvas")
    bool SourceParticlesLocalSpace = false;
    /** Safety limit for systems whose capture emitter loops after the source burst ends. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ninja Canvas", meta=(ClampMin="0.1"))
    float MaxLifetime = 5.f;
    UFUNCTION(BlueprintCallable, Category="Ninja Canvas|Editor")
    static int32 UpgradeMontageNotifies(UAnimMontage* Montage, UNiagaraSystem* System, bool LocalSpace);
#if WITH_EDITOR
    // Looping capture emitters are supported: MaxLifetime bounds their lifetime.
    virtual void ValidateAssociatedAssets() override {}
#endif
protected:
    virtual UFXSystemComponent* SpawnEffect(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation) override;
};
