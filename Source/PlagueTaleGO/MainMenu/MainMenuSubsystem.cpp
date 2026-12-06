#include "MainMenuSubsystem.h"
#include "MenuLevelNode.h"
#include "MenuLevelRail.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Audio/AudioTags.h"
#include "PlagueTaleGO/Audio/BoardAudioSubsystem.h"
#include "PlagueTaleGO/Progression/BoardLevelFlowSubsystem.h"
#include "PlagueTaleGO/Progression/BoardLevelSequence.h"
#include "Algo/Sort.h"
#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "TimerManager.h"

UMainMenuSubsystem* UMainMenuSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UMainMenuSubsystem>() : nullptr;
}

bool UMainMenuSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMainMenuSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FadeTimer);
	}
	Super::Deinitialize();
}

// ---------------------------------------------------------------------------
// Démarrage
// ---------------------------------------------------------------------------
void UMainMenuSubsystem::StartMenu(ACameraActor* InTitleCamera, AMenuLevelRail* InRail, const FMainMenuTimings& InTimings)
{
	TitleCamera = InTitleCamera;
	Rail = InRail;
	Timings = InTimings;

	if (!TitleCamera)
	{
		UE_LOG(LogPlagueTaleGO, Error, TEXT("[MainMenu] Aucune caméra de titre : ajouter le tag réglé dans BP_MainMenuGameMode (Title Camera Tag) dans Details > Actor > Tags d'un CameraActor. Le nom affiché dans l'Outliner n'est pas un tag. Le menu démarre sur le rail et ne pourra pas revenir au titre."));
	}
	if (!Rail)
	{
		UE_LOG(LogPlagueTaleGO, Error, TEXT("[MainMenu] Aucun rail de sélection des niveaux : placer un BP_MenuLevelRail dans la map du menu."));
	}

	GatherLevelNodes();

	APlayerController* PlayerController = GetPlayerController();
	if (!PlayerController)
	{
		return;
	}

	// Retour depuis l'écran de fin d'un niveau : directement sur la sélection (le fondu d'entrée du HUD couvre le changement)
	int32 ReturnLevelIndex = INDEX_NONE;
	UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(this);
	if (LevelFlow && LevelFlow->ConsumeMenuReturn(ReturnLevelIndex) && Rail)
	{
		SelectNode(FindDefaultNodeIndex(ReturnLevelIndex), true, false);
		PlayerController->SetViewTarget(Rail);
		SetScreen(EMainMenuScreen::LevelSelect);
		return;
	}

	AActor* StartViewTarget = TitleCamera ? static_cast<AActor*>(TitleCamera.Get()) : static_cast<AActor*>(Rail.Get());
	PlayerController->SetViewTarget(StartViewTarget);
	SetScreen(EMainMenuScreen::Title);
}

// ---------------------------------------------------------------------------
// Demandes
// ---------------------------------------------------------------------------
void UMainMenuSubsystem::RequestStart()
{
	if (bIsTransitioning || CurrentScreen != EMainMenuScreen::Title || !Rail)
	{
		return;
	}
	// Le rail se place pendant que la caméra du titre est encore affichée : rien ne se voit
	SelectNode(FindDefaultNodeIndex(INDEX_NONE), true, false);
	PlayMenuSound(AudioTags::Menu_Start);
	FadeToScreen(EMainMenuScreen::LevelSelect, Rail);
}

void UMainMenuSubsystem::RequestBack()
{
	if (bIsTransitioning)
	{
		return;
	}

	if (CurrentScreen == EMainMenuScreen::Settings)
	{
		SetScreen(EMainMenuScreen::Title);
		return;
	}

	if (CurrentScreen == EMainMenuScreen::LevelFocus)
	{
		PlayMenuSound(AudioTags::Menu_LevelUnfocus);
		BlendToViewTarget(Rail);
		SetScreen(EMainMenuScreen::LevelSelect);
		return;
	}

	if (CurrentScreen == EMainMenuScreen::LevelSelect)
	{
		if (!TitleCamera)
		{
			UE_LOG(LogPlagueTaleGO, Warning, TEXT("[MainMenu] Retour au titre impossible : aucune caméra de titre (voir l'erreur au démarrage du menu)."));
			return;
		}
		PlayMenuSound(AudioTags::Menu_Back);
		FadeToScreen(EMainMenuScreen::Title, TitleCamera);
	}
}

void UMainMenuSubsystem::RequestOpenSettings()
{
	if (bIsTransitioning || CurrentScreen != EMainMenuScreen::Title)
	{
		return;
	}
	SetScreen(EMainMenuScreen::Settings);
}

