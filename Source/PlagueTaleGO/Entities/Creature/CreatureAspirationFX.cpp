#include "CreatureAspirationFX.h"
#include "CreaturePawn.h"
#include "PlagueTaleGO/Level/Definitions/CreatureEntityType.h"
#include "PlagueTaleGO/Board/BoardNode.h"
#include "PlagueTaleGO/Entities/Player/APlayerPawn.h"
#include "PlagueTaleGO/Turns/GameFlowSubsystem.h"
#include "PlagueTaleGO/BlueDust/BlueDustTrailComponent.h"
#include "Components/DecalComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/LightComponent.h"
#include "Components/MeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"
#include "UObject/UObjectIterator.h"

UCreatureAspirationFXComponent::UCreatureAspirationFXComponent()
{
	// Tick seulement pendant le fondu d'une lumière (éclat, lumières du niveau)
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

const UCreatureEntityType* UCreatureAspirationFXComponent::GetCreatureType() const
{
	const ACreaturePawn* Creature = Cast<ACreaturePawn>(GetOwner());
	return Creature ? Creature->GetCreatureType() : nullptr;
}

const FCreatureAspirationFXSettings* UCreatureAspirationFXComponent::GetSettings() const
{
	const UCreatureEntityType* Type = GetCreatureType();
	return Type ? &Type->AspirationFX : nullptr;
}

FVector UCreatureAspirationFXComponent::GetMouthLocation() const
{
	const UCreatureEntityType* Type = GetCreatureType();
	const AActor* Owner = GetOwner();
	return Owner ? Owner->GetActorLocation() + FVector(0.f, 0.f, Type ? Type->DetectionParticlesTargetHeight : 0.f) : FVector::ZeroVector;
}

UBlueDustTrailComponent* UCreatureAspirationFXComponent::GetPlayerTrail() const
{
	const UWorld* World = GetWorld();
	const UGameFlowSubsystem* GameFlow = World ? World->GetSubsystem<UGameFlowSubsystem>() : nullptr;
	const APlayerPawn* Player = GameFlow ? GameFlow->GetPlayerPawn() : nullptr;
	return Player ? Player->GetBlueDustTrail() : nullptr;
}

void UCreatureAspirationFXComponent::StartDetectionFX(const TArray<ABoardNode*>& Zone, const TArray<ABoardNode*>& AspiratedTraces,
	const FVector& Mouth, const TArray<FVector>& Sources)
{
	const FCreatureAspirationFXSettings* Settings = GetSettings();
	UWorld* World = GetWorld();
	if (!Settings || !World)
	{
		return;
	}
	bDetectionFXActive = true;

	// Gueule qui avale : un éclat par inspiration, au moment où les grains arrivent (MouthFlashPhase)
	if (Settings->bMouthFlash)
	{
		const float Interval = FMath::Max(Settings->PulseInterval, 0.2f);
		World->GetTimerManager().SetTimer(DetectionFlashTimer, this, &UCreatureAspirationFXComponent::HandleDetectionFlashTimer,
			Interval, /*bLoop*/ true, /*FirstDelay*/ Interval * FMath::Clamp(Settings->MouthFlashPhase, 0.f, 1.f));
	}

	// Centre de la zone : la distorsion se place entre la gueule et lui
	FVector ZoneCenter = Mouth;
	int32 NodeCount = 0;
	FVector Sum = FVector::ZeroVector;
	for (const ABoardNode* Node : Zone)
	{
		if (Node)
		{
			Sum += Node->GetActorLocation();
			++NodeCount;
		}
	}
	if (NodeCount > 0)
	{
		ZoneCenter = Sum / NodeCount;
	}

	// L'air se trouble au début de l'aspiration (13/12/2026, demande GP) : une distorsion par source (joueur, traces),
	// Niagara en boucle arrêté par StopDetectionFX. Ses particules filent vers la gueule en s'affaiblissant. Sans source :
	// entre la gueule et le centre de la zone
	if (Settings->bHaze)
	{
		UNiagaraSystem* System = Settings->HazeParticles ? Settings->HazeParticles.Get()
			: LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/NS_CreatureAspirationHaze.NS_CreatureAspirationHaze"), nullptr, LOAD_NoWarn);
		if (System)
		{
			for (const TWeakObjectPtr<UNiagaraComponent>& Previous : Hazes)
			{
				if (Previous.IsValid())
				{
					Previous->Deactivate();
				}
			}
			Hazes.Reset();

			TArray<FVector> Starts = Sources;
			if (Starts.Num() == 0)
			{
				Starts.Add(ZoneCenter);
			}
			const int32 Count = FMath::Min(Starts.Num(), FMath::Clamp(Settings->HazeMaxSources, 1, 6));
			for (int32 Index = 0; Index < Count; ++Index)
			{
				const FVector Start(Starts[Index].X, Starts[Index].Y, Mouth.Z);
				const FVector Location = FMath::Lerp(Mouth, Start, FMath::Clamp(Settings->HazeForward, 0.f, 1.f));
				UNiagaraComponent* Effect = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, System, Location, FRotator::ZeroRotator,
					FVector::OneVector, /*bAutoDestroy*/ true, /*bAutoActivate*/ false);
				if (Effect)
				{
					Effect->SetVariablePosition(TEXT("TargetPosition"), Mouth);
					Effect->Activate();
					Hazes.Add(Effect);
				}
			}
		}
	}

	if (Settings->bGroundStreaks)
	{
		SpawnGroundStreaks(*Settings, Zone, Mouth);
	}
	if (Settings->bDimLights && Settings->LightDimAmount > 0.f)
	{
		StartLightDim(*Settings, Zone);
	}

	// La trace aspirée pâlit (affichage seulement, par l'API de la poussière bleue : invariant 11)
	if (UBlueDustTrailComponent* Trail = GetPlayerTrail())
	{
		if (AspiratedTraces.Num() > 0 && Settings->TraceDimAmount > 0.f)
		{
			Trail->SetTraceDim(GetOwner(), AspiratedTraces, Settings->TraceDimAmount, Settings->TraceDimBlendIn);
		}
	}
}

