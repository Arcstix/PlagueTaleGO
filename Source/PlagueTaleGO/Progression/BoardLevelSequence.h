#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "BoardLevelSequence.generated.h"

class UWorld;

USTRUCT(BlueprintType)
struct FBoardLevelEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Progression", meta = (ToolTip = "Map of the level."))
	TSoftObjectPtr<UWorld> Level;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Progression", meta = (ToolTip = "Name shown to the player. Empty: the map's file name is used."))
	FText DisplayName;
};

/**
 * Ordre de jeu des niveaux (liste plate, sans chapitres pour l'instant).
 * Choisi dans Project Settings > Game > Board Levels, lu par UBoardLevelFlowSubsystem.
 */
UCLASS(BlueprintType)
class PLAGUETALEGO_API UBoardLevelSequence : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Progression", meta = (TitleProperty = "Level", ToolTip = "Levels in play order."))
	TArray<FBoardLevelEntry> Levels;

	// PackageName sans préfixe PIE (ex. /Game/Levels/L_01). INDEX_NONE si la map n'est pas dans la séquence.
	int32 FindLevelIndex(const FString& PackageName) const;

	static FString GetPackageName(const FBoardLevelEntry& Entry);

	// PackageName d'une map, toujours sans préfixe PIE : en PIE, les références vers une map déjà jouée pendant la session
	// pointent vers sa copie (/Game/Levels/UEDPIE_0_L_01). Seule façon de comparer des maps entre elles.
	static FString GetPackageName(const TSoftObjectPtr<UWorld>& Level);

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
