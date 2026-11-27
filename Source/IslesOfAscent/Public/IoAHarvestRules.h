#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "IoAItemData.h"
#include "IoAHarvestRules.generated.h"

class UStaticMesh;

/** What happens to a scattered instance once it runs out of hits. */
UENUM(BlueprintType)
enum class EIoADepletedLook : uint8
{
	/** Disappears (bushes, rocks). */
	Vanish,
	/** Tips over away from the harvester, then disappears (trees). */
	Fall
};

/** How one scattered mesh (tree, rock, bush) is harvested. */
USTRUCT(BlueprintType)
struct FIoAHarvestRule
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvest")
	TObjectPtr<UStaticMesh> Mesh = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvest")
	TObjectPtr<UIoAItemData> Yield = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvest", meta = (ClampMin = 0))
	int32 YieldPerHit = 1;

	/** Given on every hit along with the yield. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvest")
	TArray<FIoAItemStack> ExtraYields;

	/** Hits before it is used up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvest", meta = (ClampMin = 1))
	int32 Hits = 1;

	/** Given once on the last hit (the felled trunk, the broken boulder). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvest")
	TArray<FIoAItemStack> FinishBonus;

	/** Tool needed in the hand (mouse click). None = bare hands (E). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvest")
	TObjectPtr<UIoAItemData> RequiredTool = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvest")
	FText ActionName = FText::FromString(TEXT("Coletar"));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvest")
	EIoADepletedLook DepletedLook = EIoADepletedLook::Vanish;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvest", meta = (ClampMin = 1))
	float RespawnSeconds = 600.f;
};

/** Harvest rules for the meshes scattered over the island. One asset per world, set on the harvest manager. */
UCLASS(BlueprintType)
class ISLESOFASCENT_API UIoAHarvestRules : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Harvest")
	TArray<FIoAHarvestRule> Rules;

	const FIoAHarvestRule* FindRule(const UStaticMesh* Mesh) const
	{
		return Rules.FindByPredicate([Mesh](const FIoAHarvestRule& Rule) { return Rule.Mesh == Mesh; });
	}
};
