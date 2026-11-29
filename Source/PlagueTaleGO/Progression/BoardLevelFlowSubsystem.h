#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "BoardLevelFlowSubsystem.generated.h"

class APlayerController;
class UBoardLevelSequence;
class UBoardProgressSaveGame;
class UWorld;

/**
 * Enchaînement des niveaux : SEUL point d'entrée pour changer de niveau (recommencer, suivant, menu)
 * et pour la progression sauvegardée.
 * Game Instance Subsystem : il survit aux changements de map, contrairement aux World Subsystems.
 *
 * Responsabilités :
 * - situer le niveau courant dans la séquence (UBoardLevelSequence, choisie dans les Project Settings) ;
 * - changer de niveau avec un fondu au noir, un seul changement à la fois ;
 * - mémoriser les niveaux terminés (UBoardProgressSaveGame).
 */
UCLASS()
class PLAGUETALEGO_API UBoardLevelFlowSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UBoardLevelFlowSubsystem* Get(const UObject* WorldContextObject);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// --- Niveau courant ---

	// INDEX_NONE si la map courante n'est pas dans la séquence (map de test…)
	UFUNCTION(BlueprintPure, Category = "Progression")
	int32 GetCurrentLevelIndex() const;

	UFUNCTION(BlueprintPure, Category = "Progression")
	int32 GetLevelCount() const;

	// DisplayName de la séquence, sinon le nom de la map
	UFUNCTION(BlueprintPure, Category = "Progression")
	FText GetCurrentLevelDisplayName() const;

	UFUNCTION(BlueprintPure, Category = "Progression")
	bool HasNextLevel() const;

	UFUNCTION(BlueprintPure, Category = "Progression")
	bool HasMenuLevel() const;

	UFUNCTION(BlueprintPure, Category = "Progression")
	bool IsTransitioning() const { return bIsTransitioning; }

	// --- Changements de niveau (ignorés pendant un changement en cours) ---

	UFUNCTION(BlueprintCallable, Category = "Progression")
	void RestartLevel();

	UFUNCTION(BlueprintCallable, Category = "Progression")
	void OpenNextLevel();

	UFUNCTION(BlueprintCallable, Category = "Progression")
	void OpenMenu();

	// Fondu depuis le noir, au début d'un niveau
	void FadeIn(APlayerController* PlayerController) const;

	// --- Progression sauvegardée ---

	// Sans effet si la map courante n'est pas dans la séquence
	void MarkCurrentLevelCompleted();

	UFUNCTION(BlueprintPure, Category = "Progression")
	bool IsLevelCompleted(int32 LevelIndex) const;

	void ResetProgress();

	void DumpToLog() const;

private:
	UWorld* GetCurrentWorld() const;
	FString GetCurrentLevelPackageName() const;
	void TransitionTo(const FString& PackageName);
	void OpenPendingLevel();
	void SaveProgress() const;
	void HandlePostLoadMap(UWorld* LoadedWorld);

	UPROPERTY()
	TObjectPtr<UBoardLevelSequence> Sequence;

	UPROPERTY()
	TObjectPtr<UBoardProgressSaveGame> Progress;

	FString PendingLevel;
	FTimerHandle TransitionTimer;
	bool bIsTransitioning = false;
};
