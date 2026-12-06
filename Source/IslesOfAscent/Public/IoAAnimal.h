#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "IoAItemData.h"
#include "IoAAnimal.generated.h"

class UAnimSequence;
class UIoAInventoryComponent;

DECLARE_MULTICAST_DELEGATE_OneParam(FIoAAnimalDied, class AIoAAnimal*);

/**
 * A wild animal (boar). The server runs a small routine: wander around its home and stop to rest or eat, run from
 * players who come close, and when hurt either flee or charge and gore. Every machine picks the looping animation
 * from the speed (idle/eat, walk, run); attacks, hits and the death play once on all of them.
 * Dead, it stays as a carcass: E skins it for its loot. Animals are not saved; a spawner keeps the island stocked.
 */
UCLASS()
class ISLESOFASCENT_API AIoAAnimal : public ACharacter
{
	GENERATED_BODY()

public:
	AIoAAnimal();

	UPROPERTY(EditDefaultsOnly, Category = "Animal")
	FText DisplayName = FText::FromString(TEXT("Javali"));

	UPROPERTY(EditDefaultsOnly, Category = "Animal", meta = (ClampMin = 1))
	float MaxHealth = 100.f;

	/** What skinning the carcass gives. */
	UPROPERTY(EditDefaultsOnly, Category = "Animal")
	TArray<FIoAItemStack> Loot;

	UPROPERTY(EditDefaultsOnly, Category = "Animal|Behaviour")
	float WalkSpeed = 110.f;

	UPROPERTY(EditDefaultsOnly, Category = "Animal|Behaviour")
	float RunSpeed = 380.f;

	/** How far from home it wanders. */
	UPROPERTY(EditDefaultsOnly, Category = "Animal|Behaviour")
	float WanderRadius = 1500.f;

	/** A player closer than this makes it run (or, while angry, charge). */
	UPROPERTY(EditDefaultsOnly, Category = "Animal|Behaviour")
	float NoticeRange = 700.f;

	/** Chance that a hit makes it charge instead of running away. */
	UPROPERTY(EditDefaultsOnly, Category = "Animal|Behaviour", meta = (ClampMin = 0, ClampMax = 1))
	float ChargeChance = 0.6f;

	UPROPERTY(EditDefaultsOnly, Category = "Animal|Attack")
	float AttackRange = 170.f;

	UPROPERTY(EditDefaultsOnly, Category = "Animal|Attack")
	float AttackDamage = 15.f;

	UPROPERTY(EditDefaultsOnly, Category = "Animal|Attack")
	float AttackCooldown = 1.6f;

	/** Seconds into the attack animation when the tusks connect. */
	UPROPERTY(EditDefaultsOnly, Category = "Animal|Attack")
	float AttackImpactDelay = 0.5f;

	/** A carcass nobody skins disappears after this long. */
	UPROPERTY(EditDefaultsOnly, Category = "Animal")
	float CarcassLifetime = 600.f;

	UPROPERTY(EditDefaultsOnly, Category = "Animal|Animation")
	TObjectPtr<UAnimSequence> IdleAnim;

	UPROPERTY(EditDefaultsOnly, Category = "Animal|Animation")
	TObjectPtr<UAnimSequence> EatAnim;

	UPROPERTY(EditDefaultsOnly, Category = "Animal|Animation")
	TObjectPtr<UAnimSequence> WalkAnim;

	UPROPERTY(EditDefaultsOnly, Category = "Animal|Animation")
	TObjectPtr<UAnimSequence> RunAnim;

	UPROPERTY(EditDefaultsOnly, Category = "Animal|Animation")
	TObjectPtr<UAnimSequence> AttackAnim;

	UPROPERTY(EditDefaultsOnly, Category = "Animal|Animation")
	TObjectPtr<UAnimSequence> HitAnim;

	UPROPERTY(EditDefaultsOnly, Category = "Animal|Animation")
	TObjectPtr<UAnimSequence> DeathAnim;

	/** Ground speed (cm/s) the walk and run animations show at normal rate; the rate follows the real speed. */
	UPROPERTY(EditDefaultsOnly, Category = "Animal|Animation")
	float WalkAnimSpeed = 60.f;

	UPROPERTY(EditDefaultsOnly, Category = "Animal|Animation")
	float RunAnimSpeed = 260.f;

	bool IsDead() const { return bDead; }
	FText GetDisplayName() const { return DisplayName; }

	/** Server: a weapon hit. */
	void TakeHit(float Damage, AActor* From);

	/** Server: the carcass's loot goes to this bag and the carcass is gone. */
	bool Skin(UIoAInventoryComponent* Inventory);

	/** Server: where it wanders around. */
	void SetHome(const FVector& Location) { Home = Location; }

	/** Server: fires once when it dies (spawners count it). */
	FIoAAnimalDied OnDied;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	enum class EMood : uint8
	{
		Wander,
		Rest,
		Flee,
		Charge
	};

	void ThinkServer(float DeltaSeconds);
	void PickWanderPoint();
	void StartRest();
	void Attack(AActor* Victim);
	void Die();
	void MoveTowards(const FVector& Point, float Speed);
	AActor* NearestPlayer(float Range) const;
	bool IsGoodGround(const FVector& Point, FVector& OutGround) const;
	void UpdateAnimation();
	void PlayOnce(UAnimSequence* Anim);

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_PlayOnce(UAnimSequence* Anim);

	UFUNCTION()
	void OnRep_Dead();

	UPROPERTY(ReplicatedUsing = OnRep_Dead)
	bool bDead = false;

	/** Resting with the head down (eat) rather than standing (idle). */
	UPROPERTY(Replicated)
	bool bEating = false;

	float Health = 100.f;
	EMood Mood = EMood::Rest;
	FVector Home = FVector::ZeroVector;
	FVector WanderPoint = FVector::ZeroVector;
	float MoodUntil = 0.f;
	float AngryUntil = 0.f;
	float LastAttackTime = -100.f;
	float NextLookTime = 0.f;
	TWeakObjectPtr<AActor> Threat;

	/** Local animation state. */
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> CurrentLoop;
	float OneShotUntil = 0.f;
};
