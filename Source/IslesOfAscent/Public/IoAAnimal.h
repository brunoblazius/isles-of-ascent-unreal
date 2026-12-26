#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "IoAItemData.h"
#include "IoAAnimal.generated.h"

class UAnimSequence;
class UIoAInventoryComponent;
class UMaterialInterface;
class USoundBase;

DECLARE_MULTICAST_DELEGATE_OneParam(FIoAAnimalDied, class AIoAAnimal*);

/**
 * A wild animal (boar, jungle fowl). The server runs a small routine: wander around its home and stop to rest or eat, run from
 * players who come close, and when hurt either flee or charge and gore. Every machine picks the looping animation
 * from the speed (idle/eat, walk, run); attacks, hits and the death play once on all of them.
 * A bird also takes off in short, low flights while it flees. Dead, it stays as a carcass: E skins it for its loot. Animals are not saved; a spawner keeps the island stocked.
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

	/** What E does to its carcass, on the prompt ("Esfolar", "Depenar"). */
	UPROPERTY(EditDefaultsOnly, Category = "Animal")
	FText ButcherVerb = FText::FromString(TEXT("Esfolar"));

	/** Told after the name once that is done ("esfolado", "depenada"). */
	UPROPERTY(EditDefaultsOnly, Category = "Animal")
	FText ButcheredWord = FText::FromString(TEXT("esfolado"));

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
	float ChargeChance = 0.8f;

	/** Chance that, when a player comes close, it stands its ground (warns, then charges) instead of running. */
	UPROPERTY(EditDefaultsOnly, Category = "Animal|Behaviour", meta = (ClampMin = 0, ClampMax = 1))
	float Aggression = 0.5f;

	/** Seconds it stares the player down before charging. */
	UPROPERTY(EditDefaultsOnly, Category = "Animal|Behaviour")
	float WarnTime = 1.2f;

	/** Seconds it backs off after each gore before charging again. */
	UPROPERTY(EditDefaultsOnly, Category = "Animal|Behaviour")
	float BackoffTime = 0.8f;

	/** Below this share of its health it only runs away. */
	UPROPERTY(EditDefaultsOnly, Category = "Animal|Behaviour", meta = (ClampMin = 0, ClampMax = 1))
	float FleeHealthFraction = 0.25f;

	/** Upward speed (cm/s) of the short flights it takes while fleeing. 0 = it only runs. How long and high they are
	    also depends on the movement component's gravity scale. */
	UPROPERTY(EditDefaultsOnly, Category = "Animal|Flight", meta = (ClampMin = 0))
	float FlutterLift = 0.f;

	/** Forward speed of those flights. */
	UPROPERTY(EditDefaultsOnly, Category = "Animal|Flight")
	float FlutterSpeed = 500.f;

	/** Seconds on the ground between two flights. */
	UPROPERTY(EditDefaultsOnly, Category = "Animal|Flight")
	float FlutterRest = 1.6f;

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

	/** Loops while it is in the air (birds). */
	UPROPERTY(EditDefaultsOnly, Category = "Animal|Animation")
	TObjectPtr<UAnimSequence> FlyAnim;

	UPROPERTY(EditDefaultsOnly, Category = "Animal|Animation")
	TObjectPtr<UAnimSequence> HitAnim;

	UPROPERTY(EditDefaultsOnly, Category = "Animal|Animation")
	TObjectPtr<UAnimSequence> DeathAnim;

	/** Ground speed (cm/s) the walk and run animations show at normal rate; the rate follows the real speed. */
	UPROPERTY(EditDefaultsOnly, Category = "Animal|Animation")
	float WalkAnimSpeed = 60.f;

	UPROPERTY(EditDefaultsOnly, Category = "Animal|Animation")
	float RunAnimSpeed = 260.f;

	/** Flashed over the mesh for a moment when a hit lands (an unlit translucent tint). */
	UPROPERTY(EditDefaultsOnly, Category = "Animal|Feedback")
	TObjectPtr<UMaterialInterface> HitFlashMaterial;

	/** Speed (cm/s) a hit shoves it away from the attacker; a heavy hit doubles it. */
	UPROPERTY(EditDefaultsOnly, Category = "Animal|Feedback")
	float HitKnockback = 300.f;

	/** Seconds both the animal and the attacker freeze when a hit lands (hit stop); a heavy hit doubles it. */
	UPROPERTY(EditDefaultsOnly, Category = "Animal|Feedback")
	float HitStop = 0.06f;

	/** A weapon or arrow landing on it: one is picked each time, never the same twice in a row. */
	UPROPERTY(EditDefaultsOnly, Category = "Animal|Feedback")
	TArray<TObjectPtr<USoundBase>> HitSounds;

	UPROPERTY(EditDefaultsOnly, Category = "Animal|Feedback", meta = (ClampMin = 0))
	float HitSoundVolume = 1.f;

	/** Pitch of those sounds: a small animal sounds lighter (above 1). */
	UPROPERTY(EditDefaultsOnly, Category = "Animal|Feedback", meta = (ClampMin = 0.1))
	float HitSoundPitch = 1.f;

	/** How much louder and deeper a heavy hit sounds. */
	UPROPERTY(EditDefaultsOnly, Category = "Animal|Feedback", meta = (ClampMin = 1))
	float HeavyHitVolume = 1.35f;

	UPROPERTY(EditDefaultsOnly, Category = "Animal|Feedback", meta = (ClampMin = 0.1, ClampMax = 1))
	float HeavyHitPitch = 0.85f;

	/** Seconds the health bar stays over it after the last hit. */
	UPROPERTY(EditDefaultsOnly, Category = "Animal|Feedback")
	float BarShowTime = 4.f;

	/** Height above the actor's origin where the health bar and damage numbers appear. */
	UPROPERTY(EditDefaultsOnly, Category = "Animal|Feedback")
	float BarHeight = 75.f;

	bool IsDead() const { return bDead; }
	FText GetDisplayName() const { return DisplayName; }
	float GetHealthFraction() const { return MaxHealth > 0.f ? FMath::Clamp(Health / MaxHealth, 0.f, 1.f) : 0.f; }

	/** Local: whether this machine shows its health bar now (it was hit a moment ago and is alive). */
	bool IsBarShown() const { return !bDead && GetWorld()->GetTimeSeconds() < ShowBarUntil; }

	/** A damage number floating up from where a hit landed (local, drawn by the combat feedback widget). */
	struct FDamagePopup
	{
		FVector Where;
		float Damage;
		bool bHeavy;
		float Born;
	};
	const TArray<FDamagePopup>& GetPopups() const { return Popups; }

	/** Server: a weapon hit; bHeavy marks a combo finisher (bigger number, harder shove and freeze). */
	void TakeHit(float Damage, AActor* From, bool bHeavy = false);

	/** Server: the carcass's loot goes to this bag and the carcass is gone. */
	bool Skin(UIoAInventoryComponent* Inventory);

	/** Server: where it wanders around. */
	void SetHome(const FVector& Location) { Home = Location; }

	/** Server: fires once when it dies (spawners count it). */
	FIoAAnimalDied OnDied;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	enum class EMood : uint8
	{
		Wander,
		Rest,
		Flee,
		/** Stares a player down before charging. */
		Warn,
		Charge,
		/** Steps back after a gore. */
		Backoff
	};

	void ThinkServer(float DeltaSeconds);
	void PickWanderPoint();
	void StartRest();
	void Attack(AActor* Victim);
	void Die();
	void MoveTowards(const FVector& Point, float Speed);
	/** Takes off towards Away if it can fly, is rested and would come down on good ground. */
	void TryFlutter(const FVector& Away);
	AActor* NearestPlayer(float Range) const;
	bool IsGoodGround(const FVector& Point, FVector& OutGround) const;
	void UpdateAnimation();
	void PlayOnce(UAnimSequence* Anim);

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_PlayOnce(UAnimSequence* Anim);

	/** Everyone: a hit landed: damage number, health bar, flash and hit stop. */
	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_Hit(float Damage, FVector_NetQuantize Where, bool bHeavy, AActor* Attacker);

	void FreezeAnimation(AActor* Who, float Seconds);
	void PlayHitSound(const FVector& Where, bool bHeavy);

	/** The last of HitSounds played on this machine. */
	int32 LastHitSound = INDEX_NONE;

	UFUNCTION()
	void OnRep_Dead();

	UPROPERTY(ReplicatedUsing = OnRep_Dead)
	bool bDead = false;

	/** Resting with the head down (eat) rather than standing (idle). */
	UPROPERTY(Replicated)
	bool bEating = false;

	/** Replicated so every player sees the health bar drop. */
	UPROPERTY(Replicated)
	float Health = 100.f;

	/** Local feedback state. */
	float ShowBarUntil = -1.f;
	TArray<FDamagePopup> Popups;
	FTimerHandle FlashTimer;

	EMood Mood = EMood::Rest;
	FVector Home = FVector::ZeroVector;
	FVector WanderPoint = FVector::ZeroVector;
	float MoodUntil = 0.f;
	float AngryUntil = 0.f;
	float LastAttackTime = -100.f;
	float NextLookTime = 0.f;
	float NextFlutterTime = 0.f;
	TWeakObjectPtr<AActor> Threat;

	/** Local animation state. */
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> CurrentLoop;
	float OneShotUntil = 0.f;
};
