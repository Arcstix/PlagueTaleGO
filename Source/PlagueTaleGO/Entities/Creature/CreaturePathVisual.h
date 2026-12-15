// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CreatureTypes.h"   // ECreatureLifeState : un UENUM en paramètre d'une UFUNCTION doit être connu (pas de déclaration anticipée)
#include "CreaturePathVisual.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialBillboardComponent;
class UCreatureEntityType;
class UMaterialInterface;
class ACreaturePawn;
class ABoard;
class ABoardNode;

/**
 * Trajet visible d'une Créature, créé par le GameMode au lancement :
 * un cube gris transparent par case du trajet, un cube orange transparent par point de détection.
 * Chaque cube couvre toute la case. Purement visuel, sans collision (le clic doit atteindre la case).
 * Une instance de mesh par cube, dans deux composants : un seul appel de dessin par couleur.
 */
UCLASS()
class PLAGUETALEGO_API ACreaturePathVisual : public AActor
{
	GENERATED_BODY()

public:
	ACreaturePathVisual();

	// Construit les cubes à partir du trajet de la Créature et des réglages de son Data Asset.
	// Non const : s'abonne à OnTurnFinished pour allumer les points de détection après son premier tour.
	void Setup(ACreaturePawn* InCreature, const ABoard* InBoard);

	// Montre ou cache tout le trajet
	void SetPathVisible(bool bVisible);

	// Affiche un cube rouge clignotant sur chaque case de la zone (remplace la zone affichée avant)
	void ShowDetectionZone(const TArray<ABoardNode*>& Nodes);

	// Retire la zone et arrête le clignotement
	void HideDetectionZone();

	bool IsDetectionZoneShown() const;

	// Signe de danger au-dessus du trou, le tour avant sa réapparition (piloté par ACreaturePawn::UpdateSpawnWarning).
	// Location = centre du signe, dans le monde. Sans effet si le Data Asset le désactive ou si le matériau manque
	void ShowSpawnWarning(const FVector& Location);
	void HideSpawnWarning();

	// Début de la poursuite : les points de détection (cubes et objets du niveau) s'éteignent jusqu'à sa mort
	void HandleChaseStarted(const ACreaturePawn& Creature);

	// --- Néon rouge du chemin prévu (piloté par ACreaturePawn::RefreshPathLinks) ---

	// Néon sur le trajet de patrouille (spawn → fin), comme au lancement. Sans effet s'il est déjà affiché
	void ShowPatrolLinks();

	// Éteint tout le néon (Créature morte ou pas encore apparue)
	void HideLinks();

	// Néon sur le chemin de poursuite seulement : de la tête (Coords[0]) jusqu'au bout du chemin prévu.
	// Les NowLinkCount premiers liens (ceux de son prochain tour) en rouge, les suivants en rouge orangé.
	// Remplace le néon affiché avant (patrouille ou ancien chemin)
	void ShowChaseLinks(const TArray<FIntPoint>& Coords, int32 NowLinkCount);

protected:
	// Cubes des cases du trajet
	UPROPERTY(VisibleAnywhere, Category = "Creature")
	TObjectPtr<UInstancedStaticMeshComponent> PathCubes;

	// Cubes des points de détection
	UPROPERTY(VisibleAnywhere, Category = "Creature")
	TObjectPtr<UInstancedStaticMeshComponent> DetectionCubes;

	// Cubes de la zone de détection (tour du joueur avant une détection)
	UPROPERTY(VisibleAnywhere, Category = "Creature")
	TObjectPtr<UInstancedStaticMeshComponent> ZoneCubes;

	// Signe d'alerte des cases de la zone de détection : un plan à plat par case (petits traits rouges en arc),
	// affiché avec la zone mais sans clignoter (le matériau s'anime seul). 13/12/2026, demande GP
	UPROPERTY(VisibleAnywhere, Category = "Creature")
	TObjectPtr<UInstancedStaticMeshComponent> ZoneAlertMarks;

