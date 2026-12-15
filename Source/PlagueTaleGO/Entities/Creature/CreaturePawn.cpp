// Fill out your copyright notice in the Description page of Project Settings.


#include "CreaturePawn.h"

#include "CreatureBodyComponent.h"
#include "CreatureAspirationFX.h"
#include "CreaturePathVisual.h"
#include "ChaseDustWisp.h"
#include "PlayerAspirationGhost.h"
#include "CreaturePlacementSettings.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Level/Definitions/CreatureEntityType.h"
#include "Engine/World.h"
#include "PlagueTaleGO/Board/BoardNode.h"
#include "PlagueTaleGO/Board/BoardSubsystem.h"
#include "PlagueTaleGO/Entities/Player/APlayerPawn.h"
#include "PlagueTaleGO/Turns/GameFlowSubsystem.h"
#include "PlagueTaleGO/Turns/States/EnemyTurnState.h"
#include "PlagueTaleGO/BlueDust/BlueDustTrailComponent.h"
#include "DrawDebugHelpers.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "PlagueTaleGO/Audio/AudioTags.h"
#include "PlagueTaleGO/Audio/BoardAudioSubsystem.h"
#include "Components/AudioComponent.h"
#include "GameFramework/PlayerController.h"
#include "PlagueTaleGO/Camera/BoardCameraRig.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"

ACreaturePawn::ACreaturePawn()
{
	BodyVisual = CreateDefaultSubobject<UCreatureBodyComponent>(TEXT("BodyVisual"));
	// Effets de lisibilité des aspirations (13/12/2026) : composant sans position, tous ses réglages viennent du type
	AspirationFX = CreateDefaultSubobject<UCreatureAspirationFXComponent>(TEXT("AspirationFX"));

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
	SetMode(ECreatureMode::Patrol);
	SyncAnimStateWithMode();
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
	PlaySoundOnSelf(AudioTags::Creature_Spawn);

	// Demande GP (11/12/2026) : elle sort du trou → gros tremblement + petit zoom tourné vers elle
	const UCreatureEntityType* Type = GetCreatureType();
	const UWorld* World = GetWorld();
	const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
	if (ABoardCameraRig* Rig = Controller ? Cast<ABoardCameraRig>(Controller->GetViewTarget()) : nullptr)
	{
		if (Type && Type->bSpawnCameraPulse)
		{
			Rig->PlayPulse(Type->SpawnCameraPulse, GetActorLocation());
		}
	}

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
		UpdateSpawnWarning();   // compte à rebours à 0 : elle sort au prochain tour ennemi, le joueur est prévenu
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
	UpdateChaseLoop();
	UpdateDustShake();
	RefreshPathLinks();
	UpdateChaseCameraImpact();   // mort : fin de la poursuite, la caméra revient à la normale
	UpdateSpawnWarning();        // retirée avec un délai de 0 : signe tout de suite ; réapparue ou partie : signe caché
	OnLifeStateChanged.Broadcast(this, LifeState);
}

void ACreaturePawn::SetMode(ECreatureMode NewMode)
{
	Mode = NewMode;
	UpdateChaseLoop();
}

void ACreaturePawn::UpdateChaseLoop()
{
	const bool bShouldRequest = IsActive() && Mode == ECreatureMode::Chase;
	if (bShouldRequest == bChaseLoopRequested)
	{
		return;
	}
	bChaseLoopRequested = bShouldRequest;

	if (UBoardAudioSubsystem* Audio = UBoardAudioSubsystem::Get(this))
	{
		if (bShouldRequest)
		{
			Audio->AcquireSharedLoop2D(AudioTags::Creature_ChaseLoop, this, GetCreatureType());
		}
		else
		{
			Audio->ReleaseSharedLoop(AudioTags::Creature_ChaseLoop, this);
		}
	}
}

void ACreaturePawn::PlaySoundOnSelf(FGameplayTag Event) const
{
	if (UBoardAudioSubsystem* Audio = UBoardAudioSubsystem::Get(this))
	{
		Audio->PlaySoundAtLocation(Event, GetActorLocation(), GetCreatureType());
	}
}

void ACreaturePawn::SetAnimState(ECreatureAnimState NewState)
{
	if (AnimState == NewState)
	{
		return;
	}
	AnimState = NewState;
	OnAnimStateChanged.Broadcast(this, AnimState);
}

void ACreaturePawn::NotifyDetectionAnimationFinished()
{
	// Seulement depuis l'état Detection : un appel en retard (déjà repassée en Chase, retirée…) ne change rien
	if (AnimState == ECreatureAnimState::Detection && IsActive())
	{
		SyncAnimStateWithMode();   // Chase si quelque chose a été trouvé, sinon Patrol
	}
}

void ACreaturePawn::SyncAnimStateWithMode()
{
	switch (Mode)
	{
	case ECreatureMode::Patrol:
		SetAnimState(ECreatureAnimState::Patrol);
		break;
	case ECreatureMode::Detecting:
		SetAnimState(ECreatureAnimState::DetectionPreparation);
		break;
	case ECreatureMode::Chase:
		SetAnimState(ECreatureAnimState::Chase);
		break;
	}
}
void ACreaturePawn::UpdateSpawnWarning()
{
	if (!PathVisual)
	{
		return;
	}
	// Remove règle RespawnCountdown AVANT de passer en Waiting : la valeur lue ici est déjà la bonne
	const UCreatureEntityType* Type = GetCreatureType();
	const bool bWanted = Type && Type->bSpawnWarning && SpawnNode && LifeState == ECreatureLifeState::Waiting
		&& RespawnCountdown <= 0 && !IsActorBeingDestroyed();
	if (bWanted)
	{
		PathVisual->ShowSpawnWarning(SpawnNode->GetActorLocation() + FVector(0.f, 0.f, Type->SpawnWarningHeight));
	}
	else
	{
		PathVisual->HideSpawnWarning();
	}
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

	// Fin du tour du joueur (passage au tour ennemi) : les aspirations s'arrêtent (13/12/2026, demande GP)
	if (UGameFlowSubsystem* GameFlow = GetWorld() ? GetWorld()->GetSubsystem<UGameFlowSubsystem>() : nullptr)
	{
		GameFlow->OnStateChanged.AddDynamic(this, &ACreaturePawn::HandleGameFlowStateChanged);
	}

	// Poussière autour de la tête dès le début (elle est déjà active au lancement du niveau)
	if (AspirationFX)
	{
		AspirationFX->UpdateHeadDust(IsActive(), Mode == ECreatureMode::Chase);
	}
}

void ACreaturePawn::HandleGameFlowStateChanged(UGameFlowState* NewState)
{
	// OnStateChanged est diffusé AVANT Enter() du nouvel état : on coupe avant que les Créatures rejouent,
	// donc une nouvelle détection lancée pendant ce tour ennemi n'est pas touchée
	if (Cast<UEnemyTurnState>(NewState))
	{
		StopAspirationsAtTurnEnd();
	}
}

void ACreaturePawn::StopAspirationsAtTurnEnd()
{
	// Pré-aspiration : salves blanches coupées net (particules comprises), puis timer arrêté
	for (const TWeakObjectPtr<UNiagaraComponent>& Effect : InhaleAspirationEffects)
	{
		if (Effect.IsValid())
		{
			Effect->DeactivateImmediate();
		}
	}
	InhaleAspirationEffects.Reset();
	SetInhaleAspiration(false);
	// Vignette d'inspiration : fondu de sortie habituel (la vignette de poursuite, même source, n'est pas touchée)
	SetInhaleVignette(false);

	// Aspiration de la détection : coupée net. On se désabonne d'abord : la fin de l'aspiration est traitée une
	// seule fois ici (gros tremblement de la poussière et zoom de l'aspiration terminés)
	for (const TWeakObjectPtr<UNiagaraComponent>& Effect : DetectionEffects)
	{
		if (Effect.IsValid())
		{
			Effect->OnSystemFinished.RemoveDynamic(this, &ACreaturePawn::HandleDetectionEffectFinished);
			Effect->DeactivateImmediate();
		}
	}
	DetectionEffects.Reset();
	if (ActiveDetectionEffects > 0)
	{
		ActiveDetectionEffects = 0;
		UpdateDustShake();
		UpdateChaseCameraImpact();
	}
}