void UCreatureAspirationFXComponent::StopDetectionFX()
{
	if (!bDetectionFXActive)
	{
		return;
	}
	bDetectionFXActive = false;

	const FCreatureAspirationFXSettings* Settings = GetSettings();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DetectionFlashTimer);
	}
	for (const TWeakObjectPtr<UNiagaraComponent>& Effect : Hazes)
	{
		if (Effect.IsValid())
		{
			Effect->Deactivate();   // plus de nouvelles particules ; celles en vol finissent leur vie
		}
	}
	Hazes.Reset();

	// Lumières : elles remontent en LightDimBlendOut, puis reprennent exactement leur intensité d'origine
	LightDimTarget = 0.f;
	RefreshTick();

	if (UBlueDustTrailComponent* Trail = GetPlayerTrail())
	{
		Trail->SetTraceDim(GetOwner(), TArray<ABoardNode*>(), 0.f, Settings ? Settings->TraceDimBlendOut : 1.f);
	}
	// Les traînées au sol s'effacent seules (durée de vie du decal)
}

void UCreatureAspirationFXComponent::ScheduleChaseFlash()
{
	const FCreatureAspirationFXSettings* Settings = GetSettings();
	UWorld* World = GetWorld();
	if (!Settings || !World || !Settings->bMouthFlash || !Settings->bChaseMouthFlash || Settings->ChaseFlashScale <= 0.f)
	{
		return;
	}
	// Salves plus rapprochées que le délai (Chase Interval) : un éclat déjà prévu n'est pas repoussé, sinon il ne
	// partirait jamais
	if (World->GetTimerManager().IsTimerActive(ChaseFlashTimer))
	{
		return;
	}
	World->GetTimerManager().SetTimer(ChaseFlashTimer, this, &UCreatureAspirationFXComponent::HandleChaseFlashTimer,
		FMath::Max(Settings->ChaseFlashDelay, 0.01f), /*bLoop*/ false);
}

void UCreatureAspirationFXComponent::FollowMouth(UNiagaraComponent* Effect, FName TargetParameter)
{
	if (!Effect || TargetParameter.IsNone())
	{
		return;
	}
	FollowedEffects.Add({ Effect, TargetParameter });
	RefreshTick();
}

void UCreatureAspirationFXComponent::HandleDetectionFlashTimer()
{
	if (const FCreatureAspirationFXSettings* Settings = GetSettings())
	{
		PlayMouthFlash(Settings->DetectionFlashScale);
	}
}

