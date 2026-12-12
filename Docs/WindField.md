# Ascend rolling wind field

The local GPU field is a signed RGB velocity volume (cm/s). It has no pressure projection. The implementation follows the uniform local volume, motor injection and 2D slice debugging described in Rupert Renard's [GDC 2019 Wind Simulation in God of War slides](https://media.gdcvault.com/gdc2019/presentations/Renard_Rupert_Wind_Simulation.pdf), with a simpler backward advection pass and three diffusion iterations.

## Set up

1. A local `AscendWindFieldActor` is spawned automatically when a playable world begins if the level has none. Place one in a level to override its defaults. Fetch it from `AscendWindWorldSubsystem.GetActiveField`. By default it follows the first local player's pawn; set `FollowActor` or call `SetFieldCenter` to take control for cinematics, spectating or multiplayer views.
2. Place `AscendWindMotorActor` instances, or add `AscendWindMotorComponent` to VFX actors and attach it to the relevant socket. The component's local X axis is its directional / vortex axis. Set type to Directional, Omni, Vortex or Blocker. Use Sphere or an oriented Box. Assign `AscendWindMotorProfile` data assets when effects need shared tuning; `/Game/Combat/Wind/DA_WindDirectional_Default` is a starting profile. A curve drives strength from the motor's activation time and attached velocity can be added.
3. Open **Window → Wind Field Preview**. The selected field is shown, or the first field in the editor world. The atlas is `(GridX * GridZ) × GridY`; each horizontal tile is a Z slice. Grey RGB represents zero velocity; click the mode button for red magnitude. `r.Wind.DebugWireframe 1` draws the field bounds and motors. Selecting a motor actor shows its authoring gizmo.
4. Grid resolution rounds every axis up to a multiple of eight. Default 32×32×16 over 3200³ cm uses 100×100×200 cm cells. The signed `PF_FloatRGBA` format costs 128 KiB per 3D target at this size, plus a 128 KiB float preview atlas. `PF_FloatR11G11B10` was rejected because it cannot represent negative velocity without an encoding range and decode in every consumer.

## Consumers

The stable volume is `Field.WindVolume`; all RDG work ends in this same render target. The scratch target is private. Render ordering still matters: materials and Niagara systems should sample after the field's compute command in the frame.

**Material:** use a dynamic material instance with a `VolumeTexture` parameter named `WindVolume` and call `BindMaterial(MID)`. Compute `UVW = (AbsoluteWorldPosition - WindGridMin.xyz) / WindGridSize.xyz`; sample the volume with a TextureObjectParameter and TextureSampleParameterVolume (or a custom HLSL sample). The binding refreshes the texture and coordinates each tick. `/Game/Combat/Wind/MPC_WindField` contains `WindGridMin`, `WindGridSize` and `WindGridDimensions` and is assigned by default. Unreal MPCs do not carry texture parameters, so the MID supplies `WindVolume`.

**Niagara:** add a GPU user parameter `User.WindField` of type **Ascend Wind Vector Field**, then call `BindNiagara(NiagaraComponent)`. The custom DI inherits `SampleVolumeTexture`, `LoadVolumeTexture` and `TextureDimensions3D`, and adds `GetWindBounds` and `SampleWindWorld`. The binder also supplies `User.WindVolume`, `User.WindGridMin`, `User.WindGridSize` and `User.WindGridDimensions` for graph modules that use the built-in Volume Texture Sample DI. GPU Niagara is required for volume sampling. Wind velocity is cm/s, so multiply by Niagara delta time when integrating positions.

**FluidNinjaCpp:** every `UFluidNinjaCppComponent` receives registered wind motors by default through `bReceiveWindMotors`. SmokeFire and SimplePainter add the projected motor velocity to the signed RG channels of their painter while preserving BA density. SimplePainter with double buffering updates both its persistent painter and its public composite target. SideViewWater applies motor acceleration to wet grid faces before its fixed-step update; the public water target stores mass in R and horizontal/vertical velocity in G/B. All modes use the same Sphere/OBB motor shapes, strength curves, attachment velocity, and blocker-last order. `WindPainterVelocityScale` and `WindWaterForceScale` are per-component tuning values. SimplePainter switches to floating-point painter targets when wind is enabled so negative velocity survives. Set `bReceiveWindMotors = false` on a component to exclude it.

The motor's `bEnabled` property controls injection in PIE, including placed Blueprint motors whose component `AutoActivate` is off. The default painter velocity scale is `0.005`; a Ninja component configured to pause when unseen resumes its simulation once visible.

## Pipeline and tuning

Each update starts with an optional clear or scroll. Origin changes snap to full cell offsets, and the separate scroll pass uses trilinear sampling; integer offsets keep existing cells exact while new edges receive environment wind. Motors are conservatively culled against the field box on CPU and tested against sphere / OBB on GPU. Blockers are appended last to the injection buffer so they overwrite wind injected by other motors. Then backward semi-Lagrangian advection and three 6-neighbor diffusion passes run. Out-of-range neighbor loads return `EnvironmentWind`. A conditional Copy pass ensures the final result lives in `WindVolume` irrespective of pass count. The 2D preview is generated from that fixed output.

`r.Wind.Enabled`, `r.Wind.Injection`, `r.Wind.Simulation`, `r.Wind.Scrolling`, `r.Wind.Preview` and `r.Wind.DebugWireframe` control the whole system or each stage. `r.Wind.Ninja` controls the FluidNinjaCpp bridge; the master and injection switches also disable that bridge. `r.Wind.Simulation 0` lets you inspect injection without transport. `r.Wind.Injection 0` lets you inspect scrolling and transport independently.

The motor registry is per World and is disabled on dedicated servers. This is a GPU presentation field; it does not affect combat movement, root motion, hit reactions or gameplay physics until a consumer opts in. With no pressure projection, the field does not enforce incompressibility or physically correct wall flow.

## Verification

With the editor running, `python Scripts/VerifyWindField.py` creates temporary field and motor actors, reads the GPU preview back, and checks signed environment wind, injection, scrolling, new edges, simulation and blocker order. `python Scripts/VerifyWindPIE.py` checks that a playable world automatically creates one field and that it ticks. Both tests clean up their temporary state. `python Scripts/SetupWindAssets.py` recreates the starter MPC and profile if they are missing; it leaves existing authored assets alone.

`python Scripts/RunEditorPython.py Scripts/VerifyWindNinjaBridge.py` checks two SmokeFire configurations, SimplePainter's public output, SideViewWater's wet-cell velocity, and blocker precedence across the painter modes. Its actors are temporary.
`python Scripts/VerifyWindNinjaPIE.py` checks that a placed, non-AutoActivate motor affects a Ninja painter in PIE and that switching `bEnabled` off stops injection.
