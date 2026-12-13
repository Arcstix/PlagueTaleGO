#include "LightArtefactBeam.h"
#include "PlagueTaleGO/PlagueTaleGO.h"

#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Paramètres du matériau (contrat de M_LightBeamPreview)
	const FName BeamStartParam(TEXT("BeamStart"));
	const FName BeamDirParam(TEXT("BeamDir"));
	const FName BeamRightParam(TEXT("BeamRight"));
	const FName BeamLengthParam(TEXT("BeamLength"));
	const FName BeamHalfWidthParam(TEXT("BeamHalfWidth"));            // demi-largeur au BOUT du cône
	const FName BeamStartHalfWidthParam(TEXT("BeamStartHalfWidth"));  // demi-largeur au départ du cône
	const FName CircleCenterParam(TEXT("CircleCenter"));
	const FName CircleRadiusParam(TEXT("CircleRadius"));              // 0 = pas de cercle (rayon seul)
	const FName BeamColorParam(TEXT("BeamColor"));
	const FName BeamIntensityParam(TEXT("BeamIntensity"));

	// Le plan de base d'UE fait 100 × 100 cm, centré sur son pivot, face vers +Z
	constexpr float PlaneSize = 100.f;

	// Créé par Scripts/Python/create_light_beam_preview_material.py. Remplaçable dans BP_LightArtefact (Preview Beam > Beam Material)
	const TCHAR* DefaultBeamMaterialPath = TEXT("/Game/Materials/M_LightBeamPreview.M_LightBeamPreview");
}

ALightArtefactBeam::ALightArtefactBeam()
{
	// Tick seulement pendant un changement de niveau (apparition, survol, disparition)
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);

	BeamMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BeamMesh"));
	BeamMesh->SetupAttachment(RootComponent);
	BeamMesh->SetMobility(EComponentMobility::Movable);
	// Aucune collision : le clic doit atteindre les cases en dessous
	BeamMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BeamMesh->SetCastShadow(false);

	Light = CreateDefaultSubobject<USpotLightComponent>(TEXT("Light"));
	Light->SetupAttachment(RootComponent);
	// Lumière dynamique : elle naît et meurt en jeu
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(0.f);
	Light->SetCastShadows(false);   // aperçu discret : pas d'ombre (moins cher, moins chargé)

	// ConstructorHelpers charge un asset depuis le constructeur C++ (uniquement là)
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (PlaneMesh.Succeeded())
	{
		BeamMesh->SetStaticMesh(PlaneMesh.Object);
	}
}

void ALightArtefactBeam::Show(const FLightArtefactBeamSettings& InSettings, const FVector& Start, const FVector& End, float CellSize, const FVector& LightSource)
{
	Settings = InSettings;

	const FVector Delta = End - Start;
	const float Length = Delta.Size2D();
	const FVector Direction = FVector(Delta.X, Delta.Y, 0.f).GetSafeNormal();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Direction);
	// Cône (demande GP, 12/12/2026, façon Darkwood) : étroit au départ, large au bout
	const float HalfWidth = 0.5f * CellSize * Settings.WidthRatio;
	const float StartHalfWidth = 0.5f * CellSize * Settings.StartWidthRatio;

	// --- Rayon au sol : le plan est étiré de Start à End, centré entre les deux, aussi large que le bout du cône ---
	SetActorLocationAndRotation((Start + End) * 0.5f, Direction.IsNearlyZero() ? FRotator::ZeroRotator : Direction.Rotation());
	BeamMesh->SetWorldScale3D(FVector(Length / PlaneSize, 2.f * FMath::Max(HalfWidth, StartHalfWidth) / PlaneSize, 1.f));

	if (CreateBeamMID())
	{
		// Le matériau calcule le dégradé dans le monde à partir de ces valeurs : il ne dépend pas des UV du plan
		BeamMID->SetVectorParameterValue(BeamStartParam, FLinearColor(Start));
		BeamMID->SetVectorParameterValue(BeamDirParam, FLinearColor(Direction));
		BeamMID->SetVectorParameterValue(BeamRightParam, FLinearColor(Right));
		BeamMID->SetScalarParameterValue(BeamLengthParam, FMath::Max(Length, 1.f));
		BeamMID->SetScalarParameterValue(BeamHalfWidthParam, FMath::Max(HalfWidth, 1.f));
		BeamMID->SetScalarParameterValue(BeamStartHalfWidthParam, FMath::Max(StartHalfWidth, 1.f));
		BeamMID->SetScalarParameterValue(CircleRadiusParam, 0.f);   // rayon seul : le cercle est un autre acteur
	}

	// --- Spot doux : de la source au-dessus du joueur vers le bout du rayon ---
	Light->SetVisibility(Settings.bUseLight);
	if (Settings.bUseLight)
	{
		const FVector Aim = End - LightSource;
		const float Reach = Aim.Size();
		Light->SetWorldLocationAndRotation(LightSource, Aim.IsNearlyZero() ? FRotator::ZeroRotator : Aim.Rotation());
		// Cône à la largeur du rayon au bout : un cône s'élargit avec la distance
		const float ConeAngle = Reach > KINDA_SMALL_NUMBER ? FMath::RadiansToDegrees(FMath::Atan(HalfWidth * 1.5f / Reach)) : 20.f;
		Light->SetOuterConeAngle(FMath::Clamp(ConeAngle, 2.f, 60.f));
		Light->SetInnerConeAngle(ConeAngle * FMath::Clamp(Settings.InnerConeRatio, 0.f, 1.f));
		Light->SetAttenuationRadius(FMath::Max(Reach + 0.3f * CellSize, 100.f));
		Light->SetLightColor(Settings.Color);
		Light->SetVolumetricScatteringIntensity(Settings.VolumetricScattering);
	}

	Level = 0.f;
	ApplyLevel();
	TargetLevel = Settings.IdleLevel;
	SetActorTickEnabled(true);
}

