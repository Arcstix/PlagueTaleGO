// BoardSubsystem.cpp

#include "BoardSubsystem.h"
#include "Board.h"
#include "BoardNode.h"
#include "../Entities/ABoardPawn.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Core/BoardGameMode.h"
#include "PlagueTaleGO/Level/Validation/BoardValidator.h"
#include "EngineUtils.h"
#include "PlagueTaleGO/Items/BoardItemPickup.h"
#include "PlagueTaleGO/Level/Definitions/BoardItemType.h"
#include "HAL/IConsoleManager.h"
#include "PlagueTaleGO/Board/BoardLightReceiver.h"

void UBoardSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	NodesByCoord.Reset();
	Occupancy.Reset();
	PawnToNode.Reset();
	NodeItems.Reset();
	NodeBlockers.Reset();

	// 1. Le Board du niveau (grille + layout)
	TActorIterator<ABoard> BoardIt(&InWorld);
	Board = BoardIt ? *BoardIt : nullptr;
	if (!Board)
	{
		// Map sans plateau (menu principal) : normal hors d'un GameMode de plateau
		if (InWorld.GetAuthGameMode<ABoardGameMode>())
		{
			UE_LOG(LogPlagueTaleGO, Error, TEXT("[Board] Aucun ABoard dans le niveau : graphe vide."));
		}
		return;
	}

	// 2. Toutes les cases, rangées par coordonnées
	for (TActorIterator<ABoardNode> It(&InWorld); It; ++It)
	{
		ABoardNode* Node = *It;
		const FIntPoint Coord = Node->GetGridCoord();

		if (const TObjectPtr<ABoardNode>* Existing = NodesByCoord.Find(Coord))
		{
			UE_LOG(LogPlagueTaleGO, Error, TEXT("[Board] %s et %s partagent la case (%d, %d) : %s ignorée."),
				*GetNameSafe(*Existing), *GetNameSafe(Node), Coord.X, Coord.Y, *GetNameSafe(Node));
			continue;
		}
		NodesByCoord.Add(Coord, Node);
	}

	const FBoardLayout& Layout = Board->GetLayout();
	UE_LOG(LogPlagueTaleGO, Log, TEXT("[Board] Graphe construit : %d cases, %d liens."),
		NodesByCoord.Num(), Layout.Links.Num());

	// 3. Les acteurs de la scène doivent correspondre au layout (générés au Submit du Level Editor)
	for (const FBoardCell& Cell : Layout.Cells)
	{
		if (!NodesByCoord.Contains(Cell.Coord))
		{
			UE_LOG(LogPlagueTaleGO, Error, TEXT("[Board] La case (%d, %d) du layout n'a pas d'acteur : niveau non synchronisé (refaire un Submit ou BoardEditor.Resync)."),
				Cell.Coord.X, Cell.Coord.Y);
		}
	}
	for (const TPair<FIntPoint, TObjectPtr<ABoardNode>>& Pair : NodesByCoord)
	{
		if (!Layout.HasCell(Pair.Key))
		{
			UE_LOG(LogPlagueTaleGO, Warning, TEXT("[Board] %s (%d, %d) n'existe pas dans le layout : elle n'a aucun lien."),
				*GetNameSafe(Pair.Value), Pair.Key.X, Pair.Key.Y);
		}
	}

	// 4. Mêmes règles que le Submit du Level Editor : utile si un niveau a été soumis en « forçant »
	FBoardValidator::LogResult(FBoardValidator::Validate(Layout), TEXT("Lancement de la partie"));
}

ABoardNode* UBoardSubsystem::GetNodeAt(FIntPoint Coord) const
{
	const TObjectPtr<ABoardNode>* Found = NodesByCoord.Find(Coord);
	return Found ? Found->Get() : nullptr;
}

