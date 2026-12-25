#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "IoAStaminaComponent.generated.h"

class UAnimMontage;
class UEnhancedInputComponent;
class UInputAction;

/**
 * Stamina of a player character and what it pays for: the sprint, blows at animals, the dodge roll and the guard.
 * The server owns the stamina and decides blocks and dodges; the owning client predicts its own sprint, guard and roll.
 * Gathering, building and the bow are free.
 */
UCLASS(ClassGroup = (IoA), meta = (BlueprintSpawnableComponent))
class ISLESOFASCENT_API UIoAStaminaComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UIoAStaminaComponent();

	UPROPERTY(EditAnywhere, Category = "Stamina", meta = (ClampMin = 1))
	float MaxStamina = 100.f;

	/** Seconds from empty to full. */
	UPROPERTY(EditAnywhere, Category = "Stamina", meta = (ClampMin = 0.1))
	float RegenSeconds = 5.f;

	/** Seconds after the last expense before it comes back. */
	UPROPERTY(EditAnywhere, Category = "Stamina", meta = (ClampMin = 0))
	float RegenDelay = 1.f;

	/** Emptied, no sprint or guard until this much is back. */
	UPROPERTY(EditAnywhere, Category = "Stamina", meta = (ClampMin = 0))
	float RecoverStamina = 20.f;

	/** What a blow at an animal costs. */
	UPROPERTY(EditAnywhere, Category = "Stamina", meta = (ClampMin = 0))
	float AttackCost = 10.f;

	/** The sprint's speed over the normal run. */
	UPROPERTY(EditAnywhere, Category = "Stamina|Sprint", meta = (ClampMin = 1))
	float SprintScale = 1.33f;

	/** Seconds of sprint in a full bar. */
	UPROPERTY(EditAnywhere, Category = "Stamina|Sprint", meta = (ClampMin = 0.1))
	float SprintSeconds = 12.f;

	UPROPERTY(EditAnywhere, Category = "Stamina|Guard", meta = (ClampMin = 0))
	float GuardCost = 20.f;

	/** Share of a blow the guard stops. */
	UPROPERTY(EditAnywhere, Category = "Stamina|Guard", meta = (ClampMin = 0, ClampMax = 1))
	float GuardProtection = 0.7f;

	/** The guard covers blows from up to this far to each side of straight ahead (degrees). */
	UPROPERTY(EditAnywhere, Category = "Stamina|Guard", meta = (ClampMin = 0, ClampMax = 180))
	float GuardAngle = 75.f;

	/** Walking speed behind the guard, over the normal run. */
	UPROPERTY(EditAnywhere, Category = "Stamina|Guard", meta = (ClampMin = 0, ClampMax = 1))
	float GuardWalkScale = 0.4f;

	UPROPERTY(EditAnywhere, Category = "Stamina|Dodge", meta = (ClampMin = 0))
	float DodgeCost = 25.f;

	/** How far the roll goes (cm) and in how long. */
	UPROPERTY(EditAnywhere, Category = "Stamina|Dodge", meta = (ClampMin = 0))
	float DodgeDistance = 420.f;

	UPROPERTY(EditAnywhere, Category = "Stamina|Dodge", meta = (ClampMin = 0.05))
	float DodgeTime = 0.6f;

	/** Seconds from the start of the roll in which no blow lands. */
	UPROPERTY(EditAnywhere, Category = "Stamina|Dodge", meta = (ClampMin = 0))
	float DodgeSafeTime = 0.4f;

	/** The roll. */
	UPROPERTY(EditAnywhere, Category = "Stamina|Dodge")
	TObjectPtr<UAnimMontage> DodgeMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "Stamina|Input")
	TObjectPtr<UInputAction> SprintAction = nullptr;

	UPROPERTY(EditAnywhere, Category = "Stamina|Input")
	TObjectPtr<UInputAction> DodgeAction = nullptr;

	UPROPERTY(EditAnywhere, Category = "Stamina|Input")
	TObjectPtr<UInputAction> GuardAction = nullptr;

	UFUNCTION(BlueprintPure, Category = "Stamina")
	float GetStamina() const { return Stamina; }

	/** Emptied and not yet recovered. */
	UFUNCTION(BlueprintPure, Category = "Stamina")
	bool IsExhausted() const { return bExhausted; }

	UFUNCTION(BlueprintPure, Category = "Stamina")
	bool IsSprinting() const { return bSprinting; }

	UFUNCTION(BlueprintPure, Category = "Stamina")
	bool IsGuarding() const { return bGuarding; }

	UFUNCTION(BlueprintPure, Category = "Stamina")
	bool IsDodging() const;

	/** World time the guard last stopped a blow, for its animation. */
	float GetLastBlockTime() const { return LastBlockTime; }

	/** Owner: binds the sprint, dodge and guard actions. */
	void BindInput(UEnhancedInputComponent* Input);

	/** Owner: the sprint or guard button went down or up. */
	UFUNCTION(BlueprintCallable, Category = "Stamina")
	void SetSprintHeld(bool bHeld);

	UFUNCTION(BlueprintCallable, Category = "Stamina")
	void SetGuardHeld(bool bHeld);

	/** Owner: rolls where the player is steering (standing still: straight ahead). */
	UFUNCTION(BlueprintCallable, Category = "Stamina")
	void Dodge();

	/** Server: pays Cost, or does nothing and returns false when there is not enough. */
	bool TrySpend(float Cost);

	/** Server: a blow is landing. Returns what is left of Amount; bOutBlocked when the guard took it. 0 = dodged. */
	float TakeOnGuard(float Amount, const AActor* Attacker, bool& bOutBlocked);

	/** Server, tests: sets the stamina. */
	void SetStamina(float Value);

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	void OnSprintPressed() { SetSprintHeld(true); }
	void OnSprintReleased() { SetSprintHeld(false); }
	void OnGuardPressed() { SetGuardHeld(true); }
	void OnGuardReleased() { SetGuardHeld(false); }

	UFUNCTION(Server, Reliable)
	void Server_SetWants(bool bSprint, bool bGuard);

	UFUNCTION(Server, Reliable)
	void Server_Dodge(FVector_NetQuantizeNormal Direction);

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_Dodge();

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_Blocked();

	UFUNCTION()
	void OnRep_Guarding();

	/** Dead, at a boat's helm, climbing, swimming or in the air: none of this. */
	bool CanAct() const;
	bool CanGuard() const;
	/** Server and owner: what the buttons held amount to right now. */
	void UpdateStates();
	void SetGuarding(bool bNew);
	/** Server and owner, on their own copy of the pawn: the roll's movement. */
	void StartDodge(const FVector& Direction);
	void PlayDodge();
	void Spend(float Amount);

	UPROPERTY(Replicated)
	float Stamina = 100.f;

	UPROPERTY(Replicated)
	bool bExhausted = false;

	UPROPERTY(Replicated)
	bool bSprinting = false;

	UPROPERTY(ReplicatedUsing = OnRep_Guarding)
	bool bGuarding = false;

	/** Buttons held (the owner's, sent to the server). */
	bool bWantsSprint = false;
	bool bWantsGuard = false;

	float RunSpeed = 600.f;
	bool bOrientToMovement = true;
	float LastSpendTime = -100.f;
	float DodgeUntil = -100.f;
	float SafeUntil = -100.f;
	float LastBlockTime = -100.f;
};
