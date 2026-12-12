#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "AscendEnergyEditorLibrary.generated.h"

class UMaterialInterface;
class UNiagaraSystem;

/**
 * Editor-only authoring helpers for the elemental energy pickup.
 *
 * The orb's visuals are a Niagara system (a glowing core plus a swarm of motes) rather than the
 * self-lit sphere of the first pass. Building that asset by hand in the Niagara editor is a
 * throwaway step: the system is generated here so `Scripts/SetupElementalEnergyOrb.py` can rebuild
 * it, and so an engine upgrade that invalidates the modules can be fixed by rerunning one script.
 */
UCLASS()
class PROJECTASCEND_API UAscendEnergyEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
#if WITH_EDITOR
    /** Author variants without touching the shared fire arrow or vortex. */
    UFUNCTION(BlueprintCallable, Category="Ascend|Energy|Editor")
    static bool ConfigureBlastStepTrail(UNiagaraSystem* Copy);
    UFUNCTION(BlueprintCallable, Category="Ascend|Energy|Editor")
    static bool ConfigureBlastRing(UNiagaraSystem* Copy, int32 Count, float Radius, float Tube, float Strength, float Lifetime);

    /** Replace the burst on a copy of the impact system with the flight system and capture its world-space trail emitter. */
    UFUNCTION(BlueprintCallable, Category="Ascend|Energy|Editor")
    static bool ConfigureArrowCanvasEmitters(UNiagaraSystem* ImpactCopy, UNiagaraSystem* FlightSystem, FName TrailEmitter);
