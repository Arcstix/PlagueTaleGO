// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "BoardGameMode.generated.h"

class APlayerPawn;
class UBoardSubsystem;
class ABoardItemPickup;
class ACreaturePawn;
class ACreatureSpawnPoint;
class ABoardNode;
class ACreaturePathVisual;
class ABoard;
class AExitDoor;
struct FBoardCell;
struct FBoardEntityPlacement;
struct FBoardItemPlacement;

/**
 * GameMode des niveaux de plateau : crée les pions de départ décrits par le layout
 * du ABoard, puis lance la machine à états (UGameFlowSubsystem).
 */
UCLASS()
class PLAGUETALEGO_API ABoardGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABoardGameMode();
	// Lance la partie : fait apparaître les pions depuis les cases du niveau
	virtual void StartPlay() override;

	UFUNCTION(BlueprintPure, Category = "Board")
	APlayerPawn* GetPlayerPawn() const { return PlayerPawn; }

protected:
	// Classe du visuel des objets posés. Remplaçable par un BP enfant (animation…).
	UPROPERTY(EditDefaultsOnly, Category = "Board", meta = (ToolTip = "Actor class used to show items placed on cells."))
	TSubclassOf<ABoardItemPickup> ItemPickupClass;

	// Classe du point de spawn des Créatures. Remplaçable par un BP enfant (animation…).
	UPROPERTY(EditDefaultsOnly, Category = "Board", meta = (ToolTip = "Actor class used to show the spawn point of each creature."))
	TSubclassOf<ACreatureSpawnPoint> CreatureSpawnPointClass;

	// Classe du visuel du trajet des Créatures. Remplaçable par un BP enfant.
	UPROPERTY(EditDefaultsOnly, Category = "Board", meta = (ToolTip = "Actor class used to show the path and detection points of each creature."))
	TSubclassOf<ACreaturePathVisual> CreaturePathVisualClass;

	// Classe de la porte des sorties (niveaux avec une Créature). Remplaçable par un BP enfant (mesh, animation).
	UPROPERTY(EditDefaultsOnly, Category = "Board", meta = (ToolTip = "Actor class of the door that blocks each exit until every creature spawn point is lit."))
	TSubclassOf<AExitDoor> ExitDoorClass;

private:
	// Parcourt les cases du layout et crée chaque entité de départ sur sa case
	void SpawnBoardEntities();

	// Crée un pion de départ, lui transmet ses réglages et l'enregistre sur sa case
	void SpawnEntity(const FBoardCell& Cell, const FBoardEntityPlacement& Placement, UBoardSubsystem& BoardSubsystem);

	// Crée le visuel d'un objet posé sur une case
	void SpawnItemPickup(const FBoardCell& Cell, const FBoardItemPlacement& Placement, UBoardSubsystem& BoardSubsystem);

	// Crée le point de spawn visible d'une Créature sur sa case, et les relie
	void SpawnCreatureSpawnPoint(ACreaturePawn& Creature, ABoardNode& Node);

	// Crée le visuel du trajet d'une Créature (cubes du trajet et des points de détection)
	void SpawnCreaturePathVisual(ACreaturePawn& Creature, const ABoard& Board);

	// Pose une porte sur chaque lien des sorties (appelé seulement s'il y a au moins un point de spawn)
	void SpawnExitDoors(const ABoard& Board, UBoardSubsystem& BoardSubsystem);

	// Un point de spawn vient d'être neutralisé : si c'était le dernier, les portes s'ouvrent
	UFUNCTION()
	void HandleSpawnPointNeutralized(ACreatureSpawnPoint* SpawnPoint);

	UPROPERTY()
	TArray<TObjectPtr<ACreatureSpawnPoint>> SpawnPoints;

	UPROPERTY()
	TArray<TObjectPtr<AExitDoor>> ExitDoors;
	
	// Le pion joueur créé au démarrage
	UPROPERTY()
	TObjectPtr<APlayerPawn> PlayerPawn;
	
};
