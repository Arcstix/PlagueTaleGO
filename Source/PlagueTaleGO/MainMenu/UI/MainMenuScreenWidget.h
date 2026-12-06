#pragma once

#include "CoreMinimal.h"
#include "PlagueTaleGO/UI/MenuScreenWidget.h"
#include "MainMenuScreenWidget.generated.h"

class UMainMenuSubsystem;

/**
 * Base d'un écran du menu principal (un widget par écran, affiché par AMainMenuHUD) qui envoie ses demandes
 * à UMainMenuSubsystem. Navigation clavier : UMenuScreenWidget.
 */
UCLASS(Abstract)
class PLAGUETALEGO_API UMainMenuScreenWidget : public UMenuScreenWidget
{
	GENERATED_BODY()

protected:
	UMainMenuSubsystem* GetMenu() const;
};
