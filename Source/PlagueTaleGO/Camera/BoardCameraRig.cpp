// Fill out your copyright notice in the Description page of Project Settings.


#include "BoardCameraRig.h"

#include "BoardCameraBehavior.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PlagueTaleGO/PlagueTaleGO.h"

namespace
{
	// En dessous de ces écarts, la cible est considérée comme atteinte
	constexpr float PivotTolerance = 0.5f;       // cm
	constexpr float AngleTolerance = 0.05f;      // degrés
	constexpr float ArmLengthTolerance = 0.5f;   // cm
}

// Sets default values
ABoardCameraRig::ABoardCameraRig()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;   // tick seulement pendant un mouvement

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(Root);
	SpringArm->bDoCollisionTest = false;          // le décor ne rapproche jamais la caméra
	SpringArm->bUsePawnControlRotation = false;
	SpringArm->bEnableCameraLag = false;          // le lissage est fait par le rig
	SpringArm->bEnableCameraRotationLag = false;
	SpringArm->SetUsingAbsoluteRotation(true);    // l'orientation ne dépend que de la pose

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);

	// Trouvé par ABoardPlayerController::SetupBoardCamera
	Tags.Add(TEXT("BoardCamera"));
}

// Called when the game starts or when spawned
void ABoardCameraRig::BeginPlay()
{
	Super::BeginPlay();
	// Le bras se met à jour après le rig dans la même image : pas d'image de retard
	SpringArm->PrimaryComponentTick.AddPrerequisite(this, PrimaryActorTick);

	// Valeurs réglées dans le BP / le niveau, restaurées après chaque secousse
	BaseFieldOfView = Camera->FieldOfView;
	BaseCameraLocation = Camera->GetRelativeLocation();
	BaseCameraRotation = Camera->GetRelativeRotation();

	SetTargetPose(GetFramingPose(), true);

	if (Behavior)
	{
		Behavior->Activate(this);
	}
}

void ABoardCameraRig::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Behavior)
	{
		Behavior->Deactivate();
	}
	Super::EndPlay(EndPlayReason);
}

void ABoardCameraRig::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Aperçu dans l'éditeur : la caméra est déjà à sa pose de départ
	ApplyArm(GetFramingPose());
}

FBoardCameraPose ABoardCameraRig::GetFramingPose() const
{
	FBoardCameraPose Pose;
	Pose.Pivot = GetActorLocation();
	Pose.Pitch = StartPitch;
	Pose.Yaw = StartYaw;
	Pose.ArmLength = StartArmLength;
	return Pose;
}

void ABoardCameraRig::ApplyPose(const FBoardCameraPose& Pose)
{
	SetActorLocation(Pose.Pivot);
	ApplyArm(Pose);
}

void ABoardCameraRig::ApplyArm(const FBoardCameraPose& Pose)
{
	SpringArm->SetWorldRotation(Pose.GetRotation());
	SpringArm->TargetArmLength = Pose.ArmLength;
}

bool ABoardCameraRig::HasReachedTarget() const
{
	return FVector::Dist(CurrentPose.Pivot, TargetPose.Pivot) <= PivotTolerance
		&& FMath::Abs(FRotator::NormalizeAxis(CurrentPose.Pitch - TargetPose.Pitch)) <= AngleTolerance
		&& FMath::Abs(FRotator::NormalizeAxis(CurrentPose.Yaw - TargetPose.Yaw)) <= AngleTolerance
		&& FMath::Abs(CurrentPose.ArmLength - TargetPose.ArmLength) <= ArmLengthTolerance;
}

