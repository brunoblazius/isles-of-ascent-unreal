#pragma once

#include "CoreMinimal.h"
#include "Chaos/ChaosEngineInterface.h"
#include "Components/ActorComponent.h"
#include "Engine/DataAsset.h"
#include "IoAFootstepComponent.generated.h"

class ACharacter;
class USkeletalMeshComponent;
class USoundAttenuation;
class USoundBase;

/** Recordings of one kind of ground: one of them is picked per step, never the same twice in a row. */
USTRUCT(BlueprintType)
struct FIoAStepSounds
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps")
	TArray<TObjectPtr<USoundBase>> Walk;

	/** Empty = the walking ones. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps")
	TArray<TObjectPtr<USoundBase>> Run;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps", meta = (ClampMin = 0))
	float Volume = 1.f;

	/** Second layer played with every step: what the legs brush against (grass). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps")
	TArray<TObjectPtr<USoundBase>> Brush;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps", meta = (ClampMin = 0))
	float BrushVolume = 1.f;
};

/** Footstep sounds by ground (physical surface) and how loud they are. */
UCLASS(BlueprintType)
class ISLESOFASCENT_API UIoAFootstepData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Ground -> sounds. The landscape's layers and any mesh give their ground through their physical material. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps")
	TMap<TEnumAsByte<EPhysicalSurface>, FIoAStepSounds> Surfaces;

	/** Everything players build, and boats. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps")
	TEnumAsByte<EPhysicalSurface> BuiltSurface = SurfaceType3;

	/** Ground that says nothing about itself (scattered rocks). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps")
	TEnumAsByte<EPhysicalSurface> OtherSurface = SurfaceType4;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps", meta = (ClampMin = 0))
	float WalkVolume = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps", meta = (ClampMin = 0))
	float RunVolume = 0.7f;

	/** How much louder the foot and the brushing get at SprintSpeed than at a normal run (600 cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps", meta = (ClampMin = 0))
	float SprintFootScale = 1.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps", meta = (ClampMin = 0))
	float SprintBrushScale = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps", meta = (ClampMin = 601))
	float SprintSpeed = 800.f;

	/** Landing from a jump or a fall. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps", meta = (ClampMin = 0))
	float LandVolume = 1.f;

	/** From this speed (cm/s) on it is a run. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps", meta = (ClampMin = 1))
	float RunSpeed = 350.f;

	/** Each step's pitch varies by up to this much. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps", meta = (ClampMin = 0, ClampMax = 0.5))
	float PitchVariation = 0.07f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Footsteps")
	TObjectPtr<USoundAttenuation> Attenuation = nullptr;
};

/**
 * Plays a footstep each time a foot of the visible body comes down, on every machine, for every player's character.
 * It watches the foot bones, so it fits any animation; a body off screen (whose bones do not move) steps by distance.
 * The inventory component adds it to its owner.
 */
UCLASS(ClassGroup = (IoA))
class ISLESOFASCENT_API UIoAFootstepComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UIoAFootstepComponent();

	UPROPERTY()
	TObjectPtr<UIoAFootstepData> Data;

	/** The body whose feet are watched. */
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Body;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	struct FFoot
	{
		FName Bone;
		float Last = 0.f;
		float Highest = 0.f;
		float Ground = 0.f;
	};

	/** True on the frame Foot comes to rest after swinging. */
	bool HasLanded(FFoot& Foot, float Height, float DeltaTime) const;

	EPhysicalSurface SurfaceBelow(const ACharacter& Character) const;
	void PlayStep(const ACharacter& Character, bool bRun, float Volume, float Pitch, float Sprint = 0.f);

	/** One of Sounds, never Last again. */
	USoundBase* PlayLayer(const TArray<TObjectPtr<USoundBase>>& Sounds, TWeakObjectPtr<USoundBase>& Last, const FVector& At, float Volume, float Pitch) const;

	FFoot Feet[2];
	float Travelled = 0.f;
	bool bWasFalling = false;
	bool bFresh = true;
	TWeakObjectPtr<USoundBase> LastSound;
	TWeakObjectPtr<USoundBase> LastBrush;
};
