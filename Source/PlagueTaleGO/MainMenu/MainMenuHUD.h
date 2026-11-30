#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "MainMenuTypes.h"
#include "MainMenuHUD.generated.h"

class UMainMenuScreenWidget;

/**
 * Interface du menu principal (HUD Class de AMainMenuGameMode) : affiche le widget de l'écran courant.
 * Observe UMainMenuSubsystem::OnScreenChanged, ne décide de rien. Lance le fondu d'entrée de la map.
 * Les widgets sont créés à leur première apparition puis gardés (cachés quand leur écran n'est plus actif).
 */
UCLASS()
class PLAGUETALEGO_API AMainMenuHUD : public AHUD
{
	GENERATED_BODY()

public:
	// Widget de l'écran courant, nullptr si cet écran n'en a pas
	UMainMenuScreenWidget* GetActiveScreenWidget() const { return ActiveScreen; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditDefaultsOnly, Category = "UI", meta = (ToolTip = "Widget shown for each menu screen. A screen without an entry shows no widget."))
	TMap<EMainMenuScreen, TSubclassOf<UMainMenuScreenWidget>> ScreenWidgetClasses;

private:
	UFUNCTION()
	void HandleScreenChanged(EMainMenuScreen NewScreen, EMainMenuScreen OldScreen);

	UMainMenuScreenWidget* GetOrCreateScreenWidget(EMainMenuScreen Screen);

	UPROPERTY()
	TMap<EMainMenuScreen, TObjectPtr<UMainMenuScreenWidget>> ScreenWidgets;

	UPROPERTY()
	TObjectPtr<UMainMenuScreenWidget> ActiveScreen;
};
