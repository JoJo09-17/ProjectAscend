"""Run in the Unreal editor after compiling the Magic module changes.

Authors 70 prototype scrolls (35 active / 35 passive), their catalog, and a
reusable scroll library from ScrollCatalogData.py. Existing spell tuning is
preserved when run again, except a canonical active with an exact zero cost is
migrated to its positive authored cost to enforce the paid-casting rule.
The progression catalog starts with five actives; every other scroll requires
its authored character level and an actual probabilistic drop. Dedicated cast animations remain future
content; the current spells use immediate casts and data-authored cooldowns.
"""
import json
from math import isfinite
import runpy
from pathlib import Path

import unreal


ASSETS = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
ROOT = "/Game/Combat/Magic"


def data_asset(name, asset_class):
    path = ROOT + "/" + name
    existing = unreal.load_asset(path) if ASSETS.does_asset_exist(path) else None
    if existing:
        assert isinstance(existing, asset_class), "Unexpected asset type: " + path
        return existing, False
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", asset_class)
    created = TOOLS.create_asset(name, ROOT, asset_class, factory)
    assert created, "Could not create " + path
    return created, True


DATA = runpy.run_path(str(Path(__file__).resolve().with_name("ScrollCatalogData.py")))
CONTENT_COUNTS = DATA["validate_catalog_data"]()
SPELLS = DATA["SCROLLS"]
ALL_IDS = [spec["spell_id"] for spec in SPELLS]


def merge_ids(existing, required):
    """Keep authored order and unknown custom IDs; only append missing IDs."""
    result = list(existing)
    present = {str(value).casefold() for value in result}
    for value in required:
        if str(value).casefold() not in present:
            result.append(value)
            present.add(str(value).casefold())
    return result


def without_managed_ids(existing):
    """Remove generated reward shortcuts while retaining independently authored entries."""
    managed = {value.casefold() for value in ALL_IDS}
    return [value for value in existing if str(value).casefold() not in managed]


def authored_value(key, value):
    if key == "element":
        return getattr(unreal.AscendElement, value)
    if key == "execution":
        return getattr(unreal.AscendScrollExecution, value)
    if key == "tint":
        return unreal.LinearColor(*value)
    if key == "passive_bonuses":
        bonuses = unreal.AscendScrollPassiveBonuses()
        for field, amount in value.items():
            bonuses.set_editor_property(field, amount)
        return bonuses
    return value


# Preserve the existing list, including assets authored outside this generator.
catalog, catalog_created = data_asset("DA_MagicScrollCatalog", unreal.AscendMagicScrollCatalog)
existing_scrolls = list(catalog.get_editor_property("scrolls"))
existing_by_id = {}
for entry in existing_scrolls:
    assert entry and isinstance(entry, unreal.AscendMagicScrollDefinition), "Invalid existing catalog entry"
    key = str(entry.get_editor_property("spell_id")).casefold()
    assert key not in existing_by_id, "Existing catalog contains duplicate spell ID: " + key
    existing_by_id[key] = entry

scrolls = []
created_paths = []
cost_repairs = []
progression_migrations = []
was_level_drop_catalog = catalog.get_editor_property("unlock_by_level_drops")
progression, progression_created = data_asset("DA_CharacterProgression", unreal.AscendCharacterProgressionDefinition)
if progression_created:
    for key, value in DATA["PROGRESSION_DEFAULTS"].items():
        progression.set_editor_property(key, value)
    created_paths.append(progression.get_path_name())
assert progression.is_valid_definition(), "Invalid character progression profile; existing tuning was not overwritten"
# Inspect the complete planned migration before modifying existing scroll assets.
planned_starters = {value.casefold() for value in DATA["STARTER_IDS"]}
planned_starters.update(str(value).casefold() for value in without_managed_ids(catalog.get_editor_property("starter_spells")))
planned_levels = {}
for spec in SPELLS:
    entry = existing_by_id.get(spec["spell_id"].casefold())
    canonical_path = ROOT + "/" + spec["asset"] + "." + spec["asset"]
    canonical = not entry or entry.get_path_name() == canonical_path
    apply_defaults = not entry or (canonical and not was_level_drop_catalog)
    required_level = spec["required_level"] if apply_defaults else entry.get_editor_property("required_level")
    drop_weight = spec["drop_weight"] if apply_defaults else entry.get_editor_property("drop_weight")
    planned_levels[spec["spell_id"].casefold()] = (required_level, drop_weight)