// Called every frame
void ABoardCameraRig::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bPoseMoving)
	{
		CurrentPose.Pivot = FMath::VInterpTo(CurrentPose.Pivot, TargetPose.Pivot, DeltaTime, PivotSpeed);

		// RInterpTo prend le chemin le plus court : de 350° à 10°, la caméra passe par 0°
		const FRotator NewRotation = FMath::RInterpTo(CurrentPose.GetRotation(), TargetPose.GetRotation(), DeltaTime, RotationSpeed);
		CurrentPose.Pitch = NewRotation.Pitch;
		CurrentPose.Yaw = NewRotation.Yaw;

		CurrentPose.ArmLength = FMath::FInterpTo(CurrentPose.ArmLength, TargetPose.ArmLength, DeltaTime, ArmLengthSpeed);

		if (HasReachedTarget())
		{
			CurrentPose = TargetPose;     // on termine pile sur la cible
			bPoseMoving = false;
		}

		ApplyPose(CurrentPose);
	}

	// Effets par-dessus la pose : maintenu (poursuite) + ponctuel (apparition…), additionnés puis appliqués une fois
	if (bImpactActive || bPulseActive)
	{
		FVector Offset = FVector::ZeroVector;
		float Zoom = 0.f;
		UpdateImpact(DeltaTime, Offset, Zoom);
		const float FocusWeight = UpdatePulse(DeltaTime, Offset, Zoom);
		ApplyCameraEffects(Offset, Zoom, FocusWeight);
	}
	if (bVignetteActive)
	{
		UpdateVignette(DeltaTime);
	}
	if (bWaveActive)
	{
		UpdateVignetteWave(DeltaTime);
	}
	RefreshTickEnabled();
}

void ABoardCameraRig::SetTargetPose(const FBoardCameraPose& NewTarget, bool bInstant)
{
	TargetPose = NewTarget;

	if (bInstant)
	{
		CurrentPose = TargetPose;
		ApplyPose(CurrentPose);
		bPoseMoving = false;
	}
	else
	{
		bPoseMoving = !HasReachedTarget();
	}
	RefreshTickEnabled();
}

void ABoardCameraRig::RefreshTickEnabled()
{
	SetActorTickEnabled(bPoseMoving || bImpactActive || bPulseActive || bVignetteActive || bWaveActive);
}

void ABoardCameraRig::PlayPulse(const FBoardCameraPulse& Pulse, const FVector& FocusLocation)
{
	ActivePulse = Pulse;
	PulseFocus = FocusLocation;
	PulseTime = 0.f;
	PulseSeed = FMath::FRandRange(0.f, 1000.f);
	bPulseActive = true;
	RefreshTickEnabled();
}

float ABoardCameraRig::UpdatePulse(float DeltaTime, FVector& OutOffset, float& OutZoom)
{
	if (!bPulseActive)
	{
		return 0.f;
	}
	PulseTime += DeltaTime;
	if (PulseTime >= FMath::Max(ActivePulse.Duration, ActivePulse.ZoomDuration))
	{
		bPulseActive = false;
		return 0.f;
	}

	// Enveloppe : montée en RiseTime, puis extinction douce jusqu'à Duration (0 au-delà).
	// Montée adoucie aux deux bouts (InOut) : utile pour le zoom, plus lent ; le tremblement monte trop vite pour la voir
	auto Envelope = [this](float RiseTime, float InDuration)
	{
		const float Duration = FMath::Max(InDuration, KINDA_SMALL_NUMBER);
		if (PulseTime >= Duration)
		{
			return 0.f;
		}
		const float Rise = FMath::Min(RiseTime, Duration * 0.9f);
		if (Rise > KINDA_SMALL_NUMBER && PulseTime < Rise)
		{
			return FMath::InterpEaseInOut(0.f, 1.f, PulseTime / Rise, 2.f);
		}
		const float Fall = (PulseTime - Rise) / FMath::Max(Duration - Rise, KINDA_SMALL_NUMBER);
		return FMath::Square(1.f - FMath::Clamp(Fall, 0.f, 1.f));
	};
	const float Weight = Envelope(ActivePulse.RiseTime, ActivePulse.Duration);            // tremblement
	const float ZoomWeight = Envelope(ActivePulse.ZoomRiseTime, ActivePulse.ZoomDuration); // zoom + rotation

	// Même bruit que l'effet maintenu, plus fort et plus rapide
	const float NoiseTime = PulseTime * ActivePulse.ShakeFrequency;
	const FVector Noise(0.f,
		FMath::PerlinNoise1D(PulseSeed + NoiseTime),
		FMath::PerlinNoise1D(PulseSeed + 500.f + NoiseTime));
	OutOffset += Noise * ActivePulse.ShakeAmplitude * Weight;
	OutZoom += ActivePulse.ZoomFOV * ZoomWeight;
	return ZoomWeight;
}

