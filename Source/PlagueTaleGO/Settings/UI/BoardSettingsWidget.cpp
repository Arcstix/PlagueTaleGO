#include "BoardSettingsWidget.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Audio/BoardAudioSettings.h"
#include "PlagueTaleGO/Audio/BoardAudioSubsystem.h"
#include "PlagueTaleGO/UI/MenuButtonWidget.h"
#include "PlagueTaleGO/UI/MenuOptionWidget.h"
#include "Components/PanelWidget.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/KismetSystemLibrary.h"

#define LOCTEXT_NAMESPACE "BoardSettingsWidget"

namespace BoardSettings
{
	// Ordre des valeurs de WindowModeOption
	TArray<EWindowMode::Type> GetWindowModes()
	{
		return { EWindowMode::Fullscreen, EWindowMode::WindowedFullscreen, EWindowMode::Windowed };
	}

	TArray<FText> GetWindowModeLabels()
	{
		return { LOCTEXT("Fullscreen", "Fullscreen"), LOCTEXT("Borderless", "Borderless"), LOCTEXT("Windowed", "Windowed") };
	}
}

void UBoardSettingsWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	WindowModeOption->OnValueChanged.AddDynamic(this, &UBoardSettingsWidget::HandleWindowModeChanged);
	ResolutionOption->OnValueChanged.AddDynamic(this, &UBoardSettingsWidget::HandleResolutionChanged);
	BackButton->OnClicked.AddDynamic(this, &UBoardSettingsWidget::HandleBackClicked);

	BuildVolumeRows();

	TArray<UMenuNavigableWidget*> Navigable = { WindowModeOption.Get(), ResolutionOption.Get() };
	for (UMenuOptionWidget* Row : VolumeOptions)
	{
		Navigable.Add(Row);
	}
	Navigable.Add(BackButton.Get());
	SetNavigableButtons(Navigable);
}

void UBoardSettingsWidget::OnScreenShown()
{
	Super::OnScreenShown();
	RefreshDisplayOptions();
	RefreshVolumeOptions();
}

// ---------------------------------------------------------------------------
// Affichage
// ---------------------------------------------------------------------------
void UBoardSettingsWidget::RefreshDisplayOptions()
{
	const UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
	if (!Settings)
	{
		return;
	}

	const EWindowMode::Type WindowMode = Settings->GetFullscreenMode();
	const TArray<EWindowMode::Type> WindowModes = BoardSettings::GetWindowModes();
	const int32 WindowModeIndex = WindowModes.IndexOfByKey(WindowMode);
	WindowModeOption->SetValues(BoardSettings::GetWindowModeLabels(), WindowModeIndex != INDEX_NONE ? WindowModeIndex : WindowModes.Num() - 1);

	// Résolutions de l'écran, limitées à celle du bureau (une fenêtre plus grande que l'écran serait inutilisable)
	const FIntPoint DesktopResolution = Settings->GetDesktopResolution();
	const FIntPoint CurrentResolution = Settings->GetScreenResolution();
	TArray<FIntPoint> Supported;
	UKismetSystemLibrary::GetSupportedFullscreenResolutions(Supported);
	Resolutions.Reset();
	for (const FIntPoint& Resolution : Supported)
	{
		if (Resolution.X <= DesktopResolution.X && Resolution.Y <= DesktopResolution.Y)
		{
			Resolutions.AddUnique(Resolution);
		}
	}
	Resolutions.AddUnique(CurrentResolution);
	Resolutions.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X == B.X ? A.Y < B.Y : A.X < B.X; });

	TArray<FText> Labels;
	for (const FIntPoint& Resolution : Resolutions)
	{
		Labels.Add(FText::Format(LOCTEXT("Resolution", "{0} x {1}"), FText::AsNumber(Resolution.X, &FNumberFormattingOptions::DefaultNoGrouping()),
			FText::AsNumber(Resolution.Y, &FNumberFormattingOptions::DefaultNoGrouping())));
	}
	ResolutionOption->SetValues(Labels, Resolutions.IndexOfByKey(CurrentResolution));
	ResolutionOption->SetAvailable(WindowMode != EWindowMode::WindowedFullscreen);
}