for key, entry in existing_by_id.items():
    if key not in planned_levels:
        planned_levels[key] = (entry.get_editor_property("required_level"), entry.get_editor_property("drop_weight"))
for key, (required_level, drop_weight) in planned_levels.items():
    assert 1 <= required_level <= progression.get_editor_property("max_level"), \
        "Scroll level exceeds the preserved progression profile: " + key
    assert key not in planned_starters or required_level == 1, "Starter must be available at level one: " + key
    assert isfinite(drop_weight) and drop_weight >= 0 and (key in planned_starters or drop_weight > 0), \
        "Non-starter requires a finite positive drop weight: " + key
assert ASSETS.save_loaded_asset(progression)
material_path = ROOT + "/M_MagicScrollVisual"
spell_material = unreal.load_asset(material_path) if ASSETS.does_asset_exist(material_path) else None
if not spell_material:
    spell_material = TOOLS.create_asset("M_MagicScrollVisual", ROOT, unreal.Material, unreal.MaterialFactoryNew())
    assert spell_material, material_path
    spell_material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    spell_material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    spell_material.set_editor_property("two_sided", True)
    material_edit = unreal.MaterialEditingLibrary
    color = material_edit.create_material_expression(spell_material, unreal.MaterialExpressionVectorParameter, -420, 0)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(0.3, 0.9, 0.65, 1.0))
    opacity = material_edit.create_material_expression(spell_material, unreal.MaterialExpressionScalarParameter, -420, 180)
    opacity.set_editor_property("parameter_name", "Opacity")
    opacity.set_editor_property("default_value", 0.75)
    assert material_edit.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    assert material_edit.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)
    material_edit.recompile_material(spell_material)
    created_paths.append(spell_material.get_path_name())
assert ASSETS.save_loaded_asset(spell_material)

for spec in SPELLS:
    expected_path = ROOT + "/" + spec["asset"] + "." + spec["asset"]
    existing = existing_by_id.get(spec["spell_id"].casefold())
    # If a designer supplied this ID through a custom asset, keep it and do not
    # edit that asset's tuning, presentation, or path.
    custom = bool(existing and existing.get_path_name() != expected_path)
    scroll, created = (existing, False) if custom else data_asset(spec["asset"], unreal.AscendMagicScrollDefinition)
    if created:
        for key, value in spec.items():
            if key not in ("asset", "icon_element"):
                scroll.set_editor_property(key, authored_value(key, value))
        created_paths.append(scroll.get_path_name())
    assert str(scroll.get_editor_property("spell_id")) == spec["spell_id"], scroll.get_path_name()
    if not custom and not created and not was_level_drop_catalog:
        # One-time acquisition migration, independent of all existing combat tuning.
        previous_level = scroll.get_editor_property("required_level")
        previous_weight = scroll.get_editor_property("drop_weight")
        scroll.set_editor_property("required_level", spec["required_level"])
        scroll.set_editor_property("drop_weight", spec["drop_weight"])
        progression_migrations.append(dict(spell_id=spec["spell_id"], previous_level=previous_level,
                                          previous_weight=previous_weight, required_level=spec["required_level"],
                                          drop_weight=spec["drop_weight"]))
    if not custom and not created and not scroll.is_passive() and scroll.get_editor_property("energy_cost") == 0.0:
        # This narrow migration fixes free actives only. Positive designer costs,
        # all other tuning, and externally authored assets remain unchanged.
        cost = spec["energy_cost"]
        scroll.set_editor_property("energy_cost", cost)
        repair = dict(spell_id=spec["spell_id"], asset=scroll.get_path_name(), previous=0.0, energy_cost=cost)
        cost_repairs.append(repair)
        unreal.log("MAGIC_SCROLL_ENERGY_COST_REPAIR " + json.dumps(repair, ensure_ascii=False))
    if not custom and not scroll.is_passive() and scroll.get_editor_property("mechanics_revision") < 1:
        for key, value in DATA["MECHANICS_UPGRADES"].get(spec["spell_id"], {}).items():
            scroll.set_editor_property(key, authored_value(key, value))
        scroll.set_editor_property("mechanics_revision", 1)
        unreal.log("MAGIC_SCROLL_MECHANICS_UPGRADE " + spec["spell_id"])
    assert scroll.is_passive() or scroll.get_editor_property("energy_cost") > 0.0, \
        "Active scroll requires a positive energy cost (custom assets are not modified): " + scroll.get_path_name()
    assert scroll.is_valid_definition(), scroll.get_path_name()
    if not custom:
        # Backfill presentation without resetting any existing gameplay tuning.
        if not scroll.get_editor_property("spell_material"):
            scroll.set_editor_property("spell_material", spell_material)
        if not scroll.get_editor_property("icon"):
            icon_path = "/Game/UI/Elements/Textures/T_Element_" + spec["icon_element"]
            icon = unreal.load_asset(icon_path)
            assert icon, icon_path
            scroll.set_editor_property("icon", icon)
        assert ASSETS.save_loaded_asset(scroll), scroll.get_path_name()
    scrolls.append(scroll)

