#include "BoardLevelFlowSubsystem.h"
#include "BoardLevelSequence.h"
#include "BoardLevelSettings.h"
#include "BoardProgressSaveGame.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "AudioDevice.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "TimerManager.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/Images/SImage.h"

namespace
{
	constexpr const TCHAR* ProgressSlotName = TEXT("BoardProgress");

	// AddToViewport place un widget UMG à ZOrder + 10 : très au-dessus pour recouvrir toute l'interface
	constexpr int32 FadeOverlayZOrder = 10000;
}

UBoardLevelFlowSubsystem* UBoardLevelFlowSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UBoardLevelFlowSubsystem>() : nullptr;
}

// ---------------------------------------------------------------------------
// Cycle de vie
// ---------------------------------------------------------------------------
void UBoardLevelFlowSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Sequence = GetDefault<UBoardLevelSettings>()->LevelSequence.LoadSynchronous();
	if (!Sequence)
	{
		UE_LOG(LogPlagueTaleGO, Warning, TEXT("[LevelFlow] Aucune séquence de niveaux : la choisir dans Project Settings > Game > Board Levels > Level Sequence. Le bouton « Suivant » restera caché."));
	}

	if (UGameplayStatics::DoesSaveGameExist(ProgressSlotName, 0))
	{
		Progress = Cast<UBoardProgressSaveGame>(UGameplayStatics::LoadGameFromSlot(ProgressSlotName, 0));
	}
	if (!Progress)
	{
		Progress = Cast<UBoardProgressSaveGame>(UGameplayStatics::CreateSaveGameObject(UBoardProgressSaveGame::StaticClass()));
	}

	FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UBoardLevelFlowSubsystem::HandlePostLoadMap);
}

void UBoardLevelFlowSubsystem::Deinitialize()
{
	FCoreUObjectDelegates::PostLoadMapWithWorld.RemoveAll(this);
	const UGameInstance* GameInstance = GetGameInstance();
	if (UGameViewportClient* Viewport = GameInstance ? GameInstance->GetGameViewportClient() : nullptr; Viewport && FadeOverlay.IsValid())
	{
		Viewport->RemoveViewportWidgetContent(FadeOverlay.ToSharedRef());
	}
	FadeOverlay.Reset();
	if (UWorld* World = GetCurrentWorld())
	{
		World->GetTimerManager().ClearTimer(TransitionTimer);
	}
	Super::Deinitialize();
}

void UBoardLevelFlowSubsystem::HandlePostLoadMap(UWorld* LoadedWorld)
{
	// Le délégué est global : en PIE à plusieurs joueurs, chaque instance reçoit les chargements des autres
	if (!LoadedWorld || LoadedWorld->GetGameInstance() != GetGameInstance())
	{
		return;
	}
	bIsTransitioning = false;
	PendingLevel.Reset();

	// Le fondu audio (bShouldFadeAudio) agit sur le volume général de l'appareil audio, qui survit au changement de map.
	// Une map sans fondu d'entrée resterait muette : on rétablit le volume, le fondu d'entrée éventuel le reprend à l'image suivante.
	if (FAudioDeviceHandle AudioDevice = LoadedWorld->GetAudioDevice())
	{
		AudioDevice->SetTransientPrimaryVolume(1.f);
	}
}

// ---------------------------------------------------------------------------
// Niveau courant
// ---------------------------------------------------------------------------
UWorld* UBoardLevelFlowSubsystem::GetCurrentWorld() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetWorld() : nullptr;
}

FString UBoardLevelFlowSubsystem::GetCurrentLevelPackageName() const
{
	const UWorld* World = GetCurrentWorld();
	const UPackage* Package = World ? World->GetPackage() : nullptr;
	// En PIE, la map jouée est une copie : /Game/Levels/UEDPIE_0_L_01
	return Package ? UWorld::RemovePIEPrefix(Package->GetName()) : FString();
}

int32 UBoardLevelFlowSubsystem::GetCurrentLevelIndex() const
{
	return Sequence ? Sequence->FindLevelIndex(GetCurrentLevelPackageName()) : INDEX_NONE;
}

int32 UBoardLevelFlowSubsystem::GetLevelCount() const
{
	return Sequence ? Sequence->Levels.Num() : 0;
}

FText UBoardLevelFlowSubsystem::GetCurrentLevelDisplayName() const
{
	const int32 Index = GetCurrentLevelIndex();
	return Index != INDEX_NONE
		? GetLevelDisplayName(Index)
		: FText::FromString(FPackageName::GetShortName(GetCurrentLevelPackageName()));
}

