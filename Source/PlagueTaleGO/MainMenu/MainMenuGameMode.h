#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MainMenuTypes.h"
#include "MainMenuGameMode.generated.h"

/**
 * GameMode de la map du menu principal : aucun pion, trouve les acteurs de la scène (caméra du titre, rail)
 * puis lance le menu (UMainMenuSubsystem). Controller et HUD par défaut : ceux du menu (remplacés par leurs BP).
 */
UCLASS()
class PLAGUETALEGO_API AMainMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMainMenuGameMode();

	virtual void StartPlay() override;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Menu", meta = (ToolTip = "Tag of the CameraActor that frames the title screen."))
	FName TitleCameraTag = TEXT("MenuTitleCamera");

	UPROPERTY(EditDefaultsOnly, Category = "Menu")
	FMainMenuTimings Timings;
};
