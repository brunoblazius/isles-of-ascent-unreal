#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IoAResourceNode.generated.h"

class UIoAInventoryComponent;
class UIoAItemData;
class UStaticMeshComponent;

/** Something in the world that gives items when interacted with (bush, stone, tree). Server authoritative. */
UCLASS()
class ISLESOFASCENT_API AIoAResourceNode : public AActor
{
	GENERATED_BODY()

public:
	AIoAResourceNode();

	/** Server only. Gives the yield to the inventory; returns false if depleted or the inventory is full. */
	bool Harvest(UIoAInventoryComponent* Inventory);

	bool IsDepleted() const { return bDepleted; }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Resource")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resource")
	TObjectPtr<UIoAItemData> Yield = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resource", meta = (ClampMin = 1))
	int32 YieldPerHarvest = 1;

	/** Harvests before the node disappears. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resource", meta = (ClampMin = 1))
	int32 HarvestsPerSpawn = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resource", meta = (ClampMin = 0))
	float RespawnSeconds = 120.f;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UFUNCTION()
	void OnRep_Depleted();

	void Respawn();

	UPROPERTY(ReplicatedUsing = OnRep_Depleted)
	bool bDepleted = false;

	int32 HarvestsLeft = 0;
	FTimerHandle RespawnTimer;
};
