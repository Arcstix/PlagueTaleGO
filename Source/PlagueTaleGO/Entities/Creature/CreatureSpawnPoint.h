// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PlagueTaleGO/Board/BoardLightReceiver.h"
#include "CreatureSpawnPoint.generated.h"

class UStaticMeshComponent;
class ACreaturePawn;
class ABoardNode;
class UCreatureEntityType;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSpawnPointNeutralized, ACreatureSpawnPoint*, SpawnPoint);

/**
 * Point de spawn visible d'une Créature, créé par le GameMode sur la case de spawn.
 * Reste en place pendant toute la partie, même quand la Créature est retirée :
 * c'est lui que le LightArtefact pourra éclairer pour empêcher la Créature de revenir.
 * Pas de collision : le clic du joueur doit atteindre la case en dessous.
 * Le mesh et l'échelle viennent du Data Asset de la Créature ; un BP enfant peut ajouter une animation.
 */
UCLASS()
class PLAGUETALEGO_API ACreatureSpawnPoint : public AActor, public IBoardLightReceiver
{
	GENERATED_BODY()

public:
	// Sets default values for this actor's properties
	ACreatureSpawnPoint();

	// Relie le point à sa Créature et applique le visuel du Data Asset. Appelé par le GameMode juste après la création.
	void Setup(ACreaturePawn* InCreature, ABoardNode* InNode);

	UFUNCTION(BlueprintPure, Category = "Creature")
	ACreaturePawn* GetCreature() const { return Creature; }

	UFUNCTION(BlueprintPure, Category = "Creature")
	ABoardNode* GetNode() const { return Node; }

	// Éclairé par le LightArtefact : neutralisé, sa Créature meurt (si elle est sur le plateau) et ne réapparaîtra plus.
	// Sa case n'est plus bloquée (le joueur peut y marcher) et le point est caché
	virtual void OnLitByArtefact(UBoardItem* Item, ABoardNode* InNode) override;

	UFUNCTION(BlueprintPure, Category = "Creature")
	bool IsNeutralized() const { return bNeutralized; }

	// Diffusé une seule fois, quand le point est neutralisé (sons, effets…)
	UPROPERTY(BlueprintAssignable, Category = "Creature")
	FOnSpawnPointNeutralized OnNeutralized;

protected:
	UPROPERTY(VisibleAnywhere, Category = "Creature")
	TObjectPtr<UStaticMeshComponent> Mesh;

	// Hauteur du visuel au-dessus du centre de la case (cm)
	UPROPERTY(EditDefaultsOnly, Category = "Creature", meta = (ToolTip = "Height of the spawn point above the cell center (cm)."))
	float HeightOffset = 5.f;

	UPROPERTY(VisibleInstanceOnly, Category = "Creature")
	bool bNeutralized = false;
	
	// --- État (debug) ---

	UPROPERTY(VisibleInstanceOnly, Category = "Creature")
	TObjectPtr<ACreaturePawn> Creature;

	UPROPERTY(VisibleInstanceOnly, Category = "Creature")
	TObjectPtr<ABoardNode> Node;
};
