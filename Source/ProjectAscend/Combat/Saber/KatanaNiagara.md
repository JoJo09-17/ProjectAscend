# Saber Katana Niagara animation binding

## Current status: removed at user request (2026-09-28)

Both Katana Niagara systems have been unbound from Manny and HellGirl Saber attack/skill montages using `Scripts/RemoveSaberKatanaNiagara.py`. The source particle assets and hand IK repairs remain. Damage and wind notifications are preserved. The binding setup and verification notes below describe the former setup; running the binding scripts would restore it.

## Former binding and alignment repair

Systems: `/Game/ArtAsset/VFX/Niagara/Katana/NS_Katana_LightAttack_001` and `NS_Katana_Trail`.

`Scripts/BindSaberKatanaNiagara.py` authors two Timed Niagara Effect states per existing melee hit window on the dedicated `Katana Niagara` montage track. It covers 8 normal light/heavy montages and 6 attacking skill montages per profile (14 montages, 28 states). Both Manny's original profile and the currently configured HellGirl Saber profile were updated: 28 montages and 56 states total. `Scripts/BindHellGirlKatanaNiagara.py` selects the retargeted profile. Non-attacking stages remain without FX.

Both systems attach to the equipped Katana's hand bone using the weapon attachment transform composed with the blade-center transform. System X aligns with the blade axis. Start/end times follow the current damage window. End events deactivate emission and allow existing particles to finish naturally. Parameters remain editable on each Notify. Re-running the setup replaces only this dedicated track's events.

2026-09-28 alignment repair: `NS_Katana_Trail` now uses `CustomSideVector`, because `Particles.RibbonFacing = Engine.Owner.SystemXAxis` represents the blade's longitudinal axis. `Custom` interprets the same vector as a surface normal and rotates the ribbon width away from the blade. Actual simulation-cache verification confirmed 25 particles follow the moved component path (0 cm perpendicular offset) and the requested blade axis (vector error below 1e-6). Ribbon width remains 50 cm.

`Scripts/FixKatanaHandIKAndRibbon.py` also repaired static `ik_hand_gun`, `ik_hand_r`, and `ik_hand_l` tracks in 28 Manny/HellGirl attack sequences, including skills. Targets now follow the corresponding FK hand, with the gun-parent movement resolved before computing child-local tracks. At 21 times per sequence, maximum hand error was 0.752 cm / 0.464 degrees; root, pelvis, FK hands, feet and foot IK positions were unchanged. The ribbon itself follows `hand_r`, so this hand IK defect is separate from the confirmed renderer-axis defect. Reports: `Saved/KatanaHandIKRepair.json`, `Saved/KatanaRibbonGeometry.json`. Full in-game visual inspection under actual combo inputs remains outstanding.

Saved assets were checked for both system references and matching hit-window times. `Ascend.Combat.Saber.MixedCombo` and `Ascend.Combat.Saber.SkillSlots` passed. Full PIE visual/cancellation QA was interrupted by a separate task restarting the shared editor; do not treat it as passed. `Scripts/VerifySaberKatanaNiagaraPIE.py` requires a Saber player already selected and never changes character DA configuration.
