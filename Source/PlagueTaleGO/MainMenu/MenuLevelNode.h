#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MainMenuTypes.h"
#include "MenuLevelNode.generated.h"

class UBoxComponent;
class UCameraComponent;
class USceneComponent;
class UWorld;

/**
 * Zone d'un niveau dans la sélection du menu principal : posée le long du rail, une par niveau de DA_LevelSequence.
 * - Level : la map lancée ; son index et son état (verrouillé, débloqué, terminé) sont donnés par UMainMenuSubsystem.
 * - ClickVolume : la zone cliquable (seule elle est testée, le décor ne bloque jamais le clic).
 * - FocusCamera : le point de vue du rapprochement, cadré dans le viewport.
 * Visuels sans script : un composant enfant portant un Component Tag n'est visible que dans l'état correspondant
 * (MenuLocked, MenuUnlocked, MenuCompleted, MenuSelected, MenuHovered).
 */
UCLASS()
class PLAGUETALEGO_API AMenuLevelNode : public AActor
{
	GENERATED_BODY()

public:
	AMenuLevelNode();

	const TSoftObjectPtr<UWorld>& GetLevel() const { return Level; }

	UFUNCTION(BlueprintPure, Category = "Menu")
	int32 GetLevelIndex() const { return LevelIndex; }

	UFUNCTION(BlueprintPure, Category = "Menu")
	EMenuLevelState GetLevelState() const { return LevelState; }

	UFUNCTION(BlueprintPure, Category = "Menu")
	bool IsUnlocked() const { return LevelState != EMenuLevelState::Locked; }

	// Appelés par UMainMenuSubsystem
	void InitLevel(int32 InLevelIndex, EMenuLevelState InLevelState);
	void SetSelected(bool bInSelected);
	void SetHovered(bool bInHovered);

	// Distance du rayon jusqu'à la zone cliquable, faux si le rayon la manque
	bool TraceClickVolume(const FVector& Start, const FVector& End, float& OutDistance) const;

protected:
	virtual void BeginPlay() override;

	// Pour une animation propre au BP (optionnel) : la visibilité des composants tagués est déjà gérée
	UFUNCTION(BlueprintImplementableEvent, Category = "Menu")
	void OnLevelStateChanged(EMenuLevelState NewState);

	UFUNCTION(BlueprintImplementableEvent, Category = "Menu")
	void OnSelectionChanged(bool bIsSelected);

	UFUNCTION(BlueprintImplementableEvent, Category = "Menu")
	void OnHoverChanged(bool bIsHovered);

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UBoxComponent> ClickVolume;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UCameraComponent> FocusCamera;

	UPROPERTY(EditAnywhere, Category = "Menu", meta = (ToolTip = "Map launched by this zone. Must be in DA_LevelSequence, otherwise the zone is ignored."))
	TSoftObjectPtr<UWorld> Level;

private:
	void ApplyTaggedVisibility();

	int32 LevelIndex = INDEX_NONE;
	EMenuLevelState LevelState = EMenuLevelState::Unlocked;
	bool bSelected = false;
	bool bHovered = false;
};
