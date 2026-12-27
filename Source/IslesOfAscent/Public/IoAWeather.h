#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IoAWeather.generated.h"

class UInstancedStaticMeshComponent;
class UAudioComponent;
class UStaticMesh;
class UMaterialInterface;
class USoundBase;
class UMaterialInstanceDynamic;
class UDirectionalLightComponent;
class USkyLightComponent;
class UExponentialHeightFogComponent;
class UVolumetricCloudComponent;
class UGerstnerWaterWaves;
class UMaterialParameterCollection;

/**
 * Rain and wind for the whole island. One per level (placed in the map).
 * The server decides when it rains and where the wind blows, and replicates that; every machine draws
 * its own drops around its camera, darkens its own sky and plays its own sound.
 * Drops stop on the first thing above the ground (roofs, the raft's cover, tree tops), so a covered
 * spot stays dry; IsSheltered() is the same test for gameplay.
 * In a strong rain lightning strikes now and then: a flash, a bolt in the sky and the thunder after it
 * (later the farther it fell), the same strike on every machine.
 * Console (server): IoA.Rain 1 / IoA.Rain 0 to start or stop it now, IoA.Lightning to strike now.
 */
UCLASS()
class ISLESOFASCENT_API AIoAWeather : public AActor
{
	GENERATED_BODY()

public:
	AIoAWeather();

	static AIoAWeather* Get(const UObject* WorldContext);

	/** 0 = dry, 1 = full rain, eased over FadeTime on each machine. */
	UFUNCTION(BlueprintPure, Category = "Weather")
	float GetRainAmount() const { return RainAmount; }

	UFUNCTION(BlueprintPure, Category = "Weather")
	bool IsRaining() const { return bRaining; }

	/** A heavy storm is blowing: giant waves that break boats out at sea. */
	UFUNCTION(BlueprintPure, Category = "Weather")
	bool IsStorming() const { return bStorm && bRaining; }

	/** A heavy storm starts within StormWarning seconds. */
	UFUNCTION(BlueprintPure, Category = "Weather")
	bool IsStormComing() const { return bStormComing; }

	/** Nothing but sea around At, as far as OpenSeaRadius: where a storm damages boats. */
	bool IsOpenSea(const FVector2D& At) const;

	/** Horizontal wind in cm/s (direction and strength). */
	UFUNCTION(BlueprintPure, Category = "Weather")
	FVector GetWind() const;

	/** How rough the sea is on this machine: 0 calm, 1 the worst storm. */
	UFUNCTION(BlueprintPure, Category = "Weather")
	float GetSeaForce() const;

	/** From this machine's player to the shoreline in cm: above 0 out at sea, below 0 inland. */
	UFUNCTION(BlueprintPure, Category = "Weather")
	float GetShoreDistance() const { return ShoreDistance; }

	/** Something solid above Location (a roof, a cover, a tree) keeps the rain off. */
	UFUNCTION(BlueprintPure, Category = "Weather")
	bool IsSheltered(const FVector& Location, const AActor* Ignore = nullptr) const;

	/** A real roof above Location (something built, not a tree): keeps the cold off too. */
	UFUNCTION(BlueprintPure, Category = "Weather")
	bool IsUnderRoof(const FVector& Location, const AActor* Ignore = nullptr) const;

	/** Server: start or stop the rain now; the cycle carries on from there. */
	void SetRaining(bool bRain);

	/** Server: a heavy storm now, or after its warning; false ends it. */
	void SetStorm(bool bInStorm, bool bWarnFirst = false);

	/** Server: a lightning strike now, somewhere around the island. */
	void StrikeLightning();

	/** Seconds of dry weather between rains (random in range). */
	UPROPERTY(EditAnywhere, Category = "Weather|Cycle")
	FVector2D ClearDuration = FVector2D(360.f, 900.f);

	/** Seconds each rain lasts (random in range). */
	UPROPERTY(EditAnywhere, Category = "Weather|Cycle")
	FVector2D RainDuration = FVector2D(120.f, 300.f);

	/** Share of the rains that are heavy storms. */
	UPROPERTY(EditAnywhere, Category = "Weather|Storm", meta = (ClampMin = 0, ClampMax = 1))
	float StormChance = 0.2f;

	/** Seconds players are warned before a heavy storm. */
	UPROPERTY(EditAnywhere, Category = "Weather|Storm")
	float StormWarning = 60.f;

