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

	void OpenCommand(const TArray<FString>& Args, UWorld* World)
	{
		UBoardLevelFlowSubsystem* LevelFlow = GetLevelFlow(World);
		if (!LevelFlow)
		{
			return;
		}
		if (Args.IsEmpty())
		{
			UE_LOG(LogPlagueTaleGO, Warning, TEXT("[LevelFlow] Usage : LevelFlow.Open <numéro du niveau, à partir de 1>"));
			return;
		}
		LevelFlow->OpenLevel(FCString::Atoi(*Args[0]) - 1);
	}

	void MenuCommand(UWorld* World)
	{
		if (UBoardLevelFlowSubsystem* LevelFlow = GetLevelFlow(World))
		{
			LevelFlow->OpenMenu();
		}
	}

	void SetCompletedCommand(const TArray<FString>& Args, UWorld* World)
	{
		UBoardLevelFlowSubsystem* LevelFlow = GetLevelFlow(World);
		if (!LevelFlow)
		{
			return;
		}
		if (Args.IsEmpty())
		{
			UE_LOG(LogPlagueTaleGO, Warning, TEXT("[LevelFlow] Usage : LevelFlow.SetCompleted <numéro du niveau, à partir de 1> [1 = terminé (défaut), 0 = non terminé]"));
			return;
		}
		const bool bCompleted = Args.Num() < 2 || FCString::Atoi(*Args[1]) != 0;
		LevelFlow->SetLevelCompleted(FCString::Atoi(*Args[0]) - 1, bCompleted);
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

	FAutoConsoleCommandWithWorldAndArgs GOpenCommand(
		TEXT("LevelFlow.Open"),
		TEXT("Ouvre le niveau N de la séquence (N à partir de 1), même s'il est verrouillé."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&OpenCommand));

	FAutoConsoleCommandWithWorld GMenuCommand(
		TEXT("LevelFlow.Menu"),
		TEXT("Ouvre le menu principal sur la sélection des niveaux, comme le bouton Menu de l'écran de fin."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&MenuCommand));

	FAutoConsoleCommandWithWorldAndArgs GSetCompletedCommand(
		TEXT("LevelFlow.SetCompleted"),
		TEXT("Marque le niveau N terminé (LevelFlow.SetCompleted N) ou non terminé (LevelFlow.SetCompleted N 0). Le menu le prend en compte à sa prochaine ouverture."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SetCompletedCommand));

	FAutoConsoleCommandWithWorld GResetProgressCommand(
		TEXT("LevelFlow.ResetProgress"),
		TEXT("Efface les niveaux terminés de la sauvegarde."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&ResetProgressCommand));
}
#endif
