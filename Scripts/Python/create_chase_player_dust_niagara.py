# Génère NS_ChasePlayerDust (dans /Game/FX) : la poussière bleue qui s'échappe du joueur pendant la poursuite
# et se fait aspirer vers la Créature (demande GP, 12/12/2026). Puis l'assigne à
# DA_Entity_Creature > Chase Player Dust Particles.
#
# Prérequis : le C++ a été recompilé (la propriété ChasePlayerDustParticles doit exister sur UCreatureEntityType).
#
# À lancer DANS l'éditeur : Tools > Execute Python Script... > choisir ce fichier.
#
# NS_ChasePlayerDust est une copie de NS_BlueDust, le Niagara de la TRACE : mêmes particules (Ground + Motes,
# M_BlueDustParticle) et mêmes paramètres User. Le mouvement d'aspiration vient du code (AChaseDustWisp), qui
# fait voyager le segment du joueur à la tête : aucun module à ajouter (l'API Python ne sait pas en construire).
# Une copie plutôt que NS_BlueDust lui-même : on peut la retoucher à la main sans changer la trace.
#
# Version précédente (12/12/2026 matin) : copie de NS_CreatureDetection, trop proche de l'aspiration de la Créature.
# Une copie sans la marque SOURCE_TAG est donc supprimée puis recréée depuis NS_BlueDust.

import unreal

FX_DIR = "/Game/FX"
SOURCE_PATH = "/Game/FX/NS_BlueDust"
SYSTEM_NAME = "NS_ChasePlayerDust"
CREATURE_TYPE_PATH = "/Game/Data/Entities/DA_Entity_Creature"
SOURCE_TAG = "ChasePlayerDustSource"   # métadonnée posée sur la copie : de quel Niagara elle vient

eal = unreal.EditorAssetLibrary


def build_system():
    system_path = f"{FX_DIR}/{SYSTEM_NAME}"
    if eal.does_asset_exist(system_path):
        existing = eal.load_asset(system_path)
        if existing and eal.get_metadata_tag(existing, SOURCE_TAG) == SOURCE_PATH:
            unreal.log_warning(f"[ChasePlayerDust] {system_path} existe déjà (copie de NS_BlueDust) : réutilisé tel quel.")
            return existing
        unreal.log_warning(f"[ChasePlayerDust] {system_path} vient d'une ancienne version : supprimé puis recréé.")
        if not eal.delete_asset(system_path):
            unreal.log_error(f"[ChasePlayerDust] Suppression de {system_path} impossible (ouvert ?). Le fermer et relancer.")
            return None
        # L'asset supprimé reste en mémoire jusqu'au prochain ramasse-miettes : sans lui, la copie au même chemin
        # échoue (« An asset already exists at this location »)
        unreal.SystemLibrary.collect_garbage()
        if eal.does_asset_exist(system_path):
            unreal.log_error(f"[ChasePlayerDust] {system_path} est encore là après suppression. Le supprimer à la main "
                             "dans le Content Browser (ou redémarrer l'éditeur), puis relancer ce script.")
            return None

    if not eal.does_asset_exist(SOURCE_PATH):
        unreal.log_error(f"[ChasePlayerDust] {SOURCE_PATH} introuvable : impossible de créer {SYSTEM_NAME}.")
        return None

    # Un lancement précédent a pu supprimer l'ancienne copie sans la retirer de la mémoire : on nettoie avant de copier
    unreal.SystemLibrary.collect_garbage()
    system = eal.duplicate_asset(SOURCE_PATH, system_path)
    if not system:
        unreal.log_error(f"[ChasePlayerDust] Copie de {SOURCE_PATH} vers {system_path} impossible.")
        return None
    eal.set_metadata_tag(system, SOURCE_TAG, SOURCE_PATH)
    eal.save_asset(system_path)
    unreal.log(f"[ChasePlayerDust] {system_path} créé (copie de {SOURCE_PATH}).")
    return system


def assign_to_creature_type(system):
    creature_type = eal.load_asset(CREATURE_TYPE_PATH)
    if not creature_type:
        unreal.log_error(f"[ChasePlayerDust] {CREATURE_TYPE_PATH} introuvable : assigner Chase Player Dust Particles à la main.")
        return
    try:
        creature_type.set_editor_property("chase_player_dust_particles", system)
    except Exception as error:   # propriété absente = C++ pas encore recompilé
        unreal.log_error(f"[ChasePlayerDust] Impossible de régler Chase Player Dust Particles ({error}). "
                         "Recompiler le C++ puis relancer.")
        return
    eal.save_asset(CREATURE_TYPE_PATH)
    unreal.log(f"[ChasePlayerDust] {CREATURE_TYPE_PATH} > Chase Player Dust Particles = {system.get_name()}.")


niagara_system = build_system()
if niagara_system:
    assign_to_creature_type(niagara_system)
