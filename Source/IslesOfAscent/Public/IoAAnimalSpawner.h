#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IoAAnimalSpawner.generated.h"

class AIoAAnimal;

/** Placed in a level: keeps a few animals of one kind around it, and replaces each one some minutes after it dies. */
UCLASS()
class ISLESOFASCENT_API AIoAAnimalSpawner : public AActor
{
	GENERATED_BODY()

public:
	AIoAAnimalSpawner();

	UPROPERTY(EditAnywhere, Category = "Spawner")
	TSubclassOf<AIoAAnimal> AnimalClass;

	UPROPERTY(EditAnywhere, Category = "Spawner", meta = (ClampMin = 0))
	int32 Count = 3;

	/** Animals appear within this distance and wander around their own spot. */
	UPROPERTY(EditAnywhere, Category = "Spawner")
	float Radius = 2000.f;

	UPROPERTY(EditAnywhere, Category = "Spawner")
	float RespawnSeconds = 300.f;

protected:
	virtual void BeginPlay() override;

private:
	void SpawnOne();
	void HandleDied(AIoAAnimal* Animal);
};
