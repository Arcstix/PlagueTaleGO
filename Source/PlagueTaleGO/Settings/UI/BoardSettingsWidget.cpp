#include "BoardSettingsWidget.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Audio/BoardAudioSettings.h"
#include "PlagueTaleGO/Audio/BoardAudioSubsystem.h"
#include "PlagueTaleGO/UI/MenuButtonWidget.h"
#include "PlagueTaleGO/UI/MenuComboBoxWidget.h"
#include "PlagueTaleGO/UI/MenuOptionWidget.h"
#include "PlagueTaleGO/UI/MenuSliderWidget.h"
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

UBoardSettingsWidget::UBoardSettingsWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	ResolutionPresets = { FIntPoint(1920, 1080), FIntPoint(2560, 1440) };
}

void UBoardSettingsWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	WindowModeOption->OnValueChanged.AddDynamic(this, &UBoardSettingsWidget::HandleWindowModeChanged);
	ResolutionComboBox->OnSelectionChanged.AddDynamic(this, &UBoardSettingsWidget::HandleResolutionChanged);
	BackButton->OnClicked.AddDynamic(this, &UBoardSettingsWidget::HandleBackClicked);

	BuildVolumeSliders();

	TArray<UMenuNavigableWidget*> Navigable = { WindowModeOption.Get(), ResolutionComboBox.Get() };
	for (UMenuSliderWidget* VolumeSlider : VolumeSliders)
	{
		Navigable.Add(VolumeSlider);
	}
	Navigable.Add(BackButton.Get());
	SetNavigableButtons(Navigable);
}

void UBoardSettingsWidget::OnScreenShown()
{
	Super::OnScreenShown();
	RefreshDisplayOptions();
	RefreshVolumeSliders();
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

	// Limitées à la résolution du bureau : une fenêtre plus grande que l'écran serait inutilisable
	const FIntPoint DesktopResolution = Settings->GetDesktopResolution();
	const FIntPoint CurrentResolution = Settings->GetScreenResolution();
	TArray<FIntPoint> Candidates = ResolutionPresets;
	if (Candidates.IsEmpty())
	{
		UKismetSystemLibrary::GetSupportedFullscreenResolutions(Candidates);
	}
	Resolutions.Reset();
	for (const FIntPoint& Resolution : Candidates)
	{
		if (Resolution.X <= DesktopResolution.X && Resolution.Y <= DesktopResolution.Y)
		{
			Resolutions.AddUnique(Resolution);
		}
	}
	Resolutions.AddUnique(CurrentResolution);
	Resolutions.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X == B.X ? A.Y < B.Y : A.X < B.X; });

	TArray<FString> Labels;
	for (const FIntPoint& Resolution : Resolutions)
	{
		Labels.Add(FString::Printf(TEXT("%d x %d"), Resolution.X, Resolution.Y));
	}
	ResolutionComboBox->SetOptions(Labels, Resolutions.IndexOfByKey(CurrentResolution));
	ResolutionComboBox->SetAvailable(WindowMode != EWindowMode::WindowedFullscreen);
}

void UBoardSettingsWidget::HandleWindowModeChanged(UMenuOptionWidget* Option, int32 NewIndex)
{
	ApplyDisplaySettings();
}

void UBoardSettingsWidget::HandleResolutionChanged(UMenuComboBoxWidget* ComboBoxWidget, int32 NewIndex)
{
	ApplyDisplaySettings();
}

void UBoardSettingsWidget::ApplyDisplaySettings()
{
	UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
	const TArray<EWindowMode::Type> WindowModes = BoardSettings::GetWindowModes();
	const int32 WindowModeIndex = WindowModeOption->GetSelectedIndex();
	if (!Settings || !WindowModes.IsValidIndex(WindowModeIndex) || !Resolutions.IsValidIndex(ResolutionComboBox->GetSelectedIndex()))
	{
		return;
	}

	const EWindowMode::Type WindowMode = WindowModes[WindowModeIndex];
	Settings->SetFullscreenMode(WindowMode);
	Settings->SetScreenResolution(WindowMode == EWindowMode::WindowedFullscreen
		? Settings->GetDesktopResolution()
		: Resolutions[ResolutionComboBox->GetSelectedIndex()]);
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
void UBoardSettingsWidget::BuildVolumeSliders()
{
	VolumeList->ClearChildren();
	VolumeSliders.Reset();

	const TArray<FBoardVolumeChannel>& Channels = GetDefault<UBoardAudioSettings>()->VolumeChannels;
	if (!VolumeSliderClass)
	{
		if (!Channels.IsEmpty())
		{
			UE_LOG(LogPlagueTaleGO, Error, TEXT("[Settings] %s : Volume Slider Class vide, aucun slider de volume."), *GetNameSafe(GetClass()));
		}
		return;
	}

	for (const FBoardVolumeChannel& Channel : Channels)
	{
		UMenuSliderWidget* VolumeSlider = CreateWidget<UMenuSliderWidget>(this, VolumeSliderClass);
		if (!VolumeSlider)
		{
			continue;
		}
		VolumeSlider->SetOptionId(Channel.Id);
		VolumeSlider->SetLabel(Channel.DisplayName);
		VolumeSlider->SetStepCount(VolumeSteps);
		VolumeSlider->OnValueChanged.AddDynamic(this, &UBoardSettingsWidget::HandleVolumeChanged);
		VolumeList->AddChild(VolumeSlider);
		VolumeSliders.Add(VolumeSlider);
	}
}

void UBoardSettingsWidget::RefreshVolumeSliders()
{
	const UBoardAudioSubsystem* Audio = UBoardAudioSubsystem::Get(this);
	if (!Audio)
	{
		return;
	}
	for (UMenuSliderWidget* VolumeSlider : VolumeSliders)
	{
		VolumeSlider->SetValue(Audio->GetChannelVolume(VolumeSlider->GetOptionId()));
	}
}

void UBoardSettingsWidget::HandleVolumeChanged(UMenuSliderWidget* SliderWidget, float NewValue)
{
	if (UBoardAudioSubsystem* Audio = UBoardAudioSubsystem::Get(this))
	{
		Audio->SetChannelVolume(SliderWidget->GetOptionId(), NewValue);
	}
}

void UBoardSettingsWidget::HandleBackClicked(UMenuButtonWidget* Button)
{
	RequestBack();
}

#undef LOCTEXT_NAMESPACE
