#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "IoAClimbComponent.generated.h"

class AIoABuildPiece;
class UAnimMontage;

/**
 * Climbing built hand ladders. Walking into a ladder grabs it, and dropping through an open trapdoor catches the
 * ladder below it. On the ladder, pushing toward it climbs and pulling away goes down; at the top the climber steps
 * off onto the floor beyond the opening, at the bottom back onto the floor, and jump lets go. Climbing up into a
 * closed trapdoor pushes it open. Runs on the locally controlled character: position and movement mode reach the
 * server with its moves.
 */
UCLASS(ClassGroup = (IoA), meta = (BlueprintSpawnableComponent))
class ISLESOFASCENT_API UIoAClimbComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UIoAClimbComponent();

	UFUNCTION(BlueprintPure, Category = "Climb")
	bool IsClimbing() const { return Ladder.IsValid(); }

	/** Looping climb animation, played at the pace of the climb (held still when not moving). */
	UPROPERTY(EditAnywhere, Category = "Climb")
	TObjectPtr<UAnimMontage> ClimbMontage = nullptr;

	/** Centimetres per second up or down the ladder. */
	UPROPERTY(EditAnywhere, Category = "Climb")
	float ClimbSpeed = 90.f;

	/** How many centimetres the climb montage covers per second at play rate 1. */
	UPROPERTY(EditAnywhere, Category = "Climb")
	float MontageSpeed = 61.6f;

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void Grab(AIoABuildPiece* InLadder);
	void LetGo(bool bFalling);
	void PushHatchOpen(const AIoABuildPiece* OnLadder, float Height);

	TWeakObjectPtr<AIoABuildPiece> Ladder;
	double LastHatchPush = -10.0;
};
