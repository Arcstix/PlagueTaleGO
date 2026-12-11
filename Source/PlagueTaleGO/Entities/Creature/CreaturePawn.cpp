// Fill out your copyright notice in the Description page of Project Settings.


#include "CreaturePawn.h"

#include "CreatureBodyComponent.h"
#include "CreaturePathVisual.h"
#include "CreaturePlacementSettings.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Level/Definitions/CreatureEntityType.h"
#include "Engine/World.h"
#include "PlagueTaleGO/Board/BoardNode.h"
#include "PlagueTaleGO/Board/BoardSubsystem.h"
#include "PlagueTaleGO/Entities/Player/APlayerPawn.h"
#include "PlagueTaleGO/Turns/GameFlowSubsystem.h"
#include "PlagueTaleGO/BlueDust/BlueDustTrailComponent.h"
#include "DrawDebugHelpers.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "GameFramework/PlayerController.h"
#include "PlagueTaleGO/Camera/BoardCameraRig.h"

ACreaturePawn::ACreaturePawn()
{
	BodyVisual = CreateDefaultSubobject<UCreatureBodyComponent>(TEXT("BodyVisual"));

	// Tête animée, enfant de la racine : purement visuelle, sans collision (le clic doit atteindre les cases)
	HeadSkeletalMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("HeadSkeletalMesh"));
	HeadSkeletalMesh->SetupAttachment(RootComponent);
	HeadSkeletalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

UMeshComponent* ACreaturePawn::GetHeadMesh() const
{
	if (HeadSkeletalMesh && HeadSkeletalMesh->GetSkeletalMeshAsset())
	{
		return HeadSkeletalMesh;
	}
	return Mesh;   // ancien fonctionnement : la tête est le Static Mesh de la racine
}

bool ACreaturePawn::CanEnterCellOf(const ABoardPawn* Occupant) const
{
	return Occupant && Occupant->IsA<APlayerPawn>();
}

// ---------------------------------------------------------------------------
// Cycle de vie
// ---------------------------------------------------------------------------
void ACreaturePawn::Spawn()
{
	HideUpcomingDetectionZone();   // une détection en attente est annulée
	
	if (LifeState == ECreatureLifeState::Gone || !SpawnNode)
	{
		return;
	}

	ClearBody();          // par sécurité : une Créature qui réapparaît a toujours un corps vide

	// Repart du début du trajet, sans détection ni poursuite en cours
	PathIndex = 0;
	Mode = ECreatureMode::Patrol;
	DetectionTurnsLeft = 0;
	DetectionCenter = nullptr;
	ChaseTarget = nullptr;
	bChaseTargetIsPlayer = false;
	ChasePath.Reset();

	// Au spawn, la tête regarde vers la première case du trajet
	if (SpawnNode && Path.Num() > 0)
	{
		UpdateFacing(SpawnNode->GetGridCoord(), Path[0]);
	}

	// Téléportation sur le spawn : pas un déplacement, donc pas de OnPawnMoved ni de case de corps
	SnapToNode(SpawnNode);
	SetActorHiddenInGame(false);
	SetLifeState(ECreatureLifeState::Active);

	UE_LOG(LogPlagueTaleGO, Log, TEXT("[Creature] %s réapparaît sur %s."), *GetName(), *GetNameSafe(SpawnNode));
}

void ACreaturePawn::Remove(ECreatureRemovalReason Reason)
{
	HideUpcomingDetectionZone();   // une détection en attente est annulée
	
	if (LifeState == ECreatureLifeState::Gone)
	{
		return;
	}

	// Retirée du plateau : corps et case libérés, pion caché, poursuite oubliée
	ClearBody();
	ChasePath.Reset();
	if (UBoardSubsystem* Board = GetBoardSubsystem())
	{
		Board->UnregisterPawn(this);
	}
	SetActorHiddenInGame(true);

	// Réapparaîtra-t-elle ? Selon la raison et le Data Asset
	const UCreatureEntityType* Type = GetCreatureType();
	bool bRespawn = false;
	int32 Delay = 0;
	switch (Reason)
	{
	case ECreatureRemovalReason::EndOfPath:
	case ECreatureRemovalReason::ChaseLost:   // même réglage que la fin de trajet (à confirmer par le GD)
		bRespawn = Type && Type->bRespawnAtPathEnd;
		Delay = Type ? Type->PathEndRespawnDelay : 0;
		break;
	case ECreatureRemovalReason::LitByArtefact:
		bRespawn = Type && Type->bRespawnAfterArtefact;
		Delay = Type ? Type->ArtefactRespawnDelay : 0;
		break;
	case ECreatureRemovalReason::SpawnNeutralized:
		bRespawn = false;
		break;
	}

	// Spawn neutralisé : plus jamais de réapparition, quelle que soit la raison
	if (bSpawnNeutralized)
	{
		bRespawn = false;
	}

	UE_LOG(LogPlagueTaleGO, Log, TEXT("[Creature] %s retirée (%s) : %s"), *GetName(),
		*UEnum::GetValueAsString(Reason),
		bRespawn ? *FString::Printf(TEXT("réapparaît dans %d tour(s)"), Delay + 1) : TEXT("ne reviendra plus"));

	if (bRespawn)
	{
		RespawnCountdown = Delay;
		SetLifeState(ECreatureLifeState::Waiting);
	}
	else
	{
		SetLifeState(ECreatureLifeState::Gone);
	}
}