FText UBoardLevelFlowSubsystem::GetLevelDisplayName(int32 LevelIndex) const
{
	if (!Sequence || !Sequence->Levels.IsValidIndex(LevelIndex))
	{
		return FText::GetEmpty();
	}
	const FBoardLevelEntry& Entry = Sequence->Levels[LevelIndex];
	return Entry.DisplayName.IsEmpty()
		? FText::FromString(FPackageName::GetShortName(UBoardLevelSequence::GetPackageName(Entry)))
		: Entry.DisplayName;
}

int32 UBoardLevelFlowSubsystem::FindLevelIndex(const TSoftObjectPtr<UWorld>& Level) const
{
	return Sequence ? Sequence->FindLevelIndex(UBoardLevelSequence::GetPackageName(Level)) : INDEX_NONE;
}

bool UBoardLevelFlowSubsystem::HasNextLevel() const
{
	const int32 Index = GetCurrentLevelIndex();
	return Index != INDEX_NONE
		&& Sequence->Levels.IsValidIndex(Index + 1)
		&& !UBoardLevelSequence::GetPackageName(Sequence->Levels[Index + 1]).IsEmpty();
}

bool UBoardLevelFlowSubsystem::HasMenuLevel() const
{
	return !GetDefault<UBoardLevelSettings>()->MenuLevel.IsNull();
}

// ---------------------------------------------------------------------------
// Changements de niveau
// ---------------------------------------------------------------------------
void UBoardLevelFlowSubsystem::RestartLevel()
{
	TransitionTo(GetCurrentLevelPackageName());
}

void UBoardLevelFlowSubsystem::OpenNextLevel()
{
	if (!HasNextLevel())
	{
		UE_LOG(LogPlagueTaleGO, Warning, TEXT("[LevelFlow] Pas de niveau suivant après %s."), *GetCurrentLevelPackageName());
		return;
	}
	TransitionTo(UBoardLevelSequence::GetPackageName(Sequence->Levels[GetCurrentLevelIndex() + 1]));
}

void UBoardLevelFlowSubsystem::OpenMenu()
{
	if (!HasMenuLevel())
	{
		UE_LOG(LogPlagueTaleGO, Warning, TEXT("[LevelFlow] Aucune map de menu : la choisir dans Project Settings > Game > Board Levels > Menu Level."));
		return;
	}

	const int32 LeftLevelIndex = GetCurrentLevelIndex();
	if (TransitionTo(GetDefault<UBoardLevelSettings>()->MenuLevel.ToSoftObjectPath().GetLongPackageName()))
	{
		bMenuReturnPending = true;
		MenuReturnLevelIndex = LeftLevelIndex;
	}
}

bool UBoardLevelFlowSubsystem::OpenLevel(int32 LevelIndex, float FadeDurationOverride)
{
	if (!Sequence || !Sequence->Levels.IsValidIndex(LevelIndex))
	{
		UE_LOG(LogPlagueTaleGO, Warning, TEXT("[LevelFlow] Niveau %d inexistant : la séquence en compte %d."), LevelIndex + 1, GetLevelCount());
		return false;
	}
	return TransitionTo(UBoardLevelSequence::GetPackageName(Sequence->Levels[LevelIndex]), FadeDurationOverride);
}

bool UBoardLevelFlowSubsystem::ConsumeMenuReturn(int32& OutLevelIndex)
{
	OutLevelIndex = MenuReturnLevelIndex;
	const bool bWasPending = bMenuReturnPending;
	bMenuReturnPending = false;
	MenuReturnLevelIndex = INDEX_NONE;
	return bWasPending;
}

bool UBoardLevelFlowSubsystem::ConsumeLevelEntry()
{
	const bool bWasPending = bLevelEntryPending;
	bLevelEntryPending = false;
	return bWasPending;
}

