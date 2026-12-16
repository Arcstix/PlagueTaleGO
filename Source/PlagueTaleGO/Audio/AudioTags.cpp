#include "AudioTags.h"

namespace AudioTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Player_Footstep, "Audio.Player.Footstep", "Pas du joueur au début de chaque déplacement (3D). Varie selon le type de la case de destination.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Game_Victory, "Audio.Game.Victory", "Victoire : le joueur atteint une sortie (2D).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Game_Defeat, "Audio.Game.Defeat", "Défaite : le joueur est attrapé (2D).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(UI_HoverNode, "Audio.UI.HoverNode", "Survol d'une case cliquable sans objet (2D). Varie selon le type de la case.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(UI_HoverItem, "Audio.UI.HoverItem", "Survol d'une case cliquable qui donne un objet (2D). Varie selon le type de l'objet.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Use, "Audio.Item.Use", "Utilisation d'un objet, sur la case du joueur (3D). Varie selon le type de l'objet.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Pickup, "Audio.Item.Pickup", "Ramassage d'un objet, sur la case du joueur (3D). Varie selon le type de l'objet.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(UI_ClickDenied, "Audio.UI.ClickDenied", "Clic sur une case non jouable, sans glisser la caméra (2D). Varie selon le type de la case.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Creature_SpawnWarning, "Audio.Creature.SpawnWarning", "Créature : avertissement de spawn au prochain tour (2D).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Creature_Spawn, "Audio.Creature.Spawn", "Créature : réapparition sur son trou (3D).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Creature_Move, "Audio.Creature.Move", "Créature : début de chaque pas (3D). Réglé dans BP_WormPawn (Move Sound Event).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Creature_Preparing, "Audio.Creature.Preparing", "Créature : tour d'alerte avant une détection, jusqu'à l'aspiration (boucle 3D).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Creature_Inhale, "Audio.Creature.Inhale", "Créature : aspiration de la zone, juste après Preparing, poussière trouvée ou non (3D).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Creature_Detected, "Audio.Creature.Detected", "Créature : début de la chasse, joueur ou trace trouvé (2D).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Creature_ChaseLoop, "Audio.Creature.ChaseLoop", "Ambiance de chasse, tant qu'une Créature chasse (boucle 2D).");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Menu_ButtonHover, "Audio.Menu.ButtonHover", "Menu : un bouton devient surligné, souris ou clavier (2D).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Menu_ButtonClick, "Audio.Menu.ButtonClick", "Menu : un bouton est validé (2D).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Menu_Denied, "Audio.Menu.Denied", "Menu : action refusée, niveau verrouillé, bouton indisponible ou option à sa limite (2D).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Menu_Start, "Audio.Menu.Start", "Menu : écran titre vers la sélection des niveaux (2D).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Menu_Back, "Audio.Menu.Back", "Menu : sélection des niveaux vers l'écran titre (2D).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Menu_RailStep, "Audio.Menu.RailStep", "Menu : la caméra du rail part vers un autre niveau (2D).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Menu_LevelHover, "Audio.Menu.LevelHover", "Menu : la souris passe sur la zone d'un niveau (2D).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Menu_LevelFocus, "Audio.Menu.LevelFocus", "Menu : rapprochement sur la zone d'un niveau (2D).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Menu_LevelUnfocus, "Audio.Menu.LevelUnfocus", "Menu : retour sur le rail depuis la zone d'un niveau (2D).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Menu_LevelLaunch, "Audio.Menu.LevelLaunch", "Menu : lancement d'un niveau (2D).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Menu_OptionChange, "Audio.Menu.OptionChange", "Menu : la valeur d'une option change, ex. volume (2D).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Menu_PauseOpen, "Audio.Menu.PauseOpen", "En jeu : ouverture du menu pause (2D).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Menu_PauseClose, "Audio.Menu.PauseClose", "En jeu : fermeture du menu pause, retour au jeu (2D).");
}
