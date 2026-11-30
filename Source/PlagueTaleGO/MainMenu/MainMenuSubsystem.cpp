#include "MainMenuSubsystem.h"
#include "MenuLevelRail.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Audio/AudioTags.h"
#include "PlagueTaleGO/Audio/BoardAudioSubsystem.h"
#include "PlagueTaleGO/Progression/BoardLevelFlowSubsystem.h"
#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "TimerManager.h"

UMainMenuSubsystem* UMainMenuSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UMainMenuSubsystem>() : nullptr;
}

bool UMainMenuSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMainMenuSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FadeTimer);
	}
	Super::Deinitialize();
}

// ---------------------------------------------------------------------------
// Démarrage
// ---------------------------------------------------------------------------
void UMainMenuSubsystem::StartMenu(ACameraActor* InTitleCamera, AMenuLevelRail* InRail, const FMainMenuTimings& InTimings)
{
	TitleCamera = InTitleCamera;
	Rail = InRail;
	Timings = InTimings;

	if (!TitleCamera)
	{
		UE_LOG(LogPlagueTaleGO, Error, TEXT("[MainMenu] Aucune caméra de titre : ajouter le tag réglé dans BP_MainMenuGameMode (Title Camera Tag) dans Details > Actor > Tags d'un CameraActor. Le nom affiché dans l'Outliner n'est pas un tag. Le menu démarre sur le rail et ne pourra pas revenir au titre."));
	}
	if (!Rail)
	{
		UE_LOG(LogPlagueTaleGO, Error, TEXT("[MainMenu] Aucun rail de sélection des niveaux : placer un BP_MenuLevelRail dans la map du menu."));
	}

	APlayerController* PlayerController = GetPlayerController();
	if (!PlayerController)
	{
		return;
	}

	// Retour depuis l'écran de fin d'un niveau : directement sur la sélection (le fondu d'entrée du HUD couvre le changement)
	int32 ReturnLevelIndex = INDEX_NONE;
	UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(this);
	if (LevelFlow && LevelFlow->ConsumeMenuReturn(ReturnLevelIndex) && Rail)
	{
		PlayerController->SetViewTarget(Rail);
		SetScreen(EMainMenuScreen::LevelSelect);
		return;
	}

	AActor* StartViewTarget = TitleCamera ? static_cast<AActor*>(TitleCamera.Get()) : static_cast<AActor*>(Rail.Get());
	PlayerController->SetViewTarget(StartViewTarget);
	SetScreen(EMainMenuScreen::Title);
}

// ---------------------------------------------------------------------------
// Demandes
// ---------------------------------------------------------------------------
void UMainMenuSubsystem::RequestStart()
{
	if (bIsTransitioning || CurrentScreen != EMainMenuScreen::Title || !Rail)
	{
		return;
	}
	PlayMenuSound(AudioTags::Menu_Start);
	FadeToScreen(EMainMenuScreen::LevelSelect, Rail);
}

void UMainMenuSubsystem::RequestBack()
{
	if (bIsTransitioning)
	{
		return;
	}

	if (CurrentScreen == EMainMenuScreen::LevelSelect)
	{
		if (!TitleCamera)
		{
			UE_LOG(LogPlagueTaleGO, Warning, TEXT("[MainMenu] Retour au titre impossible : aucune caméra de titre (voir l'erreur au démarrage du menu)."));
			return;
		}
		PlayMenuSound(AudioTags::Menu_Back);
		FadeToScreen(EMainMenuScreen::Title, TitleCamera);
	}
}

void UMainMenuSubsystem::RequestOpenSettings()
{
	if (bIsTransitioning || CurrentScreen != EMainMenuScreen::Title)
	{
		return;
	}
	UE_LOG(LogPlagueTaleGO, Warning, TEXT("[MainMenu] Menu des paramètres pas encore implémenté."));
	PlayMenuSound(AudioTags::Menu_Denied);
}

void UMainMenuSubsystem::RequestQuit()
{
	if (bIsTransitioning || CurrentScreen != EMainMenuScreen::Title)
	{
		return;
	}
	UE_LOG(LogPlagueTaleGO, Log, TEXT("[MainMenu] Fermeture du jeu."));
	UKismetSystemLibrary::QuitGame(this, GetPlayerController(), EQuitPreference::Quit, false);
}

// ---------------------------------------------------------------------------
// Écrans
// ---------------------------------------------------------------------------
void UMainMenuSubsystem::SetScreen(EMainMenuScreen NewScreen)
{
	if (NewScreen == CurrentScreen)
	{
		return;
	}
	const EMainMenuScreen OldScreen = CurrentScreen;
	CurrentScreen = NewScreen;
	UE_LOG(LogPlagueTaleGO, Log, TEXT("[MainMenu] Écran : %s -> %s"),
		*UEnum::GetValueAsString(OldScreen), *UEnum::GetValueAsString(NewScreen));
	OnScreenChanged.Broadcast(NewScreen, OldScreen);
}

void UMainMenuSubsystem::FadeToScreen(EMainMenuScreen NewScreen, AActor* NewViewTarget)
{
	UWorld* World = GetWorld();
	APlayerController* PlayerController = GetPlayerController();
	if (!World || !PlayerController)
	{
		return;
	}

	PendingScreen = NewScreen;
	PendingViewTarget = NewViewTarget;

	if (Timings.ScreenFadeDuration <= 0.f || !PlayerController->PlayerCameraManager)
	{
		PlayerController->SetViewTarget(PendingViewTarget);
		SetScreen(PendingScreen);
		return;
	}

	bIsTransitioning = true;
	// bShouldFadeAudio = false : la musique du menu continue ; bHoldWhenFinished : reste noir jusqu'au fondu retour
	PlayerController->PlayerCameraManager->StartCameraFade(0.f, 1.f, Timings.ScreenFadeDuration, FLinearColor::Black, false, true);
	World->GetTimerManager().SetTimer(FadeTimer, this, &UMainMenuSubsystem::HandleFadeOutFinished, Timings.ScreenFadeDuration, false);
}

void UMainMenuSubsystem::HandleFadeOutFinished()
{
	bIsTransitioning = false;
	APlayerController* PlayerController = GetPlayerController();
	if (!PlayerController)
	{
		return;
	}

	PlayerController->SetViewTarget(PendingViewTarget);
	SetScreen(PendingScreen);
	PendingViewTarget = nullptr;

	if (PlayerController->PlayerCameraManager)
	{
		PlayerController->PlayerCameraManager->StartCameraFade(1.f, 0.f, Timings.ScreenFadeDuration, FLinearColor::Black, false, false);
	}
}

// ---------------------------------------------------------------------------
// Utilitaires
// ---------------------------------------------------------------------------
APlayerController* UMainMenuSubsystem::GetPlayerController() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetFirstPlayerController() : nullptr;
}

void UMainMenuSubsystem::PlayMenuSound(const FGameplayTag& Event) const
{
	if (UBoardAudioSubsystem* Audio = UBoardAudioSubsystem::Get(this))
	{
		Audio->PlaySound2D(Event);
	}
}
