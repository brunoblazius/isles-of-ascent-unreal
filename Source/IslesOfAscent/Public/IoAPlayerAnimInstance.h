#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "IoAPlayerAnimInstance.generated.h"

class UAnimSequence;

/**
 * Parent of the hidden mannequin's locomotion (ABP_Unarmed, ABP_Lanca). After the graph runs it raises the guard while
 * the player blocks: the weapon held across the chest, a recoil when a blow is stopped, and legs that step forward,
 * back and sideways, since the player keeps facing where the camera looks.
 */
UCLASS()
class ISLESOFASCENT_API UIoAPlayerAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	UIoAPlayerAnimInstance();

	/** Loops while the guard is up. */
	UPROPERTY(EditDefaultsOnly, Category = "Guard")
	TObjectPtr<UAnimSequence> GuardPose;

	/** Plays once over the guard when it stops a blow. */
	UPROPERTY(EditDefaultsOnly, Category = "Guard")
	TObjectPtr<UAnimSequence> GuardHit;

	UPROPERTY(EditDefaultsOnly, Category = "Guard")
	TObjectPtr<UAnimSequence> WalkForward;

	UPROPERTY(EditDefaultsOnly, Category = "Guard")
	TObjectPtr<UAnimSequence> WalkBackward;

	UPROPERTY(EditDefaultsOnly, Category = "Guard")
	TObjectPtr<UAnimSequence> WalkLeft;

	UPROPERTY(EditDefaultsOnly, Category = "Guard")
	TObjectPtr<UAnimSequence> WalkRight;

	/** Ground covered by one cycle of those walks (cm). */
	UPROPERTY(EditDefaultsOnly, Category = "Guard")
	float WalkStride = 139.f;

	/** How fast (per second) the guard goes up and down. */
	UPROPERTY(EditDefaultsOnly, Category = "Guard")
	float BlendSpeed = 8.f;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
};
