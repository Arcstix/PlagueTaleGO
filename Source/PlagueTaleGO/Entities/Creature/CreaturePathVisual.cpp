// Fill out your copyright notice in the Description page of Project Settings.


#include "CreaturePathVisual.h"
#include "CreaturePawn.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/MaterialBillboardComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Board/Board.h"
#include "PlagueTaleGO/Level/Definitions/CreatureEntityType.h"
#include "TimerManager.h"
#include "PlagueTaleGO/Board/BoardNode.h"
#include "EngineUtils.h"
#include "Components/MeshComponent.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PlagueTaleGO/Audio/AudioTags.h"
#include "PlagueTaleGO/Audio/BoardAudioSubsystem.h"

namespace
{
	// Le cube de base du moteur mesure 100 cm de côté, pivot au centre
	constexpr float EngineCubeSize = 100.f;
}

ACreaturePathVisual::ACreaturePathVisual()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	PathCubes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("PathCubes"));
	PathCubes->SetupAttachment(RootComponent);

	DetectionCubes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("DetectionCubes"));
	DetectionCubes->SetupAttachment(RootComponent);

	ZoneCubes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("ZoneCubes"));
	ZoneCubes->SetupAttachment(RootComponent);

	// Plan du moteur (100 × 100 cm, à plat, face vers +Z) : le matériau dessine les traits
	ZoneAlertMarks = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("ZoneAlertMarks"));
	ZoneAlertMarks->SetupAttachment(RootComponent);
	ZoneAlertMarks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ZoneAlertMarks->SetCastShadow(false);
	ZoneAlertMarks->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (PlaneMesh.Succeeded())
	{
		ZoneAlertMarks->SetStaticMesh(PlaneMesh.Object);
	}

	// Material Billboard : un quad toujours tourné vers la caméra, dessiné par son matériau (élément ajouté au Setup)
	SpawnWarningSign = CreateDefaultSubobject<UMaterialBillboardComponent>(TEXT("SpawnWarningSign"));
	SpawnWarningSign->SetupAttachment(RootComponent);
	SpawnWarningSign->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SpawnWarningSign->SetCastShadow(false);
	SpawnWarningSign->SetVisibility(false);

	// Mesh choisi au Setup : le même que les traits du Board
	PathLinks =CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("PathLinks"));
	PathLinks->SetupAttachment(RootComponent);
	PathLinks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PathLinks->SetCastShadow(false);

	PathLinksLater = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("PathLinksLater"));
	PathLinksLater->SetupAttachment(RootComponent);
	PathLinksLater->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PathLinksLater->SetCastShadow(false);

	// Cube du moteur par défaut (remplaçable dans un BP enfant, sur chaque composant)
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	for (UInstancedStaticMeshComponent* Cubes : { PathCubes.Get(), DetectionCubes.Get(), ZoneCubes.Get() })
	{
		if (CubeMesh.Succeeded())
		{
			Cubes->SetStaticMesh(CubeMesh.Object);
		}
		// Ne doit jamais intercepter le clic destiné aux cases, ni projeter d'ombre sur le plateau
		Cubes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Cubes->SetCastShadow(false);
	}
}

