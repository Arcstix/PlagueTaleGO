#include "MainMenuScreenWidget.h"
#include "PlagueTaleGO/MainMenu/MainMenuSubsystem.h"

UMainMenuSubsystem* UMainMenuScreenWidget::GetMenu() const
{
	return UMainMenuSubsystem::Get(this);
}