bool ACreaturePawn::TickRespawn()
{
	if (LifeState != ECreatureLifeState::Waiting)
	{
		return false;
	}
	if (RespawnCountdown > 0)
	{
		--RespawnCountdown;
		return false;
	}
	Spawn();
	return true;
}

void ACreaturePawn::SetLifeState(ECreatureLifeState NewState)
{
	if (LifeState == NewState)
	{
		return;
	}
	LifeState = NewState;
	// Mort : fin de la poursuite, donc fin du tremblement de la poussière (réapparition : elle repart en Patrol),
	// et le néon revient sur le trajet de patrouille
	UpdateDustShake();
	RefreshPathLinks();
	UpdateChaseCameraImpact();   // mort : fin de la poursuite, la caméra revient à la normale
	OnLifeStateChanged.Broadcast(this, LifeState);
}

void ACreaturePawn::NeutralizeSpawn()
{
	bSpawnNeutralized = true;

	// Déjà retirée et en attente : elle ne reviendra pas
	if (LifeState == ECreatureLifeState::Waiting)
	{
		UE_LOG(LogPlagueTaleGO, Log, TEXT("[Creature] %s : spawn neutralisé pendant l'attente, ne reviendra plus."), *GetName());
		SetLifeState(ECreatureLifeState::Gone);
	}
	// Active : elle meurt avec son spawn. Remove libère sa case et son corps, puis la passe en Gone
	// (bSpawnNeutralized vient d'être mis à vrai) ; le passage Active → Gone déclenche la désagrégation du corps.
	else if (LifeState == ECreatureLifeState::Active)
	{
		UE_LOG(LogPlagueTaleGO, Log, TEXT("[Creature] %s : spawn neutralisé, la Créature meurt avec lui."), *GetName());
		Remove(ECreatureRemovalReason::SpawnNeutralized);
	}
}

void ACreaturePawn::DebugRemoveEndOfPath()
{
	if (HasActorBegunPlay())
	{
		Remove(ECreatureRemovalReason::EndOfPath);
	}
}

void ACreaturePawn::DebugRemoveByArtefact()
{
	if (HasActorBegunPlay())
	{
		Remove(ECreatureRemovalReason::LitByArtefact);
	}
}

void ACreaturePawn::DebugShowDetectionZone()
{
	ABoardNode* Head = GetCurrentNode();
	if (!HasActorBegunPlay() || !Head)
	{
		return;
	}

	const TArray<ABoardNode*> Zone = GetDetectionNodes(Head);

	TArray<FString> Coords;
	for (const ABoardNode* Node : Zone)
	{
		const FIntPoint Coord = Node->GetGridCoord();
		Coords.Add(FString::Printf(TEXT("(%d, %d)"), Coord.X, Coord.Y));

		// Une boîte orange sur chaque case de la zone, pendant 5 secondes
		DrawDebugBox(GetWorld(), Node->GetActorLocation() + FVector(0.f, 0.f, 30.f), FVector(40.f, 40.f, 30.f),
			FColor::Orange, /*bPersistent*/ false, /*LifeTime*/ 5.f, /*DepthPriority*/ 0, /*Thickness*/ 4.f);
	}

	const FIntPoint HeadCoord = Head->GetGridCoord();
	// Les vrais cubes de la zone (tâche 18), en plus des boîtes de debug
	if (PathVisual)
	{
		PathVisual->ShowDetectionZone(Zone);
	}
	UE_LOG(LogPlagueTaleGO, Log, TEXT("[Creature] %s : zone depuis (%d, %d), face %s, %d case(s) : %s"),
		*GetName(), HeadCoord.X, HeadCoord.Y, *UEnum::GetValueAsString(Facing), Zone.Num(), *FString::Join(Coords, TEXT(" ")));
}

void ACreaturePawn::DebugHideDetectionZone()
{
	if (PathVisual)
	{
		PathVisual->HideDetectionZone();
	}
}

const UCreatureEntityType* ACreaturePawn::GetCreatureType() const
{
	return Cast<UCreatureEntityType>(GetEntityType());
}

void ACreaturePawn::ApplyPlacementSettings(const UBoardPlacementSettings* Settings)
{
	const UCreaturePlacementSettings* CreatureSettings = Cast<UCreaturePlacementSettings>(Settings);
	if (!CreatureSettings)
	{
		// Pas de réglages : Settings Class vide dans le Data Asset, ou placement soumis avant de la choisir
		UE_LOG(LogPlagueTaleGO, Warning, TEXT("[Creature] %s : aucun réglage de placement, la Créature n'a pas de trajet."),
			*GetName());
		return;
	}

	// Copies : les réglages appartiennent au layout du niveau, le pion garde les siens
	Path = CreatureSettings->Path;
	DetectionPoints = CreatureSettings->DetectionPoints;
}

