#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IoAHarvestRules.h"
#include "IoAHarvestManager.generated.h"

class AIoAResourceNode;
class UInstancedStaticMeshComponent;
class UIoAInventoryComponent;
struct FIoASavedHarvest;

/** Something the player can harvest right now: a resource actor or one scattered instance. */
struct ISLESOFASCENT_API FIoAHarvestTarget
{
	TWeakObjectPtr<AIoAResourceNode> Node;
	TWeakObjectPtr<UInstancedStaticMeshComponent> Component;
	int32 Index = INDEX_NONE;
	const FIoAHarvestRule* Rule = nullptr;
	FVector Location = FVector::ZeroVector;

	bool IsValid() const { return Node.IsValid() || (Component.IsValid() && Rule); }
	UIoAItemData* Yield() const;
	UIoAItemData* RequiredTool() const;
	FText ActionName() const;
	bool NeedsTool() const { return RequiredTool() != nullptr; }
};

/** One used-up instance, replicated so every client hides (or fells) the same trees and rocks. */
USTRUCT()
struct FIoAHarvestedInstance
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Component = nullptr;

	UPROPERTY()
	int32 Index = INDEX_NONE;

	/** Horizontal direction a felled tree falls in (away from whoever cut it). */
	UPROPERTY()
	FVector_NetQuantizeNormal FallDirection = FVector::ForwardVector;
};

/**
 * Makes the scattered trees, rocks and bushes (instanced meshes) harvestable. Keeps hit counts on the server,
 * replicates the used-up instances and brings them back after the rule's respawn time.
 * One per level; instances of actors tagged KeepTag (e.g. the cliffs) are left alone.
 */
UCLASS()
class ISLESOFASCENT_API AIoAHarvestManager : public AActor
{
	GENERATED_BODY()

public:
	AIoAHarvestManager();

	static AIoAHarvestManager* Get(const UObject* WorldContext);

	/** Nearest harvestable instance within Radius of Location that is (or is not) harvested with a tool. */
	bool FindInstance(const FVector& Location, float Radius, bool bNeedsTool, FIoAHarvestTarget& Out) const;

	/** Server only. One hit: gives the yield, and on the last hit the bonus, then uses the instance up. */
	bool HitInstance(UInstancedStaticMeshComponent* Component, int32 Index, UIoAInventoryComponent* Inventory, const FVector& From);

	/** Server: used-up instances and the seconds until each grows back, for the save file. */
	void WriteSave(TArray<FIoASavedHarvest>& Out) const;

	UPROPERTY(EditAnywhere, Category = "Harvest")
	TObjectPtr<UIoAHarvestRules> Rules;

	UPROPERTY(EditAnywhere, Category = "Harvest")
	FName KeepTag = TEXT("NoHarvest");

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	using FInstanceKey = TPair<const UInstancedStaticMeshComponent*, int32>;

	struct FWatched
	{
		TWeakObjectPtr<UInstancedStaticMeshComponent> Component;
		const FIoAHarvestRule* Rule = nullptr;
	};

	void GatherComponents();
	const FIoAHarvestRule* RuleFor(const UInstancedStaticMeshComponent* Component) const;
	void Respawn(UInstancedStaticMeshComponent* Component, int32 Index);

	/** Server: brings back the used-up instances from the save file. */
	void ReadSave(const TArray<FIoASavedHarvest>& Saved);
	void ScheduleRespawn(UInstancedStaticMeshComponent* Component, int32 Index, float Seconds);

	UFUNCTION()
	void OnRep_Harvested();

	/** Hides instances listed in Harvested and restores the ones that came back. */
	void ApplyHarvested(bool bAnimate);

	UPROPERTY(ReplicatedUsing = OnRep_Harvested)
	TArray<FIoAHarvestedInstance> Harvested;

	TArray<FWatched> Watched;

	/** Server: hits taken by instances that are not used up yet. */
	TMap<FInstanceKey, int32> HitsTaken;

	/** Server: world time each used-up instance grows back. */
	TMap<FInstanceKey, double> RespawnAt;

	/** Instances currently hidden here, with the transform to restore. */
	TMap<FInstanceKey, FTransform> Hidden;

	bool bReceivedFirstState = false;
};

/** Cosmetic copy of a felled tree: tips over around its base, rests, then sinks away. Local only. */
UCLASS(NotPlaceable)
class ISLESOFASCENT_API AIoAFallingTree : public AActor
{
	GENERATED_BODY()

public:
	AIoAFallingTree();

	void Start(UStaticMesh* Mesh, const FTransform& Transform, const FVector& Direction);

	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Mesh;

	FTransform Base;
	FVector Axis = FVector::RightVector;
	float Age = 0.f;
};