void ABoardCameraRig::ApplyCameraEffects(const FVector& Offset, float Zoom, float FocusWeight)
{
	Camera->SetRelativeLocation(BaseCameraLocation + Offset);
	Camera->SetFieldOfView(BaseFieldOfView - Zoom);
	Camera->SetRelativeRotation(BaseCameraRotation);

	if (FocusWeight <= 0.f || ActivePulse.FocusStrength <= 0.f)
	{
		return;
	}
	// « Vers elle » : la caméra tourne un peu vers la cible du coup (part FocusStrength du chemin, MaxFocusAngle au plus).
	// Calculé dans le monde depuis la rotation hors effet, puis réappliqué : la pose et le bras ne sont pas touchés
	const FQuat BaseQuat = Camera->GetComponentQuat();
	const FVector ToFocus = (PulseFocus - Camera->GetComponentLocation()).GetSafeNormal();
	if (ToFocus.IsNearlyZero())
	{
		return;
	}
	const FQuat FullTurn = FQuat::FindBetweenNormals(BaseQuat.GetForwardVector(), ToFocus);
	const float FullAngle = FMath::RadiansToDegrees(FullTurn.GetAngle());
	if (FullAngle <= KINDA_SMALL_NUMBER)
	{
		return;
	}
	const float WantedAngle = FMath::Min(FullAngle * ActivePulse.FocusStrength, ActivePulse.MaxFocusAngle) * FocusWeight;
	const FQuat Turn = FQuat::Slerp(FQuat::Identity, FullTurn, WantedAngle / FullAngle);
	Camera->SetWorldRotation(Turn * BaseQuat);
}

void ABoardCameraRig::StartImpact(UObject* Source, const FBoardCameraImpact& Impact)
{
	if (!Source)
	{
		return;
	}
	ImpactSources.AddUnique(Source);
	ActiveImpact = Impact;
	if (!bImpactActive)
	{
		// Nouvel effet. Sinon : il continue, et zoom / amplitude glissent vers les nouvelles valeurs (UpdateImpact)
		ImpactDelayLeft = FMath::Max(Impact.Delay, 0.f);
		ImpactSeed = FMath::FRandRange(0.f, 1000.f);   // un tremblement différent à chaque fois
		ImpactTime = 0.f;
		CurrentImpactZoom = Impact.ZoomFOV;
		CurrentImpactShake = Impact.ShakeAmplitude;
		bImpactActive = true;
	}
	RefreshTickEnabled();
}

