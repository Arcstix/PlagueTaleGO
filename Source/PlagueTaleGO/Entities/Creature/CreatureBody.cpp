#include "CreatureBody.h"

#include "CreatureBodyStyle.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SplineComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "PlagueTaleGO/PlagueTaleGO.h"
#include "PlagueTaleGO/Entities/ABoardPawn.h"

namespace
{
	// Taille de départ d'un pique qui pousse : une échelle nulle donne une matrice dégénérée au rendu
	constexpr float MinGrowScale = 0.01f;
}

ACreatureBody::ACreatureBody()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	// Acteur créé en jeu et modifié en permanence : tout est Movable (un Static Mesh est Static par défaut)
	Axis = CreateDefaultSubobject<USplineComponent>(TEXT("Axis"));
	Axis->SetMobility(EComponentMobility::Movable);
	Axis->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RootComponent = Axis;

	HeadCopy = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadCopy"));
	HeadCopy->SetupAttachment(RootComponent);
	HeadCopy->SetMobility(EComponentMobility::Movable);
	HeadCopy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HeadCopy->SetVisibility(false);

	HeadPoseCopy = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("HeadPoseCopy"));
	HeadPoseCopy->SetupAttachment(RootComponent);
	HeadPoseCopy->SetMobility(EComponentMobility::Movable);
	HeadPoseCopy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HeadPoseCopy->SetVisibility(false);
}

void ACreatureBody::Setup(UCreatureBodyStyle* InStyle, const ABoardPawn* InHead)
{
	Style = InStyle;
	Head = InHead;
	if (!Style)
	{
		return;
	}

	bool bHasMesh = false;
	for (const FCreatureBodySpikeMesh& Entry : Style->SpikeMeshes)
	{
		// Composants créés en jeu (pas dans le constructeur) : un par mesh, il faut les enregistrer à la main
		UInstancedStaticMeshComponent* Spikes = NewObject<UInstancedStaticMeshComponent>(this);
		Spikes->SetupAttachment(RootComponent);
		Spikes->SetMobility(EComponentMobility::Movable);
		Spikes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Spikes->SetStaticMesh(Entry.Mesh);
		Spikes->RegisterComponent();
		AddInstanceComponent(Spikes);
		SpikeComponents.Add(Spikes);

		// Matériau choisi : celui du mesh dans le style, sinon celui de tous les piques, sinon ceux du mesh (nullptr)
		UMaterialInterface* ChosenMaterial = Entry.Material ? Entry.Material.Get() : Style->SpikeMaterial.Get();

		for (int32 Slot = 0; Slot < Spikes->GetNumMaterials(); ++Slot)
		{
			// Instance dynamique (pour le Dissolve) du matériau choisi, ou du matériau du mesh sur ce slot
			if (UMaterialInstanceDynamic* Material = Spikes->CreateDynamicMaterialInstance(Slot, ChosenMaterial))
			{
				SpikeMaterials.Add(Material);
			}
		}
		bHasMesh |= Entry.Mesh && Entry.Weight > 0.f;
	}

	if (!bHasMesh)
	{
		UE_LOG(LogPlagueTaleGO, Warning, TEXT("[CreatureBody] %s : aucun mesh de pique utilisable dans %s, le corps sera invisible."),
			*GetNameSafe(InHead), *GetNameSafe(Style));
	}

	ResetBody();
}

void ACreatureBody::AddStep(const FVector& From, const FVector& To, bool bFromHole)
{
	if (!Style || bDisintegrating)
	{
		return;
	}

	const FVector Height(0.f, 0.f, Style->AxisHeight);
	if (Axis->GetNumberOfSplinePoints() == 0)
	{
		AddAxisPoint(From + FVector(0.f, 0.f, bFromHole ? Style->HoleAxisHeight : Style->AxisHeight));
	}
	else if (bTrackingHead)
	{
		// Pas enchaîné dans la même image que la fin du précédent : aucun Tick n'a encore fixé son point
		SetLastAxisPoint(StepTarget);
	}

	AddAxisPoint(From + Height);
	StepTarget = To + Height;
	bTrackingHead = true;
	UpdateTickState();
}

