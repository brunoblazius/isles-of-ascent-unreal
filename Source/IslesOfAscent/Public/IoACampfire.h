#pragma once

#include "CoreMinimal.h"
#include "IoACraftingStation.h"
#include "IoACampfire.generated.h"

class UAudioComponent;
class UPointLightComponent;
class UStaticMeshComponent;

/** The campfire: a cooking station with flames, a crackling loop and a warm light that flickers (each machine flickers its own). */
UCLASS()
class ISLESOFASCENT_API AIoACampfire : public AIoACraftingStation
{
	GENERATED_BODY()

public:
	AIoACampfire();

	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Campfire")
	TObjectPtr<UStaticMeshComponent> Flames;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Campfire")
	TObjectPtr<UPointLightComponent> Light;

	/** The crackling, set on the Blueprint (a looping sound with its own attenuation). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Campfire")
	TObjectPtr<UAudioComponent> Crackle;

	/** Light intensity the flicker moves around. */
	UPROPERTY(EditAnywhere, Category = "Campfire")
	float BaseIntensity = 10.f;

	/** How far the flicker moves the intensity, as a share of BaseIntensity. */
	UPROPERTY(EditAnywhere, Category = "Campfire", meta = (ClampMin = 0, ClampMax = 1))
	float Flicker = 0.25f;

protected:
	virtual void BeginPlay() override;

private:
	float Time = 0.f;
};
