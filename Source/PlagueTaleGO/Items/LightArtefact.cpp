// Fill out your copyright notice in the Description page of Project Settings.


#include "LightArtefact.h"
#include "PlagueTaleGO/Board/BoardSubsystem.h"
#include "PlagueTaleGO/Board/BoardNode.h"
#include "PlagueTaleGO/Board/BoardLightReceiver.h"
#include "PlagueTaleGO/Level/Definitions/BoardItemType.h"
#include "PlagueTaleGO/Board/Board.h"
#include "PlagueTaleGO/Board/BoardTypes.h"
#include "Engine/World.h"

ULightArtefact::ULightArtefact()
{
	// Nature de l'objet : le joueur choisit une direction avant de l'utiliser
	Targeting = EBoardItemTargeting::Direction;
}

TArray<ABoardNode*> ULightArtefact::Use(const FBoardItemUseContext& Context)
{
	if (!Context.Board || !Context.OriginNode)
	{
		return {};
	}
	// Portée réglée dans le Data Asset (UBoardItemType) : illimitée = jusqu'à la dernière case du plateau
	// dans cette direction. Sans Data Asset (objet créé autrement), la portée du Blueprint sert de secours.
	int32 EffectiveRange = Range;
	if (const UBoardItemType* Type = GetItemType())
	{
		EffectiveRange = Type->bUnlimitedRange
			? Context.Board->GetDistanceToBoardEdge(Context.OriginNode, Context.Direction)
			: Type->Range;
	}

	// Le plateau fait le calcul : il est la seule autorité sur la grille
	return Context.Board->GetNodesInDirection(Context.OriginNode, Context.Direction, EffectiveRange, bStopAtGap);
}


void ULightArtefact::ApplyToNode(ABoardNode* Node)
{
	UWorld* World = Node ? Node->GetWorld() : nullptr;
	UBoardSubsystem* Board = World ? World->GetSubsystem<UBoardSubsystem>() : nullptr;
	if (!Board)
	{
		return;
	}

	// Liste copiée : un récepteur peut quitter la case pendant l'appel (Créature retirée)
	const TArray<UObject*> Receivers = Board->GetLightReceiversAt(Node);
	for (UObject* Receiver : Receivers)
	{
		if (IBoardLightReceiver* AsReceiver = Cast<IBoardLightReceiver>(Receiver))
		{
			AsReceiver->OnLitByArtefact(this, Node);
		}
	}
}

float ULightArtefact::PlayFeedback(const FBoardItemUseContext& Context, const TArray<ABoardNode*>& AffectedNodes)
{
	for (ABoardNode* Node : AffectedNodes)
	{
		if (Node)
		{
			Node->PlayHighlightFade(LightFade);
		}
	}

	if (!bPlayFlash)
	{
		return LightFade.Duration;
	}
	PlayFlash(Context, AffectedNodes);
	// Le tour attend la fin du plus long des deux effets
	return FMath::Max(LightFade.Duration, Flash.Duration);
}

void ULightArtefact::PlayFlash(const FBoardItemUseContext& Context, const TArray<ABoardNode*>& AffectedNodes) const
{
	UWorld* World = Context.OriginNode ? Context.OriginNode->GetWorld() : nullptr;
	const ABoard* BoardActor = Context.Board ? Context.Board->GetBoard() : nullptr;
	if (!World || !BoardActor)
	{
		return;
	}

	const FIntPoint OriginCoord = Context.OriginNode->GetGridCoord();
	const FVector Ground = BoardActor->GridToWorld(OriginCoord);
	const FVector Source = Ground + FVector(0.f, 0.f, Flash.SourceHeight);

	// Visée : la dernière case éclairée (au sol), la lumière plonge donc vers les cases touchées.
	// Aucune case touchée : une case plus loin dans la direction choisie (direction du clic).
	const ABoardNode* LastLit = AffectedNodes.IsEmpty() ? nullptr : AffectedNodes.Last();
	const FVector Target = LastLit
		? LastLit->GetActorLocation()
		: BoardActor->GridToWorld(OriginCoord + BoardDirection::ToGridOffset(Context.Direction));

	const float BeamLength = FVector::Dist(Source, Target);
	const float Reach = BeamLength + Flash.ExtraReachCells * BoardActor->CellSize;

	// Cône resserré (demande GP, 11/12/2026) : un cône s'élargit avec la distance, donc la contrainte est au bout.
	// Demi-largeur voulue à la portée = LaneWidthRatio × demi-case → demi-angle = atan(demi-largeur / portée).
	// Ainsi la lumière reste dans la rangée de cases éclairées et ne déborde pas sur les voisines.
	float ConeAngle = Flash.ConeAngle;
	if (Flash.bFitConeToLane && Reach > KINDA_SMALL_NUMBER)
	{
		const float HalfLaneWidth = 0.5f * BoardActor->CellSize * Flash.LaneWidthRatio;
		ConeAngle = FMath::Min(ConeAngle, FMath::RadiansToDegrees(FMath::Atan(HalfLaneWidth / Reach)));
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ALightArtefactFlash* FlashActor = World->SpawnActor<ALightArtefactFlash>(ALightArtefactFlash::StaticClass(), Source, FRotator::ZeroRotator, Params))
	{
		FlashActor->Fire(Flash, Source, Target, Reach, ConeAngle);
	}
}