	/** Wind strength in a heavy storm (cm/s). */
	UPROPERTY(EditAnywhere, Category = "Weather|Storm")
	FVector2D StormWind = FVector2D(750.f, 950.f);

	/** Height of the waves in a heavy storm (see WaveScale). */
	UPROPERTY(EditAnywhere, Category = "Weather|Storm")
	float StormWaveScale = 3.8f;

	/** Sun and sky light in a heavy storm, relative to plain rain. */
	UPROPERTY(EditAnywhere, Category = "Weather|Storm")
	float StormLightScale = 0.55f;

	/** Distance from any land at which boats are out at sea (cm). */
	UPROPERTY(EditAnywhere, Category = "Weather|Storm")
	float OpenSeaRadius = 6000.f;

	/** Seconds the rain takes to build up or die down. */
	UPROPERTY(EditAnywhere, Category = "Weather|Cycle")
	float FadeTime = 15.f;

	/** Wind strength in cm/s, dry and in rain. */
	UPROPERTY(EditAnywhere, Category = "Weather|Wind")
	FVector2D ClearWind = FVector2D(120.f, 320.f);

	UPROPERTY(EditAnywhere, Category = "Weather|Wind")
	FVector2D RainWind = FVector2D(350.f, 650.f);

	/** Drops drawn around the camera at full rain. */
	UPROPERTY(EditAnywhere, Category = "Weather|Drops")
	int32 MaxDrops = 1600;

	/** Horizontal radius around the camera where drops fall (cm). */
	UPROPERTY(EditAnywhere, Category = "Weather|Drops")
	float DropRadius = 1500.f;

	/** How high above the camera drops start (cm). */
	UPROPERTY(EditAnywhere, Category = "Weather|Drops")
	float DropHeight = 1200.f;

	UPROPERTY(EditAnywhere, Category = "Weather|Drops")
	float FallSpeed = 1300.f;

	/** Streak length and width (cm). */
	UPROPERTY(EditAnywhere, Category = "Weather|Drops")
	FVector2D DropSize = FVector2D(65.f, 1.6f);

	UPROPERTY(EditAnywhere, Category = "Weather|Drops")
	TObjectPtr<UStaticMesh> DropMesh;

	UPROPERTY(EditAnywhere, Category = "Weather|Drops")
	TObjectPtr<UMaterialInterface> DropMaterial;

	UPROPERTY(EditAnywhere, Category = "Weather|Sound")
	TObjectPtr<USoundBase> RainSound;

	UPROPERTY(EditAnywhere, Category = "Weather|Sound")
	float RainVolume = 0.8f;

	/** Looping wind, louder and a little higher the harder it blows; muffled under a roof. */
	UPROPERTY(EditAnywhere, Category = "Weather|Sound")
	TObjectPtr<USoundBase> WindSound;

	/** Volume of the wind at its strongest (RainWind's upper end). */
	UPROPERTY(EditAnywhere, Category = "Weather|Sound")
	float WindVolume = 0.6f;

	/** The same out at sea, with no leaves in it: takes over from WindSound away from the shore. */
	UPROPERTY(EditAnywhere, Category = "Weather|Sound")
	TObjectPtr<USoundBase> SeaWindSound;

	/** Waves on the beach, heard near the shoreline on both sides of it. */
	UPROPERTY(EditAnywhere, Category = "Weather|Sound")
	TObjectPtr<USoundBase> BeachSound;

	/** Swell and lapping water, heard away from the shore. */
	UPROPERTY(EditAnywhere, Category = "Weather|Sound")
	TObjectPtr<USoundBase> OpenSeaSound;

	/** Volume of the sea sounds in a storm; a calm sea is about half of it. */
	UPROPERTY(EditAnywhere, Category = "Weather|Sound")
	float SeaVolume = 0.6f;

	/** Height of the ocean's waves, times what its wave asset says: with no wind, and with the strongest. */
	UPROPERTY(EditAnywhere, Category = "Weather|Sea")
	FVector2D WaveScale = FVector2D(0.7f, 2.6f);

	/** How fast the sea answers the wind (wave scale per second). */
	UPROPERTY(EditAnywhere, Category = "Weather|Sea")
	float WaveChange = 0.06f;

