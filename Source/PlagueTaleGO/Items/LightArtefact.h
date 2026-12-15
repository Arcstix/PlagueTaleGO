// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BoardItem.h"
#include "PlagueTaleGO/Board/BoardHighlightType.h"
#include "LightArtefactFlash.h"   // FLightArtefactFlashSettings : struct en UPROPERTY, doit être connue (pas de déclaration anticipée)
#include "LightArtefactBeam.h"    // FLightArtefactBeamSettings : idem
#include "LightArtefact.generated.h"

/**
 * Artefact de lumière : éclaire les cases dans une direction choisie par le joueur (nord, sud, est, ouest),
 * jusqu'à une certaine distance. Le choix ne dépend pas des liens : on peut éclairer
 * vers une case qui n'est pas reliée à celle du joueur.
 * Contexte (pas encore implémenté) : les ennemis qui se trouvent dans la zone éclairée mourront.
 * Les valeurs (portée…) se règlent dans le Blueprint enfant BP_LightArtefact.
 */
UCLASS()
class PLAGUETALEGO_API ULightArtefact : public UBoardItem
{
	GENERATED_BODY()

public:
	ULightArtefact();

	// --- Utilisation ---

	// Cases éclairées dans Context.Direction
	virtual TArray<ABoardNode*> Use(const FBoardItemUseContext& Context) override;

	// Effet de jeu : prévient les récepteurs de lumière de la case (tête de Créature, point de spawn…)
	virtual void ApplyToNode(ABoardNode* Node) override;

	// --- Réglages ---

	UFUNCTION(BlueprintPure, Category = "Item")
	int32 GetRange() const { return Range; }

	// Feedback : fondu de lumière sur les cases éclairées
	virtual float PlayFeedback(const FBoardItemUseContext& Context, const TArray<ABoardNode*>& AffectedNodes) override;
	virtual void StopFeedback(const TArray<ABoardNode*>& AffectedNodes) override;

	// Aperçu du choix : un rayon lumineux doux par direction possible, à la place des cases jaunes (demande GP, 11/12/2026)
	virtual void ShowDirectionPreview(const FBoardItemUseContext& Context, const TArray<FBoardDirectionOption>& Options) override;
	virtual void SetPreviewHoveredOption(const TArray<FBoardDirectionOption>& Options, int32 PreviousIndex, int32 NewIndex) override;
	virtual void HideDirectionPreview(const TArray<FBoardDirectionOption>& Options) override;

protected:
	// Portée de secours, seulement si l'objet ne vient pas d'un Data Asset.
	// En jeu, la portée se règle dans le Data Asset (UBoardItemType : Range / Unlimited Range).
	UPROPERTY(EditDefaultsOnly, Category = "Item", meta = (ClampMin = "1",
		DisplayName = "Fallback Range (cells)",
		ToolTip = "Used only when the item does not come from a Data Asset. The real range is set in the item's Data Asset (Range / Unlimited Range)."))
	int32 Range = 3;

	// Vrai : la lumière s'arrête à la première coordonnée sans case.
	// Faux : elle saute les trous et continue jusqu'à la portée. En attente de la décision des GD.
	UPROPERTY(EditDefaultsOnly, Category = "Item", meta = (
		DisplayName = "Stop At Gap",
		ToolTip = "If checked, the light stops at the first grid position without a cell. Otherwise it skips it (the gap still uses up range)."))
	bool bStopAtGap = false;

	// Fondu joué sur les cases éclairées
	UPROPERTY(EditDefaultsOnly, Category = "Item|Feedback", meta = (
		ToolTip = "Light fade played on the lit cells once the artefact is used."))
	FBoardHighlightFade LightFade;

	// Flash photo : un spot au-dessus du joueur, tiré vers la direction choisie (demande GP, 11/12/2026)
	UPROPERTY(EditDefaultsOnly, Category = "Item|Feedback", meta = (
		ToolTip = "Plays a camera-flash-like spot light from the player toward the chosen direction."))
	bool bPlayFlash = true;

	UPROPERTY(EditDefaultsOnly, Category = "Item|Feedback", meta = (EditCondition = "bPlayFlash",
		ToolTip = "Settings of the camera flash."))
	FLightArtefactFlashSettings Flash;

	// Aperçu avant l'utilisation : rayons lumineux doux. Décoché = cases colorées comme les autres objets
	UPROPERTY(EditDefaultsOnly, Category = "Item|Preview", meta = (
		ToolTip = "While the player chooses a direction, shows a soft light beam per possible direction instead of coloring the cells."))
	bool bPreviewBeams = true;

	UPROPERTY(EditDefaultsOnly, Category = "Item|Preview", meta = (EditCondition = "bPreviewBeams",
		ToolTip = "Settings of the preview beams."))
	FLightArtefactBeamSettings PreviewBeam;

private:
	// Rayons affichés, un par option (même ordre que les options ; nullptr si le rayon n'a pas pu être créé)
	UPROPERTY(Transient)
	TArray<TObjectPtr<ALightArtefactBeam>> PreviewBeams;

	// Cercle de lumière autour du joueur, d'où partent les cônes (PreviewBeam > Show Circle)
	UPROPERTY(Transient)
	TObjectPtr<ALightArtefactBeam> PreviewCircle;

	// Vrai si l'aperçu affiché est celui de la base (cases colorées) : HideDirectionPreview doit l'enlever pareil
	bool bShowingBasePreview = false;

	// Lance le flash depuis la case du joueur vers les cases éclairées (ou la direction choisie si aucune)
	void PlayFlash(const FBoardItemUseContext& Context, const TArray<ABoardNode*>& AffectedNodes) const;
};