void ACreaturePathVisual::Setup(ACreaturePawn* InCreature, const ABoard* InBoard)
{
	const UCreatureEntityType* Type = InCreature ? InCreature->GetCreatureType() : nullptr;
	if (!Type || !InBoard)
	{
		return;
	}

	if (!Type->PathCubeMaterial || !Type->DetectionCubeMaterial)
	{
		UE_LOG(LogPlagueTaleGO, Warning, TEXT("[Creature] %s : Path Cube Material ou Detection Cube Material vide dans %s."),
			*GetNameSafe(InCreature), *GetNameSafe(Type));
	}
	PathCubes->SetMaterial(0, Type->PathCubeMaterial);
	DetectionCubes->SetMaterial(0, Type->DetectionCubeMaterial);
	ZoneCubes->SetMaterial(0, Type->DetectionZoneMaterial);

	// Réglages de la zone, gardés pour ShowDetectionZone.
	// Un peu moins large que la case : aucune face ne coïncide avec celles des cubes du trajet.
	Board = InBoard;
	ZoneCubeWidth = Board.IsValid() ? Board->CellSize * FMath::Min(Type->PathCubeCellFill, 0.98f) : 0.f;
	ZoneCubeHeight = Type->DetectionZoneCubeHeight;
	ZoneBlinkInterval = Type->DetectionZoneBlinkInterval;
	bZoneCubesEnabled = Type->bDetectionZoneCubes;

	// Signe d'alerte (13/12/2026, demande GP). Matériau par défaut chargé par son chemin (pas besoin de toucher au
	// Data Asset) ; LOAD_NoWarn : pas d'avertissement s'il n'a pas encore été généré. Pas de matériau = pas de signe
	AlertMarkSize = 0.f;
	if (Type->bDetectionAlertMarks)
	{
		UMaterialInterface* AlertMaterial = Type->DetectionAlertMaterial ? Type->DetectionAlertMaterial.Get()
			: LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_DetectionAlertMarks.M_DetectionAlertMarks"), nullptr, LOAD_NoWarn);
		if (AlertMaterial)
		{
			ZoneAlertMarks->SetMaterial(0, AlertMaterial);
			AlertMarkSize = InBoard->CellSize * Type->DetectionAlertCellFill;
			AlertMarkZOffset = Type->DetectionAlertZOffset;
		}
		else
		{
			UE_LOG(LogPlagueTaleGO, Warning, TEXT("[Creature] %s : pas de matériau pour le signe d'alerte (lancer Scripts/Python/create_detection_alert_material.py)."),
				*GetNameSafe(InCreature));
		}
	}

	// Signe de danger avant la réapparition (13/12/2026, demande GP). Même principe : matériau par défaut chargé par son chemin
	bSpawnWarningReady = false;
	if (Type->bSpawnWarning && SpawnWarningSign->Elements.IsEmpty())
	{
		UMaterialInterface* WarningMaterial = Type->SpawnWarningMaterial ? Type->SpawnWarningMaterial.Get()
			: LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_SpawnWarningSign.M_SpawnWarningSign"), nullptr, LOAD_NoWarn);
		if (WarningMaterial)
		{
			// Taille en unités du monde (pas en pixels), sans courbe d'opacité ni de taille selon la distance
			SpawnWarningSign->AddElement(WarningMaterial, /*DistanceToOpacityCurve*/ nullptr, /*bSizeIsInScreenSpace*/ false,
				Type->SpawnWarningSize, Type->SpawnWarningSize, /*DistanceToSizeCurve*/ nullptr);
			bSpawnWarningReady = true;
		}
		else
		{
			UE_LOG(LogPlagueTaleGO, Warning, TEXT("[Creature] %s : pas de matériau pour le signe de danger (lancer Scripts/Python/create_spawn_warning_material.py)."),
				*GetNameSafe(InCreature));
		}
	}

	// Taille d'un cube : toute la case (CellFill), sur la hauteur réglée
	const float Width = InBoard->CellSize * Type->PathCubeCellFill;
	const FVector Scale(Width / EngineCubeSize, Width / EngineCubeSize, Type->PathCubeHeight / EngineCubeSize);

	// Un float par instance, lu par le matériau néon des points de détection (PerInstanceCustomData[0] = 1).
	// Sans effet sur le matériau orange de départ s'il ne le lit pas. À régler AVANT d'ajouter les instances.
	DetectionCubes->SetNumCustomDataFloats(1);

	for (const FIntPoint& Coord : InCreature->GetPath())
	{
		// Le pivot du cube est en son centre : on le monte de la moitié de sa hauteur pour qu'il pose sur la case
		const FVector Location = InBoard->GridToWorld(Coord) + FVector(0.f, 0.f, Type->PathCubeHeight * 0.5f);
		const FTransform Transform(FRotator::ZeroRotator, Location, Scale);

		// Un point de détection remplace le cube gris (une seule couleur par case)
		UInstancedStaticMeshComponent* Cubes = InCreature->IsDetectionPoint(Coord) ? DetectionCubes : PathCubes;
		const int32 Instance = Cubes->AddInstance(Transform, /*bWorldSpace*/ true);
		if (Cubes == DetectionCubes)
		{
			DetectionCubes->SetCustomDataValue(Instance, 0, 1.f, /*bMarkRenderStateDirty*/ false);
		}
	}

	BuildPathLinks(*InCreature, *InBoard);

	// Points de détection allumés à la fin du premier tour de la Créature, éteints à sa mort :
	// les cubes (si un matériau allumé est réglé) et les objets du niveau qui portent le matériau Detection Point Glow
	DetectionActiveMaterial = Type->DetectionPointActiveMaterial;
	const bool bLightCubes = DetectionActiveMaterial && DetectionCubes->GetInstanceCount() > 0;
	const bool bLightObjects = Type->DetectionPointGlowMaterial != nullptr;
	if (bLightCubes || bLightObjects)
	{
		InCreature->OnTurnFinished.AddUniqueDynamic(this, &ACreaturePathVisual::HandleCreatureTurnFinished);
		InCreature->OnLifeStateChanged.AddUniqueDynamic(this, &ACreaturePathVisual::HandleCreatureLifeStateChanged);
	}
	// DEBUG (néon) : à repasser en Verbose une fois la feature validée
	UE_LOG(LogPlagueTaleGO, Log, TEXT("[Creature] %s (%s) : %d point(s) de détection, matériau allumé = %s, matériau des objets = %s, %d néon(s) de trajet."),
		*GetNameSafe(InCreature), *GetNameSafe(Type), DetectionCubes->GetInstanceCount(),
		*GetNameSafe(DetectionActiveMaterial), *GetNameSafe(Type->DetectionPointGlowMaterial), PathLinks->GetInstanceCount());
}

