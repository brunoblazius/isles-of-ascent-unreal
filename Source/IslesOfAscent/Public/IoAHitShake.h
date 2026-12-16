#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraShakeBase.h"
#include "IoAHitShake.generated.h"

/** A short decaying jolt: the camera kicks back and settles, as a weapon hit lands. */
UCLASS()
class ISLESOFASCENT_API UIoAHitShakePattern : public UCameraShakePattern
{
	GENERATED_BODY()

public:
	/** Seconds until it has settled. */
	UPROPERTY(EditAnywhere, Category = "Shake")
	float Duration = 0.18f;

	/** Strongest offset, in cm along the view and in degrees of pitch. */
	UPROPERTY(EditAnywhere, Category = "Shake")
	float Amplitude = 3.f;

	/** Oscillations per second. */
	UPROPERTY(EditAnywhere, Category = "Shake")
	float Frequency = 28.f;

protected:
	virtual void GetShakePatternInfoImpl(FCameraShakeInfo& OutInfo) const override;
	virtual void StartShakePatternImpl(const FCameraShakePatternStartParams& Params) override;
	virtual void UpdateShakePatternImpl(const FCameraShakePatternUpdateParams& Params, FCameraShakePatternUpdateResult& OutResult) override;
	virtual bool IsFinishedImpl() const override;

private:
	float Elapsed = 0.f;
};

UCLASS()
class ISLESOFASCENT_API UIoAHitShake : public UCameraShakeBase
{
	GENERATED_BODY()

public:
	UIoAHitShake(const FObjectInitializer& ObjectInitializer);
};
