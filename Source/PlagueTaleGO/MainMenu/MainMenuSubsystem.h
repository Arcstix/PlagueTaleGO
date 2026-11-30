#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MainMenuTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "MainMenuSubsystem.generated.h"

class AActor;
class ACameraActor;
class AMenuLevelRail;
class APlayerController;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMainMenuScreenChanged, EMainMenuScreen, NewScreen, EMainMenuScreen, OldScreen);

/**
 * Chef d'orchestre du menu principal : SEUL à changer d'écran (titre, sélection, rapprochement, lancement)
 * et à choisir la caméra active (view target).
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

	UPROPERTY(BlueprintAssignable, Category = "Menu")
	FOnMainMenuScreenChanged OnScreenChanged;

	// --- Demandes (ignorées pendant un fondu ou si l'écran courant ne s'y prête pas) ---

	// Titre → sélection des niveaux
	UFUNCTION(BlueprintCallable, Category = "Menu")
	void RequestStart();

	// Sélection → titre
	UFUNCTION(BlueprintCallable, Category = "Menu")
	void RequestBack();

	// Point d'accroche du futur menu des paramètres
	UFUNCTION(BlueprintCallable, Category = "Menu")
	void RequestOpenSettings();

	UFUNCTION(BlueprintCallable, Category = "Menu")
	void RequestQuit();

private:
	// Seul endroit où CurrentScreen change
	void SetScreen(EMainMenuScreen NewScreen);

	// Fondu au noir, changement de caméra et d'écran dans le noir, puis fondu depuis le noir
	void FadeToScreen(EMainMenuScreen NewScreen, AActor* NewViewTarget);
	void HandleFadeOutFinished();

	APlayerController* GetPlayerController() const;
	void PlayMenuSound(const FGameplayTag& Event) const;

	UPROPERTY()
	TObjectPtr<ACameraActor> TitleCamera;

	UPROPERTY()
	TObjectPtr<AMenuLevelRail> Rail;

	UPROPERTY()
	TObjectPtr<AActor> PendingViewTarget;

	FMainMenuTimings Timings;
	EMainMenuScreen CurrentScreen = EMainMenuScreen::None;
	EMainMenuScreen PendingScreen = EMainMenuScreen::None;
	FTimerHandle FadeTimer;
	bool bIsTransitioning = false;
};