// ---------------------------------------------------------------------------
// Vignette de couleur (post-process)
// ---------------------------------------------------------------------------
void ABoardCameraRig::StartVignette(UObject* Source, const FBoardCameraVignette& Vignette, AActor* FlowFrom, AActor* FlowTo)
{
	if (!Source || !EnsureVignetteMID())
	{
		return;
	}

	VignetteSources.AddUnique(Source);
	ActiveVignette = Vignette;
	VignetteMID->SetVectorParameterValue(TEXT("DustColorA"), Vignette.DustColorA);
	VignetteMID->SetVectorParameterValue(TEXT("DustColorB"), Vignette.DustColorB);
	VignetteMID->SetScalarParameterValue(TEXT("GrainDensity"), Vignette.GrainDensity);
	VignetteMID->SetScalarParameterValue(TEXT("GrainSize"), Vignette.GrainSize);
	VignetteMID->SetScalarParameterValue(TEXT("GrainStretch"), Vignette.GrainStretch);
	VignetteMID->SetScalarParameterValue(TEXT("VignetteRadius"), Vignette.Radius);
	VignetteMID->SetScalarParameterValue(TEXT("VignetteSoftness"), Vignette.Softness);
	VignetteMID->SetScalarParameterValue(TEXT("EdgeCoverage"), Vignette.EdgeCoverage);
	VignetteMID->SetScalarParameterValue(TEXT("TowardSideBoost"), Vignette.TowardSideBoost);
	VignetteMID->SetScalarParameterValue(TEXT("ZigzagShare"), Vignette.ZigzagShare);
	VignetteMID->SetScalarParameterValue(TEXT("ZigzagAmplitude"), Vignette.ZigzagAmplitude);
	VignetteMID->SetScalarParameterValue(TEXT("ZigzagRate"), Vignette.ZigzagRate);
	VignetteMID->SetVectorParameterValue(TEXT("HazeColor"), Vignette.HazeColor);
	VignetteMID->SetScalarParameterValue(TEXT("HazeOpacity"), Vignette.HazeOpacity);
	VignetteMID->SetScalarParameterValue(TEXT("HazeRadius"), Vignette.HazeRadius);
	VignetteMID->SetScalarParameterValue(TEXT("HazeSoftness"), Vignette.HazeSoftness);
	VignetteMID->SetScalarParameterValue(TEXT("DarkRadius"), Vignette.DarkRadius);
	VignetteMID->SetScalarParameterValue(TEXT("DarkSoftness"), Vignette.DarkSoftness);
	// DarkOpacity n'est pas envoyée ici : elle glisse vers la nouvelle valeur dans UpdateVignette.
	// La vitesse (AspirationSpeed) non plus : le rig fait avancer les grains lui-même (UpdateVignetteFlow)
	VignetteFlowFrom = FlowFrom;
	VignetteFlowTo = FlowTo;
	if (!bVignetteActive)
	{
		// Nouvelle vignette : la direction repart de celle du moment (pas de virage depuis l'ancienne),
		// l'obscurité part directement de sa valeur (le fondu d'entrée s'en charge)
		VignetteFlowDirection = FVector2D::ZeroVector;
		CurrentVignetteDark = Vignette.DarkOpacity;
		bVignetteActive = true;
		RefreshVignetteBlendable();
	}
	RefreshTickEnabled();
}

bool ABoardCameraRig::EnsureVignetteMID()
{
	if (VignetteMID)
	{
		return true;
	}
	// Matériau par défaut chargé ici (pas avec ConstructorHelpers) : trouvé dès que le script Python l'a créé.
	// LOAD_NoWarn : pas d'avertissement s'il n'existe pas encore
	UMaterialInterface* Material = VignetteMaterial ? VignetteMaterial.Get()
		: LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_PP_DustVignette.M_PP_DustVignette"), nullptr, LOAD_NoWarn);
	if (!Material)
	{
		UE_LOG(LogPlagueTaleGO, Warning, TEXT("[Camera] Vignette sans matériau : lancer Scripts/Python/create_dust_vignette_material.py."));
		return false;
	}
	// Copie dynamique : ses paramètres changent à chaque image sans toucher l'asset
	VignetteMID = UMaterialInstanceDynamic::Create(Material, this);
	return VignetteMID != nullptr;
}

void ABoardCameraRig::StopVignette(UObject* Source)
{
	VignetteSources.Remove(Source);
	// L'effacement se fait dans UpdateVignette (plus aucune source valide)
}

void ABoardCameraRig::UpdateVignette(float DeltaTime)
{
	VignetteSources.RemoveAll([](const TWeakObjectPtr<UObject>& Source) { return !Source.IsValid(); });
	const bool bRequested = VignetteSources.Num() > 0;

	// Poids : monte vers 1 en BlendInTime tant que c'est demandé, redescend vers 0 en BlendOutTime sinon
	const float BlendTime = bRequested ? ActiveVignette.BlendInTime : ActiveVignette.BlendOutTime;
	const float Step = BlendTime > KINDA_SMALL_NUMBER ? DeltaTime / BlendTime : 1.f;
	VignetteWeight = FMath::Clamp(VignetteWeight + (bRequested ? Step : -Step), 0.f, 1.f);

	if (VignetteMID)
	{
		const float Eased = FMath::InterpEaseInOut(0.f, 1.f, VignetteWeight, 2.f);
		VignetteMID->SetScalarParameterValue(TEXT("VignetteAmount"), ActiveVignette.Intensity * Eased);

		// Obscurité : glisse vers la valeur demandée (ex. inspiration sombre → poursuite sans obscurité), sans saut
		CurrentVignetteDark = FMath::FInterpTo(CurrentVignetteDark, ActiveVignette.DarkOpacity, DeltaTime, DarkBlendSpeed);
		VignetteMID->SetScalarParameterValue(TEXT("DarkOpacity"), CurrentVignetteDark);
	}
	UpdateVignetteFlow(DeltaTime);

	if (!bRequested && VignetteWeight <= 0.f)
	{
		// Fin : le matériau est retiré du post-process (aucun coût quand plus rien ne joue).
		// VignetteAmount est à 0 : une vague qui joue encore n'affiche que ses propres grains
		bVignetteActive = false;
		RefreshVignetteBlendable();
	}
}

