#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Roguelike/AscendBuildDefinition.h"
#include "AscendSceneBuilds.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;
class UPrimitiveComponent;
class UAscendElementResourceComponent;
class AAscendSceneElementSource;
class UProceduralMeshComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class UStaticMesh;

UENUM(BlueprintType)
enum class EAscendSceneVisualRole : uint8
{
    Carry, Weapon, Projectile, Field, Link, Impact, Mark, Label
};

/** Per-build presentation: the same element may use different authored meshes and FX. */
USTRUCT(BlueprintType)
struct PROJECTASCEND_API FAscendSceneVisualStyle
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UStaticMesh> Mesh;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UNiagaraSystem> Niagara;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TSoftObjectPtr<UMaterialInterface> Material;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector Scale = FVector::OneVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FLinearColor Tint = FLinearColor::White;
    /** Water bands, wind streamlines and short electric arcs; Earth always uses its authored rock mesh. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bUseProceduralShape = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TMap<FName, float> NiagaraFloatParameters;
};

/** Each selected build owns its own rules and upgrade pool, including builds of the same element. */
UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendSceneBuildDefinition : public UAscendBuildDefinition
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scene Build") TMap<FName, float> Rules;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Presentation") TObjectPtr<UMaterialInterface> PresentationMaterial;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Presentation") TMap<EAscendSceneVisualRole, FAscendSceneVisualStyle> Presentations;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Presentation") bool bShowWorldLabels = false;
    UFUNCTION(BlueprintPure, Category="Scene Build") float GetRule(FName Key, float DefaultValue) const;
};

/** A visible, non-blade causer. Collision and damage are resolved by the owning runtime's sweeps. */
UCLASS(NotBlueprintable)
class PROJECTASCEND_API AAscendSceneBuildVisual : public AActor
{
    GENERATED_BODY()
public:
    AAscendSceneBuildVisual();
    void Configure(EAscendElement Element, EAscendSceneVisualRole InVisualRole, const FAscendSceneVisualStyle& Style,
        FVector WorldSize, const FString& Text = FString(), bool bShowLabel = false);
    void Animate(float Phase, float QuantityFraction = 1.f);
    void SetLabel(const FString& Text);
    void SetMeshVisible(bool bVisible);
    UFUNCTION(BlueprintPure, Category="Presentation") EAscendSceneVisualRole GetVisualRole() const { return VisualRole; }
    UFUNCTION(BlueprintPure, Category="Presentation") bool UsesAuthoredMesh() const;
    UFUNCTION(BlueprintPure, Category="Presentation") UStaticMesh* GetAuthoredMesh() const;
    UFUNCTION(BlueprintPure, Category="Presentation") int32 GetRibbonVertexCount() const;
private:
    void RebuildFlow(float Phase, float QuantityFraction);
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Surface;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Flow;
    UPROPERTY() TObjectPtr<UNiagaraComponent> FX;
    UPROPERTY() TObjectPtr<UTextRenderComponent> Label;
    EAscendElement VisualElement = EAscendElement::None;
    EAscendSceneVisualRole VisualRole = EAscendSceneVisualRole::Impact;
    FVector ShapeSize = FVector::OneVector;
    bool bProcedural = false;
    bool bLabelsEnabled = false;
};

struct FAscendSceneBuildMark
{
    int32 Stacks = 0;
    double Expires = 0.;
    FVector Point = FVector::ZeroVector;
    TWeakObjectPtr<UPrimitiveComponent> Anchor;
    TWeakObjectPtr<AAscendSceneBuildVisual> Label;
};

struct FAscendSceneBuildShot
{
    TWeakObjectPtr<AAscendSceneBuildVisual> Visual;
    FVector Direction = FVector::ForwardVector;
    FVector TurnPoint = FVector::ZeroVector;
    float Speed = 1600.f;
    float Radius = 35.f;
    float Damage = 20.f;
    float Push = 250.f;
    float Age = 0.f;
    float OutSeconds = .7f;
    float Lifetime = 4.f;
    float ResourceSpent = 0.f;
    float ReturnAmount = 0.f;
    float HitRefund = 0.f;
    int32 RemainingHits = 1;
    bool bReturning = false;
    bool bReturns = false;
    bool bReturnDamage = false;
    bool bAnyHit = false;
    bool bRefundedHit = false;
    bool bPuddleMade = false;
    TSet<TWeakObjectPtr<AAscendCharacterBase>> HitTargets;
};