void ALightArtefactBeam::ShowCircle(const FLightArtefactBeamSettings& InSettings, const FVector& Center, float CellSize, const FVector& LightSource)
{
	Settings = InSettings;
	bIsCircle = true;
	const float Radius = FMath::Max(Settings.CircleRadiusCells * CellSize, 1.f);

	// --- Disque au sol : plan carré centré sur le joueur, aussi large que le cercle ---
	SetActorLocationAndRotation(Center, FRotator::ZeroRotator);
	BeamMesh->SetWorldScale3D(FVector(2.f * Radius / PlaneSize, 2.f * Radius / PlaneSize, 1.f));

	if (CreateBeamMID())
	{
		BeamMID->SetVectorParameterValue(CircleCenterParam, FLinearColor(Center));
		BeamMID->SetScalarParameterValue(CircleRadiusParam, Radius);
		BeamMID->SetScalarParameterValue(BeamLengthParam, 0.f);   // pas de cône
	}

	// --- Spot vertical : éclaire vraiment le sol et les objets autour du joueur ---
	Light->SetVisibility(Settings.bUseLight);
	if (Settings.bUseLight)
	{
		const float Height = FMath::Max(LightSource.Z - Center.Z, 10.f);
		Light->SetWorldLocationAndRotation(LightSource, FRotator(-90.f, 0.f, 0.f));   // pointe vers le bas
		const float ConeAngle = FMath::RadiansToDegrees(FMath::Atan(Radius * 1.2f / Height));
		Light->SetOuterConeAngle(FMath::Clamp(ConeAngle, 5.f, 80.f));
		Light->SetInnerConeAngle(ConeAngle * FMath::Clamp(Settings.InnerConeRatio, 0.f, 1.f));
		Light->SetAttenuationRadius(FMath::Max(Height * 2.f + Radius, 100.f));
		Light->SetLightColor(Settings.Color);
		Light->SetVolumetricScatteringIntensity(Settings.VolumetricScattering);
	}

	Level = 0.f;
	ApplyLevel();
	TargetLevel = Settings.CircleLevel;
	SetActorTickEnabled(true);
}

UMaterialInstanceDynamic* ALightArtefactBeam::CreateBeamMID()
{
	// Matériau par défaut chargé ici plutôt qu'avec ConstructorHelpers : ainsi il est trouvé dès que le script Python
	// l'a créé, sans redémarrer l'éditeur. LOAD_NoWarn : pas d'avertissement s'il n'existe pas encore.
	UMaterialInterface* Material = Settings.BeamMaterial.Get();
	if (!Material)
	{
		Material = LoadObject<UMaterialInterface>(nullptr, DefaultBeamMaterialPath, nullptr, LOAD_NoWarn);
	}
	if (!Material)
	{
		// Sans matériau, le plan afficherait le damier gris par défaut : on le cache
		BeamMesh->SetVisibility(false);
		UE_LOG(LogPlagueTaleGO, Warning, TEXT("[ItemUse] Rayon d'aperçu sans matériau : lancer Scripts/Python/create_light_beam_preview_material.py."));
		return nullptr;
	}
	BeamMID = UMaterialInstanceDynamic::Create(Material, this);
	BeamMesh->SetMaterial(0, BeamMID);
	BeamMID->SetVectorParameterValue(BeamColorParam, Settings.Color);
	return BeamMID;
}

void ALightArtefactBeam::SetHovered(bool bHovered)
{
	if (bDestroyWhenOff || bIsCircle)
	{
		return;   // en train de s'éteindre, ou cercle (toujours au même niveau) : le survol ne compte pas
	}
	TargetLevel = bHovered ? 1.f : Settings.IdleLevel;
	SetActorTickEnabled(true);
}

void ALightArtefactBeam::FadeOutAndDestroy()
{
	bDestroyWhenOff = true;
	TargetLevel = 0.f;
	SetActorTickEnabled(true);
}

void ALightArtefactBeam::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Vitesse constante : passer de 0 à 1 prend BlendTime secondes
	Level = FMath::FInterpConstantTo(Level, TargetLevel, DeltaSeconds, 1.f / FMath::Max(Settings.BlendTime, 0.01f));
	ApplyLevel();

	if (FMath::IsNearlyEqual(Level, TargetLevel))
	{
		if (bDestroyWhenOff)
		{
			Destroy();
			return;
		}
		SetActorTickEnabled(false);
	}
}

void ALightArtefactBeam::ApplyLevel()
{
	// Courbe douce (smoothstep) : le rayon apparaît et s'éteint sans à-coup
	const float Eased = FMath::SmoothStep(0.f, 1.f, Level);
	if (BeamMID)
	{
		BeamMID->SetScalarParameterValue(BeamIntensityParam, Settings.BeamIntensity * Eased);
	}
	if (Settings.bUseLight)
	{
		Light->SetIntensity(Settings.LightIntensity * Eased);
	}
}