void ACreaturePawn::SetSpawn(ACreatureSpawnPoint* InSpawnPoint, ABoardNode* InSpawnNode)
{
	SpawnPoint = InSpawnPoint;
	SpawnNode = InSpawnNode;

	// Au spawn, la tête regarde vers la première case du trajet
	if (SpawnNode && Path.Num() > 0)
	{
		UpdateFacing(SpawnNode->GetGridCoord(), Path[0]);
	}
}

TArray<ABoardNode*> ACreaturePawn::GetDetectionNodes(const ABoardNode* Center, EBoardDirection InFacing) const
{
	TArray<ABoardNode*> Nodes;
	const UBoardSubsystem* Board = GetBoardSubsystem();
	const UCreatureEntityType* Type = GetCreatureType();
	if (!Board || !Type || !Center)
	{
		return Nodes;
	}

	// Devant, à droite, à gauche : jamais derrière. Même calcul que le LightArtefact (liens ignorés,
	// une coordonnée sans case compte dans la distance).
	for (const EBoardDirection Direction : { InFacing, BoardDirection::TurnRight(InFacing), BoardDirection::TurnLeft(InFacing) })
	{
		Nodes.Append(Board->GetNodesInDirection(Center, Direction, Type->DetectionRange, Type->bDetectionStopsAtGap));
	}
	return Nodes;
}

void ACreaturePawn::OnLitByArtefact(UBoardItem* Item, ABoardNode* Node)
{
	// Seule la tête compte : elle seule occupe une case (le corps ne fait que bloquer)
	if (!IsActive() || Node != GetCurrentNode())
	{
		return;
	}

	//UE_LOG(LogPlagueTaleGO, Log, TEXT("[Creature] %s : tête éclairée par %s."), *GetName(), *GetNameSafe(Item));
	Remove(ECreatureRemovalReason::LitByArtefact);
}

void ACreaturePawn::BeginPlay()
{
	Super::BeginPlay();

	UE_LOG(LogPlagueTaleGO, Log, TEXT("[Creature] %s : trajet de %d case(s), %d point(s) de détection."),
		*GetName(), Path.Num(), DetectionPoints.Num());

	// Filet de sécurité en attendant la règle de validation (tâche 4)
	for (const FIntPoint& Point : DetectionPoints)
	{
		if (!Path.Contains(Point))
		{
			UE_LOG(LogPlagueTaleGO, Warning, TEXT("[Creature] %s : le point de détection (%d, %d) n'est pas sur le trajet."),
				*GetName(), Point.X, Point.Y);
		}
	}

	// Chaque déplacement accepté par le Board passe par OnPawnMoved
	if (UBoardSubsystem* Board = GetBoardSubsystem())
	{
		Board->OnPawnMoved.AddDynamic(this, &ACreaturePawn::HandlePawnMoved);
	}

	// Enchaîne les pas du tour à la fin de chaque animation
	OnMoveFinished.AddDynamic(this, &ACreaturePawn::HandleOwnMoveFinished);
}

void ACreaturePawn::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UBoardSubsystem* Board = GetBoardSubsystem())
	{
		Board->OnPawnMoved.RemoveDynamic(this, &ACreaturePawn::HandlePawnMoved);
	}
	// Créature détruite pendant une aspiration ou une poursuite : la poussière ne doit pas trembler pour toujours.
	// Plus d'aspiration ni de poursuite : UpdateDustShake retire sa demande (0). En fin de PIE, la trace peut déjà
	// être partie (pas grave : plus rien à afficher)
	ActiveDetectionEffects = 0;
	Mode = ECreatureMode::Patrol;
	UpdateDustShake();
	UpdateChaseCameraImpact();
	Super::EndPlay(EndPlayReason);
}

UBoardSubsystem* ACreaturePawn::GetBoardSubsystem() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetSubsystem<UBoardSubsystem>() : nullptr;
}

void ACreaturePawn::HandlePawnMoved(ABoardPawn* MovedPawn, ABoardNode* FromNode, ABoardNode* ToNode)
{
	if (MovedPawn != this || !FromNode)
	{
		return;
	}

	if (ToNode)
	{
		UpdateFacing(FromNode->GetGridCoord(), ToNode->GetGridCoord());
	}

	// Le spawn est déjà bloqué par son point de spawn et porte son propre visuel
	if (FromNode == SpawnNode)
	{
		return;
	}

	AddBodyNode(FromNode);
}

