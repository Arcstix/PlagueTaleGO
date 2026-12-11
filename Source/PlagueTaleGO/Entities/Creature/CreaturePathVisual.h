// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CreaturePathVisual.generated.h"

class UInstancedStaticMeshComponent;
class ACreaturePawn;
class ABoard;
class ABoardNode;

/**
 * Trajet visible d'une Créature, créé par le GameMode au lancement :
 * un cube gris transparent par case du trajet, un cube orange transparent par point de détection.
 * Chaque cube couvre toute la case. Purement visuel, sans collision (le clic doit atteindre la case).
 * Une instance de mesh par cube, dans deux composants : un seul appel de dessin par couleur.
 */
UCLASS()
class PLAGUETALEGO_API ACreaturePathVisual : public AActor
{
	GENERATED_BODY()

public:
	ACreaturePathVisual();

	// Construit les cubes à partir du trajet de la Créature et des réglages de son Data Asset
	void Setup(const ACreaturePawn* InCreature, const ABoard* InBoard);

	// Montre ou cache tout le trajet
	void SetPathVisible(bool bVisible);

	// Affiche un cube rouge clignotant sur chaque case de la zone (remplace la zone affichée avant)
	void ShowDetectionZone(const TArray<ABoardNode*>& Nodes);

	// Retire la zone et arrête le clignotement
	void HideDetectionZone();

	bool IsDetectionZoneShown() const;

protected:
	// Cubes des cases du trajet
	UPROPERTY(VisibleAnywhere, Category = "Creature")
	TObjectPtr<UInstancedStaticMeshComponent> PathCubes;

	// Cubes des points de détection
	UPROPERTY(VisibleAnywhere, Category = "Creature")
	TObjectPtr<UInstancedStaticMeshComponent> DetectionCubes;

	// Cubes de la zone de détection (tour du joueur avant une détection)
	UPROPERTY(VisibleAnywhere, Category = "Creature")
	TObjectPtr<UInstancedStaticMeshComponent> ZoneCubes;

private:
	// Clignotement : bascule la visibilité des cubes de la zone
	void ToggleZoneBlink();

	// Réglages lus au Setup
	TWeakObjectPtr<const ABoard> Board;
	float ZoneCubeWidth = 0.f;
	float ZoneCubeHeight = 30.f;
	float ZoneBlinkInterval = 0.4f;

	FTimerHandle ZoneBlinkTimer;
};