void ACreaturePawn::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UBoardSubsystem* Board = GetBoardSubsystem())
	{
		Board->OnPawnMoved.RemoveDynamic(this, &ACreaturePawn::HandlePawnMoved);
	}
	if (bChaseLoopRequested)
	{
		if (UBoardAudioSubsystem* Audio = UBoardAudioSubsystem::Get(this))
		{
			Audio->ReleaseSharedLoop(AudioTags::Creature_ChaseLoop, this);
		}
		bChaseLoopRequested = false;
	}
	if (UGameFlowSubsystem* GameFlow = GetWorld() ? GetWorld()->GetSubsystem<UGameFlowSubsystem>() : nullptr)
	{
		GameFlow->OnStateChanged.RemoveDynamic(this, &ACreaturePawn::HandleGameFlowStateChanged);
	}
	// Créature détruite pendant une aspiration ou une poursuite : la poussière ne doit pas trembler pour toujours.
	// Plus d'aspiration ni de poursuite : UpdateDustShake retire sa demande (0). En fin de PIE, la trace peut déjà
	// être partie (pas grave : plus rien à afficher)
	ActiveDetectionEffects = 0;
	Mode = ECreatureMode::Patrol;
	UpdateDustShake();
	UpdateChaseCameraImpact();
	SetInhaleVignette(false);
	SetInhaleAspiration(false);
	SetPreparingLoop(false);
	if (PathVisual)
	{
		PathVisual->HideSpawnWarning();
	}
	EndDetectionHitStop();   // ne jamais laisser le jeu ralenti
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

	// Filet de sécurité : normalement la tête regarde déjà vers ce pas (FaceNextStep à la fin du pas précédent).
	// Si le pas réel diffère (chemin de Chase redessiné…), elle s'aligne au départ, pas pendant le déplacement.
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

	// Filet de sécurité : si l'Anim Blueprint n'a pas signalé la fin de l'animation de détection,
	// l'animation suit de nouveau le mode (Chase ou Patrol)
	SyncAnimStateWithMode();

	// En détection : elle ne bouge pas, son délai avance, puis elle détecte
	if (Mode == ECreatureMode::Detecting)
	{
		--DetectionTurnsLeft;
		if (DetectionTurnsLeft <= 0)
		{
			HideUpcomingDetectionZone();   // la détection commence : fin du clignotement
			FinishDetecting();

			// Détection finie (Patrol ou Chase) : la tête se tourne vers son prochain pas
			if (IsActive())
			{
				FaceNextStep();
			}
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

	const bool bContinue = OnStepFinished(GetCurrentNode());

	// Pas terminé (fin de l'animation de déplacement) : la tête se tourne tout de suite vers son prochain pas,
	// ce tour-ci ou au tour suivant, pour que le joueur puisse l'anticiper. Jamais pendant le déplacement.
	// Sur un point de détection, elle garde la direction d'arrivée : c'est elle qui oriente la zone en T.
	FaceNextStep();

	if (!bContinue)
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

void ACreaturePawn::FaceNextStep()
{
	// Prochaine case prévue : trajet en Patrol, chemin dessiné en Chase ; rien en Detecting ou au bout du trajet
	const ABoardNode* Current = GetCurrentNode();
	const ABoardNode* Next = ChooseNextStep();
	if (Current && Next)
	{
		UpdateFacing(Current->GetGridCoord(), Next->GetGridCoord());
	}
}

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

	SetMode(ECreatureMode::Detecting);
	SyncAnimStateWithMode();   // Detection Preparation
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
	// Animation de détection, quel que soit le résultat. À sa fin, NotifyDetectionAnimationFinished passe
	// l'animation à Chase ou à Patrol selon le mode décidé ci-dessous (filet de sécurité : son tour suivant)
	SetAnimState(ECreatureAnimState::Detection);

	if (Detect(DetectionCenter))
	{
		// Joueur ou trace de poussière bleue, même conséquence (pas de one-shot) : elle sait maintenant
		// où est le joueur et le poursuit indéfiniment, sans jamais refaire de détection.
		// Seule sa mort (éclairée, spawn neutralisé) arrête la poursuite. Elle commence au tour suivant.
		// Elle dessine tout de suite son chemin jusqu'au joueur ; ensuite il ne fait que s'allonger.
		if (UBoardAudioSubsystem* Audio = UBoardAudioSubsystem::Get(this))
		{
			Audio->PlaySound2D(AudioTags::Creature_Detected, GetCreatureType());
		}
		SetMode(ECreatureMode::Chase);
		ChasePath.Reset();
		UpdateChasePath();
		RefreshPathLinks();  // le néon quitte le trajet de patrouille et suit le chemin vers le joueur
		if (PathVisual)
		{
			PathVisual->HandleChaseStarted(*this);   // les points de détection s'éteignent jusqu'à sa mort
		}
		UpdateChaseCameraImpact();   // tremblement + zoom de la caméra pendant toute la poursuite
		UpdateDustShake();   // reste GROS tant que l'aspiration dure, puis MOYEN pour toute la poursuite
		if (bChaseTargetIsPlayer)
		{
			UpdatePlayerMark(/*bBurst*/ true);   // le souffle l'a attrapé : son corps se couvre de points bleus
		}
		// Double translucide du joueur aspiré : qu'elle ait trouvé le joueur OU une trace (13/12/2026, demande GP)
		PlayPlayerGhost();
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
	SetMode(ECreatureMode::Patrol);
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
	PlayDetectionParticles(Zone, Center, PlayerNode, Trail);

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

	PlaySoundOnSelf(AudioTags::Creature_Inhale);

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
	SetInhaleVignette(true);   // elle prend son souffle : les bords de l'écran foncent
	SetInhaleAspiration(true); // et aspire déjà un peu, en blanc, autour de sa tête
	SetPreparingLoop(true);
}

void ACreaturePawn::HideUpcomingDetectionZone()
{
	if (PathVisual)
	{
		PathVisual->HideDetectionZone();
	}
	SetInhaleVignette(false);
	SetInhaleAspiration(false);
	SetPreparingLoop(false);
}

void ACreaturePawn::SetPreparingLoop(bool bOn)
{
	UBoardAudioSubsystem* Audio = UBoardAudioSubsystem::Get(this);
	if (!Audio)
	{
		return;
	}
	if (bOn && IsActive() && !IsValid(PreparingLoop))
	{
		PreparingLoop = Audio->StartLoopAttached(AudioTags::Creature_Preparing, GetRootComponent(), GetCreatureType());
	}
	else if (!bOn && PreparingLoop)
	{
		// Fondu court : Inhale démarre juste après
		Audio->StopLoop(PreparingLoop, 0.15f);
		PreparingLoop = nullptr;
	}
}

// ---------------------------------------------------------------------------
// Souffle (12/12/2026, demande GP, référence A Plague Tale: Resonance) : feedback seul, aucune règle
// ---------------------------------------------------------------------------
ABoardCameraRig* ACreaturePawn::GetBoardCameraRig() const
{
	// La caméra du plateau est la cible de vue du joueur (ABoardPlayerController::SetupBoardCamera)
	const UWorld* World = GetWorld();
	const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
	return Controller ? Cast<ABoardCameraRig>(Controller->GetViewTarget()) : nullptr;
}

void ACreaturePawn::SetInhaleVignette(bool bOn)
{
	const UCreatureEntityType* Type = GetCreatureType();
	const bool bWanted = bOn && Type && Type->bDetectionInhaleVignette && IsActive() && !IsActorBeingDestroyed();
	if (bWanted == bInhaleVignetteOn)
	{
		return;
	}
	ABoardCameraRig* Rig = GetBoardCameraRig();
	if (!Rig)
	{
		bInhaleVignetteOn = false;
		return;
	}

	bInhaleVignetteOn = bWanted;
	if (bWanted)
	{
		// Même direction que la vignette de poursuite : du joueur vers elle (sa poussière va être aspirée)
		const UGameFlowSubsystem* GameFlow = GetWorld()->GetSubsystem<UGameFlowSubsystem>();
		APlayerPawn* Player = GameFlow ? GameFlow->GetPlayerPawn() : nullptr;
		Rig->StartVignette(this, Type->DetectionInhaleVignette, Player, this);
	}
	else if (!bChaseVignetteOn)
	{
		// Même source (this) que la vignette de poursuite : on ne l'arrête pas si la poursuite l'a déjà reprise.
		// Si la détection lance la poursuite juste après, StartVignette la reprend dans la même image, sans fondu :
		// ses réglages remplacent ceux de l'inspiration (l'obscurité glisse en douceur, la vague masque le passage)
		Rig->StopVignette(this);
	}
}

void ACreaturePawn::PlayDetectionWave(bool bFoundAnything)
{
	const UCreatureEntityType* Type = GetCreatureType();
	ABoardCameraRig* Rig = GetBoardCameraRig();
	if (!Type || !Type->bDetectionWave || !Rig)
	{
		return;
	}

	FBoardCameraVignetteWave Wave = Type->DetectionWave;
	if (!bFoundAnything)
	{
		// Aspiration à vide : grise et plus discrète (même règle de couleur que les particules de détection)
		Wave.ColorA = Type->DetectionWaveEmptyColor;
		Wave.ColorB = Type->DetectionWaveEmptyColor;
		Wave.Opacity *= Type->DetectionWaveEmptyScale;
		Wave.DarkOpacity *= Type->DetectionWaveEmptyScale;
	}
	const UGameFlowSubsystem* GameFlow = GetWorld()->GetSubsystem<UGameFlowSubsystem>();
	APlayerPawn* Player = GameFlow ? GameFlow->GetPlayerPawn() : nullptr;
	Rig->PlayVignetteWave(Wave, Player, this);
}

void ACreaturePawn::UpdatePlayerMark(bool bBurst)
{
	const UCreatureEntityType* Type = GetCreatureType();
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const bool bWanted = Type && Type->bPlayerMark && IsActive() && Mode == ECreatureMode::Chase
		&& !IsActorBeingDestroyed() && HasActorBegunPlay();
	FTimerManager& Timers = World->GetTimerManager();

	if (!bWanted)
	{
		// Fin de la poursuite : plus de nouvelles particules, celles en vie finissent leur durée (extinction douce)
		Timers.ClearTimer(PlayerMarkBurstTimer);
		if (UNiagaraComponent* Effect = PlayerMarkEffect.Get())
		{
			Effect->Deactivate();
		}
		PlayerMarkEffect.Reset();
		return;
	}

	const UGameFlowSubsystem* GameFlow = World->GetSubsystem<UGameFlowSubsystem>();
	APlayerPawn* Player = GameFlow ? GameFlow->GetPlayerPawn() : nullptr;
	if (!Player)
	{
		return;
	}

	UNiagaraComponent* Effect = PlayerMarkEffect.Get();
	if (!Effect)
	{
		// Niagara par défaut chargé par son chemin (pas besoin de toucher au Data Asset) ; LOAD_NoWarn : pas
		// d'avertissement s'il n'existe pas encore
		UNiagaraSystem* System = Type->PlayerMarkParticles ? Type->PlayerMarkParticles.Get()
			: LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/NS_PlayerMarked.NS_PlayerMarked"), nullptr, LOAD_NoWarn);
		if (!System)
		{
			return;
		}
		// Attaché au joueur (il le suit), centré sur son corps : boîte englobante de ses meshes visibles.
		// Les effets (Niagara) sont ignorés : un effet déjà attaché (ex. celui d'une autre Créature) agrandirait la boîte
		FBox Body(ForceInit);
		Player->ForEachComponent<UMeshComponent>(/*bIncludeFromChildActors*/ false, [&Body](const UMeshComponent* BodyMesh)
		{
			// Pas « Mesh » : masquerait ABoardPawn::Mesh (erreur C4458, traitée comme une erreur par UE)
			if (BodyMesh->IsVisible())
			{
				Body += BodyMesh->Bounds.GetBox();
			}
		});
		if (!Body.IsValid)
		{
			Body = FBox::BuildAABB(Player->GetActorLocation(), FVector(25.f, 25.f, 60.f));
		}
		USceneComponent* Root = Player->GetRootComponent();
		if (!Root)
		{
			return;
		}
		Effect = UNiagaraFunctionLibrary::SpawnSystemAttached(System, Root, NAME_None,
			Root->GetComponentTransform().InverseTransformPosition(Body.GetCenter()), FRotator::ZeroRotator,
			EAttachLocation::KeepRelativeOffset, /*bAutoDestroy*/ true, /*bAutoActivate*/ false);
		if (!Effect)
		{
			return;
		}
		// Rotation et échelle absolues : la boîte reste alignée monde (BodySize est mesurée en monde) et l'échelle du
		// mesh du joueur ne rétrécit pas les particules
		Effect->SetUsingAbsoluteRotation(true);
		Effect->SetUsingAbsoluteScale(true);
		Effect->SetWorldRotation(FRotator::ZeroRotator);
		Effect->SetWorldScale3D(FVector::OneVector);
		Effect->SetVariableVec3(TEXT("BodySize"), Body.GetSize());
		Effect->SetVariableLinearColor(TEXT("SparkleColor"), Type->PlayerMarkColor);
		Effect->SetVariableFloat(TEXT("SparkleRate"), 0.f);
		Effect->Activate();
		PlayerMarkEffect = Effect;
	}

	if (bBurst)
	{
		// Bouffée, puis retour au scintillement faible de la poursuite après PlayerMarkBurstTime
		Effect->SetVariableFloat(TEXT("SparkleRate"), Type->PlayerMarkDetectionRate);
		Timers.SetTimer(PlayerMarkBurstTimer, this, &ACreaturePawn::HandlePlayerMarkBurstEnd,
			FMath::Max(Type->PlayerMarkBurstTime, 0.1f), /*bLoop*/ false);
	}
	else if (!Timers.IsTimerActive(PlayerMarkBurstTimer))
	{
		Effect->SetVariableFloat(TEXT("SparkleRate"), Type->PlayerMarkChaseRate);
	}
}

void ACreaturePawn::PlayPlayerGhost()
{
	const UCreatureEntityType* Type = GetCreatureType();
	UWorld* World = GetWorld();
	if (!Type || !Type->bPlayerGhost || !World)
	{
		return;
	}
	const UGameFlowSubsystem* GameFlow = World->GetSubsystem<UGameFlowSubsystem>();
	APlayerPawn* Player = GameFlow ? GameFlow->GetPlayerPawn() : nullptr;
	if (!Player)
	{
		return;
	}

	// Déjà là (nouvelle détection pendant la poursuite) : simple secousse
	if (APlayerAspirationGhost* Existing = PlayerGhostActor.Get())
	{
		Existing->PlayBurst();
		return;
	}

	// Créé sur le joueur ; Setup copie ses meshes. Il reste jusqu'à la fin de la poursuite (UpdatePlayerGhost)
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.Owner = this;
	if (APlayerAspirationGhost* Ghost = World->SpawnActor<APlayerAspirationGhost>(
		APlayerAspirationGhost::StaticClass(), Player->GetActorTransform(), Params))
	{
		Ghost->Setup(Player, this, Type->PlayerGhost);
		PlayerGhostActor = Ghost;
	}
}

void ACreaturePawn::UpdatePlayerGhost()
{
	// Le double ne vit que pendant la poursuite : mort, retour en patrouille, destruction → fondu puis destruction
	const bool bChasing = IsActive() && Mode == ECreatureMode::Chase && !IsActorBeingDestroyed();
	if (bChasing)
	{
		return;
	}
	if (APlayerAspirationGhost* Ghost = PlayerGhostActor.Get())
	{
		Ghost->StopAndFade();
	}
	PlayerGhostActor.Reset();
}

void ACreaturePawn::HandlePlayerMarkBurstEnd()
{
	const UCreatureEntityType* Type = GetCreatureType();
	if (UNiagaraComponent* Effect = PlayerMarkEffect.Get())
	{
		Effect->SetVariableFloat(TEXT("SparkleRate"), Type ? Type->PlayerMarkChaseRate : 0.f);
	}
}

void ACreaturePawn::PlayDetectionParticles(const TArray<ABoardNode*>& Zone, const ABoardNode* Center,
	const ABoardNode* PlayerNode, const UBlueDustTrailComponent* Trail)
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

	// Souffle (12/12/2026, demande GP) : vague de grains sur tout l'écran, même couleur que l'aspiration
	PlayDetectionWave(bFoundAnything);

	// Arrêt sur image (13/12/2026, demande GP) : seulement quand elle trouve le joueur ou une trace. Lancé avant les
	// effets : tout naît figé, puis part d'un coup
	if (bFoundAnything)
	{
		PlayDetectionHitStop();
	}

	const FCreatureAspirationFXSettings& FX = Type->AspirationFX;
	UNiagaraSystem* System = bFoundAnything ? Type->DetectionParticlesFound.Get() : Type->DetectionParticlesEmpty.Get();
	FLinearColor Color = bFoundAnything ? Type->DetectionParticlesFoundColor : Type->DetectionParticlesEmptyColor;
	// Détection ratée (13/12/2026, demande GP) : plus d'aspiration, quelques grains blancs qui montent du sol
	bool bMissGrains = false;
	if (!bFoundAnything && FX.bMissGroundParticles)
	{
		UNiagaraSystem* MissSystem = FX.MissParticles ? FX.MissParticles.Get()
			: LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/NS_CreatureDetectionMiss.NS_CreatureDetectionMiss"), nullptr, LOAD_NoWarn);
		if (MissSystem)
		{
			System = MissSystem;
			Color = FX.MissColor;
			bMissGrains = true;
		}
	}
	if (!System)
	{
		System = Type->DetectionParticlesFound.Get();   // un seul Niagara suffit : la couleur vient du code
	}
	if (!System)
	{
		return;
	}
	// DEBUG (force de l'aspiration) : à repasser en Verbose une fois la feature validée
	UE_LOG(LogPlagueTaleGO, Log, TEXT("[Creature] %s : aspiration %s, force %.2f (%s), %d case(s)."), *GetName(),
		bFoundAnything ? TEXT("AVEC détection") : TEXT("à vide"),
		bFoundAnything ? Type->DetectionParticlesFoundStrength : Type->DetectionParticlesEmptyStrength,
		*Type->DetectionParticlesStrengthParameter.ToString(), Zone.Num());

	const FVector Target = GetActorLocation() + FVector(0.f, 0.f, Type->DetectionParticlesTargetHeight);
	const float BaseStrength = bFoundAnything ? Type->DetectionParticlesFoundStrength : Type->DetectionParticlesEmptyStrength;

	// Aspiration arrêtée au joueur (13/12/2026, demande GP) : s'il est dans la zone, les cases de sa ligne plus loin que
	// lui n'ont aucun effet. Visuel seul : Detect a déjà sa propre zone complète. Les cases de la zone sont sur 3 lignes
	// droites depuis Center : même ligne que le joueur = mêmes signes de décalage en X et en Y
	TArray<ABoardNode*> VisualZone = Zone;
	if (FX.bStopAtPlayer && Center && PlayerNode && Zone.Contains(PlayerNode))
	{
		const FIntPoint ToPlayer = PlayerNode->GetGridCoord() - Center->GetGridCoord();
		const int32 PlayerDistance = FMath::Abs(ToPlayer.X) + FMath::Abs(ToPlayer.Y);
		VisualZone.RemoveAll([&](const ABoardNode* Node)
		{
			if (!Node)
			{
				return false;
			}
			const FIntPoint ToNode = Node->GetGridCoord() - Center->GetGridCoord();
			const bool bSameLine = FMath::Sign(ToNode.X) == FMath::Sign(ToPlayer.X) && FMath::Sign(ToNode.Y) == FMath::Sign(ToPlayer.Y);
			return bSameLine && FMath::Abs(ToNode.X) + FMath::Abs(ToNode.Y) > PlayerDistance;
		});
	}

	// Cases dont la trace est aspirée (lecture seule de la poussière bleue), dans la zone visible seulement
	TArray<ABoardNode*> TraceNodes;
	if (Trail)
	{
		for (const FBlueDustTrace& Trace : Trail->FindTracesIn(VisualZone))
		{
			TraceNodes.AddUnique(Trace.Node.Get());
		}
	}

	// Ligne d'une case = signes de son décalage depuis Center (la zone est faite de 3 lignes droites depuis Center)
	auto LineOf = [Center](const ABoardNode* Node)
	{
		const FIntPoint Offset = Node->GetGridCoord() - Center->GetGridCoord();
		return FIntPoint(FMath::Sign(Offset.X), FMath::Sign(Offset.Y));
	};
	// Elle trouve quelque chose (13/12/2026, demande GP) : l'aspiration ne part que des lignes du joueur et des traces
	if (bFoundAnything && FX.bOnlyFoundDirections && Center)
	{
		TArray<FIntPoint> FoundLines;
		if (PlayerNode && VisualZone.Contains(PlayerNode))
		{
			FoundLines.AddUnique(LineOf(PlayerNode));
		}
		for (const ABoardNode* TraceNode : TraceNodes)   // de la plus récente à la plus ancienne
		{
			if (TraceNode)
			{
				FoundLines.AddUnique(LineOf(TraceNode));
			}
		}
		// Une seule direction (demande GP) : la première = joueur, sinon la trace la plus récente
		if (FX.bSingleDirection && FoundLines.Num() > 1)
		{
			FoundLines.SetNum(1);
		}
		if (FoundLines.Num() > 0)
		{
			VisualZone.RemoveAll([&](const ABoardNode* Node) { return Node && !FoundLines.Contains(LineOf(Node)); });
			// Traces des autres directions : ni décollées, ni pâlies, ni traînées au sol
			TraceNodes.RemoveAll([&](const ABoardNode* Node) { return !VisualZone.Contains(Node); });
		}
	}
	// Détection ratée : grains seulement sur les cases proches (Miss Range)
	if (bMissGrains && FX.MissRange > 0 && Center)
	{
		VisualZone.RemoveAll([&](const ABoardNode* Node)
		{
			if (!Node)
			{
				return false;
			}
			const FIntPoint Offset = Node->GetGridCoord() - Center->GetGridCoord();
			return FMath::Abs(Offset.X) + FMath::Abs(Offset.Y) > FX.MissRange;
		});
	}

	// Oublie les effets déjà finis (détruits seuls : bAutoDestroy)
	DetectionEffects.RemoveAll([](const TWeakObjectPtr<UNiagaraComponent>& Effect) { return !Effect.IsValid(); });

	// Un effet d'aspiration : Strength = force envoyée, StreamAmount = courants (rubans) du Niagara (0 = aucun),
	// Scale = échelle du composant (Shape Location du Niagara l'applique : zone d'apparition plus petite)
	auto SpawnEffect = [&](const FVector& Location, float Strength, float StreamAmount, float Scale)
	{
		// Créé sans démarrer : la cible et la couleur doivent être connues avant la première image de l'effet
		UNiagaraComponent* Effect = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			this, System, Location, FRotator::ZeroRotator, FVector(Scale),
			/*bAutoDestroy*/ true, /*bAutoActivate*/ false);
		if (!Effect)
		{
			return;
		}
		Effect->SetVariablePosition(Type->DetectionParticlesTargetParameter, Target);
		// Sans effet si le Niagara ne déclare pas ce paramètre User : il garde alors sa propre couleur
		if (!Type->DetectionParticlesColorParameter.IsNone())
		{
			Effect->SetVariableLinearColor(Type->DetectionParticlesColorParameter, Color);
		}
		// Force de l'aspiration (demande GP, 11/12/2026) : beaucoup plus forte si elle trouve quelque chose,
		// un peu plus faible sinon. Le Niagara multiplie sa quantité (et sa vitesse) de particules par cette valeur
		if (!Type->DetectionParticlesStrengthParameter.IsNone())
		{
			Effect->SetVariableFloat(Type->DetectionParticlesStrengthParameter, Strength);
		}
		// Rythme en inspirations et courants (13/12/2026) : paramètres User de NS_CreatureDetectionBreath, noms fixes
		// (ignorés par un Niagara qui ne les déclare pas)
		Effect->SetVariableFloat(TEXT("PulseInterval"), FMath::Max(FX.PulseInterval, 0.2f));
		Effect->SetVariableFloat(TEXT("StreamAmount"), StreamAmount);
		// Gros tremblement seulement si le joueur et/ou sa trace se font aspirer (demande GP, 11/12/2026) :
		// une aspiration qui ne trouve rien n'est pas comptée. Compté avant Activate : un effet vide pourrait finir tout de suite
		if (bFoundAnything)
		{
			Effect->OnSystemFinished.AddUniqueDynamic(this, &ACreaturePawn::HandleDetectionEffectFinished);
			++ActiveDetectionEffects;
		}
		DetectionEffects.Add(Effect);   // coupé à la fin du tour du joueur (StopAspirationsAtTurnEnd)
		Effect->Activate();
	};

	for (const ABoardNode* Node : VisualZone)
	{
		if (!Node)
		{
			continue;
		}
		// Quand elle trouve quelque chose (13/12/2026) : les grains viennent surtout de ce qu'elle prend. Les cases sans
		// trace ni joueur gardent la couleur mais sont plus faibles, et seules les autres lancent des courants
		const bool bHoldsSomething = Node == PlayerNode || TraceNodes.Contains(Node);
		const float Strength = (bFoundAnything && !bHoldsSomething) ? BaseStrength * FX.BareCellStrengthScale : BaseStrength;
		FVector Location = Node->GetActorLocation();
		float Scale = 1.f;
		// Case du joueur attrapé (13/12/2026, demande GP) : l'effet part un peu devant lui, côté Créature, dans une zone
		// resserrée : l'aspiration va jusqu'à lui sans le traverser
		if (bFoundAnything && Node == PlayerNode)
		{
			Location = GetPlayerStopLocation(PlayerNode);
			Scale = FMath::Clamp(FX.PlayerCellSpread, 0.05f, 1.f);
		}
		SpawnEffect(Location, Strength, bHoldsSomething ? 1.f : 0.f, Scale);
	}

	// La trace se décolle (13/12/2026) : des effets resserrés le long de chaque trace aspirée, partis de la poussière
	// elle-même (segment affiché, lu par l'API de la poussière bleue)
	if (bFoundAnything && FX.bTracePeel && Trail)
	{
		const int32 PerTrace = FMath::Clamp(FX.TracePeelEffectsPerTrace, 1, 8);
		for (ABoardNode* TraceNode : TraceNodes)
		{
			FVector SegmentStart = TraceNode ? TraceNode->GetActorLocation() : FVector::ZeroVector;
			FVector SegmentEnd = SegmentStart;
			if (!TraceNode || !Trail->GetTraceSegment(TraceNode, SegmentStart, SegmentEnd))
			{
				continue;
			}
			for (int32 Index = 0; Index < PerTrace; ++Index)
			{
				const float Alpha = (Index + 0.5f) / PerTrace;
				SpawnEffect(FMath::Lerp(SegmentStart, SegmentEnd, Alpha), BaseStrength * FX.TracePeelStrengthScale, 0.f,
					FMath::Clamp(FX.TracePeelSpread, 0.05f, 1.f));
			}
		}
	}

	// Gueule qui avale, air qui se trouble, traînées au sol, lumières, trace qui pâlit (arrêtés par UpdateDustShake
	// à la fin de l'aspiration)
	if (bFoundAnything && AspirationFX && ActiveDetectionEffects > 0)
	{
		// Distorsion (13/12/2026, retours GP) : sur la (ou les, sans Single Direction) direction aspirée, de la case de
		// départ côté Créature jusqu'à la cible touchée, jamais au-delà. Cible = le joueur (point d'arrêt devant lui),
		// sinon la trace la plus proche de cette ligne. Dans l'ordre depuis la Créature (Haze Max Sources garde le début)
		TArray<FVector> HazeSources;
		if (Center)
		{
			auto DistanceOf = [Center](const ABoardNode* Node)
			{
				const FIntPoint Offset = Node->GetGridCoord() - Center->GetGridCoord();
				return FMath::Abs(Offset.X) + FMath::Abs(Offset.Y);
			};
			TMap<FIntPoint, const ABoardNode*> TargetOfLine;
			for (const ABoardNode* TraceNode : TraceNodes)
			{
				if (!TraceNode)
				{
					continue;
				}
				const ABoardNode** Current = TargetOfLine.Find(LineOf(TraceNode));
				if (!Current || DistanceOf(TraceNode) < DistanceOf(*Current))
				{
					TargetOfLine.Add(LineOf(TraceNode), TraceNode);
				}
			}
			if (PlayerNode && VisualZone.Contains(PlayerNode))
			{
				TargetOfLine.Add(LineOf(PlayerNode), PlayerNode);   // le joueur passe avant les traces de sa ligne
			}
			for (const TPair<FIntPoint, const ABoardNode*>& Pair : TargetOfLine)
			{
				const int32 TargetDistance = DistanceOf(Pair.Value);
				TArray<const ABoardNode*> Before;   // cases de la ligne entre la Créature et la cible
				for (const ABoardNode* Node : VisualZone)
				{
					if (Node && LineOf(Node) == Pair.Key && DistanceOf(Node) < TargetDistance)
					{
						Before.Add(Node);
					}
				}
				Before.Sort([&DistanceOf](const ABoardNode& A, const ABoardNode& B) { return DistanceOf(&A) < DistanceOf(&B); });
				for (const ABoardNode* Node : Before)
				{
					HazeSources.Add(Node->GetActorLocation());
				}
				HazeSources.Add(Pair.Value == PlayerNode ? GetPlayerStopLocation(PlayerNode) : Pair.Value->GetActorLocation());
			}
		}
		AspirationFX->StartDetectionFX(VisualZone, TraceNodes, Target, HazeSources);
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
	// Le joueur penche vers elle exactement pendant le gros tremblement : même condition, mêmes moments d'appel
	UpdatePlayerLean();
	// Effets de lisibilité de l'aspiration (gueule, air, lumières, trace pâlie) : aussi longtemps que le gros tremblement
	if (AspirationFX && !(ActiveDetectionEffects > 0 && IsActive()))
	{
		AspirationFX->StopDetectionFX();
	}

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

void ACreaturePawn::UpdatePlayerLean()
{
	// Force voulue, de la plus forte à la plus faible (13/12/2026, demande GP : aussi en poursuite et en pré-aspiration,
	// beaucoup moins fort que pendant l'aspiration)
	const UCreatureEntityType* Type = GetCreatureType();
	float Strength = 0.f;
	const UWorld* TimerWorld = GetWorld();
	if (Type && Type->bPlayerAspirationLean && IsActive() && !IsActorBeingDestroyed() && HasActorBegunPlay())
	{
		if (ActiveDetectionEffects > 0)
		{
			Strength = 1.f;
		}
		else if (Mode == ECreatureMode::Chase)
		{
			Strength = Type->ChaseLeanStrength;
		}
		else if (TimerWorld && TimerWorld->GetTimerManager().IsTimerActive(InhaleAspirationTimer))
		{
			Strength = Type->InhaleLeanStrength;
		}
	}
	if (FMath::IsNearlyEqual(Strength, RequestedPlayerLean))
	{
		return;
	}
	RequestedPlayerLean = Strength;

	const UWorld* World = GetWorld();
	const UGameFlowSubsystem* GameFlow = World ? World->GetSubsystem<UGameFlowSubsystem>() : nullptr;
	APlayerPawn* Player = GameFlow ? GameFlow->GetPlayerPawn() : nullptr;
	if (!Player)
	{
		return;
	}
	if (Strength > 0.f)
	{
		Player->StartAspirationLean(this, Strength);   // le joueur glisse vers la nouvelle force
	}
	else
	{
		Player->StopAspirationLean(this);
	}
}

void ACreaturePawn::PlayDetectionHitStop()
{
	const UCreatureEntityType* Type = GetCreatureType();
	UWorld* World = GetWorld();
	if (!Type || !Type->bDetectionHitStop || !World)
	{
		return;
	}
	// Ralentit tout le jeu (temps global) : particules, caméra, vague, pions. La durée du timer est comptée en temps
	// ralenti, d'où Durée réelle × Dilatation
	const float Dilation = FMath::Clamp(Type->DetectionHitStopTimeDilation, 0.01f, 1.f);
	UGameplayStatics::SetGlobalTimeDilation(this, Dilation);
	bHitStopActive = true;
	World->GetTimerManager().SetTimer(HitStopTimer, this, &ACreaturePawn::EndDetectionHitStop,
		FMath::Max(Type->DetectionHitStopDuration * Dilation, 0.001f), /*bLoop*/ false);
}

void ACreaturePawn::EndDetectionHitStop()
{
	if (!bHitStopActive)
	{
		return;
	}
	bHitStopActive = false;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HitStopTimer);
	}
	UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
}