void ACreaturePawn::AddBodyNode(ABoardNode* Node)
{
	UBoardSubsystem* Board = GetBoardSubsystem();
	if (!Board || !Node || BodyNodes.Contains(Node))
	{
		return;
	}

	BodyNodes.Add(Node);

	// Source = la Créature : ClearBody retire tous ses blocages d'un coup, sans toucher au spawn
	Board->AddNodeBlocker(Node, this);
}

void ACreaturePawn::ClearBody()
{
	if (UBoardSubsystem* Board = GetBoardSubsystem())
	{
		Board->RemoveAllBlockersFrom(this);
	}
	BodyNodes.Reset();
}

// ---------------------------------------------------------------------------
// Tour
// ---------------------------------------------------------------------------
void ACreaturePawn::StartTurn()
{
	// Retirée : seul son compte à rebours avance (elle ne bouge pas le tour où elle réapparaît)
	if (!IsActive())
	{
		TickRespawn();
		OnTurnFinished.Broadcast(this);
		return;
	}

	// En détection : elle ne bouge pas, son délai avance, puis elle détecte
	if (Mode == ECreatureMode::Detecting)
	{
		--DetectionTurnsLeft;
		if (DetectionTurnsLeft <= 0)
		{
			HideUpcomingDetectionZone();   // la détection commence : fin du clignotement
			FinishDetecting();
		}
		else if (DetectionTurnsLeft == 1)
		{
			ShowUpcomingDetectionZone();   // dernier tour d'attente : le joueur doit voir la zone
		}
		OnTurnFinished.Broadcast(this);
		return;
	}

	// Arrivée au bout du trajet au tour précédent, et plus rien à faire : retirée ce tour-ci
	if (Mode == ECreatureMode::Patrol && PathIndex >= Path.Num())
	{
		Remove(ECreatureRemovalReason::EndOfPath);
		OnTurnFinished.Broadcast(this);
		return;
	}

	// En Chase : le chemin dessiné est gardé, et prolongé jusqu'à la nouvelle case du joueur
	if (Mode == ECreatureMode::Chase)
	{
		UpdateChasePath();
		RefreshPathLinks();   // nouveau chemin ou chemin prolongé jusqu'au joueur : néon jusqu'au bout
	}

	bTakingTurn = true;
	StepsLeft = GetStepsThisTurn();
	ContinueTurn();
}

void ACreaturePawn::ContinueTurn()
{
	if (!bTakingTurn)
	{
		return;
	}
	if (StepsLeft <= 0 || !IsActive())
	{
		FinishTurn();
		return;
	}
	
	ABoardNode* Next = ChooseNextStep();
	if (!Next)
	{
		OnNoStepAvailable();
		FinishTurn();
		return;
	}

	const EMoveResult Result = RequestMove(Next);
	if (Result != EMoveResult::Accepted)
	{
		// Case prise entre-temps (par une autre Créature qui joue en même temps…) : le tour s'arrête là
		UE_LOG(LogPlagueTaleGO, Log, TEXT("[Creature] %s : pas vers %s refusé (%s)."),
			*GetName(), *GetNameSafe(Next), *UEnum::GetValueAsString(Result));
		FinishTurn();
		return;
	}

	--StepsLeft;
	// Suite dans HandleOwnMoveFinished, à la fin de l'animation
}

void ACreaturePawn::HandleOwnMoveFinished(ABoardPawn* MovedPawn)
{
	if (!bTakingTurn)
	{
		return;   // déplacement hors de son tour : rien à enchaîner
	}

	if (!OnStepFinished(GetCurrentNode()))
	{
		FinishTurn();
		return;
	}
	ContinueTurn();
}

ABoardNode* ACreaturePawn::GetPlayerNode() const
{
	const UWorld* World = GetWorld();
	const UGameFlowSubsystem* GameFlow = World ? World->GetSubsystem<UGameFlowSubsystem>() : nullptr;
	const APlayerPawn* Player = GameFlow ? GameFlow->GetPlayerPawn() : nullptr;
	return Player ? Player->GetCurrentNode() : nullptr;
}

bool ACreaturePawn::IsPlayerOn(const ABoardNode* Node) const
{
	return Node && GetPlayerNode() == Node;
}

const UBlueDustTrailComponent* ACreaturePawn::GetPlayerTrail() const
{
	const UWorld* World = GetWorld();
	const UGameFlowSubsystem* GameFlow = World ? World->GetSubsystem<UGameFlowSubsystem>() : nullptr;
	const APlayerPawn* Player = GameFlow ? GameFlow->GetPlayerPawn() : nullptr;
	return Player ? Player->GetBlueDustTrail() : nullptr;
}

// ---------------------------------------------------------------------------
// Détection
// ---------------------------------------------------------------------------

void ACreaturePawn::UpdateFacing(FIntPoint From, FIntPoint To)
{
	EBoardDirection Direction;
	if (!BoardDirection::FromGridOffset(To - From, Direction))
	{
		return;   // pas un pas en croix : la tête garde sa direction
	}

	Facing = Direction;

	// La Créature regarde dans la direction de la tête (axe X du mesh vers Facing)
	SetActorRotation(FRotator(0.f, BoardDirection::ToYaw(Facing), 0.f));
}

