#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "IoAHelmAnimInstance.generated.h"

class UAnimSequence;
class UStaticMeshComponent;

/**
 * Standing at a boat's steering board, on the hidden locomotion mesh (the visible body retargets from it): the idle
 * with the feet apart (or sitting on a canoe's bench), a slight lean and the right hand on the handle, wherever the board has swung to.
 */
UCLASS(Transient)
class ISLESOFASCENT_API UIoAHelmAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	UIoAHelmAnimInstance();

	/** The steering board; its handle is the top of the mesh. */
	TWeakObjectPtr<UStaticMeshComponent> Board;

	/** Above 0 the pilot sits on a bench this high (cm above the feet), legs forward. */
	float SeatHeight = 0.f;

	UPROPERTY()
	TObjectPtr<UAnimSequence> Idle;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
};
