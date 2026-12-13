#include "PlayerAspirationGhost.h"

#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "PlagueTaleGO/PlagueTaleGO.h"

APlayerAspirationGhost::APlayerAspirationGhost()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;   // activé par Setup, une fois les meshes copiés

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

void APlayerAspirationGhost::Setup(AActor* Source, AActor* Target, const FPlayerAspirationGhostSettings& InSettings)
{
	if (!Source)
	{
		Destroy();
		return;
	}
	SourceActor = Source;
	TargetActor = Target;
	Settings = InSettings;
	Age = 0.f;
	BurstAge = 0.f;   // première secousse dès l'apparition
	StopAge = -1.f;
	NoiseSeed = FMath::FRandRange(0.f, 1000.f);   // deux doubles ne tremblent pas pareil

	UMaterialInterface* Material = Settings.Material ? Settings.Material.Get()
		: LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_PlayerGhost.M_PlayerGhost"), nullptr, LOAD_NoWarn);
	if (!Material)
	{
		UE_LOG(LogPlagueTaleGO, Warning, TEXT("[Creature] Double du joueur : pas de matériau (M_PlayerGhost absent ? lancer Scripts/Python/create_player_ghost_material.py)"));
		Destroy();
		return;
	}
	GhostMID = UMaterialInstanceDynamic::Create(Material, this);
	GhostMID->SetVectorParameterValue(TEXT("GhostColor"), Settings.Color);
	GhostMID->SetScalarParameterValue(TEXT("GhostEmissive"), Settings.EmissiveStrength);
	GhostMID->SetScalarParameterValue(TEXT("GhostOpacity"), 0.f);   // monte pendant FadeInTime

	SetActorTransform(Source->GetActorTransform());
	CopyMeshes(Source, GhostMID);
	SetActorTickEnabled(true);
	Tick(0.f);   // première pose tout de suite (sinon une image à l'origine du joueur, sans décalage)
}

void APlayerAspirationGhost::CopyMeshes(AActor* Source, UMaterialInterface* Material)
{
	const FTransform SourceTransform = Source->GetActorTransform();

	// Seulement les meshes visibles du joueur (pas d'éventuels Niagara, aides de debug…)
	Source->ForEachComponent<UMeshComponent>(/*bIncludeFromChildActors*/ false, [&](UMeshComponent* SourceMesh)
	{
		if (!SourceMesh->IsVisible() || SourceMesh->bHiddenInGame)
		{
			return;
		}

		UMeshComponent* Copy = nullptr;
		if (const UStaticMeshComponent* Static = Cast<UStaticMeshComponent>(SourceMesh))
		{
			UStaticMeshComponent* StaticCopy = NewObject<UStaticMeshComponent>(this);
			StaticCopy->SetStaticMesh(Static->GetStaticMesh());
			Copy = StaticCopy;
		}
		else if (USkeletalMeshComponent* Skeletal = Cast<USkeletalMeshComponent>(SourceMesh))
		{
			// Poseable Mesh : un Skeletal Mesh dont on impose la pose os par os (pas d'animation propre).
			// La pose du joueur est recopiée à chaque Tick (CopyPoseFromSkeletalComponent)
			UPoseableMeshComponent* PoseCopy = NewObject<UPoseableMeshComponent>(this);
			PoseCopy->SetSkinnedAssetAndUpdate(Skeletal->GetSkinnedAsset());
			PoseCopies.Add(PoseCopy);
			PoseSources.Add(Skeletal);
			Copy = PoseCopy;
		}
		if (!Copy)
		{
			return;   // autre type de mesh : ignoré
		}

		// Pur affichage : ni collision (le clic doit atteindre les cases), ni ombre (un fantôme n'en a pas)
		Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Copy->SetGenerateOverlapEvents(false);
		Copy->SetCastShadow(false);
		Copy->SetReceivesDecals(false);
		Copy->SetupAttachment(Root);
		// Même place par rapport à l'acteur que dans le joueur, quel que soit son parent là-bas
		Copy->SetRelativeTransform(SourceMesh->GetComponentTransform().GetRelativeTransform(SourceTransform));
		Copy->RegisterComponent();
		ApplyMaterial(Copy, Material);
	});

	for (int32 Index = 0; Index < PoseCopies.Num(); ++Index)
	{
		if (PoseSources[Index].IsValid())
		{
			PoseCopies[Index]->CopyPoseFromSkeletalComponent(PoseSources[Index].Get());
		}
	}
}