	// Signe de danger au-dessus du trou (toujours face à la caméra), le tour avant la réapparition. 13/12/2026, demande GP
	UPROPERTY(VisibleAnywhere, Category = "Creature")
	TObjectPtr<UMaterialBillboardComponent> SpawnWarningSign;

	// Néon rouge par-dessus les traits du plateau, le long du trajet (spawn → fin)
	UPROPERTY(VisibleAnywhere, Category = "Creature")
	TObjectPtr<UInstancedStaticMeshComponent> PathLinks;

	// Poursuite : néon rouge orangé des liens des tours suivants (copie du matériau de PathLinks, NeonColor changé)
	UPROPERTY(VisibleAnywhere, Category = "Creature")
	TObjectPtr<UInstancedStaticMeshComponent> PathLinksLater;

private:
	// Fin du premier tour de chaque vie de la Créature : les points de détection s'allument.
	// UFUNCTION obligatoire : OnTurnFinished est un délégué dynamique (AddDynamic passe par la réflexion).
	UFUNCTION()
	void HandleCreatureTurnFinished(ACreaturePawn* Creature);

	// Mort de la Créature (Waiting ou Gone) : les points de détection reviennent à la normale
	UFUNCTION()
	void HandleCreatureLifeStateChanged(ACreaturePawn* Creature, ECreatureLifeState NewState);

	// Allume ou éteint les points de détection : cubes et objets du niveau (sans effet si déjà dans cet état)
	void SetDetectionPointsLit(const ACreaturePawn& Creature, bool bLit);

	// Règle le paramètre DetectionPointGlowParameter sur les objets du niveau dont un matériau descend de
	// DetectionPointGlowMaterial (Data Asset). Renvoie le nombre d'emplacements de matériau touchés
	int32 SetDetectionPointObjectsGlow(const UCreatureEntityType& Type, float Value) const;

	// Matériau des points de détection une fois allumés (lu au Setup)
	UPROPERTY()
	TObjectPtr<UMaterialInterface> DetectionActiveMaterial;

	// Points de détection actuellement allumés
	bool bDetectionPointsLit = false;

	// Vrai entre une réapparition et le OnTurnFinished diffusé dans le même tour (ignoré)
	bool bIgnoreNextTurnFinished = false;

	// Prépare le néon (mesh, matériau, réglages) et l'affiche sur le trajet de patrouille
	void BuildPathLinks(const ACreaturePawn& Creature, const ABoard& InBoard);

	// Remplace les néons par un néon par lien entre deux cases consécutives de Coords (traits du Board).
	// Les NowLinkCount premiers liens vont dans PathLinks (rouge), les suivants dans PathLinksLater (rouge orangé).
	// INDEX_NONE = tout en rouge (patrouille)
	void SetLinkPath(const TArray<FIntPoint>& Coords, int32 NowLinkCount = INDEX_NONE);

	// Néon : trajet de patrouille (spawn → Path), réglages lus au Setup, état affiché
	TArray<FIntPoint> PatrolLinkCoords;
	float LinkThicknessScale = 1.f;
	float LinkZOffset = 0.f;
	bool bLinksEnabled = false;
	bool bShowingPatrolLinks = false;

	// Clignotement : bascule la visibilité des cubes de la zone
	void ToggleZoneBlink();

	// Réglages lus au Setup
	TWeakObjectPtr<const ABoard> Board;
	float ZoneCubeWidth = 0.f;
	float ZoneCubeHeight = 30.f;
	float ZoneBlinkInterval = 0.4f;
	// Cubes clignotants de la zone affichés (Data Asset > Detection Zone Cubes ; non par défaut depuis le 13/12/2026)
	bool bZoneCubesEnabled = false;
	// Signe d'alerte : taille du plan (cm, 0 = pas de signe) et hauteur au-dessus de la case
	float AlertMarkSize = 0.f;
	float AlertMarkZOffset = 2.f;
	// Signe de danger prêt (matériau trouvé et élément ajouté au billboard au Setup)
	bool bSpawnWarningReady = false;

	FTimerHandle ZoneBlinkTimer;
};