void ACreatureBody::Disintegrate(const UMeshComponent* HeadMesh)
{
	if (!Style || bDisintegrating)
	{
		return;
	}

	SpawnDisintegrationParticles(HeadMesh);
	if (Style->DisintegrationDuration <= 0.f)
	{
		ResetBody();
		return;
	}

	// Les piques qui poussaient se désagrègent à leur taille actuelle
	GrowingSpikes.Reset();
	bTrackingHead = false;

	if (Style->bDisintegrateHead)
	{
		if (const USkeletalMeshComponent* SkeletalHead = Cast<USkeletalMeshComponent>(HeadMesh))
		{
			// Tête animée : copie figée dans la pose où l'animation en était au moment du retrait
			if (SkeletalHead->GetSkeletalMeshAsset())
			{
				HeadPoseCopy->SetSkinnedAssetAndUpdate(SkeletalHead->GetSkeletalMeshAsset());
				HeadPoseCopy->SetWorldTransform(SkeletalHead->GetComponentTransform());
				// L'API demande un pointeur non const ; la tête n'est que lue
				HeadPoseCopy->CopyPoseFromSkeletalComponent(const_cast<USkeletalMeshComponent*>(SkeletalHead));
				ShowHeadCopy(HeadPoseCopy, SkeletalHead);
			}
		}
		else if (const UStaticMeshComponent* StaticHead = Cast<UStaticMeshComponent>(HeadMesh))
		{
			if (StaticHead->GetStaticMesh())
			{
				HeadCopy->SetStaticMesh(StaticHead->GetStaticMesh());
				HeadCopy->SetWorldTransform(StaticHead->GetComponentTransform());
				ShowHeadCopy(HeadCopy, StaticHead);
			}
		}
	}

	bDisintegrating = true;
	DisintegrationAge = 0.f;
	SetDissolve(0.f);
	SetShadowFollowsDissolve(true);
	UpdateTickState();
}

void ACreatureBody::ResetBody()
{
	Axis->ClearSplinePoints(true);
	for (UInstancedStaticMeshComponent* Spikes : SpikeComponents)
	{
		Spikes->ClearInstances();
	}
	GrowingSpikes.Reset();
	NextSpikeDistance = 0.f;
	bTrackingHead = false;

	bDisintegrating = false;
	DisintegrationAge = 0.f;
	SetDissolve(0.f);
	SetShadowFollowsDissolve(false);

	HeadCopy->SetVisibility(false);
	HeadCopy->SetStaticMesh(nullptr);
	HeadCopy->EmptyOverrideMaterials();
	HeadPoseCopy->SetVisibility(false);
	HeadPoseCopy->SetSkinnedAssetAndUpdate(nullptr);
	HeadPoseCopy->EmptyOverrideMaterials();
	HeadMaterials.Reset();

	if (Style && Style->Seed != 0)
	{
		Random.Initialize(Style->Seed);
	}
	else
	{
		Random.GenerateNewSeed();
	}

	UpdateTickState();
}

void ACreatureBody::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bTrackingHead && Style)
	{
		const ABoardPawn* HeadPawn = Head.Get();
		if (HeadPawn && HeadPawn->IsMoving())
		{
			SetLastAxisPoint(HeadPawn->GetActorLocation() + FVector(0.f, 0.f, Style->AxisHeight));
		}
		else
		{
			SetLastAxisPoint(StepTarget);
			bTrackingHead = false;
		}
		PlaceSpikes();
	}

	UpdateGrowth(DeltaSeconds);
	UpdateDisintegration(DeltaSeconds);
	UpdateTickState();
}

void ACreatureBody::AddAxisPoint(const FVector& Location)
{
	Axis->AddSplinePoint(Location, ESplineCoordinateSpace::World, /*bUpdateSpline*/ false);
	const ESplinePointType::Type Type = Style && Style->bSmoothCorners ? ESplinePointType::CurveClamped : ESplinePointType::Linear;
	Axis->SetSplinePointType(Axis->GetNumberOfSplinePoints() - 1, Type, /*bUpdateSpline*/ true);
}

void ACreatureBody::SetLastAxisPoint(const FVector& Location)
{
	const int32 Last = Axis->GetNumberOfSplinePoints() - 1;
	if (Last >= 0)
	{
		Axis->SetLocationAtSplinePoint(Last, Location, ESplineCoordinateSpace::World, /*bUpdateSpline*/ true);
	}
}