UCLASS(Abstract)
class PROJECTASCEND_API UAscendSceneSwordRuntime : public UAscendBuildRuntime
{
    GENERATED_BODY()
public:
    virtual bool SupportsDefinition(const UAscendBuildDefinition* Definition) const override;
    virtual void Initialize(UAscendBuildComponent* InBuildComponent) override;
    virtual void Shutdown() override;
    virtual void Tick(float DeltaTime) override;
    virtual FText GetSummaryText() const override;
    UFUNCTION(BlueprintPure, Category="Scene Build") float GetSecondaryDamage() const { return SecondaryDamage; }
    UFUNCTION(BlueprintPure, Category="Scene Build") int32 GetElementAttackCount() const { return ElementAttackCount; }
    UFUNCTION(BlueprintPure, Category="Scene Build") int32 GetMarkStacks(AAscendCharacterBase* Target) const;
    UFUNCTION(BlueprintPure, Category="Scene Build") bool IsTargetWet(AAscendCharacterBase* Target) const;

protected:
    virtual EAscendElement RuntimeElement() const { return EAscendElement::None; }
    virtual void OnShotHit(FAscendSceneBuildShot& Shot, AAscendCharacterBase* Target, const FVector& Point) {}
    virtual void OnShotEnded(FAscendSceneBuildShot& Shot, bool bArrived);
    AAscendCharacterBase* Hero() const;
    UAscendElementResourceComponent* Resources() const;
    const UAscendSceneBuildDefinition* Rules() const;
    float Rule(FName Key, float DefaultValue) const;
    float Upgrade(FName Key) const;
    bool IsCurrent() const;
    bool Spend(float Amount);
    float Stock() const;
    AAscendSceneBuildVisual* Visual(FVector Point, FVector WorldSize, const FString& Label = FString(), float Lifetime = 0.f,
        EAscendSceneVisualRole Role = EAscendSceneVisualRole::Impact);
    void Beam(FVector From, FVector To, float Width = 5.f);
    TArray<TPair<AAscendCharacterBase*, FVector>> Targets(FVector Point, float Radius) const;
    float Deal(AAscendCharacterBase* Target, FVector Point, float Damage, AActor* Causer, float Push = 0.f, float Stagger = 0.f);
    void PushTarget(AAscendCharacterBase* Target, FVector Point, FVector Direction, float Speed, float Stagger = 0.f);
    void Mark(AAscendCharacterBase* Target, FVector Point, int32 Stacks, float Duration);
    void ClearMark(AAscendCharacterBase* Target);
    bool InWater(FVector Point) const;
    AAscendSceneElementSource* WaterPatch(FVector Point, float Quantity, float Radius, float Duration);
    void LaunchShot(FVector Direction, float Damage, float Radius, float Speed, int32 Hits, float Push,
        float Spent = 0.f, float ReturnAmount = 0.f, bool bReturnDamage = false, float HitRefund = 0.f);
    bool BeginAttack(uint64 AttackId);
    void SetCapacity(float Bonus);

    TMap<TWeakObjectPtr<AAscendCharacterBase>, FAscendSceneBuildMark> Marks;
    TMap<TWeakObjectPtr<AAscendCharacterBase>, uint64> LastMarkedWindow;
    TArray<FAscendSceneBuildShot> Shots;
    TArray<TWeakObjectPtr<AActor>> OwnedVisuals;
    TArray<TWeakObjectPtr<AAscendSceneElementSource>> OwnedWater;
    uint64 LastElementAttack = MAX_uint64;
    uint64 LastResourceWindow = MAX_uint64;
    bool bWindowPaid = false;
    bool bInSecondary = false;
    bool bShuttingDown = false;
    int32 ElementAttackCount = 0;
    float SecondaryDamage = 0.f;
    float AppliedCapacityBonus = -1.f;
    float WetScanElapsed = 0.f;
    float PresentationTime = 0.f;
    TWeakObjectPtr<AAscendSceneBuildVisual> CarryVisual;
    TWeakObjectPtr<AAscendSceneBuildVisual> WeaponCarryVisual;
};

UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendGaleSwordRuntime : public UAscendSceneSwordRuntime
{
    GENERATED_BODY()
public:
    virtual void Tick(float DeltaTime) override;
    virtual void OnAttackWindow(bool bHeavy, bool bFinisher, int32 SkillSlot, uint64 AttackId, uint64 WindowId) override;
    virtual void OnDodge() override;
    virtual void OnSkillCommitted(int32 SkillSlot) override;
    virtual FText GetSummaryText() const override;
    UFUNCTION(BlueprintPure, Category="Wind Build") float GetMomentum() const { return Momentum; }
protected:
    virtual EAscendElement RuntimeElement() const override { return EAscendElement::Wind; }
    virtual void OnShotHit(FAscendSceneBuildShot& Shot, AAscendCharacterBase* Target, const FVector& Point) override;
private:
    void FireWind(FVector Direction, float Scale, int32 Blades, bool bSkill = false);
    float Momentum = 0.f;
    FVector PreviousPosition = FVector::ZeroVector;
    double VortexUntil = 0.;
    TWeakObjectPtr<AAscendSceneBuildVisual> MomentumLabel;
    TWeakObjectPtr<AAscendSceneBuildVisual> VortexVisual;
};

UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendConduitSwordRuntime : public UAscendSceneSwordRuntime
{
    GENERATED_BODY()
public:
    virtual void Tick(float DeltaTime) override;
    virtual void OnDirectHit(const FAscendBuildHit& Hit) override;
    virtual void OnAttackWindow(bool bHeavy, bool bFinisher, int32 SkillSlot, uint64 AttackId, uint64 WindowId) override;
    virtual void OnSkillCommitted(int32 SkillSlot) override;
    virtual FText GetSummaryText() const override;
protected:
    virtual EAscendElement RuntimeElement() const override { return EAscendElement::Thunder; }
private:
    void Chain(FVector Origin, int32 SkillSlot);
    int32 ChainCount = 0;
};

UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendTideSwordRuntime : public UAscendSceneSwordRuntime
{
    GENERATED_BODY()
public:
    virtual void Tick(float DeltaTime) override;
    virtual void OnDirectHit(const FAscendBuildHit& Hit) override;
    virtual void OnAttackWindow(bool bHeavy, bool bFinisher, int32 SkillSlot, uint64 AttackId, uint64 WindowId) override;
    virtual void OnDodge() override;
    virtual void OnSkillCommitted(int32 SkillSlot) override;
    virtual FText GetSummaryText() const override;
protected:
    virtual EAscendElement RuntimeElement() const override { return EAscendElement::Water; }
    virtual void OnShotHit(FAscendSceneBuildShot& Shot, AAscendCharacterBase* Target, const FVector& Point) override;
    virtual void OnShotEnded(FAscendSceneBuildShot& Shot, bool bArrived) override;
private:
    void FireWater(float Cost, float Scale = 1.f);
    void ReclaimWater(float Amount);
    float WaterRecovered = 0.f;
    double ReturnPushAt = 0.;
    FVector ReturnCenter = FVector::ZeroVector;
    float ReturnRadius = 0.f;
};

UCLASS(BlueprintType)
class PROJECTASCEND_API UAscendStoneSwordRuntime : public UAscendSceneSwordRuntime
{
    GENERATED_BODY()
public:
    virtual void Shutdown() override;
    virtual void Tick(float DeltaTime) override;
    virtual void OnAttackWindow(bool bHeavy, bool bFinisher, int32 SkillSlot, uint64 AttackId, uint64 WindowId) override;
    virtual void OnSkillCommitted(int32 SkillSlot) override;
    virtual float AbsorbIncomingDamage(float Damage) override;
    virtual FText GetSummaryText() const override;
    UFUNCTION(BlueprintPure, Category="Earth Build") int32 GetShardCount() const;
    UFUNCTION(BlueprintPure, Category="Earth Build") float GetShieldDurability() const;
protected:
    virtual EAscendElement RuntimeElement() const override { return EAscendElement::Earth; }
    virtual void OnShotHit(FAscendSceneBuildShot& Shot, AAscendCharacterBase* Target, const FVector& Point) override;
    virtual void OnShotEnded(FAscendSceneBuildShot& Shot, bool bArrived) override;
private:
    void SyncShards();
    void FireStones(int32 Count, float Scale);
    TArray<float> ShardDurability;
    TArray<TWeakObjectPtr<AAscendSceneBuildVisual>> ShardVisuals;
    float PreviousMaxDurability = 20.f;
    float OrbitTime = 0.f;
    float ReturnedFragments = 0.f;
    float DamageBlocked = 0.f;
};