void ABoardCameraRig::UpdateVignetteFlow(float DeltaTime)
{
	if (!VignetteMID || !Camera)
	{
		return;
	}

	const FVector2D Target = ComputeScreenFlow(VignetteFlowFrom.Get(), VignetteFlowTo.Get());
	if (!Target.IsZero())
	{
		if (VignetteFlowDirection.IsZero())
		{
			VignetteFlowDirection = Target;
		}
		else
		{
			// Lissage exponentiel : la direction tourne en douceur quand le joueur ou la Créature change de côté
			const float Alpha = 1.f - FMath::Exp(-ActiveVignette.DirectionBlendSpeed * DeltaTime);
			const FVector2D Blended = FMath::Lerp(VignetteFlowDirection, Target, Alpha).GetSafeNormal();
			// Demi-tour exact : le mélange passe par zéro, on prend directement la nouvelle direction
			VignetteFlowDirection = Blended.IsZero() ? Target : Blended;
		}
	}

	// Les grains avancent dans la direction actuelle. Cumulé ici (et non Time × direction dans le matériau) pour qu'un
	// changement de direction ne fasse pas sauter tous les grains. Ramené dans [-1000, 1000] : précision des float
	// (un seul saut des grains, après plus d'une heure de poursuite)
	const float Step = ActiveVignette.AspirationSpeed * DeltaTime;
	VignetteFlowOffset += VignetteFlowDirection * Step;
	VignetteFlowOffset.X = FMath::Fmod(VignetteFlowOffset.X, 1000.0);
	VignetteFlowOffset.Y = FMath::Fmod(VignetteFlowOffset.Y, 1000.0);
	if (!VignetteFlowDirection.IsZero())
	{
		VignetteFlowDistance = FMath::Fmod(VignetteFlowDistance + Step, 1000.f);
	}

	VignetteMID->SetVectorParameterValue(TEXT("FlowDirection"),
		FLinearColor(VignetteFlowDirection.X, VignetteFlowDirection.Y, 0.f, 0.f));
	VignetteMID->SetVectorParameterValue(TEXT("FlowOffset"),
		FLinearColor(VignetteFlowOffset.X, VignetteFlowOffset.Y, 0.f, 0.f));
	VignetteMID->SetScalarParameterValue(TEXT("FlowDistance"), VignetteFlowDistance);
}

FVector2D ABoardCameraRig::ComputeScreenFlow(const AActor* From, const AActor* To) const
{
	if (!Camera || !From || !To)
	{
		return FVector2D::ZeroVector;
	}
	// Direction From → To vue par la caméra. On projette l'écart monde sur les axes droite / haut de la caméra
	// (projection sans perspective) : ça marche même si l'un des deux est hors champ ou derrière la caméra,
	// là où une vraie projection à l'écran échouerait. y de l'écran vers le bas, comme ViewportUV dans le matériau
	const FVector Delta = To->GetActorLocation() - From->GetActorLocation();
	const FVector2D Flow(FVector::DotProduct(Delta, Camera->GetRightVector()), -FVector::DotProduct(Delta, Camera->GetUpVector()));
	return Flow.GetSafeNormal();   // nul si les deux sont l'un sur l'autre (vue du dessus)
}