void ACreatureBody::PlaceSpikes()
{
	if (!Style || SpikeComponents.IsEmpty() || Axis->GetSplineLength() <= UE_KINDA_SMALL_NUMBER)
	{
		return;
	}

	const float Limit = Axis->GetSplineLength() - Style->HeadClearance;
	while (NextSpikeDistance <= Limit)
	{
		for (int32 Index = 0; Index < Style->SpikesPerRow; ++Index)
		{
			AddSpike(NextSpikeDistance);
		}
		NextSpikeDistance += FMath::Max(Style->Spacing, 1.f);
	}
}

void ACreatureBody::AddSpike(float Distance)
{
	const int32 MeshIndex = PickSpikeMesh();
	if (MeshIndex == INDEX_NONE)
	{
		return;
	}
	const FCreatureBodySpikeMesh& Entry = Style->SpikeMeshes[MeshIndex];

	const auto RandomIn = [this](const FFloatInterval& Range) { return Random.FRandRange(Range.Min, Range.Max); };

	// Repère de l'axe : X vers la tête, Y à droite, Z en haut.
	// Angles négatifs : une rotation positive autour de X irait vers la gauche, autour de Y vers la tête.
	const FQuat AxisRotation = Axis->GetQuaternionAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
	const FQuat Radial = AxisRotation * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(-RandomIn(Style->AroundAxisAngle)));
	const FQuat TiltRotation(FVector::RightVector, FMath::DegreesToRadians(-RandomIn(Style->Tilt)));
	const FQuat TwistRotation(FVector::UpVector, FMath::DegreesToRadians(RandomIn(Style->Twist)));

	// Produit de quaternions lu de droite à gauche : correction du mesh, rotation sur soi, inclinaison, puis orientation radiale
	const FQuat Rotation = Radial * TiltRotation * TwistRotation * Entry.MeshRotationOffset.Quaternion();
	const FVector Location = Axis->GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World)
		+ Radial.GetUpVector() * RandomIn(Style->AxisDistance);
	const FTransform Target(Rotation, Location, FVector(RandomIn(Style->Scale) * Entry.ScaleMultiplier));

	UInstancedStaticMeshComponent* Spikes = SpikeComponents[MeshIndex];
	if (Style->GrowDuration <= 0.f)
	{
		Spikes->AddInstance(Target, /*bWorldSpace*/ true);
		return;
	}

	FTransform Start = Target;
	Start.SetScale3D(Target.GetScale3D() * MinGrowScale);

	FGrowingSpike& Growing = GrowingSpikes.AddDefaulted_GetRef();
	Growing.ComponentIndex = MeshIndex;
	Growing.InstanceIndex = Spikes->AddInstance(Start, /*bWorldSpace*/ true);
	Growing.Target = Target;
}

int32 ACreatureBody::PickSpikeMesh()
{
	float TotalWeight = 0.f;
	for (const FCreatureBodySpikeMesh& Entry : Style->SpikeMeshes)
	{
		if (Entry.Mesh && Entry.Weight > 0.f)
		{
			TotalWeight += Entry.Weight;
		}
	}
	if (TotalWeight <= 0.f)
	{
		return INDEX_NONE;
	}

	float Roll = Random.FRandRange(0.f, TotalWeight);
	int32 LastValid = INDEX_NONE;
	for (int32 Index = 0; Index < Style->SpikeMeshes.Num(); ++Index)
	{
		const FCreatureBodySpikeMesh& Entry = Style->SpikeMeshes[Index];
		if (!Entry.Mesh || Entry.Weight <= 0.f)
		{
			continue;
		}
		LastValid = Index;
		Roll -= Entry.Weight;
		if (Roll <= 0.f)
		{
			return Index;
		}
	}
	return LastValid;
}

