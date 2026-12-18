#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "IoABowAnimInstance.generated.h"

class UAnimSequence;

/**
 * Parent of ABP_Arco (the locomotion while a bow is in hand, on the hidden mannequin the visible body retargets from).
 * After the graph runs, on the ground and with no other montage playing, the body takes the Mixamo longbow set:
 * - carrying: the game's own idle / walk / run, the bow arm calmed toward a relaxed hanging arm;
 * - drawing: the legs and hips from the aiming walk in four directions (standing: the draw's own stance), the upper
 *   body stays on the draw montage, and the spine turns so the drawn bow points where the camera looks.
 */
UCLASS()
class ISLESOFASCENT_API UIoABowAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	UIoABowAnimInstance();

	/** Carrying: the bow arm (clavicle to wrist) leans this much toward this pose's arm, over the game's own walk and
	 *  run. The Mixamo bow idle, walk and run hunch the whole body, so they are not used. */
	UPROPERTY(EditDefaultsOnly, Category = "Bow|Carry")
	TObjectPtr<UAnimSequence> CarryArmPose;

	UPROPERTY(EditDefaultsOnly, Category = "Bow|Carry", meta = (ClampMin = "0", ClampMax = "1"))
	float CarryArmHold = 0.65f;

	/** Carrying: the bow lies front to back through the fist (as in the Mixamo bow idle); the arm opens this far out
	 *  (degrees) so the bow clears the thigh. */
	UPROPERTY(EditDefaultsOnly, Category = "Bow|Carry")
	float CarryArmOut = 12.f;

	/** Ground covered by one cycle of the aiming walk (cm): sets how fast it plays for the speed. */
	UPROPERTY(EditDefaultsOnly, Category = "Bow|Aim")
	float WalkStride = 139.f;

	/** The aiming walk is at full weight from this ground speed (cm/s). */
	UPROPERTY(EditDefaultsOnly, Category = "Bow|Aim")
	float WalkSpeed = 150.f;

	/** The draw: its last frame gives the standing archer's legs. */
	UPROPERTY(EditDefaultsOnly, Category = "Bow|Aim")
	TObjectPtr<UAnimSequence> DrawStance;

	UPROPERTY(EditDefaultsOnly, Category = "Bow|Aim")
	TObjectPtr<UAnimSequence> AimWalkForward;

	UPROPERTY(EditDefaultsOnly, Category = "Bow|Aim")
	TObjectPtr<UAnimSequence> AimWalkBackward;

	UPROPERTY(EditDefaultsOnly, Category = "Bow|Aim")
	TObjectPtr<UAnimSequence> AimWalkLeft;

	UPROPERTY(EditDefaultsOnly, Category = "Bow|Aim")
	TObjectPtr<UAnimSequence> AimWalkRight;

	/** Turns the chest right (+) or left (-) while drawing, so the arrow line (string hand to bow hand) is on the aim. */
	UPROPERTY(EditDefaultsOnly, Category = "Bow|Aim")
	float AimYawOffset = -19.5f;

	/** The chest leans up and down with the camera, at most this far (degrees). */
	UPROPERTY(EditDefaultsOnly, Category = "Bow|Aim")
	float MaxAimPitch = 60.f;

	/** How fast (per second) the poses fade in and out. */
	UPROPERTY(EditDefaultsOnly, Category = "Bow")
	float BlendSpeed = 6.f;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
};
