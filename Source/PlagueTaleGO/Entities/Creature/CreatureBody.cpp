#include "CreatureBody.h"

#include "CreatureBodyStyle.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SplineComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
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

		for (int32 Slot = 0; Slot < Spikes->GetNumMaterials(); ++Slot)
		{
			if (UMaterialInstanceDynamic* Material = Spikes->CreateDynamicMaterialInstance(Slot))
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

void ACreatureBody::Disintegrate(const UStaticMeshComponent* HeadMesh)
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

	if (Style->bDisintegrateHead && HeadMesh && HeadMesh->GetStaticMesh())
	{
		HeadCopy->SetStaticMesh(HeadMesh->GetStaticMesh());
		HeadCopy->SetWorldTransform(HeadMesh->GetComponentTransform());

		// Toujours de nouveaux matériaux dynamiques : ceux de la tête peuvent déjà en être (effets de lumière)
		// et doivent rester intacts pour sa réapparition
		for (int32 Slot = 0; Slot < HeadMesh->GetNumMaterials(); ++Slot)
		{
			UMaterialInterface* Source = HeadMesh->GetMaterial(Slot);
			if (!Source)
			{
				continue;
			}
			UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Source, this);
			HeadCopy->SetMaterial(Slot, Material);
			HeadMaterials.Add(Material);
		}
		HeadCopy->SetVisibility(true);
	}

	bDisintegrating = true;
	DisintegrationAge = 0.f;
	SetDissolve(0.f);
#if !UE_BUILD_SHIPPING
	DebugLoggedQuarter = 0;
	LogDissolveState(TEXT("Début de la désagrégation"), 0.f, /*bDetailed*/ true);
#endif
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

	HeadCopy->SetVisibility(false);
	HeadCopy->SetStaticMesh(nullptr);
	HeadCopy->EmptyOverrideMaterials();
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
#if !UE_BUILD_SHIPPING
	const int32 Quarter = FMath::FloorToInt(Alpha * 4.f);
	if (Quarter > DebugLoggedQuarter)
	{
		DebugLoggedQuarter = Quarter;
		LogDissolveState(TEXT("Désagrégation"), Alpha, /*bDetailed*/ false);
	}
#endif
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

void ACreatureBody::SpawnDisintegrationParticles(const UStaticMeshComponent* HeadMesh) const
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

// ---------------------------------------------------------------------------
// Debug TEMPORAIRE : diagnostic du dissolve (à retirer)
// ---------------------------------------------------------------------------
#if WITH_EDITOR
void ACreatureBody::DebugSetDissolve()
{
	SetDissolve(DebugDissolveValue);
	LogDissolveState(TEXT("Debug Set Dissolve"), DebugDissolveValue, /*bDetailed*/ true);
}
#endif

#if !UE_BUILD_SHIPPING
void ACreatureBody::LogDissolveState(const TCHAR* Context, float Value, bool bDetailed) const
{
	const FName Parameter = Style ? Style->DissolveParameter : NAME_None;
	UE_LOG(LogPlagueTaleGO, Log, TEXT("[CreatureBody] %s : %s = %.3f envoyé à %d matériau(x) de piques et %d de tête."),
		Context, *Parameter.ToString(), Value, SpikeMaterials.Num(), HeadMaterials.Num());
	if (!bDetailed)
	{
		return;
	}

	for (const UInstancedStaticMeshComponent* Spikes : SpikeComponents)
	{
		const UStaticMesh* Mesh = Spikes ? Spikes->GetStaticMesh() : nullptr;
		if (!Mesh)
		{
			continue;
		}
		UE_LOG(LogPlagueTaleGO, Log, TEXT("[CreatureBody]   Mesh %s : %d instance(s), Nanite %s, Overlay Material %s"),
			*Mesh->GetName(), Spikes->GetInstanceCount(), Mesh->IsNaniteEnabled() ? TEXT("oui") : TEXT("non"),
			*GetNameSafe(Spikes->GetOverlayMaterial()));

		for (int32 Slot = 0; Slot < Spikes->GetNumMaterials(); ++Slot)
		{
			const UMaterialInterface* Rendered = Spikes->GetMaterial(Slot);
			const UMaterialInstanceDynamic* Dynamic = Cast<UMaterialInstanceDynamic>(Rendered);
			const UMaterialInterface* Parent = Dynamic ? Dynamic->Parent.Get() : Rendered;

			// Interrogé sur le parent : un matériau dynamique accepte une valeur même pour un paramètre qui n'existe pas
			float ParentValue = 0.f;
			const bool bParameterExists = Parent && Parent->GetScalarParameterValue(FHashedMaterialParameterInfo(Parameter), ParentValue);
			float CurrentValue = 0.f;
			if (Dynamic)
			{
				Dynamic->GetScalarParameterValue(FHashedMaterialParameterInfo(Parameter), CurrentValue);
			}

			UE_LOG(LogPlagueTaleGO, Log,
				TEXT("[CreatureBody]     Slot %d : rendu %s (dynamique : %s, reçoit la valeur : %s), parent %s, paramètre trouvé : %s (défaut %.3f), valeur actuelle %.3f, Blend Mode %s, Clip %.3f"),
				Slot, *GetNameSafe(Rendered), Dynamic ? TEXT("oui") : TEXT("non"),
				Dynamic && SpikeMaterials.Contains(Dynamic) ? TEXT("oui") : TEXT("non"),
				*GetNameSafe(Parent), bParameterExists ? TEXT("oui") : TEXT("NON"), ParentValue, CurrentValue,
				Rendered ? *StaticEnum<EBlendMode>()->GetNameStringByValue(static_cast<int64>(Rendered->GetBlendMode())) : TEXT("-"),
				Rendered ? Rendered->GetOpacityMaskClipValue() : 0.f);
		}
	}
}
#endif
