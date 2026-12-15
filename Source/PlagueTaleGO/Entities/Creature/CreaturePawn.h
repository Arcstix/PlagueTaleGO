// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "PlagueTaleGO/Entities/ABoardPawn.h"
#include "CreatureTypes.h"
#include "PlagueTaleGO/Board/BoardLightReceiver.h"
#include "CreaturePawn.generated.h"

class UCreatureEntityType;
class ACreatureSpawnPoint;
class ABoardNode;
class ACreaturePathVisual;
class AChaseDustWisp;
class UBlueDustTrailComponent;
class UNiagaraComponent;
class UAudioComponent;
class UGameFlowState;
class ABoardCameraRig;
class UCreatureBodyComponent;
class UCreatureAspirationFXComponent;
class UNiagaraSystem;
class USkeletalMeshComponent;
class UMeshComponent;
class APlayerAspirationGhost;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCreatureLifeStateChanged, ACreaturePawn*, Creature, ECreatureLifeState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCreatureTurnFinished, ACreaturePawn*, Creature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCreatureAnimStateChanged, ACreaturePawn*, Creature, ECreatureAnimState, NewState);

/**
 * La Créature (appelée « Worm » ou « Ver » dans les anciens documents).
 * Suit un trajet et détecte : le joueur ou une trace de poussière bleue dans sa zone = poursuite du joueur (Chase),
 * sans fin jusqu'à sa mort (éclairée, spawn neutralisé). Pas de one-shot : seule sa tête sur la case du joueur fait perdre.
 * Joue son tour elle-même (StartTurn), lancée par UEnemyTurnState. Elle ne décide jamais de la défaite :
 * UGameFlowSubsystem::IsPlayerCaught lit sa case.
 */
UCLASS()
class PLAGUETALEGO_API ACreaturePawn : public ABoardPawn, public IBoardLightReceiver
{
	GENERATED_BODY()

public:
	ACreaturePawn();

	// La Créature peut entrer sur la case du joueur : elle l'attrape
	virtual bool CanEnterCellOf(const ABoardPawn* Occupant) const override;
	
	// --- Cycle de vie ---

	// Place la Créature sur sa case de spawn, au début du trajet, et la rend active
	void Spawn();

	// Retire la Créature du plateau (case et corps libérés), puis Waiting ou Gone selon le Data Asset et la raison
	void Remove(ECreatureRemovalReason Reason);

	// Appelé à chaque tour ennemi tant qu'elle attend. Renvoie true si elle vient de réapparaître.
	bool TickRespawn();

	UFUNCTION(BlueprintPure, Category = "Creature")
	ECreatureLifeState GetLifeState() const { return LifeState; }

	UFUNCTION(BlueprintPure, Category = "Creature")
	bool IsActive() const { return LifeState == ECreatureLifeState::Active; }

	// Index dans le trajet de la prochaine case à atteindre (0 = première case après le spawn)
	int32 GetPathIndex() const { return PathIndex; }

	UFUNCTION(BlueprintPure, Category = "Creature")
	ECreatureMode GetMode() const { return Mode; }

	// État d'animation de la tête (Patrol, Detection Preparation, Detection, Chase), pour l'Anim Blueprint
	UFUNCTION(BlueprintPure, Category = "Creature|Animation")
	ECreatureAnimState GetAnimState() const { return AnimState; }

	// Diffusé à chaque changement d'état d'animation (ex. lancer un montage au début de la détection)
	UPROPERTY(BlueprintAssignable, Category = "Creature|Animation")
	FOnCreatureAnimStateChanged OnAnimStateChanged;

	// Appelé par UCreatureAnimInstance à la fin de l'animation de détection :
	// l'état d'animation passe à Chase si la détection a trouvé le joueur ou de la poussière, sinon à Patrol.
	// Purement visuel : la règle (Chase ou Patrol) est déjà décidée. Sans appel, le passage se fait à son tour suivant.
	UFUNCTION(BlueprintCallable, Category = "Creature|Animation")
	void NotifyDetectionAnimationFinished();

