# Génère le néon rouge des liens du trajet de la Créature : MI_LinkNeonCreature (dans /Game/Materials),
# puis l'assigne à DA_Entity_Creature > Path Link Material.
#
# Prérequis : MI_LinkNeon existe (create_link_neon_material.py) et le C++ a été recompilé
# (la propriété PathLinkMaterial doit exister sur UCreatureEntityType).
#
# À lancer DANS l'éditeur : Tools > Execute Python Script... > choisir ce fichier.
#
# MI_LinkNeonCreature est une instance ENFANT de MI_LinkNeon : elle ne change que NeonColor (rouge).
# GlowIntensity, PulseSpeed, PulseAmount sont hérités : régler MI_LinkNeon règle aussi le rouge
# (sauf si on coche ces paramètres dans MI_LinkNeonCreature pour les surcharger).

import unreal

MATERIAL_DIR = "/Game/Materials"
PARENT_PATH = "/Game/Materials/MI_LinkNeon"
INSTANCE_NAME = "MI_LinkNeonCreature"
CREATURE_TYPE_PATH = "/Game/Data/Entities/DA_Entity_Creature"
NEON_RED = unreal.LinearColor(1.0, 0.05, 0.02, 1.0)

mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


def build_instance():
    instance_path = f"{MATERIAL_DIR}/{INSTANCE_NAME}"
    if eal.does_asset_exist(instance_path):
        unreal.log_warning(f"[LinkNeon] {instance_path} existe déjà : réutilisé tel quel.")
        return eal.load_asset(instance_path)

    parent = eal.load_asset(PARENT_PATH)
    if not parent:
        unreal.log_error(f"[LinkNeon] {PARENT_PATH} introuvable : lancer d'abord create_link_neon_material.py.")
        return None

    instance = asset_tools.create_asset(INSTANCE_NAME, MATERIAL_DIR, unreal.MaterialInstanceConstant,
                                        unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(instance, parent)
    # Seule surcharge : la couleur. Le reste suit MI_LinkNeon.
    mel.set_material_instance_vector_parameter_value(instance, "NeonColor", NEON_RED)
    mel.update_material_instance(instance)
    eal.save_asset(instance_path)
    unreal.log(f"[LinkNeon] {instance_path} créé (enfant de MI_LinkNeon, NeonColor rouge).")
    return instance


def assign_to_creature_type(material):
    creature_type = eal.load_asset(CREATURE_TYPE_PATH)
    if not creature_type:
        unreal.log_error(f"[LinkNeon] {CREATURE_TYPE_PATH} introuvable : assigner Path Link Material à la main.")
        return
    try:
        creature_type.set_editor_property("path_link_material", material)
    except Exception as error:   # propriété absente = C++ pas encore recompilé
        unreal.log_error(f"[LinkNeon] Impossible de régler Path Link Material ({error}). Recompiler le C++ puis relancer.")
        return
    eal.save_asset(CREATURE_TYPE_PATH)
    unreal.log(f"[LinkNeon] {CREATURE_TYPE_PATH} > Path Link Material = {material.get_name()}.")


created = build_instance()
if created:
    assign_to_creature_type(created)