void ACreaturePawn::StartDetecting(ABoardNode* Center)
{
	const UCreatureEntityType* Type = GetCreatureType();

	Mode = ECreatureMode::Detecting;
	DetectionCenter = Center;
	DetectionTurnsLeft = Type ? Type->DetectionDelay : 0;

	UE_LOG(LogPlagueTaleGO, Log, TEXT("[Creature] %s commence une détection sur %s (délai : %d tour(s))."),
		*GetName(), *GetNameSafe(Center), DetectionTurnsLeft);

	// Le joueur voit la zone pendant son tour juste avant la détection
	if (DetectionTurnsLeft == 1)
	{
		ShowUpcomingDetectionZone();
	}
	else if (DetectionTurnsLeft <= 0)
	{
		FinishDetecting();   // filet de sécurité : le délai minimum est 1
	}
}

void ACreaturePawn::FinishDetecting()
{
	if (Detect(DetectionCenter))
	{
		// Joueur ou trace de poussière bleue, même conséquence (pas de one-shot) : elle sait maintenant
		// où est le joueur et le poursuit indéfiniment, sans jamais refaire de détection.
		// Seule sa mort (éclairée, spawn neutralisé) arrête la poursuite. Elle commence au tour suivant.
		// Elle dessine tout de suite son chemin jusqu'au joueur ; ensuite il ne fait que s'allonger.
		Mode = ECreatureMode::Chase;
		ChasePath.Reset();
		UpdateChasePath();
		RefreshPathLinks();  // le néon quitte le trajet de patrouille et suit le chemin vers le joueur
		if (PathVisual)
		{
			PathVisual->HandleChaseStarted(*this);   // les points de détection s'éteignent jusqu'à sa mort
		}
		UpdateChaseCameraImpact();   // tremblement + zoom de la caméra pendant toute la poursuite
		UpdateDustShake();   // reste GROS tant que l'aspiration dure, puis MOYEN pour toute la poursuite
		return;
	}

	// Rien trouvé au bout de son trajet : plus rien à faire, elle disparaît tout de suite
	// (sans attendre le tour suivant comme une fin de trajet sans détection)
	if (PathIndex >= Path.Num())
	{
		Remove(ECreatureRemovalReason::EndOfPath);
		return;
	}

	// Rien trouvé : elle reprend sa Patrol au tour suivant
	Mode = ECreatureMode::Patrol;
	UpdateDustShake();
}

bool ACreaturePawn::Detect(ABoardNode* Center)
{
	ChaseTarget = nullptr;
	bChaseTargetIsPlayer = false;

	const TArray<ABoardNode*> Zone = GetDetectionNodes(Center);
	const UWorld* World = GetWorld();
	const UGameFlowSubsystem* GameFlow = World ? World->GetSubsystem<UGameFlowSubsystem>() : nullptr;
	const APlayerPawn* Player = GameFlow ? GameFlow->GetPlayerPawn() : nullptr;
	ABoardNode* PlayerNode = Player ? Player->GetCurrentNode() : nullptr;
	const UBlueDustTrailComponent* Trail = Player ? Player->GetBlueDustTrail() : nullptr;

	// Particules de toutes les cases de la zone, avant le résultat
	PlayDetectionParticles(Zone, PlayerNode, Trail);

	// 1. Le joueur dans la zone : priorité absolue
	if (PlayerNode && Zone.Contains(PlayerNode))
	{
		ChaseTarget = PlayerNode;
		bChaseTargetIsPlayer = true;
	}
	// 2. Sinon, la plus ancienne trace de poussière bleue de la zone
	else if (Trail)
	{
		const TArray<FBlueDustTrace> Traces = Trail->FindTracesIn(Zone);   // de la plus récente à la plus ancienne
		if (Traces.Num() > 0)
		{
			ChaseTarget = Traces.Last().Node;
		}
	}

	UE_LOG(LogPlagueTaleGO, Log, TEXT("[Creature] %s détecte autour de %s (%d case(s), face %s) : %s"),
		*GetName(), *GetNameSafe(Center), Zone.Num(), *UEnum::GetValueAsString(Facing),
		!ChaseTarget ? TEXT("rien") : (bChaseTargetIsPlayer ? TEXT("le joueur") : *FString::Printf(TEXT("une trace sur %s"), *GetNameSafe(ChaseTarget))));

	return ChaseTarget != nullptr;
}

void ACreaturePawn::ShowUpcomingDetectionZone()
{
	if (PathVisual && DetectionCenter)
	{
		// Elle reste immobile pendant le délai : la direction actuelle est celle de la détection
		PathVisual->ShowDetectionZone(GetDetectionNodes(DetectionCenter));
	}
}

void ACreaturePawn::HideUpcomingDetectionZone()
{
	if (PathVisual)
	{
		PathVisual->HideDetectionZone();
	}
}

