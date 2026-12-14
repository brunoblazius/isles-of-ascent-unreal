#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "IoAVitalsComponent.generated.h"

class AIoABed;
class UAnimMontage;
class UIoADeathWidget;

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

	float GetHealth() const { return Health; }
	float GetBreath() const { return Breath; }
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

	/** Server only: a blow from Attacker (an animal's charge): damage, a flinch everyone sees, a shove away from it, and the player's swing in progress lost. */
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
	bool HeadUnderwater() const;

	UPROPERTY(Replicated)
	float Health = 100.f;

	UPROPERTY(Replicated)
	float Breath = 20.f;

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
