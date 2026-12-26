#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "IoAHelmAnimInstance.generated.h"

class UAnimSequence;
class USkeletalMeshComponent;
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

	/** The board is a rudder with a tiller, held at TillerGrip (its own space) instead of at the top. */
	bool bTiller = false;
	FVector TillerGrip = FVector::ZeroVector;

	/** The board is a steering wheel: the left hand holds it too, at TillerGrip mirrored across the hub. */
	bool bWheel = false;

	/** The left hand holds the rope tied to this sail's corner (none: the hand hangs free). */
	TWeakObjectPtr<UStaticMeshComponent> Sail;
	FVector SailClew = FVector::ZeroVector;

	/** Middle of the curled middle finger of the visible body, where a held bar or rope goes. Side is "l" or "r". */
	static FVector FistLocation(const USkeletalMeshComponent* Body, const TCHAR* Side);

	UPROPERTY()
	TObjectPtr<UAnimSequence> Idle;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
};
