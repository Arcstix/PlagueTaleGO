#include "BoardLevelFlowSubsystem.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

/**
 * Commandes console de test de l'enchaînement des niveaux (PIE, touche ²). Retirées du Shipping.
 */
#if !UE_BUILD_SHIPPING
// Espace de noms nommé : l'unity build compile ce fichier avec BlueDustCommands.cpp, qui a aussi un DumpCommand
namespace LevelFlowCommands
{
	UBoardLevelFlowSubsystem* GetLevelFlow(UWorld* World)
	{
		UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(World);
		if (!LevelFlow)
		{
			UE_LOG(LogPlagueTaleGO, Warning, TEXT("[LevelFlow] Commande disponible en jeu seulement : lancer le PIE et la taper dans la console du jeu."));
		}
		return LevelFlow;
	}

	void DumpCommand(UWorld* World)
	{
		if (const UBoardLevelFlowSubsystem* LevelFlow = GetLevelFlow(World))
		{
			LevelFlow->DumpToLog();
		}
	}

	void NextCommand(UWorld* World)
	{
		if (UBoardLevelFlowSubsystem* LevelFlow = GetLevelFlow(World))
		{
			LevelFlow->OpenNextLevel();
		}
	}

	void RestartCommand(UWorld* World)
	{
		if (UBoardLevelFlowSubsystem* LevelFlow = GetLevelFlow(World))
		{
			LevelFlow->RestartLevel();
		}
	}

	void ResetProgressCommand(UWorld* World)
	{
		if (UBoardLevelFlowSubsystem* LevelFlow = GetLevelFlow(World))
		{
			LevelFlow->ResetProgress();
		}
	}

	FAutoConsoleCommandWithWorld GDumpCommand(
		TEXT("LevelFlow.Dump"),
		TEXT("Log : map courante, séquence de niveaux et niveaux terminés."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&DumpCommand));

	FAutoConsoleCommandWithWorld GNextCommand(
		TEXT("LevelFlow.Next"),
		TEXT("Ouvre le niveau suivant de la séquence (sans le marquer terminé)."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&NextCommand));

	FAutoConsoleCommandWithWorld GRestartCommand(
		TEXT("LevelFlow.Restart"),
		TEXT("Recharge le niveau courant."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&RestartCommand));

	FAutoConsoleCommandWithWorld GResetProgressCommand(
		TEXT("LevelFlow.ResetProgress"),
		TEXT("Efface les niveaux terminés de la sauvegarde."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&ResetProgressCommand));
}
#endif
