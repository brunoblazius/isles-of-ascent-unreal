#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IoAArrow.generated.h"

class UIoAItemData;
class UProjectileMovementComponent;
class USphereComponent;
class UStaticMeshComponent;

/**
 * A shot arrow. The server flies it (clients follow the replicated movement): it passes through players, hurts the
 * first animal it touches and sticks in it, or sticks in the ground, a tree or a wall. A stuck arrow can be picked
 * back up with E (an arrow in an animal comes back when the carcass is skinned), unless it broke on the hit.
 * Arrows are not saved and fade after LifeSeconds.
 */
UCLASS()
class ISLESOFASCENT_API AIoAArrow : public AActor
{
	GENERATED_BODY()

public:
	AIoAArrow();

	/** Server, right after spawning: what it is, who shot it and how hard. */
	void Launch(UIoAItemData* InAmmo, const FVector& Velocity, float InDamage);

	/** The item it gives back (null once broken). */
	UIoAItemData* GetAmmo() const { return Ammo; }

	/** Landed and whole: E next to it picks it up. */
	bool CanPickUp() const { return bStuck && Ammo && !GetAttachParentActor(); }

	/** Seconds a stuck arrow stays before it fades. */
	UPROPERTY(EditAnywhere, Category = "Arrow")
	float LifeSeconds = 180.f;

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	/** Clients fly it themselves between updates. */
	virtual void PostNetReceiveVelocity(const FVector& NewVelocity) override;

private:
	UFUNCTION()
	void OnTouch(UPrimitiveComponent* Overlapped, AActor* Other, UPrimitiveComponent* OtherComp, int32 BodyIndex, bool bFromSweep, const FHitResult& Sweep);

	UFUNCTION()
	void OnStop(const FHitResult& Hit);

	UFUNCTION()
	void OnRep_Look();

	UFUNCTION()
	void OnRep_Stuck();

	/** Server: stops it at Where, pointing along its flight, and fixes it to Parent if any. */
	void Stick(const FVector& Where, USceneComponent* Parent);

	UPROPERTY(VisibleAnywhere, Category = "Arrow")
	TObjectPtr<USphereComponent> Tip;

	UPROPERTY(VisibleAnywhere, Category = "Arrow")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Arrow")
	TObjectPtr<UProjectileMovementComponent> Movement;

	UPROPERTY(Replicated)
	TObjectPtr<UIoAItemData> Ammo = nullptr;

	UPROPERTY(ReplicatedUsing = OnRep_Stuck)
	bool bStuck = false;

	/** The ammo's mesh, replicated so every machine shows it (kept when it breaks). */
	UPROPERTY(ReplicatedUsing = OnRep_Look)
	TObjectPtr<UStaticMesh> Look = nullptr;

	float Damage = 0.f;
};
