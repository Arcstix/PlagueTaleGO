// Fill out your copyright notice in the Description page of Project Settings.


#include "BoardNode.h"
#include "Board.h"
#include "BoardHighlightType.h"
#include "BoardTags.h"
#include "EngineUtils.h"   // TActorIterator
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Level/Definitions/BoardNodeType.h"

namespace
{
	// Doivent correspondre exactement aux paramètres du matériau des cases
	const FName HighlightColorParam(TEXT("HighlightColor"));
	const FName HighlightAmountParam(TEXT("HighlightAmount"));
}

ABoardNode::ABoardNode()
{
	// Tick seulement pendant un fondu de surbrillance (activé par PlayHighlightFade, coupé à la fin)
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	NodeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("NodeMesh"));
	RootComponent = NodeMesh;
}

void ABoardNode::SetCameraView(UBoardCameraView* InCameraView)
{
	CameraView = InCameraView;
}

bool ABoardNode::HasBehavior(FGameplayTag Behavior) const
{
	return NodeType && NodeType->HasBehavior(Behavior);
}

bool ABoardNode::IsBlocked() const
{
	return bRuntimeBlocked || HasBehavior(BoardTags::Node_Blocked);
}

bool ABoardNode::IsExit() const
{
	return HasBehavior(BoardTags::Node_Exit);
}

float ABoardNode::GetSurfaceZ() const
{
	// Bounds = boîte englobante du mesh dans le monde, tenue à jour par le moteur (échelle et position comprises)
	if (NodeMesh && NodeMesh->GetStaticMesh())
	{
		return NodeMesh->Bounds.GetBox().Max.Z;
	}
	return GetActorLocation().Z;
}

void ABoardNode::SetNodeType(UBoardNodeType* InNodeType)
{
	NodeType = InNodeType;
	ApplyNodeTypeVisuals();
}

void ABoardNode::SetHighlight(FLinearColor Color, float Amount)
{
	StopFade();   // une couleur fixe remplace un fondu en cours
	ApplyHighlight(Color, Amount);
}

void ABoardNode::ClearHighlight()
{
	StopFade();
	if (HighlightMaterials.Num() == 0)
	{
		return;   // jamais colorée : inutile de créer des instances pour rien
	}
	ApplyHighlight(FLinearColor::Black, 0.f);
}

void ABoardNode::PlayHighlightFade(const FBoardHighlightFade& Fade)
{
	if (Fade.Duration <= 0.f)
	{
		ClearHighlight();   // pas de durée : rien à jouer
		return;
	}

	ActiveFade = Fade;
	FadeElapsed = 0.f;

	ApplyHighlight(ActiveFade.Color, 0.f);   // départ : couleur normale
	SetActorTickEnabled(true);
}

void ABoardNode::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Le visuel est toujours recalculé depuis le type. Modifier l'asset du type met aussi
	// à jour les cases immédiatement (UBoardNodeType::PostEditChangeProperty).
	ApplyNodeTypeVisuals();

	ABoard* Board = FindBoard();
	if (!Board)
	{
		return;   // pas de Board dans le niveau : la case reste où elle est
	}

	// Cale la case sur la grille en X/Y, garde sa hauteur
	GridCoord = Board->WorldToGrid(GetActorLocation());
	const FVector Snapped = Board->GridToWorld(GridCoord);
	SetActorLocation(FVector(Snapped.X, Snapped.Y, GetActorLocation().Z));
}

void ABoardNode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (ActiveFade.Duration <= 0.f)
	{
		SetActorTickEnabled(false);   // sécurité : aucun fondu en cours
		return;
	}

	FadeElapsed += DeltaSeconds;
	const float Progress = FMath::Clamp(FadeElapsed / ActiveFade.Duration, 0.f, 1.f);

	ApplyHighlight(ActiveFade.Color, ActiveFade.Evaluate(Progress));

	if (Progress >= 1.f)
	{
		StopFade();   // la case reste sur EndAmount
	}
}

void ABoardNode::StopFade()
{
	ActiveFade.Duration = 0.f;
	FadeElapsed = 0.f;
	SetActorTickEnabled(false);
}

#if WITH_EDITOR
void ABoardNode::PostEditUndo()
{
	Super::PostEditUndo();
	ApplyNodeTypeVisuals();
}
#endif

void ABoardNode::ApplyNodeTypeVisuals()
{
	if (!NodeMesh)
	{
		return;
	}

	NodeMesh->SetStaticMesh(NodeType ? NodeType->Mesh.Get() : nullptr);
	NodeMesh->SetRelativeScale3D(NodeType ? NodeType->MeshScale : FVector::OneVector);

	// On repart des matériaux du mesh, puis on applique les surcharges du type (case vide = pas de surcharge)
	NodeMesh->EmptyOverrideMaterials();
	HighlightMaterials.Reset();
	if (!NodeType)
	{
		return;
	}
	for (int32 Index = 0; Index < NodeType->MaterialOverrides.Num(); ++Index)
	{
		if (UMaterialInterface* Material = NodeType->MaterialOverrides[Index])
		{
			NodeMesh->SetMaterial(Index, Material);
		}
	}
}

ABoard* ABoardNode::FindBoard() const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	TActorIterator<ABoard> It(World);
	return It ? *It : nullptr;
}

void ABoardNode::EnsureHighlightMaterials()
{
	if (!NodeMesh || HighlightMaterials.Num() > 0)
	{
		return;   // déjà créées
	}

	// Une instance dynamique par slot : elle remplace le matériau du slot et permet de changer ses paramètres
	for (int32 Slot = 0; Slot < NodeMesh->GetNumMaterials(); ++Slot)
	{
		if (UMaterialInstanceDynamic* Material = NodeMesh->CreateAndSetMaterialInstanceDynamic(Slot))
		{
			HighlightMaterials.Add(Material);
		}
	}
}

void ABoardNode::ApplyHighlight(FLinearColor Color, float Amount)
{
	EnsureHighlightMaterials();

	const float ClampedAmount = FMath::Clamp(Amount, 0.f, 1.f);
	for (UMaterialInstanceDynamic* Material : HighlightMaterials)
	{
		if (Material)
		{
			Material->SetVectorParameterValue(HighlightColorParam, Color);
			Material->SetScalarParameterValue(HighlightAmountParam, ClampedAmount);
		}
	}
}