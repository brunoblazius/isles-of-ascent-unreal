#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "IoAItemData.h"
#include "IoARecipeData.generated.h"

/** Turns a set of ingredients into a result item. One asset per recipe. */
UCLASS(BlueprintType)
class ISLESOFASCENT_API UIoARecipeData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe")
	TArray<FIoAItemStack> Ingredients;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe")
	TObjectPtr<UIoAItemData> Result = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe", meta = (ClampMin = 1))
	int32 ResultCount = 1;
};