merged_scrolls = list(existing_scrolls)
present = set(existing_by_id)
for scroll in scrolls:
    key = str(scroll.get_editor_property("spell_id")).casefold()
    if key not in present:
        merged_scrolls.append(scroll)
        present.add(key)
catalog.set_editor_property("scrolls", merged_scrolls)
custom_starters = without_managed_ids(catalog.get_editor_property("starter_spells"))
catalog.set_editor_property("starter_spells", merge_ids(DATA["STARTER_IDS"], custom_starters))
catalog.set_editor_property("starter_slots", list(DATA["DEFAULT_STARTER_SLOTS"]))
catalog.set_editor_property("unlock_by_dungeon_completions", False)
catalog.set_editor_property("unlock_by_level_drops", True)
catalog.set_editor_property("progression_profile", progression)
managed_ids = {value.casefold() for value in ALL_IDS}
custom_starter_ids = {str(value).casefold() for value in custom_starters}
# Unknown custom assets retain their own valid level and drop weight. Their old
# completion assignments are preserved only as migration metadata.
custom_completion_ids = [str(scroll.get_editor_property("spell_id")) for scroll in merged_scrolls
                         if str(scroll.get_editor_property("spell_id")).casefold() not in managed_ids | custom_starter_ids]
completion_rewards = list(catalog.get_editor_property("completion_rewards"))
if not completion_rewards:
    for required, reward_ids in DATA["COMPLETION_REWARDS"].items():
        reward = unreal.AscendScrollCompletionReward()
        reward.set_editor_property("required_completions", required)
        reward.set_editor_property("scroll_ids", merge_ids(reward_ids, custom_completion_ids if required == 4 else []))
        completion_rewards.append(reward)
    catalog.set_editor_property("completion_rewards", completion_rewards)
if catalog_created:
    created_paths.append(catalog.get_path_name())
# Keep historical discovery metadata and custom entries for compatibility.
# Level/drop mode ignores it: old repair flags, record interactions and completed
# runs cannot grant scrolls without an eligible actual drop.
rewards = dict(catalog.get_editor_property("discovery_rewards"))
bundles = dict(catalog.get_editor_property("discovery_bundles"))
assert catalog.is_valid_catalog(), "Magic catalog is invalid; existing tuning was not overwritten"
assert ASSETS.save_loaded_asset(catalog)

# The library provides a safe configuration point, without granting the collection.
library_path = ROOT + "/BP_MagicScrollLibrary"
library_bp = unreal.load_asset(library_path) if ASSETS.does_asset_exist(library_path) else None
if not library_bp:
    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", unreal.AscendMagicScrollLibrary)
    library_bp = TOOLS.create_asset("BP_MagicScrollLibrary", ROOT, unreal.Blueprint, factory)
    assert library_bp, library_path
    defaults = unreal.get_default_object(library_bp.generated_class())
    defaults.set_editor_property("title", "旅人卷轴书架")
    defaults.set_editor_property("safe_radius", 350.0)
    created_paths.append(library_bp.get_path_name())
defaults = unreal.get_default_object(library_bp.generated_class())
assert isinstance(defaults, unreal.AscendMagicScrollLibrary), "Unexpected library blueprint parent"
defaults.set_editor_property("scroll_ids", without_managed_ids(defaults.get_editor_property("scroll_ids")))
unreal.BlueprintEditorLibrary.compile_blueprint(library_bp)
assert ASSETS.save_loaded_asset(library_bp)