void ACreaturePawn::PlayDetectionParticles(const TArray<ABoardNode*>& Zone, const ABoardNode* PlayerNode,
	const UBlueDustTrailComponent* Trail)
{
	const UCreatureEntityType* Type = GetCreatureType();
	if (!Type)
	{
		return;
	}

	// Couleur de toute l'aspiration selon le résultat global de la détection (demande GP, 11/12/2026) :
	// bleue si le joueur ou une trace est quelque part dans la zone, grise si elle ne trouve rien.
	// Même test que Detect (joueur dans la zone, ou au moins une trace dans la zone).
	const bool bFoundAnything = (PlayerNode && Zone.Contains(PlayerNode)) || (Trail && Trail->FindTracesIn(Zone).Num() > 0);
	UNiagaraSystem* System = bFoundAnything ? Type->DetectionParticlesFound.Get() : Type->DetectionParticlesEmpty.Get();
	if (!System)
	{
		System = Type->DetectionParticlesFound.Get();   // un seul Niagara suffit : la couleur vient du code
	}
	if (!System)
	{
		return;
	}
	const FLinearColor Color = bFoundAnything ? Type->DetectionParticlesFoundColor : Type->DetectionParticlesEmptyColor;

	const FVector Target = GetActorLocation() + FVector(0.f, 0.f, Type->DetectionParticlesTargetHeight);
	for (const ABoardNode* Node : Zone)
	{
		if (!Node)
		{
			continue;
		}

		// Créé sans démarrer : la cible et la couleur doivent être connues avant la première image de l'effet
		UNiagaraComponent* Effect = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			this, System, Node->GetActorLocation(), FRotator::ZeroRotator, FVector::OneVector,
			/*bAutoDestroy*/ true, /*bAutoActivate*/ false);
		if (Effect)
		{
			Effect->SetVariablePosition(Type->DetectionParticlesTargetParameter, Target);
			// Sans effet si le Niagara ne déclare pas ce paramètre User : il garde alors sa propre couleur
			if (!Type->DetectionParticlesColorParameter.IsNone())
			{
				Effect->SetVariableLinearColor(Type->DetectionParticlesColorParameter, Color);
			}
			// Gros tremblement seulement si le joueur et/ou sa trace se font aspirer (demande GP, 11/12/2026) :
			// une aspiration qui ne trouve rien n'est pas comptée. Compté avant Activate : un effet vide pourrait finir tout de suite
			if (bFoundAnything)
			{
				Effect->OnSystemFinished.AddUniqueDynamic(this, &ACreaturePawn::HandleDetectionEffectFinished);
				++ActiveDetectionEffects;
			}
			Effect->Activate();
		}
	}

	// Gros tremblement de toute la poussière bleue pendant toute l'aspiration du joueur et/ou de sa trace
	// (jusqu'à la fin du dernier effet). Aspiration à vide ou aucun effet lancé : pas de gros tremblement.
	UpdateDustShake();
}

void ACreaturePawn::HandleDetectionEffectFinished(UNiagaraComponent* Effect)
{
	ActiveDetectionEffects = FMath::Max(ActiveDetectionEffects - 1, 0);
	if (ActiveDetectionEffects == 0)
	{
		UpdateDustShake();
		UpdateChaseCameraImpact();   // fin de l'aspiration : zoom réduit pour le reste de la poursuite
	}
}

void ACreaturePawn::UpdateDustShake()
{
	// Demande GP (11/12/2026) : toute la poussière bleue du joueur tremble, même hors de la zone.
	// GROS pendant l'aspiration, MOYEN pendant toute la poursuite, rien dès que la Créature n'est plus active
	// (mort : la poursuite s'arrête, le tremblement aussi, même si des particules d'aspiration volent encore).
	const UCreatureEntityType* Type = GetCreatureType();
	float Amplitude = 0.f;
	if (Type && IsActive() && !IsActorBeingDestroyed() && HasActorBegunPlay())
	{
		if (ActiveDetectionEffects > 0)
		{
			Amplitude = Type->DetectionDustShakeAmplitude;
		}
		else if (Mode == ECreatureMode::Chase)
		{
			Amplitude = Type->ChaseDustShakeAmplitude;
		}
	}
	if (FMath::IsNearlyEqual(Amplitude, RequestedDustShake))
	{
		return;
	}
	RequestedDustShake = Amplitude;

	// Visuel seulement, par l'API du composant (invariant 11) : il garde la plus forte demande de toutes les Créatures
	const UWorld* World = GetWorld();
	const UGameFlowSubsystem* GameFlow = World ? World->GetSubsystem<UGameFlowSubsystem>() : nullptr;
	const APlayerPawn* Player = GameFlow ? GameFlow->GetPlayerPawn() : nullptr;
	if (UBlueDustTrailComponent* Trail = Player ? Player->GetBlueDustTrail() : nullptr)
	{
		Trail->SetTrailShake(this, Amplitude, Type ? Type->DustShakeBlendTime : 0.f);
	}
}