	// Son point de spawn a été éclairé : elle meurt tout de suite si elle est sur le plateau,
	// et ne réapparaîtra plus jamais
	void NeutralizeSpawn();

	bool IsSpawnNeutralized() const { return bSpawnNeutralized; }
	
	// UI, sons, effets…
	UPROPERTY(BlueprintAssignable, Category = "Creature")
	FOnCreatureLifeStateChanged OnLifeStateChanged;

	// --- Debug (à retirer quand les tâches 20 et 21 seront faites) ---
	UFUNCTION(CallInEditor, Category = "Creature|Debug")
	void DebugRemoveEndOfPath();

	UFUNCTION(CallInEditor, Category = "Creature|Debug")
	void DebugRemoveByArtefact();

	// Debug : affiche dans le log et dessine sur le plateau la zone de détection depuis la tête (5 s)
	UFUNCTION(CallInEditor, Category = "Creature|Debug")
	void DebugShowDetectionZone();

	UFUNCTION(CallInEditor, Category = "Creature|Debug")
	void DebugHideDetectionZone();
	
	// Réglages de la Créature (Data Asset) ; nullptr si le pion a été créé avec un type qui n'est pas une Créature
	const UCreatureEntityType* GetCreatureType() const;

	// Reçoit le trajet et les points de détection du niveau (UCreaturePlacementSettings), avant BeginPlay
	virtual void ApplyPlacementSettings(const UBoardPlacementSettings* Settings) override;

	const TArray<FIntPoint>& GetPath() const { return Path; }
	bool IsDetectionPoint(FIntPoint Coord) const { return DetectionPoints.Contains(Coord); }

	// Appelé par le GameMode juste après la création du point de spawn
	void SetSpawn(ACreatureSpawnPoint* InSpawnPoint, ABoardNode* InSpawnNode);

	ACreatureSpawnPoint* GetSpawnPoint() const { return SpawnPoint; }
	ABoardNode* GetSpawnNode() const { return SpawnNode; }

	void SetPathVisual(ACreaturePathVisual* InPathVisual) { PathVisual = InPathVisual; }

	// Le mesh qui fait la tête : le Skeletal Mesh s'il a un asset, sinon le Static Mesh de la racine
	UFUNCTION(BlueprintPure, Category = "Creature")
	UMeshComponent* GetHeadMesh() const;
	ACreaturePathVisual* GetPathVisual() const { return PathVisual; }

	// --- Corps : cases quittées, bloquées jusqu'au retrait de la Créature ---

	const TArray<TObjectPtr<ABoardNode>>& GetBodyNodes() const { return BodyNodes; }
	bool IsBodyNode(const ABoardNode* Node) const { return BodyNodes.Contains(Node); }

	// Libère toutes les cases du corps (retrait de la Créature, tâche 9)
	void ClearBody();

	// --- Tour ---

	// Lance le tour de la Créature. OnTurnFinished est diffusé à la fin, parfois immédiatement
	// (Créature retirée, aucun pas possible).
	void StartTurn();

	bool IsTakingTurn() const { return bTakingTurn; }

	// Diffusé quand la Créature a fini tous ses pas du tour
	UPROPERTY(BlueprintAssignable, Category = "Creature")
	FOnCreatureTurnFinished OnTurnFinished;

	// --- Détection ---

	// Direction de la tête : celle de son dernier pas (au spawn : vers la première case du trajet)
	UFUNCTION(BlueprintPure, Category = "Creature")
	EBoardDirection GetFacing() const { return Facing; }

	// Cases de la zone de détection autour de Center, tête tournée vers InFacing :
	// devant, à droite et à gauche (jamais derrière), sans tenir compte des liens
	TArray<ABoardNode*> GetDetectionNodes(const ABoardNode* Center, EBoardDirection InFacing) const;