void ABoardCameraRig::RefreshVignetteBlendable()
{
	const bool bWanted = bVignetteActive || bWaveActive;
	if (!Camera || !VignetteMID || bWanted == bVignetteBlendableOn)
	{
		return;
	}
	bVignetteBlendableOn = bWanted;
	// Un « blendable » est un matériau post-process ajouté aux réglages de la caméra (équivalent d'un effet de
	// Post Process Volume, mais propre à cette caméra). Poids 1 : la force est gérée par VignetteAmount / WaveAmount
	TArray<FWeightedBlendable>& Blendables = Camera->PostProcessSettings.WeightedBlendables.Array;
	Blendables.RemoveAll([this](const FWeightedBlendable& Blendable) { return Blendable.Object == VignetteMID; });
	if (bWanted)
	{
		Blendables.Add(FWeightedBlendable(1.f, VignetteMID));
	}
}

// ---------------------------------------------------------------------------
// Vague de poussière ponctuelle (souffle de la Créature)
// ---------------------------------------------------------------------------
void ABoardCameraRig::PlayVignetteWave(const FBoardCameraVignetteWave& Wave, AActor* FlowFrom, AActor* FlowTo)
{
	if (!EnsureVignetteMID())
	{
		return;
	}
	ActiveWave = Wave;
	WaveTime = 0.f;
	WaveFlowFrom = FlowFrom;
	WaveFlowTo = FlowTo;
	const FVector2D Direction = ComputeScreenFlow(FlowFrom, FlowTo);
	if (!Direction.IsZero())
	{
		WaveDirection = Direction;
	}

	VignetteMID->SetVectorParameterValue(TEXT("WaveColorA"), Wave.ColorA);
	VignetteMID->SetVectorParameterValue(TEXT("WaveColorB"), Wave.ColorB);
	VignetteMID->SetScalarParameterValue(TEXT("WaveDensity"), Wave.GrainDensity);
	VignetteMID->SetScalarParameterValue(TEXT("WaveSize"), Wave.GrainSize);
	VignetteMID->SetScalarParameterValue(TEXT("WaveStretch"), Wave.GrainStretch);
	VignetteMID->SetScalarParameterValue(TEXT("WaveCoverage"), Wave.Coverage);
	VignetteMID->SetScalarParameterValue(TEXT("WaveCenterCoverage"), Wave.CenterCoverage);
	VignetteMID->SetScalarParameterValue(TEXT("WaveRadius"), Wave.EdgeRadius);
	VignetteMID->SetScalarParameterValue(TEXT("WaveSoftness"), Wave.EdgeSoftness);
	VignetteMID->SetScalarParameterValue(TEXT("WaveSpeedSpread"), Wave.SpeedSpread);

	bWaveActive = true;
	RefreshVignetteBlendable();
	RefreshTickEnabled();
}

void ABoardCameraRig::UpdateVignetteWave(float DeltaTime)
{
	WaveTime += DeltaTime;
	const float Duration = FMath::Max(ActiveWave.Duration, 0.1f);
	if (WaveTime >= Duration || !VignetteMID)
	{
		bWaveActive = false;
		if (VignetteMID)
		{
			VignetteMID->SetScalarParameterValue(TEXT("WaveAmount"), 0.f);
			VignetteMID->SetScalarParameterValue(TEXT("WaveDark"), 0.f);
		}
		RefreshVignetteBlendable();
		return;
	}

	// Force : montée adoucie en RiseTime, puis retombée adoucie jusqu'à Duration
	const float Rise = FMath::Clamp(ActiveWave.RiseTime, 0.f, Duration * 0.9f);
	const float Strength = WaveTime < Rise
		? FMath::InterpEaseInOut(0.f, 1.f, WaveTime / Rise, 2.f)
		: FMath::InterpEaseInOut(1.f, 0.f, (WaveTime - Rise) / (Duration - Rise), 2.f);

	// Direction : suit les deux acteurs (sans lissage, la vague est courte) ; gardée s'ils disparaissent
	const FVector2D Direction = ComputeScreenFlow(WaveFlowFrom.Get(), WaveFlowTo.Get());
	if (!Direction.IsZero())
	{
		WaveDirection = Direction;
	}

	// Les grains vont plus vite quand la vague est forte : lents à l'arrivée, happés au plus fort.
	// Avancée cumulée (pas Time × vitesse dans le matériau) : la vitesse change sans faire sauter les grains
	WaveDistance = FMath::Fmod(WaveDistance + ActiveWave.Speed * (0.3f + 0.7f * Strength) * DeltaTime, 1000.f);

	VignetteMID->SetScalarParameterValue(TEXT("WaveAmount"), ActiveWave.Opacity * Strength);
	VignetteMID->SetScalarParameterValue(TEXT("WaveDark"), ActiveWave.DarkOpacity * Strength);
	VignetteMID->SetScalarParameterValue(TEXT("WaveDistance"), WaveDistance);
	VignetteMID->SetVectorParameterValue(TEXT("WaveDirection"), FLinearColor(WaveDirection.X, WaveDirection.Y, 0.f, 0.f));
}

