// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "CreatureTypes.generated.h"

// État de vie d'une Créature
UENUM(BlueprintType)
enum class ECreatureLifeState : uint8
{
	// Retirée, attend son compte à rebours pour réapparaître (invisible, hors du plateau)
	Waiting,	//UMETA(ToolTip = "Removed, waiting for its countdown to come back (hidden, off the board)."),

	// Sur le plateau : elle joue chaque tour ennemi
	Active,	//UMETA(ToolTip = "On the board: plays every enemy turn."),

	// Retirée pour de bon : ne reviendra plus
	Gone	//UMETA(ToolTip = "Removed for good: will never come back.")
};

// Raison du retrait d'une Créature (décide si et quand elle réapparaît)
UENUM(BlueprintType)
enum class ECreatureRemovalReason : uint8
{
	// Arrivée au bout de son trajet
	EndOfPath,		//UMETA(ToolTip = "Reached the end of its path."),

	// Une détection du Chase n'a rien trouvé
	ChaseLost,		//UMETA(ToolTip = "A chase detection found nothing."),

	// Le LightArtefact a éclairé sa tête
	LitByArtefact,	//UMETA(ToolTip = "The LightArtefact hit its head."),

	// Son point de spawn a été éclairé : elle ne revient jamais
	SpawnNeutralized	//UMETA(ToolTip = "Its spawn point was lit: it never comes back.")
};

// Ce que fait une Créature active pendant son tour
UENUM(BlueprintType)
enum class ECreatureMode : uint8
{
	// Avance sur son trajet
	Patrol,		//UMETA(ToolTip = "Moves along its path."),

	// Arrêtée sur un point de détection, attend son délai puis détecte (tâche 12)
	Detecting,	//UMETA(ToolTip = "Stopped on a detection point: waits for its delay, then detects."),

	// Poursuit le joueur ou la poussière bleue (tâche 14)
	Chase		//UMETA(ToolTip = "Chases the player or the blue dust.")
};

// État d'animation de la tête, lu par l'Anim Blueprint (ACreaturePawn::GetAnimState / OnAnimStateChanged).
UENUM(BlueprintType)
enum class ECreatureAnimState : uint8
{
	// Avance sur son trajet
	Patrol,

	// Arrêtée sur un point de détection, attend son délai (la zone clignote pendant le dernier tour du joueur).
	// Animation jouée une fois, puis figée sur sa dernière image (réglage de l'Anim Blueprint)
	DetectionPreparation	UMETA(DisplayName = "Detection Preparation"),

	// Détecte (particules). À la fin de l'animation, UCreatureAnimInstance appelle NotifyDetectionAnimationFinished :
	// passage dans le même tour à Chase (joueur ou poussière trouvé) ou à Patrol (rien trouvé)
	Detection,

	// Poursuit le joueur
	Chase
};