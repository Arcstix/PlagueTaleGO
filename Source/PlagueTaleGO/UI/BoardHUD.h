#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "BoardHUD.generated.h"

class UBoardGameHUDWidget;
class UBoardLevelEndWidget;
class UBoardPauseMenuWidget;
class UGameFlowState;
class UMenuScreenWidget;

/**
 * Interface d'un niveau de plateau (HUD Class du GameMode) : crée les widgets, ne décide d'aucune règle de jeu.
 * - interface en jeu (boutons Pause / Relancer) : cachée pendant la pause, à la victoire et en quittant le niveau ;
 * - menu pause : SEUL à mettre le jeu en pause (SetPause) et à l'en sortir. Refusé après la victoire ou la défaite et pendant un changement de niveau ;
 * - écran de fin à la victoire, bouton Pause caché à la défaite (observe UGameFlowSubsystem::OnStateChanged) ; fondu d'entrée du niveau.
 * Tout changement de niveau (observe UBoardLevelFlowSubsystem::OnTransitionStarted) : la pause et les widgets sont fermés avant
 * le fondu au noir, sinon ils resteraient dessinés par-dessus (UMG est rendu au-dessus du fondu de caméra).
 */
UCLASS()
class PLAGUETALEGO_API ABoardHUD : public AHUD
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "UI")
	void OpenPauseMenu();

	UFUNCTION(BlueprintCallable, Category = "UI")
	void ClosePauseMenu();

	UFUNCTION(BlueprintPure, Category = "UI")
	bool IsPauseMenuOpen() const { return bPauseMenuOpen; }

	// Écran qui reçoit le clavier (menu pause ouvert), nullptr sinon
	UMenuScreenWidget* GetActiveMenuScreen() const;

	UFUNCTION(BlueprintCallable, Category = "UI")
	void RequestRestartLevel();

	// Sélection des niveaux du menu principal, caméra sur ce niveau
	UFUNCTION(BlueprintCallable, Category = "UI")
	void RequestOpenMenu();

	// Refusé si le niveau est verrouillé (UBoardLevelFlowSubsystem::IsLevelUnlocked)
	UFUNCTION(BlueprintCallable, Category = "UI")
	void RequestOpenLevel(int32 LevelIndex);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditDefaultsOnly, Category = "UI", meta = (ToolTip = "Discreet buttons shown during the game: pause, restart (WBP_GameHUD)."))
	TSubclassOf<UBoardGameHUDWidget> GameHUDWidgetClass;

	UPROPERTY(EditDefaultsOnly, Category = "UI", meta = (ToolTip = "Pause menu (WBP_PauseMenu)."))
	TSubclassOf<UBoardPauseMenuWidget> PauseMenuWidgetClass;

	UPROPERTY(EditDefaultsOnly, Category = "UI", meta = (ToolTip = "Screen shown when the level is won (WBP_LevelEnd)."))
	TSubclassOf<UBoardLevelEndWidget> LevelEndWidgetClass;

	UPROPERTY(EditDefaultsOnly, Category = "UI", meta = (ClampMin = "0", Units = "Seconds", ToolTip = "Delay between the victory and the level end screen."))
	float LevelEndDelay = 1.f;

private:
	UFUNCTION()
	void HandleGameFlowStateChanged(UGameFlowState* NewState);

	UFUNCTION()
	void HandlePauseMenuBackRequested(UMenuScreenWidget* Screen);

	UFUNCTION()
	void HandleLevelTransitionStarted();

	void ShowLevelEnd();
	void SetGamePaused(bool bPaused);
	void SetGameHUDVisible(bool bVisible);

	// Ferme la pause sans son et cache toute l'interface : appelé juste avant un changement de niveau
	void PrepareLevelExit();

	UPROPERTY()
	TObjectPtr<UBoardGameHUDWidget> GameHUDWidget;

	UPROPERTY()
	TObjectPtr<UBoardPauseMenuWidget> PauseMenuWidget;

	UPROPERTY()
	TObjectPtr<UBoardLevelEndWidget> LevelEndWidget;

	FTimerHandle LevelEndTimer;
	bool bPauseMenuOpen = false;
	bool bLevelEnded = false;
	bool bDefeated = false;
	bool bLeavingLevel = false;
};
