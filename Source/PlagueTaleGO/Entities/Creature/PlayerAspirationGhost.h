#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PlayerAspirationGhost.generated.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;
class UMeshComponent;
class UPoseableMeshComponent;
class USkeletalMeshComponent;

/**
 * Réglages du double du joueur aspiré par la Créature (Data Asset de la Créature > Creature|Visuals > Player Ghost).
 */
USTRUCT(BlueprintType)
struct PLAGUETALEGO_API FPlayerAspirationGhostSettings
{
	GENERATED_BODY()

	// Matériau translucide du double. Vide = /Game/Materials/M_PlayerGhost (Scripts/Python/create_player_ghost_material.py).
	// Paramètres envoyés par le code : GhostColor (Vector), GhostOpacity (Scalar)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ghost", meta = (
		ToolTip = "Translucent material of the double. Empty = /Game/Materials/M_PlayerGhost. Parameters set by code: GhostColor (Vector), GhostOpacity (Scalar)."))
	TObjectPtr<UMaterialInterface> Material;

	// Bleu de la poussière du joueur (13/12/2026, demande GP ; avant : blanc du personnage). Couleur de base du matériau
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ghost", meta = (
		ToolTip = "Color of the double (default: the blue of the player's dust)."))
	FLinearColor Color = FLinearColor(0.075f, 0.3f, 1.f, 1.f);

	// Lueur : Emissive = Color × Emissive Strength (comme la poussière, qui brille : M_BlueDustParticle multiplie par 5)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ghost", meta = (
		ClampMin = "0", ClampMax = "20", ToolTip = "Glow of the double: Emissive = Color x Emissive Strength (0 = lit only, no glow)."))
	float EmissiveStrength = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ghost", meta = (
		ClampMin = "0", ClampMax = "1", ToolTip = "Opacity of the double at its strongest."))
	float Opacity = 0.1f;   // à peine visible (13/12/2026, demande GP ; avant 0,3)

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ghost", meta = (
		ClampMin = "0", Units = "Seconds", ToolTip = "Fade-in time of the double."))
	float FadeInTime = 0.15f;

	// Effacement quand la poursuite s'arrête (mort de la Créature)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ghost", meta = (
		ClampMin = "0", Units = "Seconds", ToolTip = "Fade-out time when the chase ends."))
	float FadeOutTime = 0.5f;

	// Décalage permanent vers la Créature : très petit, le double reste collé au joueur
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ghost", meta = (
		ClampMin = "0", Units = "Centimeters", ToolTip = "Constant offset toward the creature. Very small: the double stays glued to the player."))
	float RestOffset = 3.f;

	// Pendant une secousse, le double est tiré en plus vers la Créature (au plus fort au milieu de la secousse)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ghost", meta = (
		ClampMin = "0", Units = "Centimeters", ToolTip = "Extra pull toward the creature during a shake burst (strongest in the middle of the burst)."))
	float BurstPull = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ghost", meta = (
		ClampMin = "0.05", Units = "Seconds", ToolTip = "Length of one shake burst."))
	float BurstDuration = 0.5f;

	// Une secousse à l'apparition, puis une tous les Burst Interval pendant la poursuite (0 = seulement la première)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ghost", meta = (
		ClampMin = "0", Units = "Seconds", ToolTip = "Time between two shake bursts during the chase (0 = only the first one, when it appears)."))
	float BurstInterval = 3.5f;   // avant 2 s

	// Tremblement au plus fort d'une secousse
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ghost", meta = (
		ClampMin = "0", Units = "Centimeters", ToolTip = "Shake amplitude at the peak of a burst."))
	float ShakeAmplitude = 9.f;   // avant 6 cm

	// Tremblement permanent entre deux secousses (0 = immobile ; 1,5 cm depuis le 13/12/2026, avant 0,3 : demande GP)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ghost", meta = (
		ClampMin = "0", Units = "Centimeters", ToolTip = "Constant shake between two bursts (0 = still)."))
	float RestShakeAmplitude = 2.5f;   // avant 1,5 cm

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ghost", meta = (
		ClampMin = "1", ClampMax = "80", ToolTip = "Shake speed (changes per second): higher = more nervous."))
	float ShakeFrequency = 30.f;
};

/**
 * Double translucide du joueur, aspiré par la Créature quand la détection trouve le joueur ou une trace
 * (13/12/2026, demande GP). Pur affichage, piloté par ACreaturePawn (PlayPlayerGhost, UpdatePlayerGhost).
 *
 * Copie les meshes VISIBLES du joueur au moment de l'apparition (mêmes meshes, mêmes positions relatives, matériau
 * translucide à la place des siens) : Static Mesh copiés tels quels, Skeletal Mesh copiés en Poseable Mesh dont la pose
 * est recopiée à chaque Tick. Le double reste COLLÉ au joueur (RestOffset vers la Créature) pendant toute la poursuite ;
 * par moments (secousse : à l'apparition, puis tous les BurstInterval), il tremble fort et se fait tirer vers la
 * Créature (BurstPull), puis revient : le joueur semble aspiré. StopAndFade l'efface puis le détruit (fin de poursuite).
 * Équivalent Unity : instancier une copie du modèle avec un matériau Transparent, déplacée dans Update.
 */
UCLASS(NotBlueprintable, NotPlaceable)
class PLAGUETALEGO_API APlayerAspirationGhost : public AActor
{
	GENERATED_BODY()

public:
	APlayerAspirationGhost();

	// Copie les meshes de Source et lance l'aspiration vers Target (suivie à chaque Tick). Appelée juste après le spawn
	void Setup(AActor* Source, AActor* Target, const FPlayerAspirationGhostSettings& InSettings);

	// Relance une secousse tout de suite (nouvelle détection pendant la poursuite)
	void PlayBurst();

	// Fin de poursuite : fondu (FadeOutTime) puis destruction
	void StopAndFade();

	virtual void Tick(float DeltaSeconds) override;

private:
	// --- Copie du joueur ---
	void CopyMeshes(AActor* Source, UMaterialInterface* Material);
	void ApplyMaterial(UMeshComponent* Copy, UMaterialInterface* Material);

	UPROPERTY()
	TObjectPtr<USceneComponent> Root;

	// Matériau partagé par toutes les copies (une seule copie dynamique : l'opacité change partout à la fois)
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> GhostMID;

	// Paires (copie poseable, Skeletal Mesh du joueur) : pose recopiée à chaque Tick
	UPROPERTY()
	TArray<TObjectPtr<UPoseableMeshComponent>> PoseCopies;
	TArray<TWeakObjectPtr<USkeletalMeshComponent>> PoseSources;

	// --- Animation ---
	TWeakObjectPtr<AActor> SourceActor;
	TWeakObjectPtr<AActor> TargetActor;
	FPlayerAspirationGhostSettings Settings;
	FVector PullDirection = FVector::ForwardVector;
	float Age = 0.f;            // depuis l'apparition (fondu d'entrée, bruit)
	float BurstAge = 0.f;       // depuis le début de la dernière secousse
	float StopAge = -1.f;       // depuis StopAndFade ; < 0 = pas arrêté
	float NoiseSeed = 0.f;
};