void ACreaturePawn::FinishTurn()
{
	if (!bTakingTurn)
	{
		return;
	}
	bTakingTurn = false;
	StepsLeft = 0;
	OnTurnFinished.Broadcast(this);
}

int32 ACreaturePawn::GetStepsThisTurn() const
{
	const UCreatureEntityType* Type = GetCreatureType();
	switch (Mode)
	{
	case ECreatureMode::Patrol:
		return Type ? Type->PatrolSpeed : 1;
	case ECreatureMode::Chase:
		return Type ? Type->ChaseSpeed : 1;
	default:
		return 0;   // Detecting : elle ne bouge pas
	}
}

ABoardNode* ACreaturePawn::ChooseNextStep() const
{
	switch (Mode)
	{
	case ECreatureMode::Patrol:
		{
			// La prochaine case du trajet
			if (!Path.IsValidIndex(PathIndex))
			{
				return nullptr;
			}
			const UBoardSubsystem* Board = GetBoardSubsystem();
			ABoardNode* Next = Board ? Board->GetNodeAt(Path[PathIndex]) : nullptr;
			if (!Next)
			{
				UE_LOG(LogPlagueTaleGO, Warning, TEXT("[Creature] %s : pas de case en (%d, %d), trajet interrompu."),
					*GetName(), Path[PathIndex].X, Path[PathIndex].Y);
			}
			return Next;
		}
	case ECreatureMode::Chase:
		{
			// La prochaine case du chemin dessiné (UpdateChasePath) : il ne change pas en cours de route
			return ChasePath.IsEmpty() ? nullptr : ChasePath[0].Get();
		}
	default:
		return nullptr;
	}
}

bool ACreaturePawn::OnStepFinished(ABoardNode* ReachedNode)
{
	if (!ReachedNode)
	{
		return true;
	}

	// Le joueur était sur cette case : attrapé. Le tour s'arrête, le conducteur passe en défaite.
	if (IsPlayerOn(ReachedNode))
	{
		UE_LOG(LogPlagueTaleGO, Log, TEXT("[Creature] %s attrape le joueur sur %s."), *GetName(), *GetNameSafe(ReachedNode));
		return false;
	}

	// Chase : la case atteinte sort du chemin, puis elle continue avec les pas qui lui restent
	if (Mode == ECreatureMode::Chase)
	{
		if (!ChasePath.IsEmpty() && ChasePath[0] == ReachedNode)
		{
			ChasePath.RemoveAt(0);
		}
		RefreshPathLinks();   // le lien qu'elle vient de parcourir s'éteint
		return true;
	}
	if (Mode != ECreatureMode::Patrol)
	{
		return true;
	}

	// La case atteinte est celle du trajet visée : on passe à la suivante
	const FIntPoint Reached = ReachedNode->GetGridCoord();
	++PathIndex;
	
	// Point de détection : elle s'y arrête, même s'il lui restait des pas, et commence sa détection
	if (IsDetectionPoint(Reached))
	{
		StartDetecting(ReachedNode);
		return false;
	}

	return true;
}

// ---------------------------------------------------------------------------
// Chemin de poursuite
// ---------------------------------------------------------------------------
TArray<ABoardNode*> ACreaturePawn::FindChaseRoute(ABoardNode* From, ABoardNode* To) const
{
	const UBoardSubsystem* Board = GetBoardSubsystem();
	if (!Board || !From || !To)
	{
		return {};
	}

	// Le plus court en nombre de pas ; à longueur égale, celui qui passe par le plus de poussière bleue.
	// Les cases occupées ne sont pas évitées : le chemin sert plusieurs tours, l'occupation sera vérifiée au moment du pas.
	const UBlueDustTrailComponent* Trail = GetPlayerTrail();
	return Board->FindPathAStarPreferring(From, To, /*bAvoidOccupied*/ false,
		[Trail](const ABoardNode* Node) { return Trail && Trail->HasTraceAt(Node); });
}

void ACreaturePawn::SetChasePath(const TArray<ABoardNode*>& Nodes)
{
	ChasePath.Reset(Nodes.Num());
	for (ABoardNode* Node : Nodes)
	{
		ChasePath.Add(Node);
	}
}