	// Même chose avec la direction actuelle de la tête
	TArray<ABoardNode*> GetDetectionNodes(const ABoardNode* Center) const { return GetDetectionNodes(Center, Facing); }

	// Case trouvée par la dernière détection (joueur ou trace), nullptr si aucune.
	// Déclenche le Chase, mais n'est pas suivie : en Chase, elle va vers la case actuelle du joueur.
	ABoardNode* GetChaseTarget() const { return ChaseTarget; }

	// Chemin de poursuite actuel (de la prochaine case à celle du joueur), pour un futur visuel
	const TArray<TObjectPtr<ABoardNode>>& GetChasePath() const { return ChasePath; }

	// Éclairée sur sa tête par le LightArtefact : retirée (réapparition selon le Data Asset)
	virtual void OnLitByArtefact(UBoardItem* Item, ABoardNode* Node) override;
	
protected:
	virtual void BeginPlay() override;

	// Copies des réglages du niveau (visibles dans le Details en PIE, pour le débogage)
	UPROPERTY(VisibleInstanceOnly, Category = "Creature")
	TArray<FIntPoint> Path;

	UPROPERTY(VisibleInstanceOnly, Category = "Creature")
	TArray<FIntPoint> DetectionPoints;

	// Point de spawn visible, et sa case (où la Créature réapparaît)
	UPROPERTY(VisibleInstanceOnly, Category = "Creature")
	TObjectPtr<ACreatureSpawnPoint> SpawnPoint;

	UPROPERTY(VisibleInstanceOnly, Category = "Creature")
	TObjectPtr<ABoardNode> SpawnNode;

	UPROPERTY(VisibleInstanceOnly, Category = "Creature")
	TObjectPtr<ACreaturePathVisual> PathVisual;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// Corps visible (spline et piques), réglé par son Style dans le BP
	UPROPERTY(VisibleAnywhere, Category = "Creature")
	TObjectPtr<UCreatureBodyComponent> BodyVisual;

	// Effets de lisibilité des aspirations (éclat de la gueule, distorsion, traînées au sol, lumières, traces pâlies),
	// réglés dans DA_Entity_Creature > Creature|Aspiration (13/12/2026)
	UPROPERTY(VisibleAnywhere, Category = "Creature")
	TObjectPtr<UCreatureAspirationFXComponent> AspirationFX;

	// Tête animée : Skeletal Mesh (et son Anim Blueprint) réglés dans le BP. Attachée à la racine (Mesh),
	// elle suit donc les déplacements et l'orientation de la Créature. Vide = la tête reste le Static Mesh de la racine.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Creature")
	TObjectPtr<USkeletalMeshComponent> HeadSkeletalMesh;

	// Cases du corps, de la plus ancienne à la plus récente
	UPROPERTY(VisibleInstanceOnly, Category = "Creature")
	TArray<TObjectPtr<ABoardNode>> BodyNodes;

	UPROPERTY(VisibleInstanceOnly, Category = "Creature")
	ECreatureLifeState LifeState = ECreatureLifeState::Active;   // créée par le GameMode sur son spawn : active

	UPROPERTY(VisibleInstanceOnly, Category = "Creature")
	ECreatureMode Mode = ECreatureMode::Patrol;

	UPROPERTY(VisibleInstanceOnly, Category = "Creature|Animation")
	ECreatureAnimState AnimState = ECreatureAnimState::Patrol;

	// Change l'état d'animation et diffuse OnAnimStateChanged s'il a changé
	void SetAnimState(ECreatureAnimState NewState);

	// Remet l'état d'animation en accord avec le mode (Patrol, Detecting → Detection Preparation, Chase)
	void SyncAnimStateWithMode();
	
	// Tours ennemis à attendre avant de réapparaître (état Waiting)
	UPROPERTY(VisibleInstanceOnly, Category = "Creature")
	int32 RespawnCountdown = 0;

