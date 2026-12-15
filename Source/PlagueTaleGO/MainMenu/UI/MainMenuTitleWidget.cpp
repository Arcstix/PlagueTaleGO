#include "MainMenuTitleWidget.h"
#include "PlagueTaleGO/MainMenu/MainMenuSubsystem.h"
#include "PlagueTaleGO/UI/MenuButtonWidget.h"

void UMainMenuTitleWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	PlayButton->OnClicked.AddDynamic(this, &UMainMenuTitleWidget::HandlePlayClicked);
	SettingsButton->OnClicked.AddDynamic(this, &UMainMenuTitleWidget::HandleSettingsClicked);
	QuitButton->OnClicked.AddDynamic(this, &UMainMenuTitleWidget::HandleQuitClicked);

	SetNavigableButtons({ PlayButton.Get(), SettingsButton.Get(), QuitButton.Get() });
}

void UMainMenuTitleWidget::HandlePlayClicked(UMenuButtonWidget* Button)
{
	if (UMainMenuSubsystem* Menu = GetMenu())
	{
		Menu->RequestStart();
	}
}

void UMainMenuTitleWidget::HandleSettingsClicked(UMenuButtonWidget* Button)
{
	if (UMainMenuSubsystem* Menu = GetMenu())
	{
		Menu->RequestOpenSettings();
	}
}

void UMainMenuTitleWidget::HandleQuitClicked(UMenuButtonWidget* Button)
{
	if (UMainMenuSubsystem* Menu = GetMenu())
	{
		Menu->RequestQuit();
	}
}