void UBoardSettingsWidget::HandleWindowModeChanged(UMenuOptionWidget* Option, int32 NewIndex)
{
	ApplyDisplaySettings();
}

void UBoardSettingsWidget::HandleResolutionChanged(UMenuOptionWidget* Option, int32 NewIndex)
{
	ApplyDisplaySettings();
}

void UBoardSettingsWidget::ApplyDisplaySettings()
{
	UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
	const TArray<EWindowMode::Type> WindowModes = BoardSettings::GetWindowModes();
	const int32 WindowModeIndex = WindowModeOption->GetSelectedIndex();
	if (!Settings || !WindowModes.IsValidIndex(WindowModeIndex) || !Resolutions.IsValidIndex(ResolutionOption->GetSelectedIndex()))
	{
		return;
	}

	const EWindowMode::Type WindowMode = WindowModes[WindowModeIndex];
	Settings->SetFullscreenMode(WindowMode);
	Settings->SetScreenResolution(WindowMode == EWindowMode::WindowedFullscreen
		? Settings->GetDesktopResolution()
		: Resolutions[ResolutionOption->GetSelectedIndex()]);
	// ConfirmVideoMode : ce mode devient le dernier mode validé (sinon le moteur peut revenir à l'ancien au prochain lancement).
	// ApplySettings applique la résolution et le mode, puis sauvegarde. Sans effet en PIE (fenêtre de l'éditeur).
	Settings->ConfirmVideoMode();
	Settings->ApplySettings(false);

	UE_LOG(LogPlagueTaleGO, Log, TEXT("[Settings] Affichage : mode %d, %dx%d"), static_cast<int32>(WindowMode),
		Settings->GetScreenResolution().X, Settings->GetScreenResolution().Y);
	RefreshDisplayOptions();
}

// ---------------------------------------------------------------------------
// Volumes
// ---------------------------------------------------------------------------
void UBoardSettingsWidget::BuildVolumeRows()
{
	VolumeList->ClearChildren();
	VolumeOptions.Reset();

	const TArray<FBoardVolumeChannel>& Channels = GetDefault<UBoardAudioSettings>()->VolumeChannels;
	if (!VolumeOptionClass)
	{
		if (!Channels.IsEmpty())
		{
			UE_LOG(LogPlagueTaleGO, Error, TEXT("[Settings] %s : Volume Option Class vide, aucune ligne de volume."), *GetNameSafe(GetClass()));
		}
		return;
	}

	TArray<FText> Values;
	for (int32 Step = 0; Step <= VolumeSteps; ++Step)
	{
		Values.Add(FText::AsPercent(static_cast<float>(Step) / VolumeSteps));
	}

	for (const FBoardVolumeChannel& Channel : Channels)
	{
		UMenuOptionWidget* Row = CreateWidget<UMenuOptionWidget>(this, VolumeOptionClass);
		if (!Row)
		{
			continue;
		}
		Row->SetOptionId(Channel.Id);
		Row->SetLabel(Channel.DisplayName);
		Row->SetValues(Values, VolumeSteps);
		Row->SetValueBarVisible(true);
		Row->OnValueChanged.AddDynamic(this, &UBoardSettingsWidget::HandleVolumeChanged);
		VolumeList->AddChild(Row);
		VolumeOptions.Add(Row);
	}
}

void UBoardSettingsWidget::RefreshVolumeOptions()
{
	const UBoardAudioSubsystem* Audio = UBoardAudioSubsystem::Get(this);
	if (!Audio)
	{
		return;
	}
	for (UMenuOptionWidget* Row : VolumeOptions)
	{
		Row->SetSelectedIndex(FMath::RoundToInt(Audio->GetChannelVolume(Row->GetOptionId()) * VolumeSteps));
	}
}

void UBoardSettingsWidget::HandleVolumeChanged(UMenuOptionWidget* Option, int32 NewIndex)
{
	if (UBoardAudioSubsystem* Audio = UBoardAudioSubsystem::Get(this))
	{
		Audio->SetChannelVolume(Option->GetOptionId(), static_cast<float>(NewIndex) / VolumeSteps);
	}
}

void UBoardSettingsWidget::HandleBackClicked(UMenuButtonWidget* Button)
{
	RequestBack();
}

#undef LOCTEXT_NAMESPACE
