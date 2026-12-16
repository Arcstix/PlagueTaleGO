#pragma once

#include "NativeGameplayTags.h"

/**
 * Gameplay Tags « natifs » des événements sonores : un tag = un moment du jeu qui joue un son.
 *
 * Le code ne connaît jamais un son directement : il demande « joue Audio.Player.Footstep »
 * à UBoardAudioSubsystem, et c'est la bibliothèque (DA_AudioLibrary) qui dit quel son jouer.
 * Équivalent Godot : l'enum SOUND_EFFECT_TYPE de l'AudioManager, mais hiérarchique
 * (Audio.Player.*, Audio.Game.*) et proposé en liste déroulante dans l'éditeur.
 *
 * - Ajouter un événement : UE_DECLARE ici + UE_DEFINE dans AudioTags.cpp, appeler le subsystem
 *   là où l'événement a lieu, puis l'ajouter au registre des événements (Source/PlagueTaleGO/Audio/CLAUDE.md).
 * - Un tag sans son dans la bibliothèque ne casse rien : warning [Audio] une fois, puis silence.
 */
namespace AudioTags
{
	// Pas du joueur au début de chaque déplacement (3D, son court ; contexte : type de la case de destination).
	// Joué via ABoardPawn::MoveSoundEvent, réglé dans BP_PlayerPawn
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Player_Footstep);

	// Victoire : le joueur atteint une sortie (2D, son court)
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Game_Victory);

	// Défaite : le joueur est attrapé (2D, son court)
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Game_Defeat);

	// Survol d'une case cliquable sans objet (2D, son court ; contexte : type de la case)
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(UI_HoverNode);

	// Survol d'une case cliquable qui donne un objet : remplace UI_HoverNode (2D, son court ; contexte : type de l'objet)
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(UI_HoverItem);

	// Utilisation d'un objet, sur la case du joueur (3D, son court ; contexte : type de l'objet)
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Use);

	// Ramassage d'un objet, sur la case du joueur (3D, son court ; contexte : type de l'objet)
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Pickup);

	// Clic sur une case non jouable pendant que le joueur peut agir, sans glisser la caméra (2D, son court ; contexte : type de la case)
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(UI_ClickDenied);

	// --- Créature (contexte : type de la Créature) ---
	
	// Prévient que le ver spawn au prochain tour (2D, son court).
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Creature_SpawnWarning);
	
	// Réapparition sur son trou (3D, son court). Pas au début du niveau : elle y est déjà
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Creature_Spawn);

	// Début de chaque pas (3D, son court ; contexte : type de la case de destination). Joué via ABoardPawn::MoveSoundEvent, réglé dans BP_WormPawn
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Creature_Move);

	// Tour d'alerte avant une détection : de l'affichage de la zone jusqu'à l'aspiration (boucle 3D attachée)
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Creature_Preparing);

	// Détection : elle aspire sa zone, juste après Preparing, poussière trouvée ou non (3D, son court)
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Creature_Inhale);

	// Début de la chasse : joueur ou trace trouvé (2D, son court)
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Creature_Detected);

	// Ambiance de chasse : tant qu'au moins une Créature chasse, coupée en fin de partie (boucle 2D partagée)
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Creature_ChaseLoop);

	// --- Menu principal (tous 2D, sons courts) ---

	// Un bouton de menu devient surligné : survol souris ou sélection clavier (UMenuNavigableWidget::HoverSound)
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Menu_ButtonHover);

	// Un bouton de menu est validé (UMenuButtonWidget::ClickSound)
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Menu_ButtonClick);

	// Action refusée : niveau verrouillé, bouton indisponible, option déjà à sa limite
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Menu_Denied);

	// Écran titre → sélection des niveaux (début du fondu)
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Menu_Start);

	// Sélection des niveaux → écran titre (début du fondu)
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Menu_Back);

	// La caméra du rail part vers un autre niveau
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Menu_RailStep);

	// La souris passe sur la zone d'un niveau
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Menu_LevelHover);

	// Rapprochement de la caméra sur la zone d'un niveau
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Menu_LevelFocus);

	// Retour de la caméra sur le rail depuis la zone d'un niveau
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Menu_LevelUnfocus);

	// Lancement d'un niveau (début du fondu au noir)
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Menu_LevelLaunch);

	// La valeur d'une ligne d'option change (UMenuOptionWidget::ChangeSound)
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Menu_OptionChange);

	// Ouverture du menu pause en jeu
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Menu_PauseOpen);

	// Fermeture du menu pause (retour au jeu)
	PLAGUETALEGO_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Menu_PauseClose);
}