void ACreatureBody::UpdateGrowth(float DeltaSeconds)
{
	if (!Style || GrowingSpikes.IsEmpty())
	{
		return;
	}

	const float Duration = FMath::Max(Style->GrowDuration, UE_KINDA_SMALL_NUMBER);
	for (int32 Index = GrowingSpikes.Num() - 1; Index >= 0; --Index)
	{
		FGrowingSpike& Growing = GrowingSpikes[Index];
		Growing.Age += DeltaSeconds;
		const float Alpha = FMath::Clamp(Growing.Age / Duration, 0.f, 1.f);
		const float Growth = FMath::Max(FMath::InterpEaseOut(0.f, 1.f, Alpha, 2.f), MinGrowScale);

		FTransform Transform = Growing.Target;
		Transform.SetScale3D(Growing.Target.GetScale3D() * Growth);
		SpikeComponents[Growing.ComponentIndex]->UpdateInstanceTransform(Growing.InstanceIndex, Transform,
			/*bWorldSpace*/ true, /*bMarkRenderStateDirty*/ true, /*bTeleport*/ true);

		if (Alpha >= 1.f)
		{
			GrowingSpikes.RemoveAtSwap(Index);
		}
	}
}

void ACreatureBody::UpdateDisintegration(float DeltaSeconds)
{
	if (!bDisintegrating || !Style)
	{
		return;
	}

	DisintegrationAge += DeltaSeconds;
	const float Alpha = FMath::Clamp(DisintegrationAge / FMath::Max(Style->DisintegrationDuration, UE_KINDA_SMALL_NUMBER), 0.f, 1.f);
	SetDissolve(Alpha);
	if (Alpha >= 1.f)
	{
		ResetBody();
	}
}

void ACreatureBody::SetDissolve(float Value)
{
	if (!Style || Style->DissolveParameter.IsNone())
	{
		return;
	}
	for (UMaterialInstanceDynamic* Material : SpikeMaterials)
	{
		Material->SetScalarParameterValue(Style->DissolveParameter, Value);
	}
	for (UMaterialInstanceDynamic* Material : HeadMaterials)
	{
		Material->SetScalarParameterValue(Style->DissolveParameter, Value);
	}
}

void ACreatureBody::SetShadowFollowsDissolve(bool bEnabled)
{
	// Les Virtual Shadow Maps gardent en cache l'ombre d'un objet immobile : un changement de matériau ne l'invalide pas.
	// Always force son recalcul à chaque image, donc seulement pendant la désagrégation.
	const EShadowCacheInvalidationBehavior Behavior = bEnabled ? EShadowCacheInvalidationBehavior::Always : EShadowCacheInvalidationBehavior::Auto;

	const auto Apply = [Behavior](UPrimitiveComponent* Component)
	{
		if (Component && Component->ShadowCacheInvalidationBehavior != Behavior)
		{
			Component->ShadowCacheInvalidationBehavior = Behavior;
			Component->MarkRenderStateDirty();
		}
	};
	for (UInstancedStaticMeshComponent* Spikes : SpikeComponents)
	{
		Apply(Spikes);
	}
	Apply(HeadCopy);
	Apply(HeadPoseCopy);
}

void ACreatureBody::ShowHeadCopy(UMeshComponent* Copy, const UMeshComponent* Source)
{
	// Toujours de nouveaux matériaux dynamiques : ceux de la tête peuvent déjà en être (effets de lumière)
	// et doivent rester intacts pour sa réapparition
	for (int32 Slot = 0; Slot < Source->GetNumMaterials(); ++Slot)
	{
		UMaterialInterface* SourceMaterial = Source->GetMaterial(Slot);
		if (!SourceMaterial)
		{
			continue;
		}
		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(SourceMaterial, this);
		Copy->SetMaterial(Slot, Material);
		HeadMaterials.Add(Material);
	}
	Copy->SetVisibility(true);
}

void ACreatureBody::SpawnDisintegrationParticles(const UMeshComponent* HeadMesh) const
{
	UNiagaraSystem* System = Style ? Style->DisintegrationParticles.Get() : nullptr;
	if (!System)
	{
		return;
	}

	if (Axis->GetNumberOfSplinePoints() > 1)
	{
		const float Length = Axis->GetSplineLength();
		const float Step = FMath::Max(Style->ParticlesSpacing, 10.f);
		for (float Distance = 0.f; Distance <= Length; Distance += Step)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, System,
				Axis->GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World),
				Axis->GetRotationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World));
		}
	}

	if (HeadMesh)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, System, HeadMesh->GetComponentLocation(), HeadMesh->GetComponentRotation());
	}
}

void ACreatureBody::UpdateTickState()
{
	SetActorTickEnabled(bTrackingHead || !GrowingSpikes.IsEmpty() || bDisintegrating);
}