bool UBoardSubsystem::AreLinked(const ABoardNode* A, const ABoardNode* B) const
{
	if (!A || !B || A == B || !Board)
	{
		return false;
	}

	const FIntPoint CoordA = A->GetGridCoord();
	const FIntPoint CoordB = B->GetGridCoord();

	// Les deux cases doivent être celles enregistrées (pas une case en doublon ignorée)
	if (GetNodeAt(CoordA) != A || GetNodeAt(CoordB) != B)
	{
		return false;
	}

	// Liens explicites : le layout garantit déjà qu'un lien relie deux voisines orthogonales
	return Board->HasLink(CoordA, CoordB);
}

TArray<ABoardNode*> UBoardSubsystem::GetNeighbors(const ABoardNode* Node) const
{
	TArray<ABoardNode*> Result;
	if (!Node || !Board)
	{
		return Result;
	}

	for (const FIntPoint& OtherCoord : Board->GetLayout().GetLinkedCoords(Node->GetGridCoord()))
	{
		if (ABoardNode* Other = GetNodeAt(OtherCoord))
		{
			Result.Add(Other);
		}
	}
	return Result;
}

void UBoardSubsystem::RegisterPawn(ABoardPawn* Entity, ABoardNode* Node)
{
	if (!Entity || !Node)
	{
		return;
	}
	SetPawnNode(Entity, Node);
}

void UBoardSubsystem::UnregisterPawn(ABoardPawn* Pawn)
{
	if (!Pawn)
	{
		return;
	}
	// nullptr = libère la case occupée et retire le pion de PawnToNode
	SetPawnNode(Pawn, nullptr);
}

ABoardNode* UBoardSubsystem::GetPawnNode(const ABoardPawn* Pawn) const
{
	ABoardNode* Found = PawnToNode.FindRef(Pawn);
	return Found ? Found : nullptr;
}

EMoveResult UBoardSubsystem::CanMovePawn(ABoardPawn* Pawn, ABoardNode* InTargetNode) const
{
	if (!Pawn || !InTargetNode)
	{
		return EMoveResult::Blocked;
	}
	if (Pawn->IsMoving())
	{
		return EMoveResult::AlreadyMoving;
	}

	ABoardNode* FromNode = GetPawnNode(Pawn);
	if (!FromNode)
	{
		return EMoveResult::NoOrigin;
	}
	if (!AreLinked(FromNode, InTargetNode))
	{
		return EMoveResult::NotAdjacent;
	}
	if (IsNodeBlocked(InTargetNode))
	{
		return EMoveResult::Blocked;
	}
	// Case occupée : refusée, sauf si le pion a le droit d'y entrer (la Créature sur le joueur)
	if (IsOccupied(InTargetNode) && !Pawn->CanEnterCellOf(GetPawnOn(InTargetNode)))
	{
		return EMoveResult::Occupied;
	}
	return EMoveResult::Accepted;
}

bool UBoardSubsystem::IsOccupied(const ABoardNode* Node) const
{
	const FNodeOccupants* Found = Occupancy.Find(Node);
	return Found && Found->Entities.Num() > 0;
}

ABoardPawn* UBoardSubsystem::GetPawnOn(const ABoardNode* Node) const
{
	const FNodeOccupants* Found = Occupancy.Find(Node);
	if (!Found || Found->Entities.Num() == 0)
	{
		return nullptr;
	}
	// Une seule entité par case pour l'instant : on renvoie la première
	return Found->Entities[0];
}

bool UBoardSubsystem::IsExit(const ABoardNode* Node) const
{
	return Node && Node->IsExit();
}

