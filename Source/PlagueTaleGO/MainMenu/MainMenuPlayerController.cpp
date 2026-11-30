#include "MainMenuPlayerController.h"
#include "MainMenuHUD.h"
#include "MainMenuSubsystem.h"
#include "MenuLevelNode.h"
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
	if (ScrollAction)
	{
		EnhancedInput->BindAction(ScrollAction, ETriggerEvent::Triggered, this, &AMainMenuPlayerController::HandleScroll);
	}
	if (PointerAction)
	{
		EnhancedInput->BindAction(PointerAction, ETriggerEvent::Started, this, &AMainMenuPlayerController::HandlePointerPressed);
		EnhancedInput->BindAction(PointerAction, ETriggerEvent::Completed, this, &AMainMenuPlayerController::HandlePointerReleased);
		EnhancedInput->BindAction(PointerAction, ETriggerEvent::Canceled, this, &AMainMenuPlayerController::HandlePointerReleased);
	}
}

void AMainMenuPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	UpdatePointerDrag();
	UpdateHover();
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

void AMainMenuPlayerController::HandleScroll(const FInputActionValue& Value)
{
	const float Axis = Value.Get<float>();
	UMainMenuSubsystem* Menu = UMainMenuSubsystem::Get(this);
	if (Menu && !FMath::IsNearlyZero(Axis))
	{
		Menu->RequestStepSelection(FMath::RoundToInt(FMath::Sign(Axis)));
	}
}

void AMainMenuPlayerController::HandlePointerPressed()
{
	float X = 0.f;
	float Y = 0.f;
	if (!GetMousePosition(X, Y))
	{
		return;
	}
	bPointerDown = true;
	bDragging = false;
	PressPosition = FVector2D(X, Y);
	LastDragPosition = PressPosition;
	PressedNode = GetLevelNodeUnderCursor();
}

void AMainMenuPlayerController::HandlePointerReleased()
{
	if (!bPointerDown)
	{
		return;
	}
	bPointerDown = false;

	UMainMenuSubsystem* Menu = UMainMenuSubsystem::Get(this);
	if (!Menu)
	{
		return;
	}
	if (bDragging)
	{
		bDragging = false;
		Menu->EndRailDrag();
		return;
	}
	// Clic validé seulement si le bouton est relâché sur la zone où il a été appuyé
	AMenuLevelNode* Node = GetLevelNodeUnderCursor();
	if (Node && Node == PressedNode.Get())
	{
		Menu->RequestSelectLevelNode(Node);
	}
}

void AMainMenuPlayerController::UpdatePointerDrag()
{
	float X = 0.f;
	float Y = 0.f;
	if (!bPointerDown || !GetMousePosition(X, Y))
	{
		return;
	}
	UMainMenuSubsystem* Menu = UMainMenuSubsystem::Get(this);
	if (!Menu)
	{
		return;
	}

	const FVector2D Position(X, Y);
	if (!bDragging)
	{
		if (FVector2D::Distance(Position, PressPosition) < DragThreshold)
		{
			return;
		}
		bDragging = true;
		Menu->BeginRailDrag();
	}
	Menu->DragRail(Position.Y - LastDragPosition.Y);
	LastDragPosition = Position;
}

void AMainMenuPlayerController::UpdateHover()
{
	if (UMainMenuSubsystem* Menu = UMainMenuSubsystem::Get(this))
	{
		Menu->SetHoveredLevelNode(bDragging ? nullptr : GetLevelNodeUnderCursor());
	}
}

AMenuLevelNode* AMainMenuPlayerController::GetLevelNodeUnderCursor() const
{
	const UMainMenuSubsystem* Menu = UMainMenuSubsystem::Get(this);
	FVector Origin;
	FVector Direction;
	if (!Menu || Menu->GetLevelNodes().IsEmpty() || !DeprojectMousePositionToWorld(Origin, Direction))
	{
		return nullptr;
	}

	constexpr float TraceLength = 100000.f;
	const FVector End = Origin + Direction * TraceLength;
	AMenuLevelNode* Nearest = nullptr;
	float NearestDistance = TNumericLimits<float>::Max();
	for (AMenuLevelNode* Node : Menu->GetLevelNodes())
	{
		float Distance = 0.f;
		if (Node && Node->TraceClickVolume(Origin, End, Distance) && Distance < NearestDistance)
		{
			NearestDistance = Distance;
			Nearest = Node;
		}
	}
	return Nearest;
}