void ACreaturePathVisual::HandleCreatureTurnFinished(ACreaturePawn* Creature)
{
	// OnTurnFinished est aussi diffusé quand la Créature ne joue pas vraiment (ACreaturePawn::StartTurn) :
	// juste après une mort (Remove puis Broadcast), pendant les tours où elle est morte, et au tour où elle
	// réapparaît (Spawn puis Broadcast). Aucun de ces tours ne compte comme son premier tour.
	if (!Creature || !Creature->IsActive())
	{
		return;
	}
	if (bIgnoreNextTurnFinished)
	{
		bIgnoreNextTurnFinished = false;   // tour de réapparition : elle vient seulement d'apparaître
		return;
	}
	// En poursuite, les points restent éteints jusqu'à sa mort (HandleChaseStarted). On reste abonné : sans effet,
	// puisque la poursuite ne s'arrête qu'à la mort, qui remet tout à zéro
	if (Creature->GetMode() == ECreatureMode::Chase)
	{
		return;
	}
	// Une seule fois par vie : on ne réécoute les tours qu'après une mort (HandleCreatureLifeStateChanged)
	Creature->OnTurnFinished.RemoveDynamic(this, &ACreaturePathVisual::HandleCreatureTurnFinished);
	SetDetectionPointsLit(*Creature, true);
}

void ACreaturePathVisual::HandleChaseStarted(const ACreaturePawn& Creature)
{
	// Demande GP (11/12/2026) : les points de détection ne servent plus pendant la poursuite, ils s'éteignent.
	// Ils se rallument à la fin du premier vrai tour de sa vie suivante (même chemin qu'après une mort)
	SetDetectionPointsLit(Creature, false);
}

void ACreaturePathVisual::HandleCreatureLifeStateChanged(ACreaturePawn* Creature, ECreatureLifeState NewState)
{
	if (!Creature)
	{
		return;
	}
	// Réapparition : rien ne change à l'écran. Spawn est appelé pendant StartTurn, qui diffuse OnTurnFinished
	// juste après : ce tour-là est ignoré, les points se rallument à la fin du premier vrai tour de la nouvelle vie.
	if (NewState == ECreatureLifeState::Active)
	{
		bIgnoreNextTurnFinished = true;
		return;
	}
	// Mort (Waiting = réapparaîtra, Gone = ne reviendra plus) : retour à la normale
	SetDetectionPointsLit(*Creature, false);

	// Prête pour la vie suivante (sans effet si elle ne revient pas : plus aucun tour ne sera joué)
	Creature->OnTurnFinished.AddUniqueDynamic(this, &ACreaturePathVisual::HandleCreatureTurnFinished);
}