TArray<ABoardNode*> UBoardSubsystem::FindPath(ABoardNode* From, ABoardNode* To, bool bAvoidOccupied) const
{
	TArray<ABoardNode*> Path;
	if (!From || !To || From == To || IsNodeBlocked(To))
	{
		return Path;
	}

	// File d'attente du parcours (on avance avec un index plutôt que de retirer en tête)
	TArray<ABoardNode*> Queue = { From };

	// Pour chaque case visitée : la case d'où l'on vient (sert à reconstruire le chemin)
	TMap<ABoardNode*, ABoardNode*> CameFrom;
	CameFrom.Add(From, nullptr);

	bool bFound = false;

	for (int32 Index = 0; Index < Queue.Num() && !bFound; ++Index)
	{
		ABoardNode* Current = Queue[Index];

		// GetNeighbors ne renvoie que les cases reliées par un lien
		for (ABoardNode* Next : GetNeighbors(Current))
		{
			if (CameFrom.Contains(Next))
			{
				continue;   // déjà visitée
			}
			if (Next != To)
			{
				if (IsNodeBlocked(Next))
				{
					continue;
				}
				if (bAvoidOccupied && IsOccupied(Next))
				{
					continue;
				}
			}

			CameFrom.Add(Next, Current);

			if (Next == To)
			{
				bFound = true;
				break;
			}
			Queue.Add(Next);
		}
	}

	if (!bFound)
	{
		return Path;   // aucun chemin
	}

	// Remonte de l'arrivée vers le départ, puis remet dans l'ordre
	for (ABoardNode* Step = To; Step && Step != From; Step = CameFrom[Step])
	{
		Path.Add(Step);
	}
	Algo::Reverse(Path);
	return Path;
}

TArray<ABoardNode*> UBoardSubsystem::FindPathAStar(ABoardNode* From, ABoardNode* To, bool bAvoidOccupied) const
{
	return FindPathAStarPreferring(From, To, bAvoidOccupied, [](const ABoardNode*) { return false; });
}

TArray<ABoardNode*> UBoardSubsystem::FindPathAStarPreferring(ABoardNode* From, ABoardNode* To, bool bAvoidOccupied,
	TFunctionRef<bool(const ABoardNode*)> IsPreferred) const
{
	TArray<ABoardNode*> Path;
	if (!From || !To || From == To || IsNodeBlocked(To))
	{
		return Path;
	}

	// Coût d'un pas : 1000, ou 999 sur une case préférée. Le nombre de pas reste le critère principal
	// (tant qu'un chemin fait moins de 1000 pas) ; à longueur égale, le chemin qui passe par le plus
	// de cases préférées est le moins cher.
	constexpr int32 StepCost = 1000;
	constexpr int32 PreferredStepCost = StepCost - 1;

	// Distance de Manhattan × le plus petit coût d'un pas : jamais plus grande que le vrai coût
	// (pas de diagonale) → A* trouve le chemin le moins cher
	const FIntPoint Goal = To->GetGridCoord();
	auto Heuristic = [Goal](const ABoardNode* Node)
	{
		const FIntPoint Delta = Goal - Node->GetGridCoord();
		return (FMath::Abs(Delta.X) + FMath::Abs(Delta.Y)) * PreferredStepCost;
	};

	// File de priorité (tas) : la case la plus prometteuse d'abord (F = G + H) ;
	// à égalité, celle déjà la plus avancée (G le plus grand), pour aller droit au but
	struct FOpenEntry
	{
		ABoardNode* Node;
		int32 F;
		int32 G;
	};
	auto Better = [](const FOpenEntry& A, const FOpenEntry& B)
	{
		return A.F < B.F || (A.F == B.F && A.G > B.G);
	};

	TArray<FOpenEntry> Open;
	TMap<ABoardNode*, int32> BestCost;      // coût le plus bas connu depuis From
	TMap<ABoardNode*, ABoardNode*> CameFrom; // case précédente sur ce meilleur chemin

	Open.HeapPush({ From, Heuristic(From), 0 }, Better);
	BestCost.Add(From, 0);

	bool bFound = false;
	while (Open.Num() > 0)
	{
		FOpenEntry Current;
		Open.HeapPop(Current, Better);

		if (Current.Node == To)
		{
			bFound = true;
			break;
		}

		// Entrée périmée : un chemin moins cher vers cette case a été trouvé depuis
		if (Current.G > BestCost.FindRef(Current.Node))
		{
			continue;
		}

		for (ABoardNode* Next : GetNeighbors(Current.Node))   // seulement les cases reliées
		{
			if (!Next || IsNodeBlocked(Next))
			{
				continue;
			}
			if (bAvoidOccupied && Next != To && IsOccupied(Next))
			{
				continue;
			}

			const int32 Cost = Current.G + (IsPreferred(Next) ? PreferredStepCost : StepCost);
			const int32* Known = BestCost.Find(Next);
			if (Known && *Known <= Cost)
			{
				continue;
			}

			BestCost.Add(Next, Cost);
			CameFrom.Add(Next, Current.Node);
			Open.HeapPush({ Next, Cost + Heuristic(Next), Cost }, Better);
		}
	}

	if (!bFound)
	{
		return Path;
	}

	// Remonte de l'arrivée au départ (départ exclu)
	for (ABoardNode* Node = To; Node != From; Node = CameFrom.FindChecked(Node))
	{
		Path.Insert(Node, 0);
	}
	return Path;
}

