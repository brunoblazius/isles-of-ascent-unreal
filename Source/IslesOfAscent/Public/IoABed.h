#pragma once

#include "CoreMinimal.h"
#include "IoABuildPiece.h"
#include "IoABed.generated.h"

/** A built bed (straw or wood). E on it makes it the player's respawn point and saves the game. */
UCLASS()
class ISLESOFASCENT_API AIoABed : public AIoABuildPiece
{
	GENERATED_BODY()

public:
	/** Bed name for prompts (the item it was built from). */
	FText GetDisplayName() const;
};
