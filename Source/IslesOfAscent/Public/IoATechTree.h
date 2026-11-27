#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "IoATechTree.generated.h"

class UIoARecipeData;

/** One tab of the tech tree (Pedra e Pano, Couro, ...). */
USTRUCT(BlueprintType)
struct FIoATechTier
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tech Tree")
	FText Numeral;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tech Tree")
	FText Name;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tech Tree")
	bool bUnlockedAtStart = false;

	/** Shown while the tier is locked: what opens it (a workbench, a discovery). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tech Tree", meta = (MultiLine = true))
	FText LockedHint;
};

/** Every recipe the player can ever learn, grouped into tiers. Tier N is Tiers[N - 1]. */
UCLASS(BlueprintType)
class ISLESOFASCENT_API UIoATechTree : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tech Tree")
	TArray<FIoATechTier> Tiers;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tech Tree")
	TArray<TObjectPtr<UIoARecipeData>> Recipes;
};
