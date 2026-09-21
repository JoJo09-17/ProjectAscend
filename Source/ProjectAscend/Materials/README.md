# MaterialController

Create a Data Asset in the Content Browser and select **MaterialController**.
One asset describes one material presentation (for example a hit flash or buff).

- `MaterialSlots`: empty targets all slots; otherwise specify zero-based slot indices.
- `Duration`: seconds, or zero for an effect that lasts until explicitly removed. It is also
  the time span a curve is read over.
- `Playback`: **Once** removes the layer at the end of `Duration`; **Loop** restarts it and
  keeps going until the layer is removed.
- `Priority`: higher values override shared parameter names; the most recently
  applied effect wins at equal priority. Different parameter names compose.
- `Parameters|Custom`: `ScalarParameters`, `VectorParameters`, `TextureParameters` by
  name, for anything the dedicated sets below do not cover. Names must match parameters
  exposed by the target material; this system does not modify shaders. Texture parameters
  missing from the parent material are skipped instead of logged. Custom entries are always
  constant values.

## Rim parameters

`Parameters|Rim` is a first-class set: the names are built in, so nothing has to be typed
into a map. Enabling it drives these parameters on every targeted slot:

| Parameter | Material parameter | Type |
| --- | --- | --- |
| `RimColor` | `RimColor` | vector (RGB from its curve; alpha stays authored) |
| `RimExponentIn` | `RimExponentIn` | scalar |
| `RimIntensity` | `RimIntensity` | scalar |

`Rim.bEnabled` is on for new assets and simply drops the set from the applied parameters
when cleared. A material that does not expose these names ignores them.

## Per-parameter curves

Every one of those three parameters has **its own `bUseCurve` switch and its own inline
curve**, and the Details panel only shows the half that is in use:

- **`bUseCurve` off** — the `Value` field is shown and applied as a constant; the curve field
  is hidden.
- **`bUseCurve` on** — the curve field is shown and the `Value` field is hidden.

In curve mode the curve **is** the value:

```
applied value = Value,    when bUseCurve is off
applied value = curve,    when bUseCurve is on
```

Each curve is an **inline `FRuntimeFloatCurve` edited in the Details panel** — the same kind
of curve widget Niagara uses. Click the graph to add keyframes, drag them, and set the interp
and tangent mode per key. No separate curve asset to create or keep in sync.

**The curve's time axis is seconds since the layer was applied**, so its keys span `0` to
`Duration`: a 0.2 s effect wants keys at 0 and 0.2. That keeps one time unit across the asset
and makes the sweep exact — the layer sweeps the whole curve once, and with `Playback` set to
Loop it sweeps again on every cycle. A curve whose keys reach past `Duration` simply will not
finish before the layer ends. A curve with `bUseCurve` on but no keys reads as 1, so switching
it on without authoring anything changes nothing.

Because the curves are per parameter, each one shapes its own timing: intensity can fade out
while the exponent holds, or the colour can flash and settle. `RimColor`'s curve drives RGB,
and its alpha always comes from `Value` because a scalar curve cannot express one. Custom map
parameters are never curved.

Only an effect that actually samples a curve keeps the component ticking while it plays; an
effect with no curves and no duration still never ticks. A persistent effect (`Duration` 0)
holds each curve's value at time 0.

## Editor preview

`AscendMaterialPreviewSubsystem` (editor only, created on demand) shows an asset on real
level geometry without entering PIE. It is deliberately three steps, so nothing happens to a
model until you ask for it:

1. Keep the Data Asset open in the Details panel.
2. Press **Preview on selected actor** in the asset's `Ascend|Preview` category. This arms a
   snap: the next model clicked in the level viewport is bound.
3. Click a model. That mesh is bound and its material slots are replaced with the subsystem's
   private MIDs. The overlay shows the asset's values at time 0 but **nothing is animating
   yet**, and parameter or curve edits show up on it immediately.
4. Press **Add Effect** to start the DA on the bound model, played **Once** or **Loop** per
   the asset's `Playback`. Pressing it again restarts the same layer instead of stacking a
   second copy, so it doubles as a replay button.
5. Press **Stop editor preview** to put the original materials back.

Selecting models while nothing is armed leaves their materials alone, so normal level editing
is unaffected.