void ACreaturePathVisual::SetDetectionPointsLit(const ACreaturePawn& Creature, bool bLit)
{
	if (bDetectionPointsLit == bLit)
	{
		return;
	}
	bDetectionPointsLit = bLit;

	const UCreatureEntityType* Type = Creature.GetCreatureType();
	if (!Type)
	{
		return;
	}

	// Cubes : matériau allumé, ou retour au matériau de départ (Detection Cube Material)
	if (DetectionActiveMaterial && DetectionCubes->GetInstanceCount() > 0)
	{
		DetectionCubes->SetMaterial(0, bLit ? DetectionActiveMaterial.Get() : Type->DetectionCubeMaterial.Get());
	}

	const int32 ObjectSlots = SetDetectionPointObjectsGlow(*Type, bLit ? 1.f : 0.f);

	UE_LOG(LogPlagueTaleGO, Log, TEXT("[Creature] %s : points de détection %s (%d cube(s), %d objet(s))."),
		*GetNameSafe(&Creature), bLit ? TEXT("allumés après son premier tour")
			: (Creature.IsActive() ? TEXT("éteints pendant sa poursuite") : TEXT("éteints à sa mort")),
		DetectionCubes->GetInstanceCount(), ObjectSlots);
}

int32 ACreaturePathVisual::SetDetectionPointObjectsGlow(const UCreatureEntityType& Type, float Value) const
{
	UWorld* World = GetWorld();
	UMaterial* GlowBase = Type.DetectionPointGlowMaterial ? Type.DetectionPointGlowMaterial->GetBaseMaterial() : nullptr;
	if (!GlowBase || Type.DetectionPointGlowParameter.IsNone() || !World)
	{
		return 0;
	}

	// Parcourt tous les meshes du niveau et garde ceux dont un emplacement de matériau descend de
	// M_DetectionPointGlow (le matériau lui-même ou n'importe quelle instance, ex. MI_DetectionPointGlow) :
	// le LD n'a qu'à appliquer le matériau, sans tag ni réglage.
	// Limite : le matériau ne dit pas à quelle Créature appartient un objet ; avec plusieurs Créatures,
	// chacune allume et éteint tous les objets.
	int32 Slots = 0;
	TArray<UMeshComponent*> Meshes;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		Meshes.Reset();
		It->GetComponents<UMeshComponent>(Meshes);
		for (UMeshComponent* Mesh : Meshes)
		{
			for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
			{
				UMaterialInterface* SlotMaterial = Mesh->GetMaterial(Slot);
				if (!SlotMaterial || SlotMaterial->GetBaseMaterial() != GlowBase)
				{
					continue;
				}

				// Copie modifiable (Material Instance Dynamic) propre à cet objet, créée en jeu seulement et réutilisée
				// ensuite (le moteur ne la recrée pas si l'emplacement en a déjà une) : l'asset n'est jamais modifié,
				// et les réglages de l'instance posée (couleur, intensité…) sont gardés.
				if (UMaterialInstanceDynamic* Dynamic = Mesh->CreateAndSetMaterialInstanceDynamic(Slot))
				{
					Dynamic->SetScalarParameterValue(Type.DetectionPointGlowParameter, Value);
					++Slots;
				}
			}
		}
	}
	return Slots;
}