#endif
	/** Keep particle placement at the attached component by disabling mesh-location modules. */
	UFUNCTION(BlueprintCallable, Category="Ascend|Energy|Editor")
	static int32 UseComponentOriginForMeshLocation(UNiagaraSystem* System);

	/** Fork the projectile's capture projection into the player's canvas coordinate frame. */
	UFUNCTION(BlueprintCallable, Category="Ascend|Energy|Editor")
	static bool ConfigureProjectileCanvasCapture(UNiagaraSystem* System);
	UFUNCTION(BlueprintCallable, Category="Ascend|Energy|Editor")
	static FString GetNiagaraGpuShaderText(UNiagaraSystem* System);
	/**
	 * Builds the energy orb Niagara system at `PackagePath/AssetName`.
	 *
	 * Layout: a continuous core emitter of large, slow, short-lived sprites that reads as a soft ball
	 * of light, plus a burst emitter of small fast motes that keep the silhouette moving. Both
	 * emitters take their sprite material from the `User.OrbMaterial` user parameter, so the orb
	 * actor can drive one dynamic material instance and have every layer follow it.
	 *
	 * The path must be free: the caller removes an existing asset first (deleting through the asset
	 * library is what clears the asset registry entry, and only that lets a fresh asset be created).
	 * Returns the created system, or nullptr when the asset could not be created.
	 */
	UFUNCTION(BlueprintCallable, Category="Ascend|Energy|Editor")
	static UNiagaraSystem* BuildEnergyOrbSystem(
		const FString& PackagePath,
		const FString& AssetName,
		UMaterialInterface* SpriteMaterial);

	/** Turn on the "Niagara Sprites" usage flag; a sprite material without it draws nothing. */
	UFUNCTION(BlueprintCallable, Category="Ascend|Energy|Editor")
	static bool EnsureNiagaraSpriteUsage(UMaterialInterface* Material);

	/** Emitter count of a Niagara system, or -1 when the asset is missing. */
	UFUNCTION(BlueprintPure, Category="Ascend|Energy|Editor")
	static int32 GetNiagaraEmitterCount(UNiagaraSystem* System);

	/** Whether a Niagara system exposes a user parameter, e.g. "User.OrbMaterial". */
	UFUNCTION(BlueprintPure, Category="Ascend|Energy|Editor")
	static bool HasNiagaraUserParameter(UNiagaraSystem* System, const FString& ParameterName);

	/**
	 * Dumps the node graph of a Niagara script (module, function, emitter or system) as readable
	 * lines: every node, every pin, and where each pin's link goes.
	 *
	 * Niagara's graph is not reachable from script, so this is how the exact pin that needs rewiring
	 * gets located before any edit is attempted.
	 */
	UFUNCTION(BlueprintCallable, Category="Ascend|Energy|Editor")
	static TArray<FString> DescribeNiagaraScriptGraph(UObject* ScriptOrEmitterOrSystem);

	/**
	 * Forks WriteParticlesToGridBasic into a panel-space copy.
	 *
	 * The original feeds the projection plane's pivot from `Engine.Owner.Position` — the same value
	 * it uses as the trace origin — so the ray/plane intersection collapses onto the owner and the
	 * written UV is always the grid centre, no matter where the particle is in the world. The copy
	 * reroutes that one pin to `Local.Module.ParticleWorldPosition`, which makes the intersection
	 * depend on the particle's world position (and therefore on the projectile's).
	 *
	 * Returns the created module, or nullptr on failure.
	 */
	UFUNCTION(BlueprintCallable, Category="Ascend|Energy|Editor")
	static UNiagaraScript* ForkWriteParticlesToGridBasic(
		const FString& SourceModulePath,
		const FString& DestPackagePath,
		const FString& DestAssetName);

	/**
	 * Copies an emitter and points its WriteParticlesToGridBasic call at a different module.
	 *
	 * The stock emitter is inherited and shared by every capture system, so the panel-space fork gets
	 * its own emitter copy; the call node's script reference is swapped here rather than editing the
	 * shared asset.
	 */
	UFUNCTION(BlueprintCallable, Category="Ascend|Energy|Editor")
	static UNiagaraEmitter* ForkEmitterWithWriteModule(
		const FString& SourceEmitterPath,
		const FString& ReplacementModulePath,
		const FString& DestPackagePath,
		const FString& DestAssetName);

	/** Copies a whole system next to a forked emitter, so a test can run without touching the original. */
	UFUNCTION(BlueprintCallable, Category="Ascend|Energy|Editor")
	static UNiagaraSystem* ForkSystemWithEmitter(
		const FString& SourceSystemPath,
		const FString& DestPackagePath,
		const FString& DestAssetName);

	/**
	 * Adds an emitter asset as a new handle on a system.
	 *
	 * Duplicating a system copies its emitter handles, which keep pointing at the original emitter
	 * asset; adding the forked emitter explicitly is what makes the copy actually use the fork.
	 */
	UFUNCTION(BlueprintCallable, Category="Ascend|Energy|Editor")
	static bool AddEmitterAssetToSystem(UNiagaraSystem* System, UNiagaraEmitter* Emitter);

	/**
	 * Points every WriteParticlesToGridBasic call inside a system's own emitters at another module.
	 *
	 * A capture system owns its writer emitter inline (it is not the shared template), so the
	 * panel-space fork has to be swapped in on the system itself rather than on an emitter asset.
	 * Returns how many call nodes were repointed.
	 */
	UFUNCTION(BlueprintCallable, Category="Ascend|Energy|Editor")
	static int32 RetargetSystemWriteModule(UNiagaraSystem* System, const FString& ReplacementModulePath);

	/**
	 * Reports every WriteParticlesToGridBasic call inside a system: which emitter owns it, which
	 * script it resolves to, and what its stack inputs are bound to.
	 *
	 * A call node whose FunctionScript no longer resolves is skipped at compile time and writes
	 * nothing, which looks identical to a projection bug — so the resolved script is checked first.
	 */
	UFUNCTION(BlueprintCallable, Category="Ascend|Energy|Editor")
	static TArray<FString> DescribeSystemWriteCalls(UNiagaraSystem* System);

	/**
	 * Replaces a module input on matching call nodes with a user parameter.
	 *
	 * Used to lift the emitter's own "Position Offset" out to a `User.` parameter: with the writer
	 * component parked at the panel, driving that offset with the projectile's world position is what
	 * makes the capture land on the projectile's spot instead of the emitter's origin.
	 * Returns how many pins were rewired.
	 */
	UFUNCTION(BlueprintCallable, Category="Ascend|Energy|Editor")
	static int32 DriveModuleInputFromUserParameter(
		UNiagaraSystem* System,
		const FString& FunctionNameContains,
		const FString& InputPinName,
		const FString& UserParameterName);

	/** Adds a Vector user parameter to a system's exposed parameters when it is not there yet. */
	UFUNCTION(BlueprintCallable, Category="Ascend|Energy|Editor")
	static bool EnsureVectorUserParameter(UNiagaraSystem* System, const FString& ParameterName,
		FVector DefaultValue);

	/**
	 * Sets a module input on a matching call node to a constant, in-place, at the emitter stack level.
	 *
	 * Some module inputs are dynamic add-pins: `Initialize Particle` only exposes `Position Offset`
	 * once `Use Position Offset` is true, so turning the toggle on has to happen before the offset can
	 * be linked. Returns how many inputs were written.
	 */
	UFUNCTION(BlueprintCallable, Category="Ascend|Energy|Editor")
	static int32 SetModuleInputOnSystem(
		UNiagaraSystem* System,
		const FString& FunctionNameContains,
		const FString& InputName,
		const FString& ValueText);

	/**
	 * Adds a module to an emitter's Particle Update stage and links one of its inputs to a user
	 * parameter, so the value can be driven per-instance at runtime.
	 *
	 * A rapid-iteration input cannot be changed after compile, so anything the game has to feed each
	 * frame (a projectile's position) has to go through a real user parameter link.
	 * Returns true when the module was added and the input linked.
	 */
	UFUNCTION(BlueprintCallable, Category="Ascend|Energy|Editor")
	static bool AddUpdateModuleDrivenByUserParameter(
		UNiagaraSystem* System,
		const FString& EmitterNameContains,
		const FString& ModulePath,
		const FString& InputName,
		const FString& InputTypeName,
		const FString& UserParameterName);

	/**
	 * Creates (or reuses) a parameter-map getter for a user parameter inside a module's graph.
	 *
	 * The getter is produced through the stack's own override-pin machinery — asking for the override
	 * pin of an input of the requested type is what makes the graph create a node that reads the
	 * parameter. Returns the output pin so the caller can rewire anything onto the parameter.
	 */
	UFUNCTION(BlueprintCallable, Category="Ascend|Energy|Editor")
	static bool EnsureUserParameterGetter(UObject* ScriptOrEmitterOrSystem, const FString& UserParameterName,
		const FString& InputTypeName);

	/**
	 * Points the value assigned to `Local.Module.ParticleWorldPosition` in a fork of
	 * WriteParticlesToGridBasic at a user parameter instead of at the particle position.
	 *
	 * This is the one place the write's world position comes from, so routing it to a parameter makes
	 * the capture land wherever the game says, independent of where the particles actually are.
	 * Returns how many assignments were rewired.
	 */
	UFUNCTION(BlueprintCallable, Category="Ascend|Energy|Editor")
	static int32 DriveWriteWorldPositionFromUserParameter(UObject* ScriptOrEmitterOrSystem,
		const FString& UserParameterName);

	/**
	 * Duplicates an existing parameter-map getter in a graph and points the copy at another variable.
	 *
	 * Asking the stack to create a getter for a made-up input crashes the editor, so the getter is
	 * cloned from one the graph already has and its variable name swapped. Used to obtain a node that
	 * reads an external world position for the capture write.
	 */
	UFUNCTION(BlueprintCallable, Category="Ascend|Energy|Editor")
	static bool CloneParameterGetter(UObject* ScriptOrEmitterOrSystem, const FString& SourcePinNameContains,
		const FString& NewVariableName);

	/** Lists every parameter-map getter's variable name and type in a graph, for clone targeting. */
	UFUNCTION(BlueprintCallable, Category="Ascend|Energy|Editor")
	static TArray<FString> ListParameterGetters(UObject* ScriptOrEmitterOrSystem);

	/**
	 * Repoints the value written into `Local.Module.ParticleWorldPosition` at an existing getter.
	 *
	 * This is a pure pin rewire — the same operation the successful projection-pivot fork performs —
	 * so no node is created and the graph stays in a state the compiler accepts. The getter is matched
	 * by the name of the parameter it reads.
	 */
	UFUNCTION(BlueprintCallable, Category="Ascend|Energy|Editor")
	static bool RepointWritePositionToGetter(UObject* ScriptOrEmitterOrSystem,
		const FString& GetterPinNameContains);

	/**
	 * Links a **module script's** input pin to a parameter, through the stack's override pin.
	 *
	 * Unlike the emitter-side helper this targets a real, existing input of the module call, which is
	 * the path the editor itself takes when a user picks "link to parameter" — no node is created, so
	 * it cannot leave the graph in a state the compiler chokes on.
	 */
	UFUNCTION(BlueprintCallable, Category="Ascend|Energy|Editor")
	static bool LinkModuleInputToParameter(
		UObject* ScriptOrEmitterOrSystem,
		const FString& FunctionNameContains,
		const FString& InputPinName,
		const FString& InputTypeName,
		const FString& ParameterName);
};