	UPROPERTY(VisibleInstanceOnly, Category = "Creature")
	int32 PathIndex = 0;

	UPROPERTY(VisibleInstanceOnly, Category = "Creature")
	EBoardDirection Facing = EBoardDirection::North;

	// Tours restants avant la détection (mode Detecting)
	UPROPERTY(VisibleInstanceOnly, Category = "Creature")
	int32 DetectionTurnsLeft = 0;

	// Case autour de laquelle la détection a lieu
	UPROPERTY(VisibleInstanceOnly, Category = "Creature")
	TObjectPtr<ABoardNode> DetectionCenter;

	// Cible de la poursuite, choisie par la détection
	UPROPERTY(VisibleInstanceOnly, Category = "Creature")
	TObjectPtr<ABoardNode> ChaseTarget;

	// Chemin de poursuite : les cases à parcourir, de la prochaine à la case du joueur.
	// Dessiné à la détection, puis seulement prolongé (jamais redessiné, sauf s'il est coupé).
	UPROPERTY(VisibleInstanceOnly, Category = "Creature")
	TArray<TObjectPtr<ABoardNode>> ChasePath;

	UPROPERTY(VisibleInstanceOnly, Category = "Creature")
	bool bChaseTargetIsPlayer = false;

	UPROPERTY(VisibleInstanceOnly, Category = "Creature")
	bool bSpawnNeutralized = false;

	// Nombre de pas autorisés ce tour (tâche 11 : vitesse de Patrol, tâche 14 : vitesse de Chase)
	virtual int32 GetStepsThisTurn() const;

	// Prochaine case du tour, ou nullptr pour s'arrêter (tâches 11 et 14 : trajet ou poursuite)
	virtual ABoardNode* ChooseNextStep() const;

	// Appelé quand un pas est terminé. Renvoie false pour finir le tour tout de suite
	// (point de détection, fin du trajet… tâches 11 et 12).
	virtual bool OnStepFinished(ABoardNode* ReachedNode);

	// Appelé quand ChooseNextStep ne trouve aucune case : en Chase, elle attend sur place le tour suivant
	virtual void OnNoStepAvailable();
	
private:
	// Abonné à UBoardSubsystem::OnPawnMoved : la case quittée devient une case du corps
	UFUNCTION()
	void HandlePawnMoved(ABoardPawn* MovedPawn, ABoardNode* FromNode, ABoardNode* ToNode);

	// Bloque Node : il fait désormais partie du corps
	void AddBodyNode(ABoardNode* Node);

	class UBoardSubsystem* GetBoardSubsystem() const;

	void SetLifeState(ECreatureLifeState NewState);

	void SetMode(ECreatureMode NewMode);

	// Ambiance de chasse demandée tant qu'elle est active et en Chase (boucle partagée entre les Créatures)
	void UpdateChaseLoop();
	bool bChaseLoopRequested = false;

	// Son court 3D sur la Créature, contexte = son type
	void PlaySoundOnSelf(FGameplayTag Event) const;

	// Fait le pas suivant, ou finit le tour
	void ContinueTurn();
	void FinishTurn();

	// Abonné à son propre OnMoveFinished : enchaîne les pas pendant son tour
	UFUNCTION()
	void HandleOwnMoveFinished(ABoardPawn* MovedPawn);

	// Case actuelle du joueur (nullptr s'il n'y a pas de joueur)
	ABoardNode* GetPlayerNode() const;

	// Vrai si le joueur est sur Node
	bool IsPlayerOn(const ABoardNode* Node) const;

	// Facing = direction du pas From → To (si ce sont deux cases voisines)
	void UpdateFacing(FIntPoint From, FIntPoint To);