bool UBoardLevelFlowSubsystem::TransitionTo(const FString& PackageName, float FadeDurationOverride)
{
	UWorld* World = GetCurrentWorld();
	if (bIsTransitioning || PackageName.IsEmpty() || !World)
	{
		return false;
	}
	EnsureFadeOverlay();

	// Un monde en pause ne fait plus avancer ses timers : le changement de niveau ne partirait jamais (ex. depuis le menu pause)
	if (World->IsPaused())
	{
		UGameplayStatics::SetGamePaused(World, false);
	}

	bIsTransitioning = true;
	bLevelEntryPending = PackageName != GetCurrentLevelPackageName();
	PendingLevel = PackageName;
	UE_LOG(LogPlagueTaleGO, Log, TEXT("[LevelFlow] Changement de niveau : %s -> %s"), *GetCurrentLevelPackageName(), *PendingLevel);
	OnTransitionStarted.Broadcast();

	const float FadeDuration = FadeDurationOverride >= 0.f ? FadeDurationOverride : GetDefault<UBoardLevelSettings>()->FadeDuration;
	const APlayerController* PlayerController = World->GetFirstPlayerController();
	if (FadeDuration <= 0.f || !PlayerController || !PlayerController->PlayerCameraManager)
	{
		OpenPendingLevel();
		return true;
	}

	// bShouldFadeAudio : le volume général suit le fondu ; bHoldWhenFinished : l'écran reste noir jusqu'au chargement
	PlayerController->PlayerCameraManager->StartCameraFade(0.f, 1.f, FadeDuration, FLinearColor::Black, true, true);
	World->GetTimerManager().SetTimer(TransitionTimer, this, &UBoardLevelFlowSubsystem::OpenPendingLevel, FadeDuration, false);
	return true;
}

void UBoardLevelFlowSubsystem::OpenPendingLevel()
{
	UWorld* World = GetCurrentWorld();
	if (!World)
	{
		bIsTransitioning = false;
		return;
	}
	// Chargement différé à la frame suivante ; bIsTransitioning repasse à faux dans HandlePostLoadMap
	UGameplayStatics::OpenLevel(World, FName(*PendingLevel));
}

void UBoardLevelFlowSubsystem::FadeIn(APlayerController* PlayerController, float FadeDurationOverride, bool bFadeAudio)
{
	EnsureFadeOverlay();
	if (!PlayerController || !PlayerController->PlayerCameraManager)
	{
		return;
	}

	// Un fondu audio déjà lancé a pu baisser le volume général, qui ne remonte pas seul si le nouveau fondu ne touche plus au son
	const UWorld* World = PlayerController->GetWorld();
	if (!bFadeAudio && World)
	{
		if (FAudioDeviceHandle AudioDevice = World->GetAudioDevice())
		{
			AudioDevice->SetTransientPrimaryVolume(1.f);
		}
	}

	const float FadeDuration = FadeDurationOverride >= 0.f ? FadeDurationOverride : GetDefault<UBoardLevelSettings>()->FadeDuration;
	if (FadeDuration <= 0.f)
	{
		PlayerController->PlayerCameraManager->StopCameraFade();
		return;
	}
	PlayerController->PlayerCameraManager->StartCameraFade(1.f, 0.f, FadeDuration, FLinearColor::Black, bFadeAudio);
}

// ---------------------------------------------------------------------------
// Progression sauvegardée
// ---------------------------------------------------------------------------
void UBoardLevelFlowSubsystem::MarkCurrentLevelCompleted()
{
	const int32 Index = GetCurrentLevelIndex();
	if (Index == INDEX_NONE || !Progress)
	{
		UE_LOG(LogPlagueTaleGO, Verbose, TEXT("[LevelFlow] %s hors séquence : progression non sauvegardée."), *GetCurrentLevelPackageName());
		return;
	}

	bool bAlreadyCompleted = false;
	Progress->CompletedLevels.Add(UBoardLevelSequence::GetPackageName(Sequence->Levels[Index]), &bAlreadyCompleted);
	if (bAlreadyCompleted)
	{
		return;
	}
	SaveProgress();
	UE_LOG(LogPlagueTaleGO, Log, TEXT("[LevelFlow] Niveau %d terminé : %s"), Index + 1, *GetCurrentLevelPackageName());
}

bool UBoardLevelFlowSubsystem::IsLevelCompleted(int32 LevelIndex) const
{
	return Progress && Sequence && Sequence->Levels.IsValidIndex(LevelIndex)
		&& Progress->CompletedLevels.Contains(UBoardLevelSequence::GetPackageName(Sequence->Levels[LevelIndex]));
}

bool UBoardLevelFlowSubsystem::IsLevelUnlocked(int32 LevelIndex) const
{
	return Sequence && Sequence->Levels.IsValidIndex(LevelIndex)
		&& (LevelIndex == 0 || IsLevelCompleted(LevelIndex - 1));
}

