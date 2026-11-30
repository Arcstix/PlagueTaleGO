#include "MainMenuLevelInfoWidget.h"
#include "PlagueTaleGO/MainMenu/MainMenuSubsystem.h"
#include "PlagueTaleGO/MainMenu/MenuLevelNode.h"
#include "PlagueTaleGO/Progression/BoardLevelFlowSubsystem.h"
#include "PlagueTaleGO/UI/MenuButtonWidget.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "MainMenuLevelInfoWidget"

UMainMenuLevelInfoWidget::UMainMenuLevelInfoWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	NavigationAxis = EMenuNavigationAxis::Horizontal;
	DefaultButtonIndex = 1;
}

void UMainMenuLevelInfoWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	StartButton->OnClicked.AddDynamic(this, &UMainMenuLevelInfoWidget::HandleStartClicked);
	BackButton->OnClicked.AddDynamic(this, &UMainMenuLevelInfoWidget::HandleBackClicked);

	// Ordre de navigation gauche → droite, comme la maquette (Quitter, Commencer)
	SetNavigableButtons({ BackButton.Get(), StartButton.Get() });
}

void UMainMenuLevelInfoWidget::OnScreenShown()
{
	Super::OnScreenShown();
	Refresh();
}

void UMainMenuLevelInfoWidget::HandleStartClicked(UMenuButtonWidget* Button)
{
	if (UMainMenuSubsystem* Menu = GetMenu())
	{
		Menu->RequestLaunchFocusedLevel();
	}
}

void UMainMenuLevelInfoWidget::HandleBackClicked(UMenuButtonWidget* Button)
{
	if (UMainMenuSubsystem* Menu = GetMenu())
	{
		Menu->RequestBack();
	}
}

void UMainMenuLevelInfoWidget::Refresh()
{
	const UMainMenuSubsystem* Menu = GetMenu();
	const UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(this);
	const AMenuLevelNode* Node = Menu ? Menu->GetSelectedNode() : nullptr;
	if (!Node || !LevelFlow)
	{
		return;
	}
	const int32 LevelIndex = Node->GetLevelIndex();

	if (LevelNumberText)
	{
		LevelNumberText->SetText(FText::Format(LOCTEXT("LevelNumber", "{0} / {1}"),
			FormatLevelNumber(LevelIndex + 1), FormatLevelNumber(LevelFlow->GetLevelCount())));
	}
	if (LevelNameText)
	{
		LevelNameText->SetText(LevelFlow->GetLevelDisplayName(LevelIndex));
	}
	if (StatusText)
	{
		StatusText->SetText(Node->GetLevelState() == EMenuLevelState::Completed ? LOCTEXT("Completed", "Completed") : LOCTEXT("ToComplete", "To Complete"));
	}
}

#undef LOCTEXT_NAMESPACE
