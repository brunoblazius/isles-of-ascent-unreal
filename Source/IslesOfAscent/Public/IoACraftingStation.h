#pragma once

#include "CoreMinimal.h"
#include "IoABuildPiece.h"
#include "IoACraftingStation.generated.h"

/** A built piece some recipes need you to stand next to (workbench, tannery, forge). */
UCLASS()
class ISLESOFASCENT_API AIoACraftingStation : public AIoABuildPiece
{
	GENERATED_BODY()

public:
	AIoACraftingStation();

	/** True if a station with this id is within its radius of Who. */
	static bool IsNear(const AActor* Who, FName StationId);

	/** Display name of the first station found with this id (for "Requer ..."), or the id itself. */
	static FText NameOf(const UObject* WorldContext, FName StationId);

	/** Matched against UIoARecipeData::RequiredStation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station")
	FName StationId = TEXT("Bancada");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station")
	FText DisplayName = FText::FromString(TEXT("Bancada de Trabalho"));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station", meta = (ClampMin = 50))
	float Radius = 350.f;

	/** Building this station opens that tier of the tech tree for its builder (0 = none). Stands in for the story unlocks for now. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station")
	int32 UnlocksTier = 0;
};