void UBoardLevelFlowSubsystem::ResetProgress()
{
	if (!Progress)
	{
		return;
	}
	Progress->CompletedLevels.Reset();
	SaveProgress();
	UE_LOG(LogPlagueTaleGO, Log, TEXT("[LevelFlow] Progression effacée."));
}

void UBoardLevelFlowSubsystem::SetLevelCompleted(int32 LevelIndex, bool bCompleted)
{
	if (!Progress || !Sequence || !Sequence->Levels.IsValidIndex(LevelIndex))
	{
		UE_LOG(LogPlagueTaleGO, Warning, TEXT("[LevelFlow] Niveau %d inexistant : la séquence en compte %d."), LevelIndex + 1, GetLevelCount());
		return;
	}

	const FString PackageName = UBoardLevelSequence::GetPackageName(Sequence->Levels[LevelIndex]);
	if (bCompleted)
	{
		Progress->CompletedLevels.Add(PackageName);
	}
	else
	{
		Progress->CompletedLevels.Remove(PackageName);
	}
	SaveProgress();
	UE_LOG(LogPlagueTaleGO, Log, TEXT("[LevelFlow] Niveau %d marqué %s."), LevelIndex + 1, bCompleted ? TEXT("terminé") : TEXT("non terminé"));
}

void UBoardLevelFlowSubsystem::SaveProgress() const
{
	if (Progress && !UGameplayStatics::SaveGameToSlot(Progress, ProgressSlotName, 0))
	{
		UE_LOG(LogPlagueTaleGO, Warning, TEXT("[LevelFlow] Échec de l'écriture de la sauvegarde %s."), ProgressSlotName);
	}
}

void UBoardLevelFlowSubsystem::DumpToLog() const
{
	UE_LOG(LogPlagueTaleGO, Log, TEXT("[LevelFlow] Map courante : %s (index %d), séquence : %s, menu : %s, changement en cours : %s"),
		*GetCurrentLevelPackageName(), GetCurrentLevelIndex(), *GetNameSafe(Sequence),
		HasMenuLevel() ? *GetDefault<UBoardLevelSettings>()->MenuLevel.ToSoftObjectPath().GetLongPackageName() : TEXT("aucun"),
		bIsTransitioning ? TEXT("oui") : TEXT("non"));

	for (int32 Index = 0; Index < GetLevelCount(); ++Index)
	{
		UE_LOG(LogPlagueTaleGO, Log, TEXT("[LevelFlow]   %d. [%s] %s (%s)"), Index + 1,
			IsLevelCompleted(Index) ? TEXT("x") : TEXT(" "),
			*Sequence->Levels[Index].DisplayName.ToString(), *UBoardLevelSequence::GetPackageName(Sequence->Levels[Index]));
	}
}

// ---------------------------------------------------------------------------
// Fondu au-dessus de l'interface
// ---------------------------------------------------------------------------
void UBoardLevelFlowSubsystem::EnsureFadeOverlay()
{
	if (FadeOverlay.IsValid())
	{
		return;
	}
	const UGameInstance* GameInstance = GetGameInstance();
	UGameViewportClient* Viewport = GameInstance ? GameInstance->GetGameViewportClient() : nullptr;
	if (!Viewport)
	{
		return;
	}
	FadeOverlay = SNew(SImage)
		.Image(&FadeOverlayBrush)
		.ColorAndOpacity(TAttribute<FSlateColor>::Create(TAttribute<FSlateColor>::FGetter::CreateUObject(this, &UBoardLevelFlowSubsystem::GetFadeOverlayColor)))
		.Visibility(EVisibility::HitTestInvisible);
	Viewport->AddViewportWidgetContent(FadeOverlay.ToSharedRef(), FadeOverlayZOrder);
}

// Évaluée à chaque image par Slate
FSlateColor UBoardLevelFlowSubsystem::GetFadeOverlayColor() const
{
	const UWorld* World = GetCurrentWorld();
	const APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
	const APlayerCameraManager* CameraManager = PlayerController ? PlayerController->PlayerCameraManager.Get() : nullptr;
	if (CameraManager && CameraManager->bEnableFading)
	{
		FLinearColor Color = CameraManager->FadeColor;
		Color.A = CameraManager->FadeAmount;
		return FSlateColor(Color);
	}
	// Entre la fin du fondu et le fondu d'entrée de la map suivante (chargement, nouveau caméra manager) : rester noir
	return FSlateColor(bIsTransitioning ? FLinearColor::Black : FLinearColor::Transparent);
}
