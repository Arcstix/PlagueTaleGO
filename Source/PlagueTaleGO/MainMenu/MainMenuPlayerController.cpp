#include "MainMenuPlayerController.h"
#include "MainMenuHUD.h"
#include "MainMenuSubsystem.h"
#include "PlagueTaleGO/MainMenu/UI/MainMenuScreenWidget.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputActionValue.h"

AMainMenuPlayerController::AMainMenuPlayerController()
{
	bShowMouseCursor = true;
	bAutoManageActiveCameraTarget = false;
}

void AMainMenuPlayerController::BeginPlay()
{
	Super::BeginPlay();

	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	SetInputMode(InputMode);

	if (UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		if (MenuMappingContext)
		{
			InputSubsystem->AddMappingContext(MenuMappingContext, 0);
		}
	}
}

void AMainMenuPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	if (!EnhancedInput)
	{
		return;
	}
	if (NavigateAction)
	{
		EnhancedInput->BindAction(NavigateAction, ETriggerEvent::Triggered, this, &AMainMenuPlayerController::HandleNavigate);
	}
	if (ConfirmAction)
	{
		EnhancedInput->BindAction(ConfirmAction, ETriggerEvent::Triggered, this, &AMainMenuPlayerController::HandleConfirm);
	}
	if (BackAction)
	{
		EnhancedInput->BindAction(BackAction, ETriggerEvent::Triggered, this, &AMainMenuPlayerController::HandleBack);
	}
}

UMainMenuScreenWidget* AMainMenuPlayerController::GetActiveScreen() const
{
	const AMainMenuHUD* MenuHUD = GetHUD<AMainMenuHUD>();
	return MenuHUD ? MenuHUD->GetActiveScreenWidget() : nullptr;
}

void AMainMenuPlayerController::HandleNavigate(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	const FIntPoint Direction(FMath::RoundToInt(FMath::Sign(Axis.X)), FMath::RoundToInt(FMath::Sign(Axis.Y)));
	if (Direction == FIntPoint::ZeroValue)
	{
		return;
	}
	if (UMainMenuScreenWidget* Screen = GetActiveScreen())
	{
		Screen->HandleNavigate(Direction);
	}
}

void AMainMenuPlayerController::HandleConfirm()
{
	if (UMainMenuScreenWidget* Screen = GetActiveScreen())
	{
		Screen->HandleConfirm();
	}
}

void AMainMenuPlayerController::HandleBack()
{
	UMainMenuScreenWidget* Screen = GetActiveScreen();
	if (Screen && Screen->HandleBack())
	{
		return;
	}
	if (UMainMenuSubsystem* Menu = UMainMenuSubsystem::Get(this))
	{
		Menu->RequestBack();
	}
}
