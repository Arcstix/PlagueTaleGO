# Génère le rouge lumineux des points de détection : MI_DetectionPointNeon (dans /Game/Materials),
# puis l'assigne à DA_Entity_Creature > Detection Point Active Material.
#
# Prérequis : MI_LinkNeon existe (create_link_neon_material.py) et le C++ a été recompilé
# (la propriété DetectionPointActiveMaterial doit exister sur UCreatureEntityType).
#
# À lancer DANS l'éditeur : Tools > Execute Python Script... > choisir ce fichier.
#
# MI_DetectionPointNeon est une instance ENFANT de MI_LinkNeon (même matériau néon, qui lit PerInstanceCustomData[0]).
# Elle surcharge la couleur (rouge) et la lueur (plus faible : un cube couvre toute la case, beaucoup plus que un trait).

import unreal

MATERIAL_DIR = "/Game/Materials"
PARENT_PATH = "/Game/Materials/MI_LinkNeon"
INSTANCE_NAME = "MI_DetectionPointNeon"
CREATURE_TYPE_PATH = "/Game/Data/Entities/DA_Entity_Creature"
NEON_RED = unreal.LinearColor(1.0, 0.03, 0.02, 1.0)
GLOW_INTENSITY = 4.0

mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


def build_instance():
    instance_path = f"{MATERIAL_DIR}/{INSTANCE_NAME}"
    if eal.does_asset_exist(instance_path):
        unreal.log_warning(f"[DetectionNeon] {instance_path} existe déjà : réutilisé tel quel.")
        return eal.load_asset(instance_path)

    parent = eal.load_asset(PARENT_PATH)
    if not parent:
        unreal.log_error(f"[DetectionNeon] {PARENT_PATH} introuvable : lancer d'abord create_link_neon_material.py.")
        return None

    instance = asset_tools.create_asset(INSTANCE_NAME, MATERIAL_DIR, unreal.MaterialInstanceConstant,
                                        unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(instance, parent)
    mel.set_material_instance_vector_parameter_value(instance, "NeonColor", NEON_RED)
    mel.set_material_instance_scalar_parameter_value(instance, "GlowIntensity", GLOW_INTENSITY)
    mel.update_material_instance(instance)
    eal.save_asset(instance_path)
    unreal.log(f"[DetectionNeon] {instance_path} créé (enfant de MI_LinkNeon, rouge, GlowIntensity {GLOW_INTENSITY}).")
    return instance


def assign_to_creature_type(material):
    creature_type = eal.load_asset(CREATURE_TYPE_PATH)
    if not creature_type:
        unreal.log_error(f"[DetectionNeon] {CREATURE_TYPE_PATH} introuvable : assigner le matériau à la main.")
        return
    try:
        creature_type.set_editor_property("detection_point_active_material", material)
    except Exception as error:   # propriété absente = C++ pas encore recompilé
        unreal.log_error(f"[DetectionNeon] Impossible de régler Detection Point Active Material ({error}). Recompiler le C++ puis relancer.")
        return
    eal.save_asset(CREATURE_TYPE_PATH)
    unreal.log(f"[DetectionNeon] {CREATURE_TYPE_PATH} > Detection Point Active Material = {material.get_name()}.")


created = build_instance()
if created:
    assign_to_creature_type(created)
