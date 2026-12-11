#include "LightArtefactFlash.h"

#include "Components/SpotLightComponent.h"

ALightArtefactFlash::ALightArtefactFlash()
{
	// Tick seulement pendant le flash (activé par Fire)
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Light = CreateDefaultSubobject<USpotLightComponent>(TEXT("Light"));
	RootComponent = Light;
	// Lumière dynamique : elle naît et meurt en jeu (une lumière Static / Stationary ne peut pas)
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(0.f);
}

void ALightArtefactFlash::Fire(const FLightArtefactFlashSettings& InSettings, const FVector& Source, const FVector& Target, float Reach, float ConeAngle)
{
	Settings = InSettings;
	Elapsed = 0.f;

	// Un spot éclaire le long de son axe X local : on l'oriente de la source vers la cible
	const FVector Direction = (Target - Source).GetSafeNormal();
	SetActorLocationAndRotation(Source, Direction.IsNearlyZero() ? FRotator::ZeroRotator : Direction.Rotation());

	Light->SetLightColor(Settings.Color);
	Light->SetOuterConeAngle(ConeAngle);
	// Pleine lumière presque jusqu'au bord : un bord doux (dégradé large) déborderait sur les cases voisines
	Light->SetInnerConeAngle(ConeAngle * FMath::Clamp(Settings.InnerConeRatio, 0.f, 1.f));
	Light->SetAttenuationRadius(FMath::Max(Reach, 100.f));
	Light->SetCastShadows(Settings.bCastShadows);
	Light->SetIntensity(Settings.RiseTime > 0.f ? 0.f : Settings.PeakIntensity);

	SetActorTickEnabled(true);
}

void ALightArtefactFlash::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Elapsed += DeltaSeconds;
	if (Elapsed >= Settings.Duration)
	{
		Destroy();
		return;
	}

	// Courbe d'un flash photo : montée quasi instantanée, puis chute rapide avec une petite traîne
	float Ratio;
	if (Elapsed < Settings.RiseTime)
	{
		Ratio = Elapsed / Settings.RiseTime;
	}
	else
	{
		const float FadeLength = FMath::Max(Settings.Duration - Settings.RiseTime, KINDA_SMALL_NUMBER);
		const float FadeProgress = FMath::Clamp((Elapsed - Settings.RiseTime) / FadeLength, 0.f, 1.f);
		Ratio = FMath::Pow(1.f - FadeProgress, Settings.FadeExponent);
	}
	Light->SetIntensity(Settings.PeakIntensity * Ratio);
}