# Only add the playable demonstration to the currently open DevelopmentMap.
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
placement = "Skipped: current map is not DevelopmentMap"
if world and world.get_path_name().split(".")[0] == "/Game/Maps/DevelopmentMap":
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    all_actors = actors.get_all_level_actors()
    matches = [a for a in all_actors if a.actor_has_tag("MagicScrollLibrary")]
    assert len(matches) <= 1, "Several tagged magic libraries exist; resolve duplicates manually"
    if matches:
        library = matches[0]
        assert isinstance(library, unreal.AscendMagicScrollLibrary), "Tagged actor has unexpected class"
    else:
        starts = sorted([a for a in all_actors if isinstance(a, unreal.PlayerStart)], key=lambda a: a.get_path_name())
        assert starts, "DevelopmentMap has no PlayerStart; no automatic placement was made"
        start = starts[0]
        location = start.get_actor_location() + start.get_actor_right_vector() * 250.0
        # PlayerStart sits at capsule-center height; align the 120 cm stand to its ground.
        capsule = start.get_component_by_class(unreal.CapsuleComponent)
        if capsule:
            location.z += 60.0 - capsule.get_scaled_capsule_half_height()
        library = actors.spawn_actor_from_class(unreal.AscendMagicScrollLibrary, location)
        assert library, "Could not place scroll library"
        library.set_editor_property("tags", [unreal.Name("MagicScrollLibrary")])
        library.set_actor_label("旅人卷轴书架")
        library.set_editor_property("title", "旅人卷轴书架")
        library.set_editor_property("safe_radius", 350.0)
    library.set_editor_property("scroll_ids", without_managed_ids(library.get_editor_property("scroll_ids")))
    assert unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()
    placement = library.get_path_name()

report = dict(catalog=catalog.get_path_name(), spells=[s.get_path_name() for s in scrolls],
              material=spell_material.get_path_name(),
              created=created_paths, cost_repairs=cost_repairs,
              progression_profile=progression.get_path_name(),
              progression_tuning={key: progression.get_editor_property(key) for key in DATA["PROGRESSION_DEFAULTS"]},
              progression_migrations=progression_migrations,
              actual_active_costs={str(s.get_editor_property("spell_id")): s.get_editor_property("energy_cost")
                                   for s in merged_scrolls if not s.is_passive()},
              library=placement, content_counts=CONTENT_COUNTS,
              catalog_total=len(merged_scrolls), starter_ids=[str(value) for value in catalog.get_editor_property("starter_spells")],
              unlock_by_dungeon_completions=False, unlock_by_level_drops=True,
              preserved_custom_starter_ids=[str(value) for value in custom_starters],
              custom_scrolls_preserving_level_and_weight=custom_completion_ids,
              completion_rewards=[dict(required_completions=reward.get_editor_property("required_completions"),
                                       scroll_ids=[str(value) for value in reward.get_editor_property("scroll_ids")])
                                  for reward in completion_rewards],
              initial_unlock_count=len(catalog.get_editor_property("starter_spells")),
              scroll_progression={str(scroll.get_editor_property("spell_id")): dict(
                  required_level=scroll.get_editor_property("required_level"), drop_weight=scroll.get_editor_property("drop_weight"))
                  for scroll in merged_scrolls},
              eligible_nonstarter_counts={level: sum(scroll.get_editor_property("required_level") <= level
                  and not catalog.is_starter_scroll(scroll.get_editor_property("spell_id")) for scroll in merged_scrolls)
                  for level in range(1, progression.get_editor_property("max_level") + 1)},
              discovery_bundles={str(key): [str(value) for value in bundle.get_editor_property("scroll_ids")] for key, bundle in bundles.items()},
              note="70 prototype scrolls: start with one active per element. Reaching a level only admits scrolls to the drop pool; only actual drops teach non-starters. Existing progression tuning is preserved. Revision-one mechanic fields migrate once; later combat tuning is preserved. Legacy completion/discovery metadata does not grant rewards. Cast animations remain prototypes.")
# Career overlay follows the base catalog on fresh installs too; its revision preserves DA tuning.
runpy.run_path(str(Path(unreal.Paths.project_dir(), "Scripts/SetupProfessionScrolls.py")))
report["profession_overlay"] = "ProfessionRevision=1: 28 common, 14 Saber, 14 Fighter, 14 Archer; v5 profession/element loadouts"
Path(unreal.Paths.project_saved_dir(), "MagicScrollSetup.json").write_text(
    json.dumps(report, ensure_ascii=False, indent=2), encoding="utf-8")
unreal.log("MAGIC_SCROLL_SETUP_COMPLETE " + json.dumps(report, ensure_ascii=False))
