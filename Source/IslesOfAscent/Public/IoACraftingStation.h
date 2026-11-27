#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IoACraftingStation.generated.h"

class UStaticMeshComponent;

/** A place some recipes need you to stand next to (workbench, tannery, forge). */
UCLASS()
class ISLESOFASCENT_API AIoACraftingStation : public AActor
{
	GENERATED_BODY()

public:
	AIoACraftingStation();

	/** True if a station with this id is within its radius of Who. */
	static bool IsNear(const AActor* Who, FName StationId);

	/** Display name of the first station found with this id (for "Requer ..."), or the id itself. */
	static FText NameOf(const UObject* WorldContext, FName StationId);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Station")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Matched against UIoARecipeData::RequiredStation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station")
	FName StationId = TEXT("Bancada");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station")
	FText DisplayName = FText::FromString(TEXT("Bancada de Trabalho"));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station", meta = (ClampMin = 50))
	float Radius = 350.f;
};
