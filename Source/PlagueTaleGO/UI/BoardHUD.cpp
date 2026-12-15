#include "BoardHUD.h"
#include "BoardGameHUDWidget.h"
#include "BoardLevelEndWidget.h"
#include "BoardPauseMenuWidget.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Audio/AudioTags.h"
#include "PlagueTaleGO/Audio/BoardAudioSubsystem.h"
#include "PlagueTaleGO/Player/BoardPlayerController.h"
#include "PlagueTaleGO/Progression/BoardLevelFlowSubsystem.h"
#include "PlagueTaleGO/Turns/GameFlowSubsystem.h"
#include "PlagueTaleGO/Turns/States/DefeatState.h"
#include "PlagueTaleGO/Turns/States/VictoryState.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

namespace BoardHUDLayout
{
	// Ordre d'affichage (Z-Order) : le menu pause au-dessus de l'interface en jeu et de l'écran de fin
	constexpr int32 GameHUDZOrder = 0;
	constexpr int32 PauseMenuZOrder = 10;
}

void ABoardHUD::BeginPlay()
{
	Super::BeginPlay();

	if (UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(this))
	{
		LevelFlow->FadeIn(GetOwningPlayerController());
		LevelFlow->OnTransitionStarted.AddDynamic(this, &ABoardHUD::HandleLevelTransitionStarted);
	}

	UWorld* World = GetWorld();
	if (UGameFlowSubsystem* GameFlow = World ? World->GetSubsystem<UGameFlowSubsystem>() : nullptr)
	{
		GameFlow->OnStateChanged.AddDynamic(this, &ABoardHUD::HandleGameFlowStateChanged);
	}

	if (GameHUDWidgetClass)
	{
		GameHUDWidget = CreateWidget<UBoardGameHUDWidget>(GetOwningPlayerController(), GameHUDWidgetClass);
		if (GameHUDWidget)
		{
			GameHUDWidget->AddToViewport(BoardHUDLayout::GameHUDZOrder);
			SetGameHUDVisible(true);
		}
	}

	if (!LevelEndWidgetClass)
	{
		UE_LOG(LogPlagueTaleGO, Warning, TEXT("[HUD] %s : Level End Widget Class vide, aucun écran de fin ne sera affiché."), *GetNameSafe(GetClass()));
	}
	if (!GameHUDWidgetClass || !PauseMenuWidgetClass)
	{
		UE_LOG(LogPlagueTaleGO, Warning, TEXT("[HUD] %s : Game HUD Widget Class ou Pause Menu Widget Class vide, pas d'interface en jeu ou de pause."), *GetNameSafe(GetClass()));
	}
}

void ABoardHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Le subsystem de la Game Instance survit au HUD : sans désabonnement, il garderait un abonné détruit
	if (UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(this))
	{
		LevelFlow->OnTransitionStarted.RemoveDynamic(this, &ABoardHUD::HandleLevelTransitionStarted);
	}

	UWorld* World = GetWorld();
	if (UGameFlowSubsystem* GameFlow = World ? World->GetSubsystem<UGameFlowSubsystem>() : nullptr)
	{
		GameFlow->OnStateChanged.RemoveDynamic(this, &ABoardHUD::HandleGameFlowStateChanged);
	}
	if (World)
	{
		World->GetTimerManager().ClearTimer(LevelEndTimer);
	}
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------
// Pause
// ---------------------------------------------------------------------------
void ABoardHUD::OpenPauseMenu()
{
	const UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(this);
	APlayerController* PlayerController = GetOwningPlayerController();
	if (bPauseMenuOpen || bLevelEnded || bDefeated || bLeavingLevel || !PauseMenuWidgetClass || !PlayerController || (LevelFlow && LevelFlow->IsTransitioning()))
	{
		return;
	}

	if (!PauseMenuWidget)
	{
		PauseMenuWidget = CreateWidget<UBoardPauseMenuWidget>(PlayerController, PauseMenuWidgetClass);
		if (!PauseMenuWidget)
		{
			return;
		}
		PauseMenuWidget->OnBackRequested.AddDynamic(this, &ABoardHUD::HandlePauseMenuBackRequested);
		PauseMenuWidget->AddToViewport(BoardHUDLayout::PauseMenuZOrder);
	}

	bPauseMenuOpen = true;
	SetGameHUDVisible(false);
	PauseMenuWidget->ShowScreen();
	if (UBoardAudioSubsystem* Audio = UBoardAudioSubsystem::Get(this))
	{
		Audio->PlaySound2D(AudioTags::Menu_PauseOpen);
	}
	SetGamePaused(true);
}