void ACreaturePawn::FinishTurn()
{
	if (!bTakingTurn)
	{
		return;
	}
	bTakingTurn = false;
	StepsLeft = 0;
	// Fin de son tour en poursuite : les liens de son prochain tour passent au rouge, les suivants restent orangés
	if (Mode == ECreatureMode::Chase)
	{
		RefreshPathLinks();
	}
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

void ACreaturePawn::UpdateChaseVignette()
{
	// Demande GP (11/12/2026) : vignette de poussière UNIQUEMENT pendant la poursuite (Chase), effacée dès qu'elle s'arrête
	const UCreatureEntityType* Type = GetCreatureType();
	const bool bWanted = Type && Type->bShowChaseVignette && IsActive() && Mode == ECreatureMode::Chase
		&& !IsActorBeingDestroyed();
	if (bWanted == bChaseVignetteOn)
	{
		return;
	}

	const UWorld* World = GetWorld();
	const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
	ABoardCameraRig* Rig = Controller ? Cast<ABoardCameraRig>(Controller->GetViewTarget()) : nullptr;
	if (!Rig)
	{
		bChaseVignetteOn = false;
		return;
	}

	bChaseVignetteOn = bWanted;
	if (bWanted)
	{
		// Demande GP (12/12/2026) : la vignette montre la poussière du joueur aspirée par la Créature, donc ses grains
		// filent à l'écran du joueur vers elle (Créature à droite du joueur = grains vers la droite). Le rig relit les deux
		// positions à chaque image : la direction suit la poursuite
		const UGameFlowSubsystem* GameFlow = World->GetSubsystem<UGameFlowSubsystem>();
		APlayerPawn* Player = GameFlow ? GameFlow->GetPlayerPawn() : nullptr;
		Rig->StartVignette(this, Type->ChaseVignette, Player, this);
	}
	else
	{
		Rig->StopVignette(this);
	}
}

void ACreaturePawn::UpdateChaseAspiration()
{
	// Demande GP (11/12/2026) : petite aspiration pendant toute la poursuite, arrêtée uniquement quand elle n'est plus en Chase
	const UCreatureEntityType* Type = GetCreatureType();
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const bool bWanted = Type && Type->bChaseAspiration && IsActive() && Mode == ECreatureMode::Chase
		&& !IsActorBeingDestroyed() && HasActorBegunPlay();
	FTimerManager& Timers = World->GetTimerManager();
	const bool bRunning = Timers.IsTimerActive(ChaseAspirationTimer);
	if (bWanted == bRunning)
	{
		return;
	}

	if (bWanted)
	{
		// Boucle : une salve tout de suite, puis toutes les ChaseAspirationInterval secondes
		// Intervalle propre à la poursuite depuis le 13/12/2026 (Aspiration FX > Chase Interval, bien plus court ; demande GP).
		// Chase Aspiration Interval reste celui de la mini-aspiration blanche du tour d'alerte
		Timers.SetTimer(ChaseAspirationTimer, this, &ACreaturePawn::PlayChaseAspirationBurst,
			FMath::Max(Type->AspirationFX.ChaseInterval, 0.1f), /*bLoop*/ true, /*FirstDelay*/ 0.f);
		return;
	}

	// Fin de la poursuite : plus de salves, et les particules en vol s'arrêtent d'émettre
	Timers.ClearTimer(ChaseAspirationTimer);
	DeactivateMiniAspiration(ChaseAspirationEffects);
}

void ACreaturePawn::PlayChaseAspirationBurst()
{
	const UCreatureEntityType* Type = GetCreatureType();
	if (!Type || !IsActive() || Mode != ECreatureMode::Chase)
	{
		return;
	}
	// Bleu de la trace du joueur (demande GP, 12/12/2026 ; avant : gris de l'aspiration à vide).
	// Version minimale de la vraie aspiration (13/12/2026, demande GP) : même Niagara que la détection
	UNiagaraSystem* ChaseSystem = Type->AspirationFX.ChaseParticles ? Type->AspirationFX.ChaseParticles.Get()
		: Type->DetectionParticlesFound.Get();
	SpawnMiniAspiration(Type->ChaseAspirationColor, ChaseAspirationEffects, ChaseSystem, /*bChase*/ true);
	// Petit scintillement à la gueule quand les grains arrivent (13/12/2026)
	if (AspirationFX)
	{
		AspirationFX->ScheduleChaseFlash();
	}
}

void ACreaturePawn::SetInhaleAspiration(bool bOn)
{
	// Demande GP (13/12/2026) : pendant le tour d'alerte, la même petite aspiration que la poursuite, mais blanche
	const UCreatureEntityType* Type = GetCreatureType();
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const bool bWanted = bOn && Type && Type->bInhaleAspiration && IsActive() && !IsActorBeingDestroyed() && HasActorBegunPlay();
	FTimerManager& Timers = World->GetTimerManager();
	if (bWanted == Timers.IsTimerActive(InhaleAspirationTimer))
	{
		return;
	}

	if (bWanted)
	{
		// Même rythme que la poursuite : une salve tout de suite, puis toutes les ChaseAspirationInterval secondes
		Timers.SetTimer(InhaleAspirationTimer, this, &ACreaturePawn::PlayInhaleAspirationBurst,
			FMath::Max(Type->ChaseAspirationInterval, 0.1f), /*bLoop*/ true, /*FirstDelay*/ 0.f);
		UpdatePlayerLean();   // le joueur penche un peu vers elle (InhaleLeanStrength)
		return;
	}

	// La détection commence (ou elle meurt) : plus de salves blanches, la grande aspiration prend le relais
	Timers.ClearTimer(InhaleAspirationTimer);
	DeactivateMiniAspiration(InhaleAspirationEffects);
	UpdatePlayerLean();
}

void ACreaturePawn::PlayInhaleAspirationBurst()
{
	const UCreatureEntityType* Type = GetCreatureType();
	if (!Type || !IsActive())
	{
		return;
	}
	// Fils blancs, lents et réguliers (13/12/2026) : Niagara propre au tour d'alerte. Vide = NS_CreatureInhaleThreads
	// chargé par son chemin ; absent = celui des petites aspirations (nullptr)
	UNiagaraSystem* Threads = Type->AspirationFX.InhaleParticles ? Type->AspirationFX.InhaleParticles.Get()
		: LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/NS_CreatureInhaleThreads.NS_CreatureInhaleThreads"), nullptr, LOAD_NoWarn);
	SpawnMiniAspiration(Type->InhaleAspirationColor, InhaleAspirationEffects, Threads);
}

void ACreaturePawn::DeactivateMiniAspiration(TArray<TWeakObjectPtr<UNiagaraComponent>>& Effects)
{
	for (const TWeakObjectPtr<UNiagaraComponent>& Effect : Effects)
	{
		if (Effect.IsValid())
		{
			Effect->Deactivate();
		}
	}
	Effects.Reset();
}

FVector ACreaturePawn::GetPlayerStopLocation(const ABoardNode* PlayerNode) const
{
	if (!PlayerNode)
	{
		return GetActorLocation();
	}
	const UCreatureEntityType* Type = GetCreatureType();
	FVector Location = PlayerNode->GetActorLocation();
	const FVector ToCreature = (GetActorLocation() - Location) * FVector(1.f, 1.f, 0.f);
	const float Distance = ToCreature.Size();
	if (Type && Distance > KINDA_SMALL_NUMBER)
	{
		// Plafonné à 90 % de la distance : jamais derrière la tête
		Location += ToCreature / Distance * FMath::Min(Type->AspirationFX.PlayerStopDistance, Distance * 0.9f);
	}
	return Location;
}

void ACreaturePawn::SpawnMiniAspiration(const FLinearColor& Color, TArray<TWeakObjectPtr<UNiagaraComponent>>& Effects,
	UNiagaraSystem* SystemOverride, bool bChase)
{
	const UCreatureEntityType* Type = GetCreatureType();
	const UBoardSubsystem* Board = GetBoardSubsystem();
	ABoardNode* Head = GetCurrentNode();
	if (!Type || !Board || !Head)
	{
		return;
	}
	// Niagara propre aux petites aspirations (13/12/2026 : la vraie détection a maintenant le sien, plus marqué).
	// Vide = NS_CreatureBreath chargé par son chemin (LOAD_NoWarn : pas d'avertissement s'il n'existe pas), sinon
	// celui de l'aspiration à vide, sinon celui de la détection. La couleur et la force viennent du code
	UNiagaraSystem* System = SystemOverride ? SystemOverride
		: Type->MiniAspirationParticles ? Type->MiniAspirationParticles.Get()
		: LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/NS_CreatureBreath.NS_CreatureBreath"), nullptr, LOAD_NoWarn);
	if (!System)
	{
		System = Type->DetectionParticlesEmpty ? Type->DetectionParticlesEmpty.Get() : Type->DetectionParticlesFound.Get();
	}
	if (!System)
	{
		return;
	}

	TArray<ABoardNode*> Zone;
	const ABoardNode* ReachedPlayer = nullptr;
	if (bChase)
	{
		// Poursuite (13/12/2026, demande GP) : une seule direction, celle du chemin vers le joueur : les Chase Range
		// prochaines cases de ChasePath (2), arrêt sur le joueur s'il est l'une d'elles. Sans chemin : tout droit devant
		const UWorld* World = GetWorld();
		const UGameFlowSubsystem* GameFlow = World ? World->GetSubsystem<UGameFlowSubsystem>() : nullptr;
		const APlayerPawn* Player = GameFlow ? GameFlow->GetPlayerPawn() : nullptr;
		const ABoardNode* PlayerNode = Player ? Player->GetCurrentNode() : nullptr;
		const int32 Range = FMath::Max(Type->AspirationFX.ChaseRange, 1);

		TArray<ABoardNode*> Ahead;
		const int32 HeadIndex = ChasePath.IndexOfByKey(Head);
		for (int32 Index = (HeadIndex == INDEX_NONE) ? 0 : HeadIndex + 1; Index < ChasePath.Num() && Ahead.Num() < Range; ++Index)
		{
			if (ChasePath[Index] && ChasePath[Index] != Head)
			{
				Ahead.Add(ChasePath[Index]);
			}
		}
		if (Ahead.Num() == 0)
		{
			Ahead = Board->GetNodesInDirection(Head, Facing, Range, Type->bDetectionStopsAtGap);
		}
		for (ABoardNode* Node : Ahead)
		{
			Zone.Add(Node);
			if (Node && Node == PlayerNode)
			{
				ReachedPlayer = PlayerNode;   // rien au-delà du joueur
				break;
			}
		}
	}
	else
	{
		// Zone plus courte que la détection : devant, à droite, à gauche de la tête, ChaseAspirationRange cases
		for (const EBoardDirection Direction : { Facing, BoardDirection::TurnRight(Facing), BoardDirection::TurnLeft(Facing) })
		{
			Zone.Append(Board->GetNodesInDirection(Head, Direction, Type->ChaseAspirationRange, Type->bDetectionStopsAtGap));
		}
	}

	// Oublie les effets déjà finis (détruits seuls : bAutoDestroy)
	Effects.RemoveAll([](const TWeakObjectPtr<UNiagaraComponent>& Effect) { return !Effect.IsValid(); });

	// La tête bouge pendant ses pas : cible recalculée à chaque salve
	const FVector Target = GetActorLocation() + FVector(0.f, 0.f, Type->DetectionParticlesTargetHeight);
	// Plusieurs effets par case (demande GP, 12/12/2026) : plus de particules sans augmenter la force, qui rend aussi
	// l'aspiration plus violente dans le Niagara. Chaque copie tire ses propres valeurs au hasard
	const int32 Copies = bChase ? FMath::Max(Type->AspirationFX.ChaseEffectsPerCell, 1) : FMath::Max(Type->ChaseAspirationEffectsPerCell, 1);
	// Poursuite : une bouffée = une seule inspiration, puis l'effet cesse d'émettre (à-coups, 13/12/2026)
	const float PuffDuration = FMath::Max(Type->AspirationFX.ChasePuffDuration, 0.1f);
	// Plus condensée vers elle (demande GP, 13/12/2026) : chaque effet part d'entre la case et la tête (SpawnPull),
	// et sa zone d'apparition est réduite par l'échelle du composant (Shape Location applique l'échelle du propriétaire)
	const float SpawnPull = FMath::Clamp(Type->ChaseAspirationSpawnPull, 0.f, 0.9f);
	const FVector SpawnScale(FMath::Clamp(Type->ChaseAspirationSpread, 0.05f, 1.f));
	for (const ABoardNode* Node : Zone)
	{
		if (!Node)
		{
			continue;
		}
		FVector SpawnLocation = FMath::Lerp(Node->GetActorLocation(), GetActorLocation(), SpawnPull);
		FVector EffectScale = SpawnScale;
		if (Node == ReachedPlayer)
		{
			// Jusqu'au joueur, sans le traverser : départ devant lui, zone resserrée
			SpawnLocation = GetPlayerStopLocation(ReachedPlayer);
			EffectScale = FVector(FMath::Min(SpawnScale.X, FMath::Clamp(Type->AspirationFX.PlayerCellSpread, 0.05f, 1.f)));
		}
		for (int32 Copy = 0; Copy < Copies; ++Copy)
		{
			UNiagaraComponent* Effect = nullptr;
			if (bChase && GetRootComponent())
			{
				// Poursuite (13/12/2026, demande GP) : accroché à la Créature (KeepWorldPosition garde le décalage) : le point
				// d'apparition avance avec elle. Échelle absolue : la taille de la zone d'apparition reste EffectScale
				Effect = UNiagaraFunctionLibrary::SpawnSystemAttached(System, GetRootComponent(), NAME_None, SpawnLocation,
					FRotator::ZeroRotator, EAttachLocation::KeepWorldPosition, /*bAutoDestroy*/ true, /*bAutoActivate*/ false);
				if (Effect)
				{
					Effect->SetUsingAbsoluteScale(true);
					Effect->SetWorldScale3D(EffectScale);
				}
			}
			else
			{
				Effect = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
					this, System, SpawnLocation, FRotator::ZeroRotator, EffectScale,
					/*bAutoDestroy*/ true, /*bAutoActivate*/ false);
			}
			if (!Effect)
			{
				continue;
			}
			Effect->SetVariablePosition(Type->DetectionParticlesTargetParameter, Target);
			// Les particules (espace monde) visent la gueule où qu'elle soit : cible mise à jour à chaque image
			if (bChase && AspirationFX)
			{
				AspirationFX->FollowMouth(Effect, Type->DetectionParticlesTargetParameter);
			}
			if (!Type->DetectionParticlesColorParameter.IsNone())
			{
				Effect->SetVariableLinearColor(Type->DetectionParticlesColorParameter, Color);
			}
			if (!Type->DetectionParticlesStrengthParameter.IsNone())
			{
				Effect->SetVariableFloat(Type->DetectionParticlesStrengthParameter, Type->ChaseAspirationStrength);
			}
			// Même rythme d'inspirations que la détection, jamais de courants (ignorés par un Niagara qui ne les déclare pas)
			Effect->SetVariableFloat(TEXT("PulseInterval"), bChase ? PuffDuration : FMath::Max(Type->AspirationFX.PulseInterval, 0.2f));
			Effect->SetVariableFloat(TEXT("StreamAmount"), 0.f);
			// Pas compté dans ActiveDetectionEffects : ni gros tremblement de la poussière, ni zoom de l'aspiration
			Effect->Activate();
			Effects.Add(Effect);
			if (bChase)
			{
				// Fin de la bouffée : plus de nouvelles particules, celles en vol finissent leur trajet (puis bAutoDestroy).
				// Timer sans handle gardé : lambda liée à cette Créature (ignorée si elle est détruite)
				const TWeakObjectPtr<UNiagaraComponent> Puff = Effect;
				FTimerHandle PuffTimer;
				GetWorldTimerManager().SetTimer(PuffTimer, FTimerDelegate::CreateWeakLambda(this, [Puff]()
				{
					if (Puff.IsValid())
					{
						Puff->Deactivate();
					}
				}), PuffDuration, /*bLoop*/ false);
			}
		}
	}
}