void ACreaturePathVisual::BuildPathLinks(const ACreaturePawn& Creature, const ABoard& InBoard)
{
	const UCreatureEntityType* Type = Creature.GetCreatureType();
	UStaticMesh* LinkMesh = InBoard.GetLinkMesh();
	if (!Type || !Type->PathLinkMaterial || !LinkMesh)
	{
		UE_LOG(LogPlagueTaleGO, Verbose, TEXT("[Creature] %s : pas de néon sur le trajet (Path Link Material vide ou pas de mesh de trait)."),
			*GetNameSafe(&Creature));
		return;
	}

	PathLinks->SetStaticMesh(LinkMesh);
	PathLinks->SetMaterial(0, Type->PathLinkMaterial);
	// Un float par instance, lu par le matériau néon (PerInstanceCustomData) : 1 = allumé.
	// Doit être réglé AVANT d'ajouter les instances.
	PathLinks->SetNumCustomDataFloats(1);

	// Tours suivants de la poursuite (demande GP, 11/12/2026) : même néon, couleur changée sur une copie
	// dynamique (MID) du matériau : aucun nouvel asset à créer, l'original n'est pas modifié
	PathLinksLater->SetStaticMesh(LinkMesh);
	UMaterialInstanceDynamic* LaterMaterial = UMaterialInstanceDynamic::Create(Type->PathLinkMaterial, this);
	if (LaterMaterial && !Type->ChaseLaterLinkColorParameter.IsNone())
	{
		LaterMaterial->SetVectorParameterValue(Type->ChaseLaterLinkColorParameter, Type->ChaseLaterLinkColor);
	}
	PathLinksLater->SetMaterial(0, LaterMaterial ? static_cast<UMaterialInterface*>(LaterMaterial) : Type->PathLinkMaterial.Get());
	PathLinksLater->SetNumCustomDataFloats(1);

	LinkThicknessScale = Type->PathLinkThicknessScale;
	LinkZOffset = Type->PathLinkZOffset;
	bLinksEnabled = true;

	// Le trajet part du spawn : spawn → Path[0] → Path[1] → …
	PatrolLinkCoords.Reset();
	if (const ABoardNode* Spawn = Creature.GetSpawnNode())
	{
		PatrolLinkCoords.Add(Spawn->GetGridCoord());
	}
	PatrolLinkCoords.Append(Creature.GetPath());

	bShowingPatrolLinks = false;
	// Créature pas encore apparue (ou déjà morte) au lancement : pas de néon tant qu'elle n'est pas là
	if (Creature.IsActive())
	{
		ShowPatrolLinks();
	}
}

void ACreaturePathVisual::HideLinks()
{
	PathLinks->ClearInstances();
	PathLinks->MarkRenderStateDirty();
	PathLinksLater->ClearInstances();
	PathLinksLater->MarkRenderStateDirty();
	bShowingPatrolLinks = false;
}

void ACreaturePathVisual::ShowPatrolLinks()
{
	if (bShowingPatrolLinks)
	{
		return;   // déjà affiché : évite de reconstruire les instances à chaque appel
	}
	SetLinkPath(PatrolLinkCoords);
	bShowingPatrolLinks = true;
}

void ACreaturePathVisual::ShowChaseLinks(const TArray<FIntPoint>& Coords, int32 NowLinkCount)
{
	// Reconstruit à chaque fois : le chemin change pendant la poursuite (recalculé, prolongé, raccourci à chaque pas)
	SetLinkPath(Coords, FMath::Max(NowLinkCount, 0));
	bShowingPatrolLinks = false;
}

void ACreaturePathVisual::SetLinkPath(const TArray<FIntPoint>& Coords, int32 NowLinkCount)
{
	const ABoard* InBoard = Board.Get();
	if (!bLinksEnabled || !InBoard)
	{
		return;
	}

	// SetNumCustomDataFloats (réglé dans BuildPathLinks) est gardé par ClearInstances
	PathLinks->ClearInstances();
	PathLinksLater->ClearInstances();
	for (int32 Index = 0; Index + 1 < Coords.Num(); ++Index)
	{
		FTransform Transform;
		if (Coords[Index] == Coords[Index + 1] || !InBoard->GetLinkTransform(Coords[Index], Coords[Index + 1], Transform))
		{
			continue;   // pas de trait dessiné entre ces deux cases (signalé par la validation du trajet)
		}

		// Même trait que le normal, un peu plus épais et plus haut pour le recouvrir
		const FVector Scale = Transform.GetScale3D();
		Transform.SetScale3D(FVector(Scale.X, Scale.Y * LinkThicknessScale, Scale.Z * LinkThicknessScale));
		Transform.AddToTranslation(FVector(0.f, 0.f, LinkZOffset));

		// Index = numéro du lien depuis la tête (0 = son prochain pas) : les NowLinkCount premiers = ce tour-ci
		UInstancedStaticMeshComponent* Target = (NowLinkCount == INDEX_NONE || Index < NowLinkCount)
			? PathLinks.Get() : PathLinksLater.Get();
		const int32 Instance = Target->AddInstance(Transform, /*bWorldSpace*/ true);
		Target->SetCustomDataValue(Instance, 0, 1.f, /*bMarkRenderStateDirty*/ false);
	}
	PathLinks->MarkRenderStateDirty();
	PathLinksLater->MarkRenderStateDirty();
}