void UMainMenuSubsystem::RequestQuit()
{
	if (bIsTransitioning || CurrentScreen != EMainMenuScreen::Title)
	{
		return;
	}
	UE_LOG(LogPlagueTaleGO, Log, TEXT("[MainMenu] Fermeture du jeu."));
	UKismetSystemLibrary::QuitGame(this, GetPlayerController(), EQuitPreference::Quit, false);
}

// ---------------------------------------------------------------------------
// Sélection des niveaux
// ---------------------------------------------------------------------------
void UMainMenuSubsystem::GatherLevelNodes()
{
	LevelNodes.Reset();
	NodeDistances.Reset();
	SelectedNodeIndex = INDEX_NONE;

	const UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(this);
	UWorld* World = GetWorld();
	if (!LevelFlow || !World)
	{
		return;
	}

	for (TActorIterator<AMenuLevelNode> It(World); It; ++It)
	{
		AMenuLevelNode* Node = *It;
		const int32 LevelIndex = LevelFlow->FindLevelIndex(Node->GetLevel());
		if (LevelIndex == INDEX_NONE)
		{
			UE_LOG(LogPlagueTaleGO, Error, TEXT("[MainMenu] %s : map « %s » absente de DA_LevelSequence, zone ignorée."),
				*Node->GetActorNameOrLabel(), *UBoardLevelSequence::GetPackageName(Node->GetLevel()));
			continue;
		}
		if (LevelNodes.ContainsByPredicate([LevelIndex](const AMenuLevelNode* Other) { return Other->GetLevelIndex() == LevelIndex; }))
		{
			UE_LOG(LogPlagueTaleGO, Error, TEXT("[MainMenu] %s : le niveau %d a déjà une zone, celle-ci est ignorée."),
				*Node->GetActorNameOrLabel(), LevelIndex + 1);
			continue;
		}

		const EMenuLevelState State = LevelFlow->IsLevelCompleted(LevelIndex) ? EMenuLevelState::Completed
			: LevelFlow->IsLevelUnlocked(LevelIndex) ? EMenuLevelState::Unlocked
			: EMenuLevelState::Locked;
		Node->InitLevel(LevelIndex, State);
		LevelNodes.Add(Node);
	}

	Algo::SortBy(LevelNodes, [](const TObjectPtr<AMenuLevelNode>& Node) { return Node->GetLevelIndex(); });

	if (LevelNodes.Num() < LevelFlow->GetLevelCount())
	{
		UE_LOG(LogPlagueTaleGO, Warning, TEXT("[MainMenu] %d niveau(x) de DA_LevelSequence sans zone dans le menu : ils ne sont pas sélectionnables."),
			LevelFlow->GetLevelCount() - LevelNodes.Num());
	}
	if (LevelNodes.IsEmpty() || !Rail)
	{
		return;
	}

	float MinDistance = TNumericLimits<float>::Max();
	float MaxDistance = TNumericLimits<float>::Lowest();
	for (const AMenuLevelNode* Node : LevelNodes)
	{
		const float Distance = Rail->GetDistanceOfLocation(Node->GetActorLocation());
		NodeDistances.Add(Distance);
		MinDistance = FMath::Min(MinDistance, Distance);
		MaxDistance = FMath::Max(MaxDistance, Distance);
	}
	Rail->SetBounds(MinDistance, MaxDistance);
}

int32 UMainMenuSubsystem::FindDefaultNodeIndex(int32 PreferredLevelIndex) const
{
	if (PreferredLevelIndex != INDEX_NONE)
	{
		const int32 PreferredNodeIndex = LevelNodes.IndexOfByPredicate([PreferredLevelIndex](const AMenuLevelNode* Node)
		{
			return Node->GetLevelIndex() == PreferredLevelIndex;
		});
		if (PreferredNodeIndex != INDEX_NONE)
		{
			return PreferredNodeIndex;
		}
	}

	int32 LastUnlockedIndex = LevelNodes.IsEmpty() ? INDEX_NONE : 0;
	for (int32 Index = 0; Index < LevelNodes.Num(); ++Index)
	{
		const EMenuLevelState State = LevelNodes[Index]->GetLevelState();
		if (State == EMenuLevelState::Unlocked)
		{
			return Index;
		}
		if (State == EMenuLevelState::Completed)
		{
			LastUnlockedIndex = Index;
		}
	}
	return LastUnlockedIndex;
}

AMenuLevelNode* UMainMenuSubsystem::GetSelectedNode() const
{
	return LevelNodes.IsValidIndex(SelectedNodeIndex) ? LevelNodes[SelectedNodeIndex].Get() : nullptr;
}