void ACreaturePawn::UpdateChasePlayerDust()
{
	// Demande GP (12/12/2026) : pendant toute la poursuite, de la poussière bleue s'échappe du joueur et se fait
	// aspirer vers la Créature. Arrêtée uniquement quand elle n'est plus en Chase (mort, destruction)
	const UCreatureEntityType* Type = GetCreatureType();
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const bool bWanted = Type && Type->bChasePlayerDust && IsActive() && Mode == ECreatureMode::Chase
		&& !IsActorBeingDestroyed() && HasActorBegunPlay();
	FTimerManager& Timers = World->GetTimerManager();
	const bool bRunning = Timers.IsTimerActive(ChasePlayerDustTimer);
	if (bWanted == bRunning)
	{
		return;
	}

	if (bWanted)
	{
		// Une salve tout de suite, puis une toutes les Chase Player Dust Interval
		Timers.SetTimer(ChasePlayerDustTimer, this, &ACreaturePawn::PlayChasePlayerDustBurst,
			FMath::Max(Type->ChasePlayerDustInterval, 0.03f), /*bLoop*/ true, /*FirstDelay*/ 0.f);
		return;
	}

	// Fin de la poursuite : plus de traînées, celles en vol s'effacent en fondu
	Timers.ClearTimer(ChasePlayerDustTimer);
	for (const TWeakObjectPtr<AChaseDustWisp>& Wisp : ChasePlayerDustWisps)
	{
		if (Wisp.IsValid())
		{
			Wisp->Dissipate();
		}
	}
	ChasePlayerDustWisps.Reset();
}

