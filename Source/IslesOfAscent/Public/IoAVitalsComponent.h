#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "IoAVitalsComponent.generated.h"

class AIoABed;
class UAnimMontage;
class UIoADeathWidget;

/** What the weather is doing to the player's warmth, for the HUD. */
UENUM(BlueprintType)
enum class EIoAChill : uint8
{
	None,
	/** Losing warmth. */
	Cold,
	/** Losing warmth, slower: under a roof. */
	Roof,
	/** Beside a campfire. */
	Fire
};

/**
 * Health and breath of a player character. The server applies the hazards (a hard landing hurts by impact speed,
 * staying under water drains breath, then health) and decides death; the owner gets a "Você morreu" screen
 * whose button respawns at the chosen bed, or beside the player start without one. Nothing is lost on death yet.
 */
UCLASS(ClassGroup = (IoA), meta = (BlueprintSpawnableComponent))
class ISLESOFASCENT_API UIoAVitalsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UIoAVitalsComponent();

	UFUNCTION(BlueprintPure, Category = "Vitals")
	float GetHealth() const { return Health; }
	float GetBreath() const { return Breath; }
	UFUNCTION(BlueprintPure, Category = "Vitals")
	float GetThirst() const { return Thirst; }
	UFUNCTION(BlueprintPure, Category = "Vitals")
	float GetHunger() const { return Hunger; }
	bool IsDead() const { return bDead; }
	bool IsUnderwater() const { return bUnderwater; }

	UPROPERTY(EditAnywhere, Category = "Vitals", meta = (ClampMin = 1))
	float MaxHealth = 100.f;

	/** Seconds of breath under water. */
	UPROPERTY(EditAnywhere, Category = "Vitals", meta = (ClampMin = 1))
	float MaxBreath = 20.f;

	/** Landing slower than this (cm/s, downwards) does not hurt. */
	UPROPERTY(EditAnywhere, Category = "Vitals")
	float SafeFallSpeed = 1300.f;

	/** Landing this fast kills. */
	UPROPERTY(EditAnywhere, Category = "Vitals")
	float DeadlyFallSpeed = 2400.f;

	UPROPERTY(EditAnywhere, Category = "Vitals")
	float DrownDamagePerSecond = 12.f;

	UPROPERTY(EditAnywhere, Category = "Vitals")
	float HealthRegenPerSecond = 1.f;

	UPROPERTY(EditAnywhere, Category = "Vitals|Thirst", meta = (ClampMin = 1))
	float MaxThirst = 100.f;

	/** Minutes from full to empty. */
	UPROPERTY(EditAnywhere, Category = "Vitals|Thirst", meta = (ClampMin = 1))
	float ThirstMinutes = 45.f;

	/** Health lost per second while thirst is empty (and no regeneration). */
	UPROPERTY(EditAnywhere, Category = "Vitals|Thirst")
	float ThirstDamagePerSecond = 0.5f;

	/** Server: drinking. */
	void Drink(float Amount);

	/** Server: thirst loaded from the player's save (below 0 = full). */
	void RestoreThirst(float Value);

	UPROPERTY(EditAnywhere, Category = "Vitals|Hunger", meta = (ClampMin = 1))
	float MaxHunger = 100.f;

	/** Minutes from full to empty (slower than thirst). */
	UPROPERTY(EditAnywhere, Category = "Vitals|Hunger", meta = (ClampMin = 1))
	float HungerMinutes = 60.f;

	/** Health lost per second while hunger is empty (and no regeneration). */
	UPROPERTY(EditAnywhere, Category = "Vitals|Hunger")
	float HungerDamagePerSecond = 0.3f;

	/** Server: eating. */
	void Eat(float Amount);

	/** Server: hunger loaded from the player's save (below 0 = full). */
	void RestoreHunger(float Value);

	/** 100 = warm, 0 = freezing. */
	UFUNCTION(BlueprintPure, Category = "Vitals")
	float GetWarmth() const { return Warmth; }

	/** 0 = dry, 1 = soaked. */
	UFUNCTION(BlueprintPure, Category = "Vitals")
	float GetWetness() const { return Wetness; }

	UFUNCTION(BlueprintPure, Category = "Vitals")
	EIoAChill GetChill() const { return Chill; }

	UPROPERTY(EditAnywhere, Category = "Vitals|Cold", meta = (ClampMin = 1))
	float MaxWarmth = 100.f;

	/** Minutes from warm to freezing on a dry night, in the open, with nothing on. Being wet at night or in the rain counts as much again. */
	UPROPERTY(EditAnywhere, Category = "Vitals|Cold", meta = (ClampMin = 0.1))
	float ColdMinutes = 3.f;

	/** Share of the cold that still gets in under a roof. */
	UPROPERTY(EditAnywhere, Category = "Vitals|Cold", meta = (ClampMin = 0, ClampMax = 1))
	float RoofCold = 0.4f;

	/** Seconds from freezing to warm in mild weather and beside a campfire. */
	UPROPERTY(EditAnywhere, Category = "Vitals|Cold", meta = (ClampMin = 1))
	float WarmSeconds = 120.f;

	UPROPERTY(EditAnywhere, Category = "Vitals|Cold", meta = (ClampMin = 1))
	float FireWarmSeconds = 45.f;

	/** How near a campfire warms (cm). */
	UPROPERTY(EditAnywhere, Category = "Vitals|Cold")
	float FireRadius = 500.f;

	/** Seconds to get soaked in full rain, to dry off, and to dry beside a campfire. */
	UPROPERTY(EditAnywhere, Category = "Vitals|Cold", meta = (ClampMin = 1))
	float SoakSeconds = 25.f;

	UPROPERTY(EditAnywhere, Category = "Vitals|Cold", meta = (ClampMin = 1))
	float DrySeconds = 90.f;

	UPROPERTY(EditAnywhere, Category = "Vitals|Cold", meta = (ClampMin = 1))
	float FireDrySeconds = 20.f;

	/** Health lost per second while freezing (and no regeneration). */
	UPROPERTY(EditAnywhere, Category = "Vitals|Cold")
	float ColdDamagePerSecond = 0.5f;

	/** Server: warmth loaded from the player's save (below 0 = warm). */
	void RestoreWarmth(float Value);

	/** Server: this bed becomes where the player wakes up after dying (saved with the world). */
	void SetBed(const FVector& Location);

	bool HasBed() const { return bHasBed; }
	const FVector& GetBedLocation() const { return BedLocation; }

	/** Server: restores a bed loaded from the world save. */
	void RestoreBed(bool bInHasBed, const FVector& Location);

	/** Death screen button. */
	UFUNCTION(BlueprintCallable, Category = "Vitals")
	void RequestRespawn();

	/** Server only. */
	void ApplyDamage(float Amount);

	/** Server only: a blow from Attacker (an animal's charge): nothing if dodged, little if blocked; else damage less what the armour worn stops, a flinch everyone sees, a shove away from it, and the player's swing in progress lost. */
	void TakeBlow(float Amount, const AActor* Attacker);

	/** Flinch played on the body when a blow lands (the held tool's HitReactMontage wins). */
	UPROPERTY(EditAnywhere, Category = "Vitals|Hit")
	TObjectPtr<UAnimMontage> HitMontage = nullptr;

	/** Speed (cm/s) of the shove away from whoever landed the blow. */
	UPROPERTY(EditAnywhere, Category = "Vitals|Hit")
	float HitKnockback = 450.f;

	/** Seconds after a blow before the player can swing again. */
	UPROPERTY(EditAnywhere, Category = "Vitals|Hit")
	float HitStun = 0.45f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UFUNCTION()
	void OnLanded(const FHitResult& Hit);

	UFUNCTION()
	void OnRep_Dead();

	UFUNCTION(Server, Reliable)
	void Server_Respawn();

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_Flinch(FVector Push);

	void Die();
	/** Server: gets wet or dry, colder or warmer. */
	void UpdateWarmth(float DeltaTime);
	bool HeadUnderwater() const;

	UPROPERTY(Replicated)
	float Health = 100.f;

	UPROPERTY(Replicated)
	float Breath = 20.f;

	UPROPERTY(Replicated)
	float Thirst = 100.f;

	/** 100 = well fed, 0 = starving. */
	UPROPERTY(Replicated)
	float Hunger = 100.f;

	UPROPERTY(Replicated)
	float Warmth = 100.f;

	UPROPERTY(Replicated)
	float Wetness = 0.f;

	UPROPERTY(Replicated)
	EIoAChill Chill = EIoAChill::None;

	/** Looked up twice a second (server). */
	float NextProbe = 0.f;

	/** Minutes out in the cold or the rain not yet taken off the clothes. */
	float Exposure = 0.f;
	bool bNearFire = false;
	bool bRoof = false;
	bool bRainedOn = false;

	UPROPERTY(Replicated)
	bool bUnderwater = false;

	UPROPERTY(ReplicatedUsing = OnRep_Dead)
	bool bDead = false;

	/** Fastest downward speed of the current fall (server). */
	float FallSpeed = 0.f;

	bool bHasBed = false;
	FVector BedLocation = FVector::ZeroVector;

	UPROPERTY(Transient)
	TObjectPtr<UIoADeathWidget> DeathScreen = nullptr;
};
