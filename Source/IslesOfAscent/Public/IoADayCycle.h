#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IoADayCycle.generated.h"

class UDirectionalLightComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMeshComponent;

/**
 * Day and night for the whole island. One per level (placed in the map).
 * The clock runs on the server's time, so every machine shows the same hour; each moves its own sun.
 * One light plays both parts: the map's sun by day, and the moon (dim and blue, from its own side) by night.
 * How bright that light and the sky are is applied by AIoAWeather, which mixes in the rain.
 * The clock is saved with the world. Console (server): IoA.Time 21.5 jumps ahead to that hour.
 */
UCLASS()
class ISLESOFASCENT_API AIoADayCycle : public AActor
{
	GENERATED_BODY()

public:
	AIoADayCycle();

	static AIoADayCycle* Get(const UObject* WorldContext);

	/** Real minutes of daylight (6:00 to 18:00) and of night (18:00 to 6:00). */
	UPROPERTY(EditAnywhere, Category = "Day", meta = (ClampMin = 0.1))
	float DayMinutes = 22.f;

	UPROPERTY(EditAnywhere, Category = "Day", meta = (ClampMin = 0.1))
	float NightMinutes = 8.f;

	/** Hour of the first day in a new world. */
	UPROPERTY(EditAnywhere, Category = "Day", meta = (ClampMin = 6, ClampMax = 18))
	float StartHour = 9.f;

	/** Height of the sun at noon and of the moon at midnight (degrees). */
	UPROPERTY(EditAnywhere, Category = "Day|Sky")
	float NoonElevation = 54.f;

	UPROPERTY(EditAnywhere, Category = "Day|Sky")
	float MoonElevation = 50.f;

	/** How far the sun and the moon travel sideways, around the yaw the sun has in the map (degrees). */
	UPROPERTY(EditAnywhere, Category = "Day|Sky")
	float SunSweep = 160.f;

	/** Brightness of the moon (lux; the sun keeps the map's value) and its colour. */
	UPROPERTY(EditAnywhere, Category = "Day|Sky")
	float MoonIntensity = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Day|Sky")
	FLinearColor MoonColor = FLinearColor(0.5f, 0.66f, 1.f);

	/** Sky light and the fog's own glow at night, relative to the day. */
	UPROPERTY(EditAnywhere, Category = "Day|Sky")
	float NightSkyLightScale = 1.5f;

	UPROPERTY(EditAnywhere, Category = "Day|Sky")
	float NightFogGlow = 0.05f;

	/** The light moves in steps of this many degrees (shadows are drawn again at each step). */
	UPROPERTY(EditAnywhere, Category = "Day|Sky", meta = (ClampMin = 0.01))
	float LightStep = 0.1f;

	/** Sky material with the stars, on StarDome (scalar "Estrelas"); shown only at night. */
	UPROPERTY(EditAnywhere, Category = "Day|Sky")
	TObjectPtr<UMaterialInterface> StarMaterial;

	UPROPERTY(VisibleAnywhere, Category = "Day|Sky")
	TObjectPtr<UStaticMeshComponent> StarDome;

	/** Hour of the day, 0 to 24. */
	UFUNCTION(BlueprintPure, Category = "Day")
	float GetHour() const;

	/** 1 on the first day; a new day starts at 6:00. */
	UFUNCTION(BlueprintPure, Category = "Day")
	int32 GetDay() const;

	/** 0 by day, 1 at night, easing through dusk and dawn. */
	UFUNCTION(BlueprintPure, Category = "Day")
	float GetNightAmount() const;

	/** What the light should give now, for a sun of SunIntensity. */
	float GetLightIntensity(float SunIntensity) const;

	/** Seconds since 6:00 of the first day (what is saved). */
	double GetClock() const;

	/** Server: jumps ahead to the next time it is this hour. */
	void SetHour(float Hour);

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	double ServerSeconds() const;
	double CycleSeconds() const { return (DayMinutes + NightMinutes) * 60.0; }
	/** Seconds after 6:00 at which it is Hour. */
	double SecondsAtHour(float Hour) const;
	/** Height of the sun in degrees, below 0 at night. */
	float GetSunElevation() const;
	void MoveLight();

	/** Clock = server time + this. */
	UPROPERTY(Replicated)
	double ClockOffset = 0.0;

	TWeakObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> StarMID;
	float SunYaw = 0.f;
	FColor SunColor = FColor::White;
	bool bSunTemperature = false;
	bool bMoonUp = false;
	FRotator AppliedRotation = FRotator(1000.f, 0.f, 0.f);
	float AppliedStars = -1.f;
};