void ACreaturePawn::PlayChasePlayerDustBurst()
{
	const UCreatureEntityType* Type = GetCreatureType();
	if (!Type || !IsActive() || Mode != ECreatureMode::Chase)
	{
		return;
	}
	UWorld* World = GetWorld();
	const UGameFlowSubsystem* GameFlow = World ? World->GetSubsystem<UGameFlowSubsystem>() : nullptr;
	const APlayerPawn* Player = GameFlow ? GameFlow->GetPlayerPawn() : nullptr;
	// Niagara de la trace (NS_BlueDust ou une copie) : sans lui, pas d'effet
	UNiagaraSystem* System = Type->ChasePlayerDustParticles.Get();
	if (!Player || !System)
	{
		return;
	}
	ChasePlayerDustWisps.RemoveAll([](const TWeakObjectPtr<AChaseDustWisp>& Item) { return !Item.IsValid(); });

	// Lance une traînée le long d'un chemin (pas compté dans ActiveDetectionEffects : ni gros tremblement, ni zoom)
	auto LaunchWisp = [&](const TArray<FVector>& Points, const FChaseDustWispMotion& Motion)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AChaseDustWisp* Wisp = World->SpawnActor<AChaseDustWisp>(AChaseDustWisp::StaticClass(), FTransform(Points[0]), Params);
		if (Wisp)
		{
			Wisp->Launch(System, Type, Points, this, Motion);
			ChasePlayerDustWisps.Add(Wisp);
		}
	};

	// 1) Depuis le joueur : la poussière émane de son corps (point au hasard autour de lui, position actuelle : l'effet
	//    le suit) et part vers la Créature de case en case, à vitesse constante (pas d'effet d'aspiration)
	FChaseDustWispMotion PlayerMotion;
	PlayerMotion.Speed = Type->ChasePlayerDustSpeed;
	PlayerMotion.Acceleration = 1.f;
	PlayerMotion.MaxDistance = Type->ChasePlayerDustTravel;
	PlayerMotion.Density = Type->ChaseDustDensity;   // mêmes grains que la poussière au sol
	PlayerMotion.Size = Type->ChaseDustSize;
	const FVector2D Offset = FMath::RandPointInCircle(Type->ChasePlayerDustStartRadius);
	const FVector PlayerStart = Player->GetActorLocation() + FVector(Offset.X, Offset.Y, Type->ChasePlayerDustHeight);
	LaunchWisp(BuildChaseDustPath(Player->GetCurrentNode(), PlayerStart, Type->ChasePlayerDustHeight), PlayerMotion);

	// 2) Depuis la poussière au sol : chaque trace a une chance de lâcher une traînée ASPIRÉE jusqu'à la tête
	//    (lente au départ, happée en arrivant).
	//    Lecture seule des traces (invariant 11) : elles ne sont pas modifiées
	const UBlueDustTrailComponent* Trail = GetPlayerTrail();
	if (!Type->bChaseTrailDust || !Trail)
	{
		return;
	}
	FChaseDustWispMotion TrailMotion;
	TrailMotion.FlightTime = Type->ChaseTrailDustFlightTime;
	const float TraceChance = Type->ChaseTrailDustChance;
	TrailMotion.Acceleration = Type->ChaseTrailDustAcceleration;
	TrailMotion.Density = Type->ChaseDustDensity;
	TrailMotion.Size = Type->ChaseDustSize;
	for (const FBlueDustTrace& Trace : Trail->GetTraces())
	{
		ABoardNode* Node = Trace.Node;
		if (!Node || FMath::FRand() >= TraceChance)
		{
			continue;
		}
		// Point au hasard sur le segment de la trace (case → case d'où le joueur est reparti), au ras du sol
		FVector Start = Node->GetActorLocation();
		if (const ABoardNode* Exit = Trace.ExitNode)
		{
			Start = FMath::Lerp(Start, Exit->GetActorLocation(), FMath::FRand());
		}
		Start.Z = Node->GetSurfaceZ() + Type->ChaseTrailDustHeight;
		LaunchWisp(BuildChaseDustPath(Node, Start, Type->ChaseTrailDustHeight), TrailMotion);
	}
}