TArray<ABoardNode*> UBoardSubsystem::GetNodesInDirection(const ABoardNode* Origin, EBoardDirection Direction,
                                                         int32 Range, bool bStopAtGap) const
{
	TArray<ABoardNode*> Result;
	if (!Origin || Range <= 0)
	{
		return Result;
	}

	const FIntPoint Start = Origin->GetGridCoord();
	const FIntPoint Step = BoardDirection::ToGridOffset(Direction);

	// Un pas = une coordonnée de la grille, qu'il y ait une case ou non
	for (int32 Distance = 1; Distance <= Range; ++Distance)
	{
		ABoardNode* Node = GetNodeAt(Start + Step * Distance);
		if (!Node)
		{
			if (bStopAtGap)
			{
				break;      // la lumière s'arrête au premier trou
			}
			continue;       // le trou est sauté, mais il a consommé un pas de la portée
		}
		Result.Add(Node);
	}

	return Result;
}

int32 UBoardSubsystem::GetDistanceToBoardEdge(const ABoardNode* Origin, EBoardDirection Direction) const
{
	if (!Origin)
	{
		return 0;
	}

	const FIntPoint Start = Origin->GetGridCoord();
	const FIntPoint Step = BoardDirection::ToGridOffset(Direction);

	// La plus lointaine case alignée avec Origin dans cette direction (trous compris dans la distance)
	int32 Farthest = 0;
	for (const TPair<FIntPoint, TObjectPtr<ABoardNode>>& Pair : NodesByCoord)
	{
		const FIntPoint Delta = Pair.Key - Start;
		const int32 Distance = Delta.X * Step.X + Delta.Y * Step.Y;   // distance le long de la direction
		if (Distance > 0 && Delta == Step * Distance)                // devant Origin, sur sa ligne
		{
			Farthest = FMath::Max(Farthest, Distance);
		}
	}
	return Farthest;
}

void UBoardSubsystem::RegisterItem(ABoardNode* Node, UBoardItemType* Type, ABoardItemPickup* Pickup)
{
	if (!Node || !Type)
	{
		return;
	}

	// Un seul objet par case pour l'instant (le layout en permet plusieurs : voir tâche 9)
	if (NodeItems.Contains(Node))
	{
		UE_LOG(LogPlagueTaleGO, Warning, TEXT("[Board] %s porte déjà un objet : %s ignoré."),
			*GetNameSafe(Node), *GetNameSafe(Type));
		if (Pickup)
		{
			Pickup->Destroy();   // pas de visuel pour un objet qu'on ne pourra pas prendre
		}
		return;
	}

	FNodeArtefact& Item = NodeItems.Add(Node);
	Item.Type = Type;
	Item.Pickup = Pickup;
	Item.bUnlimited = Type->bUnlimitedUses;
	Item.RemainingUses = FMath::Max(Type->MaxUses, 1);
}