void UCreatureAspirationFXComponent::HandleChaseFlashTimer()
{
	const ACreaturePawn* Creature = Cast<ACreaturePawn>(GetOwner());
	const FCreatureAspirationFXSettings* Settings = GetSettings();
	if (Settings && Creature && Creature->IsActive())
	{
		PlayMouthFlash(Settings->ChaseFlashScale);
	}
}

void UCreatureAspirationFXComponent::PlayMouthFlash(float Scale)
{
	const FCreatureAspirationFXSettings* Settings = GetSettings();
	AActor* Owner = GetOwner();
	if (!Settings || !Owner || Scale <= 0.f)
	{
		return;
	}
	const FVector Mouth = GetMouthLocation();

	UNiagaraSystem* System = Settings->MouthFlashParticles ? Settings->MouthFlashParticles.Get()
		: LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/NS_CreatureMouthFlash.NS_CreatureMouthFlash"), nullptr, LOAD_NoWarn);
	if (System)
	{
		// Effet unique, détruit seul. Créé sans démarrer : couleur et taille connues dès sa première image
		UNiagaraComponent* Effect = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, System, Mouth, FRotator::ZeroRotator,
			FVector::OneVector, /*bAutoDestroy*/ true, /*bAutoActivate*/ false);
		if (Effect)
		{
			Effect->SetVariableLinearColor(TEXT("FlashColor"), Settings->MouthFlashColor);
			Effect->SetVariableFloat(TEXT("FlashScale"), Scale);
			Effect->Activate();
		}
	}

	// Lumière : un seul composant, créé au premier éclat et réutilisé. NewObject + RegisterComponent = composant
	// ajouté en cours de partie (CreateDefaultSubobject ne marche que dans un constructeur)
	if (Settings->MouthFlashLightIntensity <= 0.f)
	{
		return;
	}
	if (!FlashLight)
	{
		FlashLight = NewObject<UPointLightComponent>(Owner, TEXT("MouthFlashLight"));
		FlashLight->SetMobility(EComponentMobility::Movable);
		FlashLight->SetCastShadows(false);
		FlashLight->SetIntensityUnits(ELightUnits::Lumens);
		FlashLight->RegisterComponent();
		FlashLight->AttachToComponent(Owner->GetRootComponent(), FAttachmentTransformRules::KeepWorldTransform);
	}
	FlashLight->SetWorldLocation(Mouth);
	FlashLight->SetLightColor(Settings->MouthFlashColor);
	FlashLight->SetAttenuationRadius(Settings->MouthFlashLightRadius);
	FlashLightPeak = Settings->MouthFlashLightIntensity * Scale;
	FlashLightDuration = FMath::Max(Settings->MouthFlashLightDuration, 0.05f);
	FlashLight->SetIntensity(FlashLightPeak);
	FlashLight->SetVisibility(true);
	FlashLightElapsed = 0.f;
	RefreshTick();
}

void UCreatureAspirationFXComponent::SpawnGroundStreaks(const FCreatureAspirationFXSettings& Settings, const TArray<ABoardNode*>& Zone,
	const FVector& Mouth)
{
	UMaterialInterface* Material = Settings.GroundStreakMaterial ? Settings.GroundStreakMaterial.Get()
		: LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_AspirationGroundStreak.M_AspirationGroundStreak"), nullptr, LOAD_NoWarn);
	if (!Material)
	{
		return;
	}
	const float LifeSpan = FMath::Max(Settings.GroundStreakLifeSpan, 0.1f);
	const float Fade = FMath::Clamp(Settings.GroundStreakFadeDuration, 0.f, LifeSpan);
	// Taille d'un decal : X = profondeur de projection (moitié), Y et Z = moitiés du carré au sol
	const FVector DecalSize(60.f, Settings.GroundStreakSize * 0.5f, Settings.GroundStreakSize * 0.5f);
	for (const ABoardNode* Node : Zone)
	{
		if (!Node)
		{
			continue;
		}
		// Un decal projette le long de son axe X : tangage -90 = vers le sol. Lacet = direction case → Créature
		const FVector Toward = Mouth - Node->GetActorLocation();
		const float Yaw = Toward.IsNearlyZero() ? 0.f : Toward.Rotation().Yaw;
		UDecalComponent* Decal = UGameplayStatics::SpawnDecalAtLocation(this, Material, DecalSize, Node->GetActorLocation(),
			FRotator(-90.f, Yaw + Settings.GroundStreakYawOffset, 0.f), LifeSpan);
		if (Decal)
		{
			Decal->SetFadeIn(0.f, 0.25f);
			// false : ne pas détruire le propriétaire du decal (un acteur du monde), la durée de vie suffit
			Decal->SetFadeOut(LifeSpan - Fade, Fade, /*DestroyOwnerAfterFade*/ false);
		}
	}
}

