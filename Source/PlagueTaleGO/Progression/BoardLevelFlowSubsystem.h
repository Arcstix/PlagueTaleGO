#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Styling/SlateBrush.h"
#include "BoardLevelFlowSubsystem.generated.h"

class APlayerController;
class UBoardLevelSequence;
class UBoardProgressSaveGame;
class SWidget;
class UWorld;
struct FSlateColor;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnLevelTransitionStarted);

/**
 * Enchaînement des niveaux : SEUL point d'entrée pour changer de niveau (recommencer, suivant, menu)
 * et pour la progression sauvegardée.
 * Game Instance Subsystem : il survit aux changements de map, contrairement aux World Subsystems.
 *
 * Responsabilités :
 * - situer le niveau courant dans la séquence (UBoardLevelSequence, choisie dans les Project Settings) ;
 * - changer de niveau avec un fondu au noir, un seul changement à la fois ;
 * - mémoriser les niveaux terminés (UBoardProgressSaveGame).
 * Fondu au-dessus de l'interface : le fondu de caméra (StartCameraFade) est dessiné SOUS les widgets UMG. Une image noire
 * plein écran, ajoutée au viewport au-dessus de tout widget, recopie à chaque image l'opacité du fondu de caméra du joueur :
 * tout fondu (changement de niveau, écrans du menu principal) recouvre aussi l'interface. Le son reste piloté par le fondu de caméra.
 */
UCLASS()
class PLAGUETALEGO_API UBoardLevelFlowSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UBoardLevelFlowSubsystem* Get(const UObject* WorldContextObject);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// --- Niveau courant ---

	// INDEX_NONE si la map courante n'est pas dans la séquence (map de test…)
	UFUNCTION(BlueprintPure, Category = "Progression")
	int32 GetCurrentLevelIndex() const;

	UFUNCTION(BlueprintPure, Category = "Progression")
	int32 GetLevelCount() const;

	// DisplayName de la séquence, sinon le nom de la map
	UFUNCTION(BlueprintPure, Category = "Progression")
	FText GetCurrentLevelDisplayName() const;

	// DisplayName de la séquence, sinon le nom de la map ; vide si l'index est invalide
	UFUNCTION(BlueprintPure, Category = "Progression")
	FText GetLevelDisplayName(int32 LevelIndex) const;

	// Index d'une map dans la séquence, INDEX_NONE si elle n'y est pas
	int32 FindLevelIndex(const TSoftObjectPtr<UWorld>& Level) const;

	UFUNCTION(BlueprintPure, Category = "Progression")
	bool HasNextLevel() const;

	UFUNCTION(BlueprintPure, Category = "Progression")
	bool HasMenuLevel() const;

	UFUNCTION(BlueprintPure, Category = "Progression")
	bool IsTransitioning() const { return bIsTransitioning; }

	// Un changement de niveau vient d'être accepté, juste avant le fondu au noir
	UPROPERTY(BlueprintAssignable, Category = "Progression")
	FOnLevelTransitionStarted OnTransitionStarted;

	// --- Changements de niveau (ignorés pendant un changement en cours) ---

	UFUNCTION(BlueprintCallable, Category = "Progression")
	void RestartLevel();

	UFUNCTION(BlueprintCallable, Category = "Progression")
	void OpenNextLevel();

	// Ouvre la map du menu ; le menu s'ouvrira sur la sélection des niveaux, centrée sur le niveau quitté
	UFUNCTION(BlueprintCallable, Category = "Progression")
	void OpenMenu();

	// Lance un niveau de la séquence (menu principal). Le déblocage est vérifié par l'appelant (IsLevelUnlocked).
	// Faux si le changement est refusé (index invalide, changement déjà en cours).
	// FadeDurationOverride < 0 : Fade Duration des Project Settings.
	UFUNCTION(BlueprintCallable, Category = "Progression")
	bool OpenLevel(int32 LevelIndex, float FadeDurationOverride = -1.f);

	// Fondu depuis le noir (image et son), au début d'un niveau ou du menu. FadeDurationOverride < 0 : Fade Duration des Project Settings.
	// Rappelé pendant un fondu d'entrée, le relance depuis le noir avec la nouvelle durée (0 = image visible tout de suite).
	// bFadeAudio faux : seule l'image fond, le son est à plein volume dès le départ.
	void FadeIn(APlayerController* PlayerController, float FadeDurationOverride = -1.f, bool bFadeAudio = true);

	// Vrai si la map du menu a été ouverte par OpenMenu : OutLevelIndex = niveau quitté (INDEX_NONE si hors séquence).
	// Lu une seule fois : un lancement direct de la map du menu repart sur l'écran titre.
	bool ConsumeMenuReturn(int32& OutLevelIndex);

	// Vrai si la map courante commence une nouvelle session : premier chargement du jeu, ou arrivée depuis une autre map.
	// Faux après une relance (même map). Lu une seule fois, par l'animation d'entrée du niveau (UStartState).
	bool ConsumeLevelEntry();

	// --- Progression sauvegardée ---

	// Sans effet si la map courante n'est pas dans la séquence
	void MarkCurrentLevelCompleted();

	UFUNCTION(BlueprintPure, Category = "Progression")
	bool IsLevelCompleted(int32 LevelIndex) const;

	// Déblocage séquentiel : le premier niveau, ou celui dont le précédent est terminé
	UFUNCTION(BlueprintPure, Category = "Progression")
	bool IsLevelUnlocked(int32 LevelIndex) const;

	void ResetProgress();

	// Test (commande LevelFlow.SetCompleted) : marque un niveau terminé ou non, sans y jouer
	void SetLevelCompleted(int32 LevelIndex, bool bCompleted);

	void DumpToLog() const;

private:
	UWorld* GetCurrentWorld() const;
	FString GetCurrentLevelPackageName() const;
	// Faux si le changement est refusé (changement déjà en cours, map vide)
	bool TransitionTo(const FString& PackageName, float FadeDurationOverride = -1.f);
	void OpenPendingLevel();
	void SaveProgress() const;
	void HandlePostLoadMap(UWorld* LoadedWorld);
	void EnsureFadeOverlay();
	FSlateColor GetFadeOverlayColor() const;

	UPROPERTY()
	TObjectPtr<UBoardLevelSequence> Sequence;

	UPROPERTY()
	TObjectPtr<UBoardProgressSaveGame> Progress;

	FString PendingLevel;
	FTimerHandle TransitionTimer;
	bool bIsTransitioning = false;

	// Widget Slate brut : contrairement aux widgets UMG, il n'est pas retiré du viewport au changement de map
	TSharedPtr<SWidget> FadeOverlay;
	FSlateBrush FadeOverlayBrush;

	bool bMenuReturnPending = false;
	int32 MenuReturnLevelIndex = INDEX_NONE;

	// Vrai au lancement du jeu (aucune map précédente), puis recalculé à chaque changement accepté
	bool bLevelEntryPending = true;
};