	// Tourne la tête vers la prochaine case prévue (Patrol : trajet, Chase : chemin dessiné).
	// Ne fait rien en Detecting (la direction d'arrivée oriente la zone) ni s'il n'y a plus de case.
	void FaceNextStep();

	// Passe en mode Detecting sur Center (seulement depuis un point de détection du trajet)
	void StartDetecting(ABoardNode* Center);

	// Chemin le plus court de From à To ; à longueur égale, celui avec le plus de poussière bleue
	TArray<ABoardNode*> FindChaseRoute(ABoardNode* From, ABoardNode* To) const;

	// Remplace ChasePath par Nodes
	void SetChasePath(const TArray<ABoardNode*>& Nodes);

	// Néon rouge du chemin prévu : en poursuite, seulement ce qui reste à parcourir (tête → bout de ChasePath) ;
	// sinon (patrouille, morte) le trajet de patrouille. À rappeler dès que ChasePath, Mode ou l'état de vie changent
	void RefreshPathLinks();

	// Léger tremblement + zoom de la caméra du plateau pendant toute la poursuite (réglages : ChaseCameraImpact
	// du Data Asset) ; arrêtés dès qu'elle n'est plus en Chase. À rappeler quand Mode ou l'état de vie changent
	void UpdateChaseCameraImpact();

	// Vignette de poussière pendant la poursuite (réglages : ChaseVignette du Data Asset). Appelée par UpdateChaseCameraImpact
	void UpdateChaseVignette();
	bool bChaseVignetteOn = false;

	// --- Souffle (12/12/2026, demande GP, feedback seul) ---

	// Caméra du plateau (cible de vue du joueur), ou nullptr
	ABoardCameraRig* GetBoardCameraRig() const;

	// Inspiration : vignette sombre (DetectionInhaleVignette) pendant le tour où la zone de détection clignote.
	// Allumée par ShowUpcomingDetectionZone, éteinte par HideUpcomingDetectionZone et EndPlay
	void SetInhaleVignette(bool bOn);
	bool bInhaleVignetteOn = false;

	// Signe de danger au-dessus du trou (13/12/2026, demande GP) : affiché quand elle attend et réapparaîtra au prochain
	// tour ennemi (Waiting, RespawnCountdown == 0), caché sinon. Appelée par TickRespawn, SetLifeState et EndPlay
	void UpdateSpawnWarning();

	// Vague plein écran au moment de la détection (bleue si elle trouve le joueur ou une trace, grise sinon)
	void PlayDetectionWave(bool bFoundAnything);

	// Joueur marqué : points bleus sur son corps. Bouffée quand la détection l'attrape (bBurst), puis faible pendant la
	// poursuite ; arrêté dès qu'elle n'est plus en Chase. Rappelée par UpdateChaseCameraImpact
	void UpdatePlayerMark(bool bBurst = false);
	void HandlePlayerMarkBurstEnd();
	TWeakObjectPtr<UNiagaraComponent> PlayerMarkEffect;
	FTimerHandle PlayerMarkBurstTimer;

	// Double du joueur aspiré (13/12/2026) : copie translucide collée au joueur pendant toute la poursuite, avec des
	// secousses brèves vers la Créature. PlayPlayerGhost : quand la détection trouve le joueur ou une trace
	// (FinishDetecting) ; crée le double, ou relance une secousse s'il existe déjà. UpdatePlayerGhost : l'efface dès
	// qu'elle n'est plus en Chase (rappelée par UpdateChaseCameraImpact)
	void PlayPlayerGhost();
	void UpdatePlayerGhost();
	TWeakObjectPtr<APlayerAspirationGhost> PlayerGhostActor;

	// Effet caméra demandé au rig en ce moment, et s'il l'a été avec le zoom de l'aspiration
	bool bChaseCameraImpactOn = false;
	bool bChaseCameraDuringDetection = false;

	// Début de tour en Chase (et à la détection) : dessine le chemin s'il n'y en a pas (ou s'il est coupé),
	// sinon le garde et le prolonge jusqu'à la case actuelle du joueur
	void UpdateChasePath();