bool UMainMenuSubsystem::CanStepSelection(int32 Step) const
{
	return Step != 0 && LevelNodes.IsValidIndex(SelectedNodeIndex) && LevelNodes.IsValidIndex(SelectedNodeIndex + FMath::Sign(Step));
}

void UMainMenuSubsystem::SelectNode(int32 NodeIndex, bool bInstant, bool bPlaySound)
{
	if (!LevelNodes.IsValidIndex(NodeIndex))
	{
		return;
	}

	const bool bChanged = NodeIndex != SelectedNodeIndex;
	if (bChanged)
	{
		if (AMenuLevelNode* Previous = GetSelectedNode())
		{
			Previous->SetSelected(false);
		}
		SelectedNodeIndex = NodeIndex;
		LevelNodes[SelectedNodeIndex]->SetSelected(true);
	}

	// Même sans changement : ramène la caméra sur le niveau après un glisser
	if (Rail && NodeDistances.IsValidIndex(NodeIndex))
	{
		Rail->MoveTo(NodeDistances[NodeIndex], bInstant);
	}

	if (!bChanged)
	{
		return;
	}
	if (bPlaySound)
	{
		PlayMenuSound(AudioTags::Menu_RailStep);
	}
	OnSelectionChanged.Broadcast(LevelNodes[SelectedNodeIndex]);
}

int32 UMainMenuSubsystem::FindNearestNodeIndex(float RailDistance) const
{
	int32 NearestIndex = INDEX_NONE;
	float NearestGap = TNumericLimits<float>::Max();
	for (int32 Index = 0; Index < NodeDistances.Num(); ++Index)
	{
		const float Gap = FMath::Abs(NodeDistances[Index] - RailDistance);
		if (Gap < NearestGap)
		{
			NearestGap = Gap;
			NearestIndex = Index;
		}
	}
	return NearestIndex;
}

void UMainMenuSubsystem::RequestStepSelection(int32 Step)
{
	if (bIsTransitioning || bIsDraggingRail || CurrentScreen != EMainMenuScreen::LevelSelect || !CanStepSelection(Step))
	{
		return;
	}
	SelectNode(SelectedNodeIndex + FMath::Sign(Step), false, true);
}

void UMainMenuSubsystem::RequestSelectLevelNode(AMenuLevelNode* Node)
{
	const int32 NodeIndex = LevelNodes.IndexOfByKey(Node);
	if (bIsTransitioning || CurrentScreen != EMainMenuScreen::LevelSelect || NodeIndex == INDEX_NONE)
	{
		return;
	}
	// Débloquée : le rail se déplace derrière le rapprochement, seul le son du rapprochement compte.
	// Verrouillée : pas de rapprochement, la caméra s'y aimante (son d'aimantation) puis le refus est joué.
	SelectNode(NodeIndex, false, !Node->IsUnlocked());
	RequestFocusSelectedLevel();
}

void UMainMenuSubsystem::RequestFocusSelectedLevel()
{
	AMenuLevelNode* Node = GetSelectedNode();
	if (bIsTransitioning || CurrentScreen != EMainMenuScreen::LevelSelect || !Node)
	{
		return;
	}
	if (!Node->IsUnlocked())
	{
		PlayMenuSound(AudioTags::Menu_Denied);
		return;
	}
	PlayMenuSound(AudioTags::Menu_LevelFocus);
	BlendToViewTarget(Node);
	SetScreen(EMainMenuScreen::LevelFocus);
}

void UMainMenuSubsystem::RequestLaunchFocusedLevel()
{
	const AMenuLevelNode* Node = GetSelectedNode();
	UBoardLevelFlowSubsystem* LevelFlow = UBoardLevelFlowSubsystem::Get(this);
	if (bIsTransitioning || CurrentScreen != EMainMenuScreen::LevelFocus || !Node || !Node->IsUnlocked() || !LevelFlow)
	{
		return;
	}

	SetScreen(EMainMenuScreen::Launching);
	PlayMenuSound(AudioTags::Menu_LevelLaunch);
	const float FadeDurationOverride = Timings.bOverrideLaunchFadeDuration ? Timings.LaunchFadeDuration : -1.f;
	if (!LevelFlow->OpenLevel(Node->GetLevelIndex(), FadeDurationOverride))
	{
		SetScreen(EMainMenuScreen::LevelFocus);
	}
}

void UMainMenuSubsystem::BeginRailDrag()
{
	if (bIsTransitioning || CurrentScreen != EMainMenuScreen::LevelSelect || !Rail || LevelNodes.IsEmpty())
	{
		return;
	}
	bIsDraggingRail = true;
}

