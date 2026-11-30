#include "MainMenuGameMode.h"
#include "MainMenuHUD.h"
#include "MainMenuPlayerController.h"
#include "MainMenuSubsystem.h"
#include "MenuLevelRail.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "Camera/CameraActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"

AMainMenuGameMode::AMainMenuGameMode()
{
	DefaultPawnClass = nullptr;
	PlayerControllerClass = AMainMenuPlayerController::StaticClass();
	HUDClass = AMainMenuHUD::StaticClass();
}

void AMainMenuGameMode::StartPlay()
{
	Super::StartPlay();

	UWorld* World = GetWorld();
	UMainMenuSubsystem* Menu = World ? World->GetSubsystem<UMainMenuSubsystem>() : nullptr;
	if (!Menu)
	{
		return;
	}

	ACameraActor* TitleCamera = nullptr;
	for (TActorIterator<ACameraActor> It(World); It; ++It)
	{
		if (It->ActorHasTag(TitleCameraTag))
		{
			TitleCamera = *It;
			break;
		}
	}

	AMenuLevelRail* Rail = nullptr;
	for (TActorIterator<AMenuLevelRail> It(World); It; ++It)
	{
		if (Rail)
		{
			UE_LOG(LogPlagueTaleGO, Warning, TEXT("[MainMenu] Plusieurs rails dans la map : seul %s est utilisé."), *GetNameSafe(Rail));
			break;
		}
		Rail = *It;
	}

	Menu->StartMenu(TitleCamera, Rail, Timings);
}
