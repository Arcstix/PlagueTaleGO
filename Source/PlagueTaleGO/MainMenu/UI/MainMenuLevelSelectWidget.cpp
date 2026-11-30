#include "MainMenuLevelSelectWidget.h"
#include "PlagueTaleGO/MainMenu/MainMenuSubsystem.h"
#include "PlagueTaleGO/MainMenu/MenuLevelNode.h"
#include "PlagueTaleGO/Progression/BoardLevelFlowSubsystem.h"
#include "PlagueTaleGO/UI/MenuButtonWidget.h"
#include "Components/TextBlock.h"

#define LOCTEXT_NAMESPACE "MainMenuLevelSelectWidget"

void UMainMenuLevelSelectWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	NextLevelButton->OnClicked.AddDynamic(this, &UMainMenuLevelSelectWidget::HandleNextClicked);
	PreviousLevelButton->OnClicked.AddDynamic(this, &UMainMenuLevelSelectWidget::HandlePreviousClicked);
	if (BackButton)
	{
		BackButton->OnClicked.AddDynamic(this, &UMainMenuLevelSelectWidget::HandleBackClicked);
	}
}

void UMainMenuLevelSelectWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (UMainMenuSubsystem* Menu = GetMenu())
	{
		Menu->OnSelectionChanged.AddUniqueDynamic(this, &UMainMenuLevelSelectWidget::HandleSelectionChanged);
	}
}

void UMainMenuLevelSelectWidget::NativeDestruct()
{
	if (UMainMenuSubsystem* Menu = GetMenu())
	{
		Menu->OnSelectionChanged.RemoveDynamic(this, &UMainMenuLevelSelectWidget::HandleSelectionChanged);
	}
	Super::NativeDestruct();
}

void UMainMenuLevelSelectWidget::OnScreenShown()
{
	Super::OnScreenShown();
	Refresh();
}

bool UMainMenuLevelSelectWidget::HandleNavigate(FIntPoint Direction)
{
	UMainMenuSubsystem* Menu = GetMenu();
	if (!Menu || Direction.Y == 0)
	{
		return false;
	}
	Menu->RequestStepSelection(Direction.Y);
	return true;
}

bool UMainMenuLevelSelectWidget::HandleConfirm()
{
	UMainMenuSubsystem* Menu = GetMenu();
	if (!Menu)
	{
		return false;
	}
	Menu->RequestFocusSelectedLevel();
	return true;
}

void UMainMenuLevelSelectWidget::HandleNextClicked(UMenuButtonWidget* Button)
{
	if (UMainMenuSubsystem* Menu = GetMenu())
	{
		Menu->RequestStepSelection(1);
	}
}

void UMainMenuLevelSelectWidget::HandlePreviousClicked(UMenuButtonWidget* Button)
{
	if (UMainMenuSubsystem* Menu = GetMenu())
	{
		Menu->RequestStepSelection(-1);
	}
}

void UMainMenuLevelSelectWidget::HandleBackClicked(UMenuButtonWidget* Button)
{
	if (UMainMenuSubsystem* Menu = GetMenu())
	{
		Menu->RequestBack();
	}
}

void UMainMenuLevelSelectWidget::HandleSelectionChanged(AMenuLevelNode* SelectedNode)
{
	Refresh();
}

void UMainMenuLevelSelectWidget::Refresh()
{
	const UMainMenuSubsystem* Menu = GetMenu();
	if (!Menu)
	{
		return;
	}

	NextLevelButton->SetAvailable(Menu->CanStepSelection(1));
	PreviousLevelButton->SetAvailable(Menu->CanStepSelection(-1));

	if (!LevelNameText)
	{
		return;
	}
	const AMenuLevelNode* Node = Menu->GetSelectedNode();
	const UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(this);
	LevelNameText->SetText(Node && LevelFlow
		? FText::Format(LOCTEXT("LevelName", "{0} - {1}"), FormatLevelNumber(Node->GetLevelIndex() + 1), LevelFlow->GetLevelDisplayName(Node->GetLevelIndex()))
		: FText::GetEmpty());
}

#undef LOCTEXT_NAMESPACE
