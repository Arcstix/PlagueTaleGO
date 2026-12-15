#pragma once

#include "CoreMinimal.h"
#include "MainMenuTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "MainMenuSubsystem.generated.h"

class AActor;
class ACameraActor;
class AMenuLevelNode;
class AMenuLevelRail;
class APlayerController;
struct FGameplayTag;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMainMenuScreenChanged, EMainMenuScreen, NewScreen, EMainMenuScreen, OldScreen);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMainMenuSelectionChanged, AMenuLevelNode*, SelectedNode);

/**
 * Chef d'orchestre du menu principal : SEUL à changer d'écran (titre, paramètres, sélection, rapprochement, lancement),
 * à choisir la caméra active (view target) et le niveau sélectionné sur le rail.
 * Inerte tant que AMainMenuGameMode n'a pas appelé StartMenu : dans un niveau de plateau, il existe mais ne fait rien.
 * Les widgets et le controller lui envoient des demandes (Request*), qu'il accepte ou ignore selon l'écran courant.
 */
UCLASS()
class PLAGUETALEGO_API UMainMenuSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UMainMenuSubsystem* Get(const UObject* WorldContextObject);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Deinitialize() override;

	void StartMenu(ACameraActor* InTitleCamera, AMenuLevelRail* InRail, const FMainMenuTimings& InTimings);

	// --- État ---

	UFUNCTION(BlueprintPure, Category = "Menu")
	EMainMenuScreen GetCurrentScreen() const { return CurrentScreen; }

	UFUNCTION(BlueprintPure, Category = "Menu")
	bool IsTransitioning() const { return bIsTransitioning; }

	// Zones des niveaux, triées dans l'ordre de DA_LevelSequence
	const TArray<TObjectPtr<AMenuLevelNode>>& GetLevelNodes() const { return LevelNodes; }

	UFUNCTION(BlueprintPure, Category = "Menu")
	AMenuLevelNode* GetSelectedNode() const;

	// Vrai s'il existe un niveau dans cette direction (+1 = suivant, vers le haut du rail)
	UFUNCTION(BlueprintPure, Category = "Menu")
	bool CanStepSelection(int32 Step) const;

	UPROPERTY(BlueprintAssignable, Category = "Menu")
	FOnMainMenuScreenChanged OnScreenChanged;

	UPROPERTY(BlueprintAssignable, Category = "Menu")
	FOnMainMenuSelectionChanged OnSelectionChanged;

	// --- Demandes (ignorées pendant un fondu ou si l'écran courant ne s'y prête pas) ---

	// Titre → sélection des niveaux
	UFUNCTION(BlueprintCallable, Category = "Menu")
	void RequestStart();

	// Rapprochement → sélection, sélection → titre, paramètres → titre
	UFUNCTION(BlueprintCallable, Category = "Menu")
	void RequestBack();

	// Titre → paramètres (la caméra du titre reste affichée)
	UFUNCTION(BlueprintCallable, Category = "Menu")
	void RequestOpenSettings();

	UFUNCTION(BlueprintCallable, Category = "Menu")
	void RequestQuit();

	// Molette, flèches à l'écran, clavier : +1 = niveau suivant (vers le haut du rail), -1 = précédent
	UFUNCTION(BlueprintCallable, Category = "Menu")
	void RequestStepSelection(int32 Step);

	// Clic sur la zone d'un niveau : la sélectionne et s'en rapproche
	void RequestSelectLevelNode(AMenuLevelNode* Node);

	// Sélection → rapprochement sur le niveau sélectionné (refusé s'il est verrouillé)
	UFUNCTION(BlueprintCallable, Category = "Menu")
	void RequestFocusSelectedLevel();

	// Rapprochement → lancement du niveau (fondu au noir géré par UBoardLevelFlowSubsystem)
	UFUNCTION(BlueprintCallable, Category = "Menu")
	void RequestLaunchFocusedLevel();

	// --- Rail à la souris (le controller distingue clic et glisser) ---

	void BeginRailDrag();
	void DragRail(float ScreenDeltaY);
	void EndRailDrag();

	// Zone sous la souris (nullptr si aucune) : surbrillance et son au changement
	void SetHoveredLevelNode(AMenuLevelNode* Node);

private:
	// Seul endroit où CurrentScreen change
	void SetScreen(EMainMenuScreen NewScreen);

	// Fondu au noir, changement de caméra et d'écran dans le noir, puis fondu depuis le noir
	void FadeToScreen(EMainMenuScreen NewScreen, AActor* NewViewTarget);
	void HandleFadeOutFinished();

	// Fondu de caméra entre le rail et la caméra de rapprochement d'une zone (FocusBlendDuration)
	void BlendToViewTarget(AActor* NewViewTarget);

	void GatherLevelNodes();

	// Niveau donné s'il a une zone, sinon le premier niveau débloqué non terminé, sinon le dernier débloqué
	int32 FindDefaultNodeIndex(int32 PreferredLevelIndex) const;

	void SelectNode(int32 NodeIndex, bool bInstant, bool bPlaySound);
	int32 FindNearestNodeIndex(float RailDistance) const;

	APlayerController* GetPlayerController() const;
	void PlayMenuSound(const FGameplayTag& Event) const;

	UPROPERTY()
	TObjectPtr<ACameraActor> TitleCamera;

	UPROPERTY()
	TObjectPtr<AMenuLevelRail> Rail;

	UPROPERTY()
	TObjectPtr<AActor> PendingViewTarget;

	UPROPERTY()
	TArray<TObjectPtr<AMenuLevelNode>> LevelNodes;

	// Distance le long du rail de chaque zone (même ordre que LevelNodes)
	TArray<float> NodeDistances;

	TWeakObjectPtr<AMenuLevelNode> HoveredNode;

	FMainMenuTimings Timings;
	EMainMenuScreen CurrentScreen = EMainMenuScreen::None;
	EMainMenuScreen PendingScreen = EMainMenuScreen::None;
	FTimerHandle FadeTimer;
	int32 SelectedNodeIndex = INDEX_NONE;
	bool bIsTransitioning = false;
	bool bIsDraggingRail = false;
};
