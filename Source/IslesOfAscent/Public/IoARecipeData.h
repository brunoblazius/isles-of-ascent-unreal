#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "IoAItemData.h"
#include "IoAPlaceableData.h"
#include "IoARecipeData.generated.h"

/** Branch a recipe is drawn in on the tech tree screen. Presentation only: it changes no rule. */
UENUM(BlueprintType)
enum class EIoATechBranch : uint8
{
	/** Worked out from the data: clothing, stations, building, boats/beds/water, food, ammo, materials, tools. */
	Auto,
	Tools UMETA(DisplayName = "Ferramentas"),
	Weapons UMETA(DisplayName = "Armas e caça"),
	Clothing UMETA(DisplayName = "Vestuário e armaduras"),
	Building UMETA(DisplayName = "Construção"),
	Stations UMETA(DisplayName = "Bancadas e produção"),
	Materials UMETA(DisplayName = "Materiais"),
	Survival UMETA(DisplayName = "Sobrevivência"),
};

/** Turns a set of ingredients into a result item. One asset per recipe; its place in the tech tree lives here too. */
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

	/** Name on the crafting and tech tree screens when another recipe gives the same item. Empty = the item's name. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe")
	FText RecipeName;

	FText GetRecipeName() const { return !RecipeName.IsEmpty() ? RecipeName : Result ? Result->DisplayName : FText::GetEmpty(); }

	/** Set for construction recipes: built with the hammer instead of crafted with B. The Result item only names it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe")
	TObjectPtr<UIoAPlaceableData> Placeable = nullptr;

	/** Crafting station that must be nearby (e.g. "Bancada"). None = crafted anywhere from the B screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recipe")
	FName RequiredStation;

	/** Tech tree tier: 1 Pedra e Pano, 2 Couro, 3 Fibra e Osso, 4 Metal Recuperado. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tech Tree", meta = (ClampMin = 1))
	int32 Tier = 1;

	/** Row of the tree it is drawn in (Ferramentas, Vestuário, Materiais). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tech Tree")
	EIoAItemCategory TreeSection = EIoAItemCategory::Tool;

	/** Branch it is drawn in on the tech tree screen (Auto = from the data). Presentation only. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tech Tree")
	EIoATechBranch TreeBranch = EIoATechBranch::Auto;

	/** Recipes that must be unlocked first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tech Tree")
	TArray<TObjectPtr<UIoARecipeData>> Prerequisites;

	/** Knowledge points spent to unlock it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tech Tree", meta = (ClampMin = 0))
	int32 KnowledgeCost = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tech Tree")
	bool bStartsUnlocked = false;
};