void APlayerAspirationGhost::ApplyMaterial(UMeshComponent* Copy, UMaterialInterface* Material)
{
	for (int32 Slot = 0; Slot < Copy->GetNumMaterials(); ++Slot)
	{
		Copy->SetMaterial(Slot, Material);
	}
}

void APlayerAspirationGhost::PlayBurst()
{
	BurstAge = 0.f;
}

void APlayerAspirationGhost::StopAndFade()
{
	if (StopAge < 0.f)
	{
		StopAge = 0.f;
	}
}

void APlayerAspirationGhost::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AActor* Source = SourceActor.Get();
	Age += DeltaSeconds;
	BurstAge += DeltaSeconds;
	if (StopAge >= 0.f)
	{
		StopAge += DeltaSeconds;
	}
	if (!Source || (StopAge >= 0.f && StopAge >= Settings.FadeOutTime))
	{
		Destroy();
		return;
	}

	// Secousse périodique pendant toute la poursuite (BurstInterval 0 = seulement la première)
	const float BurstDuration = FMath::Max(Settings.BurstDuration, 0.05f);
	if (Settings.BurstInterval > 0.f && BurstAge >= FMath::Max(Settings.BurstInterval, BurstDuration))
	{
		BurstAge = 0.f;
	}
	// Force de la secousse : 0 → 1 → 0 en demi-sinus sur BurstDuration, 0 entre deux secousses
	const float Burst = BurstAge < BurstDuration ? FMath::Sin(PI * BurstAge / BurstDuration) : 0.f;

	// Direction de l'aspiration : du joueur vers la Créature, à l'horizontale (elle bouge : suivie à chaque Tick)
	if (const AActor* Target = TargetActor.Get())
	{
		const FVector ToTarget = (Target->GetActorLocation() - Source->GetActorLocation()).GetSafeNormal2D();
		if (!ToTarget.IsNearlyZero())
		{
			PullDirection = ToTarget;
		}
	}

	// Collé au joueur (RestOffset), tiré vers la Créature pendant une secousse (BurstPull)
	const float Pull = Settings.RestOffset + Settings.BurstPull * Burst;

	// Tremblement : bruit de Perlin sur chaque axe (continu, donc nerveux sans téléporter), fort pendant une secousse,
	// léger frémissement entre deux. Moins en hauteur : le double reste « debout » sur le joueur
	const float Amplitude = FMath::Lerp(Settings.RestShakeAmplitude, Settings.ShakeAmplitude, Burst);
	const float NoiseTime = Age * Settings.ShakeFrequency + NoiseSeed;
	const FVector Shake(
		FMath::PerlinNoise1D(NoiseTime) * Amplitude,
		FMath::PerlinNoise1D(NoiseTime + 37.1f) * Amplitude,
		FMath::PerlinNoise1D(NoiseTime + 71.3f) * Amplitude * 0.4f);

	FTransform Transform = Source->GetActorTransform();
	Transform.AddToTranslation(PullDirection * Pull + Shake);
	SetActorTransform(Transform);

	for (int32 Index = 0; Index < PoseCopies.Num(); ++Index)
	{
		if (PoseCopies[Index] && PoseSources[Index].IsValid())
		{
			PoseCopies[Index]->CopyPoseFromSkeletalComponent(PoseSources[Index].Get());
		}
	}

	// Opacité : apparition rapide, puis constante ; effacement après StopAndFade
	if (GhostMID)
	{
		const float FadeIn = Settings.FadeInTime > 0.f ? FMath::Clamp(Age / Settings.FadeInTime, 0.f, 1.f) : 1.f;
		const float FadeOut = StopAge < 0.f ? 1.f
			: (Settings.FadeOutTime > 0.f ? 1.f - FMath::Clamp(StopAge / Settings.FadeOutTime, 0.f, 1.f) : 0.f);
		GhostMID->SetScalarParameterValue(TEXT("GhostOpacity"), Settings.Opacity * FadeIn * FadeOut);
	}
}