void UMainMenuSubsystem::DragRail(float ScreenDeltaY)
{
	if (bIsDraggingRail && Rail)
	{
		Rail->DragBy(ScreenDeltaY);
	}
}

void UMainMenuSubsystem::EndRailDrag()
{
	if (!bIsDraggingRail)
	{
		return;
	}
	bIsDraggingRail = false;
	if (Rail)
	{
		SelectNode(FindNearestNodeIndex(Rail->GetCurrentDistance()), false, true);
	}
}

void UMainMenuSubsystem::SetHoveredLevelNode(AMenuLevelNode* Node)
{
	if (CurrentScreen != EMainMenuScreen::LevelSelect || bIsTransitioning)
	{
		Node = nullptr;
	}
	if (HoveredNode.Get() == Node)
	{
		return;
	}

	if (AMenuLevelNode* Previous = HoveredNode.Get())
	{
		Previous->SetHovered(false);
	}
	HoveredNode = Node;
	if (Node)
	{
		Node->SetHovered(true);
		PlayMenuSound(AudioTags::Menu_LevelHover);
	}
}

// ---------------------------------------------------------------------------
// Écrans
// ---------------------------------------------------------------------------
void UMainMenuSubsystem::SetScreen(EMainMenuScreen NewScreen)
{
	if (NewScreen == CurrentScreen)
	{
		return;
	}
	if (NewScreen != EMainMenuScreen::LevelSelect)
	{
		SetHoveredLevelNode(nullptr);
		EndRailDrag();
	}
	const EMainMenuScreen OldScreen = CurrentScreen;
	CurrentScreen = NewScreen;
	UE_LOG(LogPlagueTaleGO, Log, TEXT("[MainMenu] Écran : %s -> %s"),
		*UEnum::GetValueAsString(OldScreen), *UEnum::GetValueAsString(NewScreen));
	OnScreenChanged.Broadcast(NewScreen, OldScreen);
}

void UMainMenuSubsystem::FadeToScreen(EMainMenuScreen NewScreen, AActor* NewViewTarget)
{
	UWorld* World = GetWorld();
	APlayerController* PlayerController = GetPlayerController();
	if (!World || !PlayerController)
	{
		return;
	}

	PendingScreen = NewScreen;
	PendingViewTarget = NewViewTarget;

	if (Timings.ScreenFadeDuration <= 0.f || !PlayerController->PlayerCameraManager)
	{
		PlayerController->SetViewTarget(PendingViewTarget);
		SetScreen(PendingScreen);
		return;
	}

	bIsTransitioning = true;
	// bShouldFadeAudio = false : la musique du menu continue ; bHoldWhenFinished : reste noir jusqu'au fondu retour
	PlayerController->PlayerCameraManager->StartCameraFade(0.f, 1.f, Timings.ScreenFadeDuration, FLinearColor::Black, false, true);
	World->GetTimerManager().SetTimer(FadeTimer, this, &UMainMenuSubsystem::HandleFadeOutFinished, Timings.ScreenFadeDuration, false);
}

void UMainMenuSubsystem::HandleFadeOutFinished()
{
	bIsTransitioning = false;
	APlayerController* PlayerController = GetPlayerController();
	if (!PlayerController)
	{
		return;
	}

	PlayerController->SetViewTarget(PendingViewTarget);
	SetScreen(PendingScreen);
	PendingViewTarget = nullptr;

	if (PlayerController->PlayerCameraManager)
	{
		PlayerController->PlayerCameraManager->StartCameraFade(1.f, 0.f, Timings.ScreenFadeDuration, FLinearColor::Black, false, false);
	}
}

void UMainMenuSubsystem::BlendToViewTarget(AActor* NewViewTarget)
{
	APlayerController* PlayerController = GetPlayerController();
	if (!PlayerController || !NewViewTarget)
	{
		return;
	}
	// La caméra utilisée est le premier UCameraComponent actif de l'acteur (FocusCamera d'une zone, Camera du rail)
	PlayerController->SetViewTargetWithBlend(NewViewTarget, Timings.FocusBlendDuration, VTBlend_EaseInOut, Timings.FocusBlendExponent);
}

// ---------------------------------------------------------------------------
// Utilitaires
// ---------------------------------------------------------------------------
APlayerController* UMainMenuSubsystem::GetPlayerController() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetFirstPlayerController() : nullptr;
}

void UMainMenuSubsystem::PlayMenuSound(const FGameplayTag& Event) const
{
	if (UBoardAudioSubsystem* Audio = UBoardAudioSubsystem::Get(this))
	{
		Audio->PlaySound2D(Event);
	}
}
