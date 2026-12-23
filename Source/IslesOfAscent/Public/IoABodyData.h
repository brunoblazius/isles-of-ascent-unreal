#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "IoABodyData.generated.h"

class UAnimInstance;
class UMaterialInterface;
class USkeletalMesh;
class UTexture2D;

class UIoAItemData;

/** How one body holds one tool, when its hands or arms differ from the ones the tool was fitted to. */
USTRUCT(BlueprintType)
struct FIoABodyGrip
{
	GENERATED_BODY()

	/** Replaces the tool's carry offset, relative to the hand bone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Grip")
	FTransform Hold;

	/** Replaces the tool's UseHoldOffset (tools with bUseHoldWhenUsing), relative to the hand bone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Grip")
	FTransform Use;

	/** A two-handed tool: every frame its shaft is turned about the right fist so it also goes through the left one. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Grip")
	bool bFollowLeftHand = false;
};

/**
 * A playable character: the base body the player starts with (before any clothes) and how it is animated.
 * Picked once on the character screen; garments look up their mesh for this body in UIoAItemData::BodyMeshes.
 */
UCLASS(BlueprintType)
class ISLESOFASCENT_API UIoABodyData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body")
	FText DisplayName;

	/** Picture on the character screen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body")
	TSoftObjectPtr<UTexture2D> Portrait;

	/** Base body on its own skeleton, with the Fit_* morphs and the torso skin section. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body")
	TObjectPtr<USkeletalMesh> Mesh = nullptr;

	/** Retargets the hidden locomotion mesh onto Mesh. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body")
	TSubclassOf<UAnimInstance> AnimClass;

	/** The same retarget with the hands and fingers taken from the animation instead of the fixed fists (holding a weapon). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body")
	TSubclassOf<UAnimInstance> HandsAnimClass;

	/** The same retarget with relaxed, open hands (nothing held). Empty: AnimClass. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body")
	TSubclassOf<UAnimInstance> FreeHandsAnimClass;

	/** The same retarget with the fingers around an axe handle (stone axe). Empty: AnimClass. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body")
	TSubclassOf<UAnimInstance> WoodcuttingAnimClass;

	/** Tools this body holds in its own way. A tool without an entry uses the offsets of its item. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body")
	TMap<TObjectPtr<UIoAItemData>, FIoABodyGrip> Grips;

	/** Moves the back of the nocked arrow away from the chest, for a body with a deeper one (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body", meta = (ClampMin = "0"))
	float NockAwayFromChest = 0.f;

	/** The lower half of a pulled bow string bends round the chest this far (cm), so it doesn't cut into it; 0 = straight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grip", meta = (ClampMin = 0))
	float StringRoundChest = 0.f;

	/** Where along that half, from the hand, it touches the chest (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grip", meta = (ClampMin = 1))
	float StringTouchesAt = 14.f;

	/** Copies the body's pose onto the worn garments (on this body's skeleton). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body")
	TSubclassOf<UAnimInstance> GearAnimClass;

	/**
	 * Material slots swapped in while a torso garment hides the torso skin (slot index -> material),
	 * e.g. the armpit of the base top shown as cloth so it does not peek out under the sleeve.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body")
	TMap<int32, TObjectPtr<UMaterialInterface>> TorsoCoveredMaterials;
};