The private MIDs live on an ownerless, transient `MaterialControllerComponent`, so no actor
joins the level: nothing is saved, the outliner stays clean, and the previewed map is never
pinned by a reference. The preview is dropped before PIE and when a new map opens.
`SetPreviewFollowsSelection(false)` keeps the bound overlay but stops following clicks;
Python can drive the same API through
`unreal.get_editor_subsystem(unreal.AscendMaterialPreviewSubsystem)`, which also exposes
`SnapPreviewToSelection`, `BindPreviewMesh`, `PlayPreviewEffect`, `SetPreviewPlayback` and
`StopPreviewEffect`.

The subsystem resamples the playing layer every editor frame, because a keyframe drag inside
an inline curve does not reach the asset's own edit hooks; the bound preview therefore
follows curve and parameter edits by itself.

The preview applies its layer with a duration override so an authored `Duration` cannot make
a validation effect fade out mid-edit; the life curve still spans the authored duration, so
the preview shows the curve's value at time 0. The subsystem also resamples that layer every
editor frame, because a keyframe drag inside the inline curve does not reach the asset's own
edit hooks; the bound preview therefore follows curve and parameter edits by itself.

Selection comes from the editor's own picking, so the normal selection brush, clicking a
component in the viewport, or picking an actor in the outliner all work. No custom viewport
tool or key binding is added.

End-to-end check on a live level, run through `Scripts/RunEditorPython.py` with the editor
open, in this order:

1. `Scripts/VerifyMaterialEditorPreview.py` — arms the snap, asserts arming changes nothing,
   clicks a model and asserts the overlay is bound but not playing, presses Add Effect and
   checks the constants on the MID, then switches on the intensity curve and checks the MIDs
   belong to an ownerless transient component rather than the level actor.
2. `Scripts/VerifyMaterialPreviewCurveLive.py` — a second command, so the editor has ticked
   real frames in between: asserts the looping preview is still playing and follows the
   intensity curve on its own, while the parameters whose switch is off stay constant.
3. `Scripts/VerifyMaterialPreviewTeardown.py` — Add Effect restarts instead of stacking, Stop
   Effect keeps the overlay bound and playable, and clearing restores the authored materials.

`Scripts/RepairOrphanPreviewMIDs.py` reports (and can repair) a level that was saved while a
preview was live.

Every Ascend base character has a `MaterialController` component. In Blueprint,
call `ApplyController(DA)` on it and retain the returned handle. Zero means failure.
Call `RemoveController(handle)` when a buff ends, or `RemoveControllersByAsset(DA)`
to remove every application of that asset. Timed effects expire automatically, or repeat when
the asset's `Playback` is Loop. Reapplication adds a separate layer, rather than refreshing an
earlier handle.
`ApplyController(DA, DurationOverride, bLoop)` overrides the lifetime and the playback for
that one layer: a negative duration (the default) uses the asset's `Duration`, zero makes the
layer persist, and `bLoop` is what the editor preview passes for a looping asset.

The component lazily creates private dynamic material instances for the character's
main mesh on the first application, and reuses them. For another mesh (weapons,
accessories, etc.), use another component and call `InitializeMaterials(mesh)`.
After changing a mesh/material loadout, reinitialize explicitly; this clears effects.

`ClearControllers` restores baseline parameters while retaining the private MIDs.
`RestoreOriginalMaterials` also puts the original material objects back. Original
MID parameters are copied into the private instances; shared materials and Data
Assets are never changed. Do not write effect parameters directly into these private
MIDs: recomposition resets them. Use another controller layer instead.

No buff/damage event is automatically connected. Configure matching material
parameters and invoke the component from the relevant gameplay event first. The enemy hit
reaction is the first wiring: `UAscendMeleeProfile::HitReactionMaterial` points at a
MaterialController and `AAscendEnemyCharacter::PlayHitReactionMaterial` applies it when the
hit montage actually plays — replacing rather than stacking on rapid hits, and clearing it on
death. See `Docs/ImpactFX.md`.

Automation tests: `Ascend.Materials.ControllerLifecycle` covers per-component MID
isolation, independent effect handles, timed expiry, persistence, and restoration;
`Ascend.Materials.DedicatedParameters` covers the built-in rim set, the custom maps, and the
per-parameter curve switches including the off case, empty curves and independent curves;
`Ascend.Materials.LifeCurvePlayback` covers curve resampling over the layer's own duration,
Once expiry, Loop wrapping, and the editor preview's duration override;
`Ascend.Materials.EditorPreviewStack` covers the MID stack the editor preview builds on top
of a level material, including inherited parameters and live re-apply.
`Ascend.Combat.Enemy.HitReaction` covers the hit-reaction wiring: the material starts with the
montage, its curves and constants reach the MID, rapid hits keep one layer, clearing returns
the parameters to baseline, and death clears it.
