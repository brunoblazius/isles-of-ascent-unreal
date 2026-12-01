#pragma once

#include "CoreMinimal.h"
#include "IoABuildPiece.h"
#include "IoADoor.generated.h"

class USceneComponent;

/** A built door leaf: E opens and closes it. The leaf swings on its pivot (the hinge); the actor itself never moves. */
UCLASS()
class ISLESOFASCENT_API AIoADoor : public AIoABuildPiece
{
	GENERATED_BODY()

public:
	AIoADoor();

	/** Server: opens it if closed, closes it if open. */
	void Toggle();

	bool IsOpen() const { return bOpen; }

	virtual void Tick(float DeltaSeconds) override;

	/** How far the leaf swings open, in degrees. */
	UPROPERTY(EditAnywhere, Category = "Door")
	float OpenAngle = 100.f;

	/** Degrees per second. */
	UPROPERTY(EditAnywhere, Category = "Door")
	float SwingSpeed = 220.f;

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Hinge;

	UPROPERTY(Replicated)
	bool bOpen = false;

	float Angle = 0.f;
};