	/** Gets "Forca" (0 calm, 1 storm), read by the surf on the beaches. */
	UPROPERTY(EditAnywhere, Category = "Weather|Sea")
	TObjectPtr<UMaterialParameterCollection> SeaParameters;

	/** Sun, sky light and fog at full rain, relative to the map's own values. */
	UPROPERTY(EditAnywhere, Category = "Weather|Sky")
	float RainSunScale = 0.3f;

	UPROPERTY(EditAnywhere, Category = "Weather|Sky")
	float RainSkyLightScale = 0.6f;

	UPROPERTY(EditAnywhere, Category = "Weather|Sky")
	float RainFogScale = 3.f;

	/** Cloud material "Cloud_GlobalCoverage" at full rain (the map's value when dry). */
	UPROPERTY(EditAnywhere, Category = "Weather|Sky")
	float RainCloudCoverage = 0.35f;

	/** Seconds between strikes while it rains hard (random in range). */
	UPROPERTY(EditAnywhere, Category = "Weather|Lightning")
	FVector2D LightningInterval = FVector2D(12.f, 40.f);

	/** How hard it must rain (0-1) for lightning. */
	UPROPERTY(EditAnywhere, Category = "Weather|Lightning")
	float LightningMinRain = 0.8f;

	/** How far from the players strikes fall (cm). */
	UPROPERTY(EditAnywhere, Category = "Weather|Lightning")
	FVector2D LightningDistance = FVector2D(50000.f, 250000.f);

	/** Height of the bolt, from the sea up into the clouds (cm). */
	UPROPERTY(EditAnywhere, Category = "Weather|Lightning")
	float BoltHeight = 120000.f;

	/** Light of the flash (lux) for the nearest strike. */
	UPROPERTY(EditAnywhere, Category = "Weather|Lightning")
	float FlashIntensity = 12.f;

	/** The sky light is multiplied by 1 + this during the flash. */
	UPROPERTY(EditAnywhere, Category = "Weather|Lightning")
	float FlashSkyLight = 3.f;

	/** Thunder sounds (one is picked per strike). */
	UPROPERTY(EditAnywhere, Category = "Weather|Lightning")
	TArray<TObjectPtr<USoundBase>> ThunderSounds;

	UPROPERTY(EditAnywhere, Category = "Weather|Lightning")
	float ThunderVolume = 1.f;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	void ServerCycle(float Now);
	/** The wind's range in the weather there is now. */
	const FVector2D& WindRange() const { return IsStorming() ? StormWind : bRaining ? RainWind : ClearWind; }
	/** Whether the ground at At is under water of this level. */
	bool IsSeaAt(const FVector2D& At, float Level) const;

	/** Everyone: the strike's flash, bolt and thunder. Yaw and Distance are from the island's middle (this actor). */
	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_Lightning(float Yaw, float Distance, int32 Seed);

	void BuildBolt(const FVector& Base, const FVector& Camera, int32 Seed);
	void UpdateLightning(float DeltaSeconds, const FVector& Camera);
	/** Brightness of the flash at Age seconds after the strike (0-1): two or three quick pulses. */
	float FlashAt(float Age) const;
	void UpdateDrops(float DeltaSeconds, const FVector& Camera);
	void UpdateSky();
	void UpdateSound(const FVector& Camera);
	void FindSky();
	/** Gives the ocean its own copy of the waves, so the asset is left alone. */
	void SetUpSea();
	void UpdateSea(float DeltaSeconds);
	/** Lifts whoever swims at the surface with the waves (what is seen, on each machine: their body still swims in flat water). */
	void FloatSwimmers(float DeltaSeconds);
	/** Measures ShoreDistance a few traces at a time. */
	void SampleShore(const FVector& Around);
	/** Whether the ground there (whatever stands on it) is below the sea. */
	bool IsSeaAt(const FVector2D& At) const { return IsSeaAt(At, SeaLevel); }
	float FloorAt(const FVector& Point, const FVector& Camera);
	void RespawnDrop(int32 Index, const FVector& Camera, bool bAnywhere);

	UPROPERTY(Replicated)
	bool bRaining = false;

	UPROPERTY(Replicated)
	bool bStorm = false;

	UPROPERTY(Replicated)
	bool bStormComing = false;

	/** Server: the next rain has been drawn already (storm or not). */
	bool bNextDrawn = false;