void ACreaturePawn::UpdateChaseCameraImpact()
{
	// Demande GP (11/12/2026) : léger tremblement + zoom pendant TOUTE la poursuite, arrêtés dès qu'elle n'est plus
	// en Chase (mort, destruction). Le rig gère le retour en douceur (BlendOutTime)
	const UCreatureEntityType* Type = GetCreatureType();
	const bool bWanted = Type && Type->bChaseCameraImpact && IsActive() && Mode == ECreatureMode::Chase
		&& !IsActorBeingDestroyed();
	// Zoom plus fort pendant l'aspiration, réduit ensuite pour le reste de la poursuite (demande GP, 11/12/2026)
	const bool bDuringDetection = ActiveDetectionEffects > 0;
	if (bWanted == bChaseCameraImpactOn && (!bWanted || bDuringDetection == bChaseCameraDuringDetection))
	{
		return;
	}
	bChaseCameraDuringDetection = bDuringDetection;

	// La caméra du plateau est la cible de vue du joueur (ABoardPlayerController::SetupBoardCamera).
	// La Créature ne fait que demander l'effet : le rig le joue par-dessus sa pose, sans gêner le comportement
	const UWorld* World = GetWorld();
	const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
	ABoardCameraRig* Rig = Controller ? Cast<ABoardCameraRig>(Controller->GetViewTarget()) : nullptr;
	if (!Rig)
	{
		bChaseCameraImpactOn = false;
		return;
	}

	bChaseCameraImpactOn = bWanted;
	if (bWanted)
	{
		// Déjà en cours : le rig fait glisser le zoom vers la nouvelle valeur, sans relancer l'effet
		FBoardCameraImpact Impact = Type->ChaseCameraImpact;
		if (!bDuringDetection)
		{
			Impact.ZoomFOV = Type->ChaseCameraZoomAfterDetection;
		}
		Rig->StartImpact(this, Impact);
	}
	else
	{
		Rig->StopImpact(this);
	}
}

void ACreaturePawn::RefreshPathLinks()
{
	if (!PathVisual)
	{
		return;
	}
	// Demande GP (11/12/2026) : morte, plus aucun néon ; il réapparaît (trajet de patrouille) à sa réapparition
	if (!IsActive())
	{
		PathVisual->HideLinks();
		return;
	}
	// En poursuite, le néon ne montre que le chemin prévu devant elle ; sinon, le trajet de patrouille
	if (Mode != ECreatureMode::Chase)
	{
		PathVisual->ShowPatrolLinks();
		return;
	}

	TArray<FIntPoint> Coords;
	Coords.Reserve(ChasePath.Num() + 1);
	if (const ABoardNode* Head = GetCurrentNode())
	{
		Coords.Add(Head->GetGridCoord());
	}
	for (const TObjectPtr<ABoardNode>& Node : ChasePath)
	{
		if (Node)
		{
			Coords.Add(Node->GetGridCoord());
		}
	}
	PathVisual->ShowChaseLinks(Coords);
}

void ACreaturePawn::UpdateChasePath()
{
	const UBoardSubsystem* Board = GetBoardSubsystem();
	ABoardNode* PlayerNode = GetPlayerNode();
	if (!Board || !PlayerNode)
	{
		return;
	}

	// Pas encore de chemin, ou chemin coupé (case devenue bloquée : son propre corps, une porte…) :
	// elle le redessine en entier depuis sa tête. C'est le seul cas où le chemin change.
	const bool bBroken = ChasePath.ContainsByPredicate([Board](const TObjectPtr<ABoardNode>& Node)
	{
		return !Node || Board->IsNodeBlocked(Node);
	});
	if (ChasePath.IsEmpty() || bBroken)
	{
		SetChasePath(FindChaseRoute(GetCurrentNode(), PlayerNode));
		UE_LOG(LogPlagueTaleGO, Log, TEXT("[Creature] %s dessine son chemin vers le joueur : %d case(s)%s."),
			*GetName(), ChasePath.Num(), bBroken ? TEXT(" (ancien chemin coupé)") : TEXT(""));
		return;
	}

	// Le joueur est déjà sur le chemin (il est revenu sur ses pas) : le chemin s'arrête à lui
	const int32 PlayerIndex = ChasePath.Find(PlayerNode);
	if (PlayerIndex != INDEX_NONE)
	{
		ChasePath.SetNum(PlayerIndex + 1);
		return;
	}

	// Sinon : le chemin est gardé tel quel, et prolongé de la fin jusqu'à la nouvelle case du joueur
	const TArray<ABoardNode*> Extension = FindChaseRoute(ChasePath.Last(), PlayerNode);
	if (Extension.IsEmpty())
	{
		// Impossible de prolonger depuis la fin : en dernier recours, nouveau chemin depuis la tête
		SetChasePath(FindChaseRoute(GetCurrentNode(), PlayerNode));
		UE_LOG(LogPlagueTaleGO, Log, TEXT("[Creature] %s ne peut pas prolonger son chemin : nouveau chemin de %d case(s)."),
			*GetName(), ChasePath.Num());
		return;
	}
	for (ABoardNode* Node : Extension)
	{
		ChasePath.Add(Node);
	}
}

void ACreaturePawn::OnNoStepAvailable()
{
	// Chase : chemin vide (aucun chemin vers le joueur pour l'instant : corps, case bloquée…).
	// Elle reste en Chase et attend sur place : UpdateChasePath réessaiera au prochain tour, sans nouvelle détection.
	if (Mode == ECreatureMode::Chase)
	{
		UE_LOG(LogPlagueTaleGO, Log, TEXT("[Creature] %s : aucun chemin vers le joueur ce tour-ci, elle attend."), *GetName());
	}
}
