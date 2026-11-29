#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "BoardProgressSaveGame.generated.h"

/**
 * Progression du joueur, écrite sur disque par UBoardLevelFlowSubsystem (Saved/SaveGames/BoardProgress.sav).
 * Un champ ajouté ici est relu à 0 / vide dans les anciennes sauvegardes.
 */
UCLASS()
class PLAGUETALEGO_API UBoardProgressSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	// Noms de package des maps terminées (ex. /Game/Levels/L_01) : indépendants de l'ordre de la séquence
	UPROPERTY()
	TSet<FString> CompletedLevels;
};