void UCreatureAspirationFXComponent::StartLightDim(const FCreatureAspirationFXSettings& Settings, const TArray<ABoardNode*>& Zone)
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	LightDimAmount = FMath::Clamp(Settings.LightDimAmount, 0.f, 1.f);
	LightDimBlendIn = Settings.LightDimBlendIn;
	LightDimBlendOut = Settings.LightDimBlendOut;
	const float RadiusSquared = FMath::Square(Settings.LightDimRadius);

	// Toutes les lumières du monde (TObjectIterator parcourt tous les objets de cette classe, on garde ceux de ce monde).
	// Statiques exclues (intensité figée), directionnelles exclues (soleil : tout le niveau), et l'éclat de la gueule
	for (TObjectIterator<ULightComponent> It; It; ++It)
	{
		ULightComponent* Light = *It;
		if (!Light || Light->GetWorld() != World || !Light->IsRegistered() || Light == FlashLight
			|| Light->Mobility == EComponentMobility::Static || Light->IsA<UDirectionalLightComponent>())
		{
			continue;
		}
		const bool bAlreadyDimmed = DimmedLights.ContainsByPredicate(
			[Light](const FDimmedLight& Dimmed) { return Dimmed.Light.Get() == Light; });
		if (bAlreadyDimmed)
		{
			continue;
		}
		const FVector LightLocation = Light->GetComponentLocation();
		const bool bNear = Zone.ContainsByPredicate([&LightLocation, RadiusSquared](const ABoardNode* Node)
		{
			return Node && FVector::DistSquared(Node->GetActorLocation(), LightLocation) <= RadiusSquared;
		});
		if (bNear)
		{
			DimmedLights.Add({ Light, Light->Intensity });
		}
	}
	LightDimTarget = DimmedLights.Num() > 0 ? 1.f : 0.f;
	RefreshTick();
}

void UCreatureAspirationFXComponent::ApplyLightDim()
{
	for (const FDimmedLight& Dimmed : DimmedLights)
	{
		if (ULightComponent* Light = Dimmed.Light.Get())
		{
			Light->SetIntensity(Dimmed.BaseIntensity * (1.f - LightDimAmount * LightDimCurrent));
		}
	}
}

void UCreatureAspirationFXComponent::RestoreLightsNow()
{
	LightDimCurrent = 0.f;
	LightDimTarget = 0.f;
	ApplyLightDim();   // intensité d'origine exacte
	DimmedLights.Reset();
}

void UCreatureAspirationFXComponent::RefreshTick()
{
	const bool bFlash = FlashLightElapsed >= 0.f;
	const bool bLightsBlending = DimmedLights.Num() > 0 && !FMath::IsNearlyEqual(LightDimCurrent, LightDimTarget);
	SetComponentTickEnabled(bFlash || bLightsBlending || FollowedEffects.Num() > 0);
}

void UCreatureAspirationFXComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Petite aspiration de la poursuite : la cible suit la gueule (effets finis oubliés)
	FollowedEffects.RemoveAll([](const FFollowedEffect& Followed) { return !Followed.Effect.IsValid(); });
	if (FollowedEffects.Num() > 0)
	{
		const FVector Mouth = GetMouthLocation();
		for (const FFollowedEffect& Followed : FollowedEffects)
		{
			Followed.Effect->SetVariablePosition(Followed.TargetParameter, Mouth);
		}
	}

	// Lumière de l'éclat : décroissance rapide (carré), puis éteinte
	if (FlashLight && FlashLightElapsed >= 0.f)
	{
		FlashLightElapsed += DeltaTime;
		const float T = FlashLightElapsed / FlashLightDuration;
		if (T >= 1.f)
		{
			FlashLight->SetVisibility(false);
			FlashLightElapsed = -1.f;
		}
		else
		{
			FlashLight->SetIntensity(FlashLightPeak * FMath::Square(1.f - T));
		}
	}

	// Lumières du niveau : glissement vers la cible ; revenues à l'origine = intensité exacte remise, liste vidée
	if (DimmedLights.Num() > 0 && !FMath::IsNearlyEqual(LightDimCurrent, LightDimTarget))
	{
		const float BlendTime = (LightDimTarget > LightDimCurrent) ? LightDimBlendIn : LightDimBlendOut;
		LightDimCurrent = FMath::FInterpConstantTo(LightDimCurrent, LightDimTarget, DeltaTime, 1.f / FMath::Max(BlendTime, 0.01f));
		if (LightDimTarget <= 0.f && LightDimCurrent <= 0.f)
		{
			RestoreLightsNow();
		}
		else
		{
			ApplyLightDim();
		}
	}

	RefreshTick();
}