// ---------------------------------------------------------------------------
// Aperçu du choix : rayons lumineux
// ---------------------------------------------------------------------------
void ULightArtefact::ShowDirectionPreview(const FBoardItemUseContext& Context, const TArray<FBoardDirectionOption>& Options)
{
	UWorld* World = Context.OriginNode ? Context.OriginNode->GetWorld() : nullptr;
	const ABoard* BoardActor = Context.Board ? Context.Board->GetBoard() : nullptr;
	if (!bPreviewBeams || !World || !BoardActor)
	{
		// Rayons désactivés (ou plateau introuvable) : cases colorées, comme les autres objets
		bShowingBasePreview = true;
		Super::ShowDirectionPreview(Context, Options);
		return;
	}

	HideDirectionPreview(Options);   // par sécurité : jamais deux séries de rayons
	const float CellSize = BoardActor->CellSize;
	const FVector Origin = Context.OriginNode->GetActorLocation();
	const FVector LightSource = Origin + FVector(0.f, 0.f, PreviewBeam.LightSourceHeight);

	// Façon Darkwood (demande GP, 12/12/2026) : un cercle de lumière autour du joueur, puis un cône par direction qui en sort
	if (PreviewBeam.bShowCircle)
	{
		FVector Center = Origin;
		Center.Z = Context.OriginNode->GetSurfaceZ() + PreviewBeam.HeightAboveCells;
		FActorSpawnParameters CircleParams;
		CircleParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		PreviewCircle = World->SpawnActor<ALightArtefactBeam>(ALightArtefactBeam::StaticClass(), Center, FRotator::ZeroRotator, CircleParams);
		if (PreviewCircle)
		{
			PreviewCircle->ShowCircle(PreviewBeam, Center, CellSize, LightSource);
		}
	}

	for (const FBoardDirectionOption& Option : Options)
	{
		const ABoardNode* LastNode = Option.Nodes.IsEmpty() ? nullptr : Option.Nodes.Last().Get();
		if (!LastNode)
		{
			PreviewBeams.Add(nullptr);   // garde l'alignement avec les indices des options
			continue;
		}

		// Direction dans le monde : de la case du joueur vers la case voisine dans cette direction
		const FVector Dir = (BoardActor->GridToWorld(Context.OriginNode->GetGridCoord() + BoardDirection::ToGridOffset(Option.Direction))
			- BoardActor->GridToWorld(Context.OriginNode->GetGridCoord())).GetSafeNormal2D();

		// Au-dessus de la plus haute surface traversée : le rayon ne passe jamais sous une case
		float GroundZ = Context.OriginNode->GetSurfaceZ();
		for (const ABoardNode* Node : Option.Nodes)
		{
			if (Node)
			{
				GroundZ = FMath::Max(GroundZ, Node->GetSurfaceZ());
			}
		}
		GroundZ += PreviewBeam.HeightAboveCells;

		FVector Start = Origin + Dir * (PreviewBeam.StartOffsetCells * CellSize);
		FVector End = LastNode->GetActorLocation() + Dir * (PreviewBeam.EndOffsetCells * CellSize);
		Start.Z = GroundZ;
		End.Z = GroundZ;

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ALightArtefactBeam* Beam = World->SpawnActor<ALightArtefactBeam>(ALightArtefactBeam::StaticClass(), Start, FRotator::ZeroRotator, Params);
		if (Beam)
		{
			Beam->Show(PreviewBeam, Start, End, CellSize, LightSource);
		}
		PreviewBeams.Add(Beam);
	}
}

void ULightArtefact::SetPreviewHoveredOption(const TArray<FBoardDirectionOption>& Options, int32 PreviousIndex, int32 NewIndex)
{
	if (bShowingBasePreview)
	{
		Super::SetPreviewHoveredOption(Options, PreviousIndex, NewIndex);
		return;
	}
	if (PreviewBeams.IsValidIndex(PreviousIndex) && PreviewBeams[PreviousIndex])
	{
		PreviewBeams[PreviousIndex]->SetHovered(false);
	}
	if (PreviewBeams.IsValidIndex(NewIndex) && PreviewBeams[NewIndex])
	{
		PreviewBeams[NewIndex]->SetHovered(true);
	}
}

void ULightArtefact::HideDirectionPreview(const TArray<FBoardDirectionOption>& Options)
{
	if (bShowingBasePreview)
	{
		bShowingBasePreview = false;
		Super::HideDirectionPreview(Options);
	}
	// Les rayons s'éteignent en douceur pendant que le flash part, puis se détruisent seuls
	for (ALightArtefactBeam* Beam : PreviewBeams)
	{
		if (IsValid(Beam))
		{
			Beam->FadeOutAndDestroy();
		}
	}
	PreviewBeams.Reset();
	if (IsValid(PreviewCircle))
	{
		PreviewCircle->FadeOutAndDestroy();
	}
	PreviewCircle = nullptr;
}

void ULightArtefact::StopFeedback(const TArray<ABoardNode*>& AffectedNodes)
{
	for (ABoardNode* Node : AffectedNodes)
	{
		if (Node)
		{
			Node->ClearHighlight();   // interrompt le fondu et rend la couleur normale
		}
	}
}