TArray<FVector> ACreaturePawn::BuildChaseDustPath(ABoardNode* From, const FVector& Start, float Height) const
{
	// Chemin de cases du départ à la tête, comme la poursuite (liens, cases bloquées) : la poussière suit les liens
	// au lieu de couper tout droit. Le dernier point (case de la tête) est remplacé par la tête par AChaseDustWisp
	TArray<FVector> Points;
	Points.Add(Start);
	const UBoardSubsystem* Board = GetBoardSubsystem();
	ABoardNode* HeadNode = GetCurrentNode();
	if (Board && From && HeadNode)
	{
		for (const ABoardNode* Node : Board->FindPathAStar(From, HeadNode, /*bAvoidOccupied*/ false))
		{
			if (Node)
			{
				FVector Point = Node->GetActorLocation();
				Point.Z = Node->GetSurfaceZ() + Height;
				Points.Add(Point);
			}
		}
	}
	// Pas de chemin (même case, case isolée) : tout droit vers la tête
	if (Points.Num() < 2)
	{
		Points.Add(GetActorLocation());
	}
	return Points;
}

void ACreaturePawn::UpdateChaseCameraImpact()
{
	// Même moments que le tremblement (passage en Chase, mort, destruction) : la vignette et la petite aspiration suivent
	UpdateChaseVignette();
	UpdateChaseAspiration();
	UpdateChasePlayerDust();
	UpdatePlayerMark();
	UpdatePlayerGhost();
	// Poussière légère autour de la tête (13/12/2026) : active, ou seulement en poursuite selon le réglage
	if (AspirationFX)
	{
		AspirationFX->UpdateHeadDust(IsActive() && !IsActorBeingDestroyed(), Mode == ECreatureMode::Chase);
	}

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
		if (bDuringDetection)
		{
			// Demande GP (12/12/2026) : l'écran tremble bien plus fort au moment où l'on se fait détecter
			Impact.ShakeAmplitude = Type->ChaseCameraShakeDuringDetection;
		}
		else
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
	// Demande GP (11/12/2026) : rouge = les liens qu'elle va parcourir à son (prochain) tour, rouge orangé = les tours d'après.
	// Pendant son tour : les pas qui lui restent (les liens orangés ne passent pas au rouge en cours de route) ;
	// hors de son tour : sa vitesse de poursuite. FinishTurn rappelle cette fonction : les couleurs glissent d'un tour
	const int32 NowLinkCount = bTakingTurn ? StepsLeft : GetStepsThisTurn();
	PathVisual->ShowChaseLinks(Coords, NowLinkCount);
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