	/** Wind the server is steering towards; every machine eases its own copy to it. */
	UPROPERTY(Replicated)
	float WindYawTarget = 0.f;

	UPROPERTY(Replicated)
	float WindStrengthTarget = 200.f;

	UPROPERTY(VisibleAnywhere, Category = "Weather")
	TObjectPtr<UInstancedStaticMeshComponent> Drops;

	UPROPERTY(VisibleAnywhere, Category = "Weather")
	TObjectPtr<UAudioComponent> Sound;

	UPROPERTY(VisibleAnywhere, Category = "Weather")
	TObjectPtr<UAudioComponent> WindAudio;

	UPROPERTY(VisibleAnywhere, Category = "Weather")
	TObjectPtr<UAudioComponent> SeaWindAudio;

	UPROPERTY(VisibleAnywhere, Category = "Weather")
	TObjectPtr<UAudioComponent> BeachAudio;

	UPROPERTY(VisibleAnywhere, Category = "Weather")
	TObjectPtr<UAudioComponent> OpenSeaAudio;

	UPROPERTY(Transient)
	TObjectPtr<UGerstnerWaterWaves> SeaWaves;

	UPROPERTY(VisibleAnywhere, Category = "Weather")
	TObjectPtr<UInstancedStaticMeshComponent> Bolt;

	/** Lights the island from the strike's side during the flash. */
	UPROPERTY(VisibleAnywhere, Category = "Weather")
	TObjectPtr<UDirectionalLightComponent> FlashLight;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BoltMID;

	float NextLightningTime = 0.f;
	/** Seconds since this machine's last strike (below 0: none going on). */
	float FlashAge = -1.f;
	float FlashNear = 1.f;
	float AppliedFlash = 0.f;
	TArray<FVector2D> FlashPulses;  // (start, strength)
	struct FThunder { float Time; float Volume; float Pitch; int32 Index; };
	TArray<FThunder> Thunders;
	FLinearColor BaseLightningColor = FLinearColor::Black;

	float RainAmount = 0.f;
	/** 0 = plain weather, 1 = heavy storm, eased like RainAmount. */
	float StormAmount = 0.f;
	float AppliedStorm = -1.f;
	float AppliedSkyAmount = -1.f;
	float AppliedNight = -1.f;
	float AppliedSun = -1.f;
	FLinearColor BaseFogGlow = FLinearColor::Black;
	float WindYaw = 0.f;
	float WindStrength = 200.f;
	float NextChangeTime = 0.f;
	float NextWindTime = 0.f;
	bool bVisuals = false;
	float SoundShelter = 0.f;

	/** The wave asset's own heights (smallest, largest) and how far they are scaled now. */
	FVector2D BaseAmplitude = FVector2D::ZeroVector;
	float SeaScale = 1.f;
	float AppliedSeaScale = -1.f;
	float SeaLevel = 0.f;
	/** Time the waves run on: the server's, so everyone sees the same wave in the same place. */
	float SeaClock = -1.f;

	/** Metres-ish (cm) from the listener to the shoreline: above 0 out at sea, below 0 inland. */
	float ShoreDistance = -100000.f;
	int32 ShoreSample = 0;
	bool bShoreFromSea = false;
	float ShoreNearest = 0.f;
	FVector2D ShoreCentre = FVector2D::ZeroVector;
	/** How far each swimmer is lifted with the waves now, 0 to 1. */
	TMap<TWeakObjectPtr<class ACharacter>, float> Floating;
	float BeachMix = 0.f;
	float OpenSeaMix = 0.f;
	float SeaWindMix = 0.f;

	TArray<FVector> DropPos;
	TArray<FTransform> DropXforms;
	int32 ActiveDrops = 0;

	/** Highest surface under each 1.5 m cell near the camera, with the time it was measured. */
	struct FCell { float Z; float Time; };
	TMap<FIntPoint, FCell> Floors;
	int32 TracesThisFrame = 0;

	TWeakObjectPtr<UDirectionalLightComponent> Sun;
	TWeakObjectPtr<USkyLightComponent> SkyLight;
	TWeakObjectPtr<UExponentialHeightFogComponent> Fog;
	TWeakObjectPtr<UVolumetricCloudComponent> Clouds;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CloudMID;
	float BaseSun = 0.f, BaseSkyLight = 0.f, BaseFog = 0.f, BaseCoverage = 0.f;
};