void ABoardHUD::ClosePauseMenu()
{
	if (!bPauseMenuOpen)
	{
		return;
	}
	bPauseMenuOpen = false;
	// Le jeu reprend dès le début de l'animation de fermeture (ShowAnim à l'envers)
	PauseMenuWidget->HideScreen();
	SetGamePaused(false);
	SetGameHUDVisible(true);
	if (UBoardAudioSubsystem* Audio = UBoardAudioSubsystem::Get(this))
	{
		Audio->PlaySound2D(AudioTags::Menu_PauseClose);
	}
}

UMenuScreenWidget* ABoardHUD::GetActiveMenuScreen() const
{
	return bPauseMenuOpen ? PauseMenuWidget.Get() : nullptr;
}

void ABoardHUD::HandlePauseMenuBackRequested(UMenuScreenWidget* Screen)
{
	ClosePauseMenu();
}

void ABoardHUD::SetGamePaused(bool bPaused)
{
	APlayerController* PlayerController = GetOwningPlayerController();
	if (!PlayerController)
	{
		return;
	}
	// En pause, le monde ne tick plus et les actions Enhanced Input sans « Trigger when Paused » ne se déclenchent plus :
	// le plateau ne reçoit plus aucun clic. Les sons 2D d'interface (bIsUISound) continuent de jouer.
	PlayerController->SetPause(bPaused);
	if (ABoardPlayerController* BoardController = Cast<ABoardPlayerController>(PlayerController))
	{
		BoardController->SetMenuInputEnabled(bPaused);
	}
}

void ABoardHUD::SetGameHUDVisible(bool bVisible)
{
	if (!GameHUDWidget)
	{
		return;
	}
	// SelfHitTestInvisible : les zones vides de l'interface laissent passer les clics vers le plateau
	const bool bShown = bVisible && !bLevelEnded && !bLeavingLevel && !bPauseMenuOpen;
	GameHUDWidget->SetVisibility(bShown ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
}

// ---------------------------------------------------------------------------
// Quitter le niveau
// ---------------------------------------------------------------------------
void ABoardHUD::RequestRestartLevel()
{
	UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(this);
	if (!LevelFlow || LevelFlow->IsTransitioning() || bLeavingLevel)
	{
		return;
	}
	LevelFlow->RestartLevel();
}

void ABoardHUD::RequestOpenMenu()
{
	UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(this);
	if (!LevelFlow || !LevelFlow->HasMenuLevel() || LevelFlow->IsTransitioning() || bLeavingLevel)
	{
		return;
	}
	LevelFlow->OpenMenu();
}

void ABoardHUD::RequestOpenLevel(int32 LevelIndex)
{
	UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(this);
	if (!LevelFlow || !LevelFlow->IsLevelUnlocked(LevelIndex) || LevelFlow->IsTransitioning() || bLeavingLevel)
	{
		return;
	}
	LevelFlow->OpenLevel(LevelIndex);
}

void ABoardHUD::HandleLevelTransitionStarted()
{
	PrepareLevelExit();
}

void ABoardHUD::PrepareLevelExit()
{
	bLeavingLevel = true;
	if (bPauseMenuOpen)
	{
		bPauseMenuOpen = false;
		PauseMenuWidget->HideScreen(true);
		SetGamePaused(false);
	}
	SetGameHUDVisible(false);
}

// ---------------------------------------------------------------------------
// Fin de niveau
// ---------------------------------------------------------------------------
void ABoardHUD::HandleGameFlowStateChanged(UGameFlowState* NewState)
{
	if (NewState && NewState->IsA<UDefeatState>())
	{
		// Le niveau se relance seul (UDefeatState) : seul Relancer reste proposé, pour passer le délai
		bDefeated = true;
		if (GameHUDWidget)
		{
			GameHUDWidget->SetPauseButtonVisible(false);
		}
		return;
	}

	UWorld* World = GetWorld();
	if (!World || !NewState || !NewState->IsA<UVictoryState>())
	{
		return;
	}

	bLevelEnded = true;
	ClosePauseMenu();
	SetGameHUDVisible(false);

	if (LevelEndDelay <= 0.f)
	{
		ShowLevelEnd();
		return;
	}
	World->GetTimerManager().SetTimer(LevelEndTimer, this, &ABoardHUD::ShowLevelEnd, LevelEndDelay, false);
}

void ABoardHUD::ShowLevelEnd()
{
	if (LevelEndWidget || !LevelEndWidgetClass)
	{
		return;
	}
	LevelEndWidget = CreateWidget<UBoardLevelEndWidget>(GetOwningPlayerController(), LevelEndWidgetClass);
	if (LevelEndWidget)
	{
		LevelEndWidget->AddToViewport();
		LevelEndWidget->ShowScreen();
	}
}
