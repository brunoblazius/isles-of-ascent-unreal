#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "IoASaveGame.h"
#include "IoAProfileSave.generated.h"

/** One playable character, kept apart from the worlds so it can enter any of them (bag, clothes, progress). */
UCLASS()
class ISLESOFASCENT_API UIoACharacterSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	FString Id;

	UPROPERTY()
	FString Name;

	/** Body, bag, clothes, hotbar and progress (its Transform is unused: positions live in each world). */
	UPROPERTY()
	FIoAPlayerSave Data;

	/** World this character last played in. */
	UPROPERTY()
	FString LastWorld;

	UPROPERTY()
	FDateTime LastPlayed;
};

/** The characters and worlds on this machine, and which were played last. */
UCLASS()
class ISLESOFASCENT_API UIoAProfileIndex : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TArray<FString> Characters;

	UPROPERTY()
	TArray<FString> Worlds;

	UPROPERTY()
	FString LastCharacter;

	UPROPERTY()
	FString LastWorld;

	/** Address last typed to join a friend. */
	UPROPERTY()
	FString LastAddress;
};