	// Fait la détection et en tire la suite : joueur ou trace = Chase (sans fin), rien = Patrol
	void FinishDetecting();

	// Cherche une cible autour de Center : le joueur en priorité, sinon la plus ancienne trace. Vrai si trouvée.
	bool Detect(ABoardNode* Center);

	bool bTakingTurn = false;
	int32 StepsLeft = 0;

	// Trace de poussière bleue du joueur (nullptr s'il n'y a pas de joueur)
	const UBlueDustTrailComponent* GetPlayerTrail() const;

	// Cubes rouges de la prochaine détection (tour du joueur juste avant), et leur retrait
	void ShowUpcomingDetectionZone();
	void HideUpcomingDetectionZone();

	// Particules de chaque case de la zone vers la Créature (l'aspiration). Couleur selon le résultat global :
	// toute la zone en bleu si le joueur ou une trace est dans la zone, toute la zone en gris sinon.
	// La poussière bleue du joueur tremble tant qu'un de ces effets est en vie.
	// Center : case d'où part la zone (pour arrêter l'aspiration au joueur, Aspiration FX > Stop At Player)
	void PlayDetectionParticles(const TArray<ABoardNode*>& Zone, const ABoardNode* Center, const ABoardNode* PlayerNode,
		const UBlueDustTrailComponent* Trail);

	// Un effet d'aspiration a fini (UNiagaraComponent::OnSystemFinished, délégué dynamique : UFUNCTION obligatoire).
	// Au dernier, le gros tremblement s'arrête (moyen si elle poursuit le joueur)
	UFUNCTION()
	void HandleDetectionEffectFinished(UNiagaraComponent* Effect);

	// Tremblement de la poussière bleue selon l'état : GROS pendant l'aspiration, MOYEN pendant la poursuite,
	// aucun sinon (morte, patrouille). À rappeler après chaque changement de ces états
	void UpdateDustShake();

	// Effets d'aspiration encore en vie, comptés seulement quand la détection a trouvé le joueur et/ou une trace
	int32 ActiveDetectionEffects = 0;

	// --- Arrêt sur image et joueur qui penche (13/12/2026, demande GP, feedback seul) ---

	// Arrêt sur image : temps global ralenti (DetectionHitStopTimeDilation) pendant DetectionHitStopDuration secondes réelles
	void PlayDetectionHitStop();
	void EndDetectionHitStop();
	FTimerHandle HitStopTimer;
	bool bHitStopActive = false;

	// Demande l'inclinaison du joueur vers elle, à la force du moment : pleine pendant l'aspiration qui a trouvé quelque
	// chose (ActiveDetectionEffects > 0), ChaseLeanStrength pendant la poursuite, InhaleLeanStrength pendant la
	// pré-aspiration, rien sinon. Appelée au début de UpdateDustShake (mêmes moments) et par SetInhaleAspiration
	void UpdatePlayerLean();
	float RequestedPlayerLean = 0.f;

	// Tous les effets de l'aspiration de la détection (trouvé ou à vide), coupés à la fin du tour du joueur
	TArray<TWeakObjectPtr<UNiagaraComponent>> DetectionEffects;

	// --- Fin des aspirations à la fin du tour du joueur (13/12/2026, demande GP) ---

	// Changement d'état de la partie (délégué dynamique : UFUNCTION obligatoire). Passage au tour ennemi = le joueur
	// a fini son tour : la pré-aspiration et l'aspiration de la détection s'arrêtent net
	UFUNCTION()
	void HandleGameFlowStateChanged(UGameFlowState* NewState);

	// Coupe net (particules en vol comprises) la pré-aspiration (mini-aspiration blanche, vignette d'inspiration)
	// et l'aspiration de la détection. La petite aspiration de la poursuite n'est pas touchée
	void StopAspirationsAtTurnEnd();

