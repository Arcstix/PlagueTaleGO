// Fill out your copyright notice in the Description page of Project Settings.


#include "CreaturePawn.h"

#include "CreaturePathVisual.h"
#include "CreaturePlacementSettings.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Level/Definitions/CreatureEntityType.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "PlagueTaleGO/Board/BoardNode.h"
#include "PlagueTaleGO/Board/BoardSubsystem.h"
#include "PlagueTaleGO/Entities/Player/APlayerPawn.h"
#include "PlagueTaleGO/Turns/GameFlowSubsystem.h"
#include "PlagueTaleGO/BlueDust/BlueDustTrailComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "CreaturePathVisual.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

ACreaturePawn::ACreaturePawn()
{
	BodySegments = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("BodySegments"));
	BodySegments->SetupAttachment(RootComponent);

	// Les segments restent sur leurs cases quand la Créature avance : transform absolu, instances en monde
	BodySegments->SetUsingAbsoluteLocation(true);
	BodySegments->SetUsingAbsoluteRotation(true);
	BodySegments->SetUsingAbsoluteScale(true);

	// Le clic doit atteindre la case en dessous
	BodySegments->SetCollisionEnabled(ECollisionEnabled::NoCollision);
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
	bDetectingFromChase = false;
	ChaseTarget = nullptr;
	bChaseTargetIsPlayer = false;
	bFollowingTrail = false;
	bSpottedPlayer = false;

	// Au spawn, la tête regarde vers la première case du trajet
	if (SpawnNode && Path.Num() > 0)
	{
		UpdateFacing(SpawnNode->GetGridCoord(), Path[0]);
	}

	// Téléportation sur le spawn : pas un déplacement, donc pas de OnPawnMoved ni de segment de corps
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

	// Retirée du plateau : corps et case libérés, pion caché
	ClearBody();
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
	// Active : elle continue, et passera en Gone à son prochain retrait (voir Remove)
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

	// Visuel des segments (Data Asset)
	if (const UCreatureEntityType* Type = GetCreatureType())
	{
		BodySegments->SetStaticMesh(Type->BodySegmentMesh);
		if (Type->BodySegmentMaterial)
		{
			BodySegments->SetMaterial(0, Type->BodySegmentMaterial);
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

	AddBodySegment(FromNode, ToNode);
}

void ACreaturePawn::AddBodySegment(ABoardNode* Node, ABoardNode* TowardNode)
{
	UBoardSubsystem* Board = GetBoardSubsystem();
	if (!Board || !Node || BodyNodes.Contains(Node))
	{
		return;
	}

	BodyNodes.Add(Node);

	// Source = la Créature : ClearBody retire tous ses blocages d'un coup, sans toucher au spawn
	Board->AddNodeBlocker(Node, this);

	if (!BodySegments->GetStaticMesh())
	{
		return;   // pas de mesh dans le Data Asset : la case est bloquée, mais rien n'est affiché
	}

	const UCreatureEntityType* Type = GetCreatureType();
	const FVector Scale = Type ? Type->BodySegmentScale : FVector::OneVector;
	const float Height = Type ? Type->BodySegmentHeightOffset : 0.f;

	// Le segment regarde vers la case suivante (axe X du mesh)
	const FVector Toward = TowardNode ? TowardNode->GetActorLocation() - Node->GetActorLocation() : FVector::ForwardVector;
	const FRotator Rotation(0.f, Toward.Rotation().Yaw, 0.f);

	const FTransform Transform(Rotation, Node->GetActorLocation() + FVector(0.f, 0.f, Height), Scale);
	BodySegments->AddInstance(Transform, /*bWorldSpace*/ true);
}

void ACreaturePawn::ClearBody()
{
	if (UBoardSubsystem* Board = GetBoardSubsystem())
	{
		Board->RemoveAllBlockersFrom(this);
	}
	BodyNodes.Reset();
	BodySegments->ClearInstances();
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

bool ACreaturePawn::IsPlayerOn(const ABoardNode* Node) const
{
	const UWorld* World = GetWorld();
	const UGameFlowSubsystem* GameFlow = World ? World->GetSubsystem<UGameFlowSubsystem>() : nullptr;
	const APlayerPawn* Player = GameFlow ? GameFlow->GetPlayerPawn() : nullptr;
	return Node && Player && Player->GetCurrentNode() == Node;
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

	// La Créature regarde dans la direction de la tête (axe X du mesh vers Facing).
	// Les segments du corps ne tournent pas : leur composant a une rotation absolue.
	SetActorRotation(FRotator(0.f, BoardDirection::ToYaw(Facing), 0.f));
}

void ACreaturePawn::StartDetecting(ABoardNode* Center, bool bFromChase)
{
	const UCreatureEntityType* Type = GetCreatureType();

	Mode = ECreatureMode::Detecting;
	DetectionCenter = Center;
	bDetectingFromChase = bFromChase;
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
		// Le joueur LUI-MÊME est dans la zone (pas seulement sa poussière bleue) : one-shot, défaite immédiate.
		// La Créature ne change pas d'état de partie elle-même (seul UGameFlowSubsystem le fait) : elle lève
		// bSpottedPlayer, que UGameFlowSubsystem::IsPlayerCaught lit à la fin du tour ennemi → UDefeatState.
		if (bChaseTargetIsPlayer)
		{
			bSpottedPlayer = true;
			UE_LOG(LogPlagueTaleGO, Warning, TEXT("[Creature] %s voit le joueur sur %s : one-shot, défaite."),
				*GetName(), *GetNameSafe(ChaseTarget));
#if !UE_BUILD_SHIPPING
			if (GEngine)
			{
				GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Red,
					FString::Printf(TEXT("[Creature] %s a vu le joueur : ONE-SHOT, défaite"), *GetName()));
			}
#endif
			return;
		}

		// Seulement une trace de poussière bleue : la poursuite commence au tour suivant
		Mode = ECreatureMode::Chase;
		bFollowingTrail = false;       // d'abord aller jusqu'à la cible
		return;
	}

	if (bDetectingFromChase)
	{
		// Détection du Chase sans résultat : elle disparaît
		Remove(ECreatureRemovalReason::ChaseLost);
	}
	else
	{
		// Détection du trajet sans résultat : elle reprend sa Patrol au tour suivant
		Mode = ECreatureMode::Patrol;
	}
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

const UBlueDustTrailComponent* ACreaturePawn::GetPlayerTrail() const
{
	const UWorld* World = GetWorld();
	const UGameFlowSubsystem* GameFlow = World ? World->GetSubsystem<UGameFlowSubsystem>() : nullptr;
	const APlayerPawn* Player = GameFlow ? GameFlow->GetPlayerPawn() : nullptr;
	return Player ? Player->GetBlueDustTrail() : nullptr;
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
	const UBlueDustTrailComponent* Trail) const
{
	const UCreatureEntityType* Type = GetCreatureType();
	if (!Type)
	{
		return;
	}

	const FVector Target = GetActorLocation() + FVector(0.f, 0.f, Type->DetectionParticlesTargetHeight);
	for (const ABoardNode* Node : Zone)
	{
		if (!Node)
		{
			continue;
		}

		// Joueur ou trace sur la case : effet « poussière bleue ». Sinon : effet gris.
		const bool bFound = Node == PlayerNode || (Trail && Trail->HasTraceAt(Node));
		UNiagaraSystem* System = bFound ? Type->DetectionParticlesFound.Get() : Type->DetectionParticlesEmpty.Get();
		if (!System)
		{
			continue;
		}

		// Créé sans démarrer : la cible doit être connue avant la première image de l'effet
		UNiagaraComponent* Effect = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			this, System, Node->GetActorLocation(), FRotator::ZeroRotator, FVector::OneVector,
			/*bAutoDestroy*/ true, /*bAutoActivate*/ false);
		if (Effect)
		{
			Effect->SetVariablePosition(Type->DetectionParticlesTargetParameter, Target);
			Effect->Activate();
		}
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
		return 0;   // Detecting (tâche 12), Chase (tâche 14) : pas encore codés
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
			// En Chase, elle connaît la position du joueur (qu'elle ait détecté le joueur ou une trace) :
			// à chaque pas, le plus court chemin vers sa case ACTUELLE. Recalculé à chaque pas, car le joueur
			// a pu bouger depuis la détection. Plus de nouvelle détection : la poursuite ne s'arrête qu'en
			// attrapant le joueur, éclairée par l'artefact, ou bloquée (voir OnNoStepAvailable).
			const UBoardSubsystem* Board = GetBoardSubsystem();
			const UWorld* World = GetWorld();
			const UGameFlowSubsystem* GameFlow = World ? World->GetSubsystem<UGameFlowSubsystem>() : nullptr;
			const APlayerPawn* Player = GameFlow ? GameFlow->GetPlayerPawn() : nullptr;
			ABoardNode* PlayerNode = Player ? Player->GetCurrentNode() : nullptr;
			if (!Board || !PlayerNode)
			{
				return nullptr;
			}

			// Contourne corps, spawns et cases occupées ; la case du joueur (l'arrivée) reste autorisée
			const TArray<ABoardNode*> Route = Board->FindPathAStar(GetCurrentNode(), PlayerNode, /*bAvoidOccupied*/ true);
			return Route.IsEmpty() ? nullptr : Route[0];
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

	// Chase : joueur pas encore attrapé, elle continue avec les pas qui lui restent (le prochain pas
	// recalcule le chemin vers le joueur). Pas de détection pendant une poursuite.
	if (Mode == ECreatureMode::Chase)
	{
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
		StartDetecting(ReachedNode, /*bFromChase*/ false);
		return false;
	}

	return true;
}

void ACreaturePawn::OnNoStepAvailable()
{
	// Chase : aucun chemin vers le joueur (bloquée par son corps, une autre Créature, une case occupée…)
	// → elle disparaît (réapparition selon les réglages de fin de trajet, voir Remove)
	if (Mode == ECreatureMode::Chase)
	{
		UE_LOG(LogPlagueTaleGO, Log, TEXT("[Creature] %s : aucun chemin vers le joueur, poursuite abandonnée."), *GetName());
		Remove(ECreatureRemovalReason::ChaseLost);
	}
}