bool UBoardSubsystem::HasItemAt(const ABoardNode* Node) const
{
	return Node && NodeItems.Contains(Node);
}

UBoardItemType* UBoardSubsystem::GetItemTypeAt(const ABoardNode* Node) const
{
	const FNodeArtefact* Item = Node ? NodeItems.Find(Node) : nullptr;
	return Item ? Item->Type.Get() : nullptr;
}

UBoardItemType* UBoardSubsystem::ConsumeItemAt(ABoardNode* Node)
{
	FNodeArtefact* Item = Node ? NodeItems.Find(Node) : nullptr;
	if (!Item)
	{
		return nullptr;
	}

	UBoardItemType* Type = Item->Type;

	if (!Item->bUnlimited)
	{
		--Item->RemainingUses;

		if (Item->RemainingUses <= 0)
		{
			// Case épuisée : on retire le visuel, la case redevient normale
			if (Item->Pickup)
			{
				Item->Pickup->Destroy();
			}
			NodeItems.Remove(Node);   // Item n'est plus valide après cette ligne

			UE_LOG(LogPlagueTaleGO, Log, TEXT("[Board] %s : objet épuisé, la case redevient normale."), *GetNameSafe(Node));
		}
	}

	return Type;
}

void UBoardSubsystem::SetPawnNode(ABoardPawn* Pawn, ABoardNode* NewNode)
{
	// Libère l'ancienne case
	if (ABoardNode* OldNode = GetPawnNode(Pawn))
	{
		if (FNodeOccupants* OldOccupants = Occupancy.Find(OldNode))
		{
			OldOccupants->Entities.Remove(Pawn);
		}
	}

	// Occupe la nouvelle (nullptr = le pion quitte le plateau)
	if (NewNode)
	{
		PawnToNode.Add(Pawn, NewNode);
		Occupancy.FindOrAdd(NewNode).Entities.AddUnique(Pawn);
	}
	else
	{
		PawnToNode.Remove(Pawn);
	}
}

EMoveResult UBoardSubsystem::TryMovePawn(ABoardPawn* Pawn, ABoardNode* InTargetNode)
{
	const EMoveResult Result = CanMovePawn(Pawn, InTargetNode);
	if (Result != EMoveResult::Accepted)
	{
		return Result;
	}

	// La case de départ n'est plus connue après SetPawnNode : on la garde pour OnPawnMoved
	ABoardNode* FromNode = GetPawnNode(Pawn);

	SetPawnNode(Pawn, InTargetNode);
	Pawn->BeginMove(InTargetNode);

	// Diffusé APRÈS la mise à jour de l'occupation : les abonnés voient le plateau dans son nouvel état
	OnPawnMoved.Broadcast(Pawn, FromNode, InTargetNode);
	return EMoveResult::Accepted;
}

// ---------------------------------------------------------------------------
// Bloqueurs de case
// ---------------------------------------------------------------------------
void UBoardSubsystem::AddNodeBlocker(ABoardNode* Node, UObject* Source)
{
	if (!Node || !Source)
	{
		return;
	}
	NodeBlockers.FindOrAdd(Node).Sources.AddUnique(Source);
}

void UBoardSubsystem::RemoveNodeBlocker(ABoardNode* Node, UObject* Source)
{
	FNodeBlockers* Found = NodeBlockers.Find(Node);
	if (!Found)
	{
		return;
	}
	Found->Sources.Remove(Source);
	if (Found->Sources.IsEmpty())
	{
		NodeBlockers.Remove(Node);
	}
}

void UBoardSubsystem::RemoveAllBlockersFrom(UObject* Source)
{
	for (auto It = NodeBlockers.CreateIterator(); It; ++It)
	{
		It->Value.Sources.Remove(Source);
		if (It->Value.Sources.IsEmpty())
		{
			It.RemoveCurrent();
		}
	}
}