	// Dernière amplitude demandée à la trace (évite de renvoyer la même)
	float RequestedDustShake = 0.f;

	// --- Petite aspiration pendant la poursuite ---

	// Lance ou arrête la petite aspiration selon l'état (Chase et active). Appelée par UpdateChaseCameraImpact
	void UpdateChaseAspiration();

	// Une salve : petits effets d'aspiration sur les cases proches de la tête (timer, tant qu'elle poursuit)
	void PlayChaseAspirationBurst();

	FTimerHandle ChaseAspirationTimer;

	// Effets de la petite aspiration encore en vie, coupés quand la poursuite s'arrête
	TArray<TWeakObjectPtr<UNiagaraComponent>> ChaseAspirationEffects;

	// Commun à la poursuite et au tour d'alerte : une salve de petits effets d'aspiration devant, à droite et à gauche
	// de la tête (réglages Chase Aspiration *), dans la couleur donnée. Les effets créés sont ajoutés à Effects.
	// SystemOverride : Niagara à utiliser à la place de celui des petites aspirations (ex. fils blancs du tour d'alerte).
	// bChase : salve de la poursuite, sur une seule direction (les prochaines cases du chemin vers le joueur, arrêt sur lui)
	// et accrochée à la Créature (elle avance avec elle, sa cible suit la gueule)
	void SpawnMiniAspiration(const FLinearColor& Color, TArray<TWeakObjectPtr<UNiagaraComponent>>& Effects,
		UNiagaraSystem* SystemOverride = nullptr, bool bChase = false);

	// Point de départ de l'effet de la case du joueur : un peu devant lui, côté Créature (Aspiration FX > Player Stop Distance)
	FVector GetPlayerStopLocation(const ABoardNode* PlayerNode) const;

	// Arrête d'émettre les effets encore en vie (les particules déjà nées finissent leur vie), puis vide la liste
	static void DeactivateMiniAspiration(TArray<TWeakObjectPtr<UNiagaraComponent>>& Effects);

	// --- Mini-aspiration blanche du tour d'alerte (13/12/2026, demande GP, feedback seul) ---

	// Lance ou arrête les salves blanches pendant le tour où la zone de détection clignote.
	// Allumée par ShowUpcomingDetectionZone, éteinte par HideUpcomingDetectionZone et EndPlay
	void SetInhaleAspiration(bool bOn);

	// Une salve blanche (timer, tant que la zone clignote)
	void PlayInhaleAspirationBurst();

	FTimerHandle InhaleAspirationTimer;

	// Effets blancs encore en vie, coupés quand la détection commence (ou à la mort)
	TArray<TWeakObjectPtr<UNiagaraComponent>> InhaleAspirationEffects;

	// Boucle Audio.Creature.Preparing : mêmes moments que SetInhaleVignette (tour d'alerte), coupée juste avant Inhale
	void SetPreparingLoop(bool bOn);

	UPROPERTY()
	TObjectPtr<UAudioComponent> PreparingLoop;

	// --- Poussière du joueur aspirée pendant la poursuite (demande GP, 12/12/2026) ---

	// Lance ou arrête les salves selon l'état (Chase et active). Appelée par UpdateChaseAspiration
	void UpdateChasePlayerDust();

	// Une salve : une traînée de poussière de la trace (AChaseDustWisp) part d'autour du joueur vers la tête
	void PlayChasePlayerDustBurst();
	// Points (monde) du départ à la tête en suivant les liens des cases (premier point = Start)
	TArray<FVector> BuildChaseDustPath(ABoardNode* From, const FVector& Start, float Height) const;

	FTimerHandle ChasePlayerDustTimer;

	// Traînées encore en vol, effacées en fondu quand la poursuite s'arrête
	TArray<TWeakObjectPtr<AChaseDustWisp>> ChasePlayerDustWisps;
};
