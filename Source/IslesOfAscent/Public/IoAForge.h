#pragma once

#include "CoreMinimal.h"
#include "IoATannery.h"
#include "IoAForge.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;

/**
 * The stone forge: a station that smelts ore and wood into bars over time, like the tannery cures hides.
 * Its fire burns, with a flickering light, only while something is smelting. Design: Docs/Ferro.md.
 */
UCLASS()
class ISLESOFASCENT_API AIoAForge : public AIoATannery
{
	GENERATED_BODY()

public:
	AIoAForge();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Forge")
	TObjectPtr<UStaticMeshComponent> Flames;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Forge")
	TObjectPtr<UPointLightComponent> Light;

	/** Light intensity the flicker moves around while it burns. */
	UPROPERTY(EditAnywhere, Category = "Forge")
	float BaseIntensity = 12.f;

protected:
	virtual void BeginPlay() override;

private:
	/** Flickers the light and lights or puts out the fire (own timer: the station itself ticks once a second). */
	void Flicker();

	FTimerHandle FlickerTimer;
};
