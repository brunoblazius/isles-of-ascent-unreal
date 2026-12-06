#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "IoABodyData.generated.h"

class UAnimInstance;
class UMaterialInterface;
class USkeletalMesh;
class UTexture2D;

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