bool UBoardSubsystem::HasNodeBlocker(const ABoardNode* Node) const
{
	const FNodeBlockers* Found = NodeBlockers.Find(Node);
	if (!Found)
	{
		return false;
	}
	for (const TWeakObjectPtr<UObject>& Source : Found->Sources)
	{
		if (Source.IsValid())
		{
			return true;   // une source détruite ne compte plus
		}
	}
	return false;
}

bool UBoardSubsystem::IsNodeBlocked(const ABoardNode* Node) const
{
	return Node && (Node->IsBlocked() || HasNodeBlocker(Node));
}

// ---------------------------------------------------------------------------
// Récepteurs de lumière
// ---------------------------------------------------------------------------
void UBoardSubsystem::RegisterLightReceiver(ABoardNode* Node, UObject* Receiver)
{
	if (!Node || !Receiver || !Receiver->Implements<UBoardLightReceiver>())
	{
		return;
	}
	LightReceivers.FindOrAdd(Node).Receivers.AddUnique(Receiver);
}

TArray<UObject*> UBoardSubsystem::GetLightReceiversAt(const ABoardNode* Node) const
{
	TArray<UObject*> Result;

	// 1. Les pions qui occupent la case (la tête d'une Créature, pas son corps : le corps n'occupe rien)
	if (const FNodeOccupants* Occupants = Occupancy.Find(Node))
	{
		for (ABoardPawn* Pawn : Occupants->Entities)
		{
			if (Pawn && Pawn->Implements<UBoardLightReceiver>())
			{
				Result.Add(Pawn);
			}
		}
	}

	// 2. Les récepteurs enregistrés, encore vivants
	if (const FNodeLightReceivers* Registered = LightReceivers.Find(Node))
	{
		for (const TWeakObjectPtr<UObject>& Receiver : Registered->Receivers)
		{
			if (Receiver.IsValid())
			{
				Result.AddUnique(Receiver.Get());
			}
		}
	}
	return Result;
}

// ---------------------------------------------------------------------------
// Commande console (hors Shipping) : Board.TestPath X1 Y1 X2 Y2
// Compare FindPath (largeur) et FindPathAStar sur deux cases du plateau.
// ---------------------------------------------------------------------------
#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorldAndArgs GBoardTestPathCommand(
	TEXT("Board.TestPath"),
	TEXT("Board.TestPath X1 Y1 X2 Y2 : compare FindPath and FindPathAStar between two cells."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UBoardSubsystem* Board = World ? World->GetSubsystem<UBoardSubsystem>() : nullptr;
		if (!Board || Args.Num() < 4)
		{
			UE_LOG(LogPlagueTaleGO, Warning, TEXT("[Board] Usage : Board.TestPath X1 Y1 X2 Y2"));
			return;
		}

		ABoardNode* From = Board->GetNodeAt(FIntPoint(FCString::Atoi(*Args[0]), FCString::Atoi(*Args[1])));
		ABoardNode* To = Board->GetNodeAt(FIntPoint(FCString::Atoi(*Args[2]), FCString::Atoi(*Args[3])));
		if (!From || !To)
		{
			UE_LOG(LogPlagueTaleGO, Warning, TEXT("[Board] TestPath : case introuvable."));
			return;
		}

		auto Describe = [](const TArray<ABoardNode*>& Path)
		{
			TArray<FString> Parts;
			for (const ABoardNode* Node : Path)
			{
				const FIntPoint Coord = Node->GetGridCoord();
				Parts.Add(FString::Printf(TEXT("(%d, %d)"), Coord.X, Coord.Y));
			}
			return FString::Printf(TEXT("%d pas : %s"), Path.Num(), *FString::Join(Parts, TEXT(" ")));
		};

		UE_LOG(LogPlagueTaleGO, Log, TEXT("[Board] FindPath      %s"), *Describe(Board->FindPath(From, To)));
		UE_LOG(LogPlagueTaleGO, Log, TEXT("[Board] FindPathAStar %s"), *Describe(Board->FindPathAStar(From, To)));
	}));
#endif