void ABoardCameraRig::StopImpact(UObject* Source)
{
	ImpactSources.Remove(Source);
	// Le retour à la normale se fait dans UpdateImpact (plus aucune source valide)
}

void ABoardCameraRig::UpdateImpact(float DeltaTime, FVector& OutOffset, float& OutZoom)
{
	if (!bImpactActive)
	{
		return;
	}

	ImpactSources.RemoveAll([](const TWeakObjectPtr<UObject>& Source) { return !Source.IsValid(); });
	const bool bRequested = ImpactSources.Num() > 0;

	if (bRequested && ImpactDelayLeft > 0.f)
	{
		ImpactDelayLeft -= DeltaTime;   // encore dans le Delay
		return;
	}

	// Poids : monte vers 1 en BlendInTime tant que c'est demandé, redescend vers 0 en BlendOutTime sinon
	const float BlendTime = bRequested ? ActiveImpact.BlendInTime : ActiveImpact.BlendOutTime;
	const float Step = BlendTime > KINDA_SMALL_NUMBER ? DeltaTime / BlendTime : 1.f;
	ImpactWeight = FMath::Clamp(ImpactWeight + (bRequested ? Step : -Step), 0.f, 1.f);

	if (!bRequested && ImpactWeight <= 0.f)
	{
		// Fin : plus aucune part ; ApplyCameraEffects remet la caméra à son état hors effet
		bImpactActive = false;
		return;
	}

	// Courbe douce du poids (départ et arrivée sans à-coup)
	const float Eased = FMath::InterpEaseInOut(0.f, 1.f, ImpactWeight, 2.f);

	// Réglages changés en cours d'effet (ex. fin de l'aspiration : zoom réduit) : transition douce, pas de saut
	CurrentImpactZoom = FMath::FInterpTo(CurrentImpactZoom, ActiveImpact.ZoomFOV, DeltaTime, ImpactSettingsBlendSpeed);
	CurrentImpactShake = FMath::FInterpTo(CurrentImpactShake, ActiveImpact.ShakeAmplitude, DeltaTime, ImpactSettingsBlendSpeed);

	// Tremblement : bruit de Perlin (plus doux qu'un aléatoire pur) sur les axes droite / haut de la caméra.
	// La caméra est attachée au bout du bras : son repère relatif suit son orientation
	ImpactTime += DeltaTime;
	const float NoiseTime = ImpactTime * ActiveImpact.ShakeFrequency;
	const FVector Offset(0.f,
		FMath::PerlinNoise1D(ImpactSeed + NoiseTime),
		FMath::PerlinNoise1D(ImpactSeed + 500.f + NoiseTime));   // valeurs continues entre -1 et 1
	OutOffset += Offset * CurrentImpactShake * Eased;

	// Zoom : champ de vision réduit tant que l'effet dure
	OutZoom += CurrentImpactZoom * Eased;
}

void ABoardCameraRig::HandleViewStep(int32 Step)
{
	if (Behavior)
	{
		Behavior->HandleViewStep(Step);
	}
}

void ABoardCameraRig::HandleDragStart()
{
	if (Behavior)
	{
		Behavior->HandleDragStart();
	}
}

void ABoardCameraRig::HandleDrag(const FVector2D& MouseDelta)
{
	if (Behavior)
	{
		Behavior->HandleDrag(MouseDelta);
	}
}

void ABoardCameraRig::HandleDragEnd()
{
	if (Behavior)
	{
		Behavior->HandleDragEnd();
	}
}

void ABoardCameraRig::HandlePlayerArrived(ABoardNode* Node)
{
	if (Behavior)
	{
		Behavior->HandlePlayerArrived(Node);
	}
}