void UCreatureAspirationFXComponent::UpdateHeadDust(bool bActive, bool bChasing)
{
	const FCreatureAspirationFXSettings* Settings = GetSettings();
	ACreaturePawn* Creature = Cast<ACreaturePawn>(GetOwner());
	const bool bWanted = Settings && Creature && Settings->bHeadDust && bActive && !Creature->IsActorBeingDestroyed()
		&& (!Settings->bHeadDustOnlyInChase || bChasing);

	if (!bWanted)
	{
		// Extinction douce : les grains déjà nés finissent leur vie
		if (HeadDust.IsValid() && HeadDust->IsActive())
		{
			HeadDust->Deactivate();
		}
		return;
	}
	if (HeadDust.IsValid())
	{
		if (!HeadDust->IsActive())
		{
			HeadDust->Activate(/*bReset*/ true);
		}
		return;
	}

	UMeshComponent* HeadMesh = Creature->GetHeadMesh();
	UNiagaraSystem* System = Settings->HeadDustParticles ? Settings->HeadDustParticles.Get()
		: LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/NS_CreatureHeadDust.NS_CreatureHeadDust"), nullptr, LOAD_NoWarn);
	if (!HeadMesh || !System)
	{
		return;
	}
	// Centré sur la boîte de la tête (le pivot est souvent à sa base). KeepWorldPosition : le décalage est gardé
	// et suit la tête ensuite. Rotation et échelle absolues : la boîte du Niagara (espace local) reste droite et
	// à la taille demandée, quelle que soit l'échelle de la tête
	const FBoxSphereBounds Bounds = HeadMesh->Bounds;
	UNiagaraComponent* Effect = UNiagaraFunctionLibrary::SpawnSystemAttached(System, HeadMesh, NAME_None,
		Bounds.Origin, FRotator::ZeroRotator, EAttachLocation::KeepWorldPosition, /*bAutoDestroy*/ false,
		/*bAutoActivate*/ false);
	if (!Effect)
	{
		return;
	}
	Effect->SetUsingAbsoluteRotation(true);
	Effect->SetUsingAbsoluteScale(true);
	Effect->SetWorldRotation(FRotator::ZeroRotator);
	Effect->SetWorldScale3D(FVector::OneVector);
	Effect->SetVariableFloat(TEXT("SparkleRate"), Settings->HeadDustRate);
	Effect->SetVariableLinearColor(TEXT("SparkleColor"), Settings->HeadDustColor);
	Effect->SetVariableVec3(TEXT("BodySize"), Bounds.BoxExtent * 2.f * FMath::Max(Settings->HeadDustBoxScale, 0.1f));
	Effect->Activate();
	HeadDust = Effect;
}

void UCreatureAspirationFXComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DetectionFlashTimer);
		World->GetTimerManager().ClearTimer(ChaseFlashTimer);
	}
	// Jamais de lumière du niveau laissée baissée, ni de trace laissée pâle
	RestoreLightsNow();
	if (bDetectionFXActive)
	{
		bDetectionFXActive = false;
		if (UBlueDustTrailComponent* Trail = GetPlayerTrail())
		{
			Trail->SetTraceDim(GetOwner(), TArray<ABoardNode*>(), 0.f, 0.f);
		}
	}
	for (const TWeakObjectPtr<UNiagaraComponent>& Effect : Hazes)
	{
		if (Effect.IsValid())
		{
			Effect->Deactivate();
		}
	}
	Hazes.Reset();
	if (HeadDust.IsValid())
	{
		HeadDust->DestroyComponent();
	}
	Super::EndPlay(EndPlayReason);
}