void ACreaturePathVisual::SetPathVisible(bool bVisible)
{
	PathCubes->SetVisibility(bVisible);
	DetectionCubes->SetVisibility(bVisible);
	PathLinks->SetVisibility(bVisible);
	PathLinksLater->SetVisibility(bVisible);
}

void ACreaturePathVisual::ShowDetectionZone(const TArray<ABoardNode*>& Nodes)
{
	HideDetectionZone();
	if (!Board.IsValid() || Nodes.IsEmpty())
	{
		return;
	}

	const FVector Scale(ZoneCubeWidth / EngineCubeSize, ZoneCubeWidth / EngineCubeSize, ZoneCubeHeight / EngineCubeSize);
	for (const ABoardNode* Node : Nodes)
	{
		if (!Node)
		{
			continue;
		}
		// Cubes clignotants : retirés par défaut le 13/12/2026 (demande GP), seul le signe d'alerte reste
		if (bZoneCubesEnabled)
		{
			const FVector Location = Board->GridToWorld(Node->GetGridCoord()) + FVector(0.f, 0.f, ZoneCubeHeight * 0.5f);
			ZoneCubes->AddInstance(FTransform(FRotator::ZeroRotator, Location, Scale), /*bWorldSpace*/ true);
		}

		// Signe d'alerte : même orientation sur toutes les cases (13/12/2026 : 4 traits sur les diagonales, les espaces
		// tombent sur les liens ; avant : tourné au hasard)
		if (AlertMarkSize > 0.f)
		{
			const FVector MarkLocation = Board->GridToWorld(Node->GetGridCoord()) + FVector(0.f, 0.f, AlertMarkZOffset);
			const FVector MarkScale(AlertMarkSize / EngineCubeSize, AlertMarkSize / EngineCubeSize, 1.f);
			ZoneAlertMarks->AddInstance(FTransform(FRotator::ZeroRotator, MarkLocation, MarkScale), /*bWorldSpace*/ true);
		}
	}
	ZoneAlertMarks->SetVisibility(ZoneAlertMarks->GetInstanceCount() > 0);

	// Cubes : clignotent jusqu'à HideDetectionZone (début de la détection)
	if (ZoneCubes->GetInstanceCount() > 0)
	{
		ZoneCubes->SetVisibility(true);
		GetWorldTimerManager().SetTimer(ZoneBlinkTimer, this, &ACreaturePathVisual::ToggleZoneBlink, ZoneBlinkInterval, /*bLoop*/ true);
	}
}

void ACreaturePathVisual::HideDetectionZone()
{
	GetWorldTimerManager().ClearTimer(ZoneBlinkTimer);
	ZoneCubes->ClearInstances();
	ZoneCubes->SetVisibility(false);
	ZoneAlertMarks->ClearInstances();
	ZoneAlertMarks->SetVisibility(false);
}

void ACreaturePathVisual::ShowSpawnWarning(const FVector& Location)
{
	if (!bSpawnWarningReady)
	{
		return;
	}
	
	if (UBoardAudioSubsystem* Audio = UBoardAudioSubsystem::Get(this))
	{
		Audio->PlaySound2D(AudioTags::Creature_SpawnWarning);
	}
	SpawnWarningSign->SetWorldLocation(Location);
	SpawnWarningSign->SetVisibility(true);
}

void ACreaturePathVisual::HideSpawnWarning()
{
	SpawnWarningSign->SetVisibility(false);
}

bool ACreaturePathVisual::IsDetectionZoneShown() const
{
	return (ZoneCubes && ZoneCubes->GetInstanceCount() > 0) || (ZoneAlertMarks && ZoneAlertMarks->GetInstanceCount() > 0);
}

void ACreaturePathVisual::ToggleZoneBlink()
{
	ZoneCubes->ToggleVisibility();
}
