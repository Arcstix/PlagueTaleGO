#include "MainMenuHUD.h"
#include "MainMenuSubsystem.h"
#include "PlagueTaleGO/UI/MenuScreenWidget.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Progression/BoardLevelFlowSubsystem.h"

void AMainMenuHUD::BeginPlay()
{
	Super::BeginPlay();

	if (const UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(this))
	{
		LevelFlow->FadeIn(GetOwningPlayerController());
	}

	if (UMainMenuSubsystem* Menu = UMainMenuSubsystem::Get(this))
	{
		Menu->OnScreenChanged.AddDynamic(this, &AMainMenuHUD::HandleScreenChanged);
		if (Menu->GetCurrentScreen() != EMainMenuScreen::None)
		{
			HandleScreenChanged(Menu->GetCurrentScreen(), EMainMenuScreen::None);
		}
	}
}

void AMainMenuHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UMainMenuSubsystem* Menu = UMainMenuSubsystem::Get(this))
	{
		Menu->OnScreenChanged.RemoveDynamic(this, &AMainMenuHUD::HandleScreenChanged);
	}
	Super::EndPlay(EndPlayReason);
}

void AMainMenuHUD::HandleScreenChanged(EMainMenuScreen NewScreen, EMainMenuScreen OldScreen)
{
	if (ActiveScreen)
	{
		ActiveScreen->SetVisibility(ESlateVisibility::Collapsed);
	}

	ActiveScreen = GetOrCreateScreenWidget(NewScreen);
	if (!ActiveScreen)
	{
		return;
	}
	// SelfHitTestInvisible : les zones vides du widget laissent passer les clics vers le monde 3D (zones des niveaux)
	ActiveScreen->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	ActiveScreen->OnScreenShown();
	ActiveScreen->NotifyShown();
}

void AMainMenuHUD::HandleScreenBackRequested(UMenuScreenWidget* Screen)
{
	UMainMenuSubsystem* Menu = UMainMenuSubsystem::Get(this);
	if (Menu && Screen == ActiveScreen)
	{
		Menu->RequestBack();
	}
}

UMenuScreenWidget* AMainMenuHUD::GetOrCreateScreenWidget(EMainMenuScreen Screen)
{
	if (TObjectPtr<UMenuScreenWidget>* Existing = ScreenWidgets.Find(Screen))
	{
		return *Existing;
	}

	const TSubclassOf<UMenuScreenWidget>* WidgetClass = ScreenWidgetClasses.Find(Screen);
	if (!WidgetClass || !*WidgetClass)
	{
		return nullptr;
	}

	UMenuScreenWidget* Widget = CreateWidget<UMenuScreenWidget>(GetOwningPlayerController(), *WidgetClass);
	if (!Widget)
	{
		return nullptr;
	}
	Widget->OnBackRequested.AddDynamic(this, &AMainMenuHUD::HandleScreenBackRequested);
	Widget->AddToViewport();
	ScreenWidgets.Add(Screen, Widget);
	return Widget;
}
