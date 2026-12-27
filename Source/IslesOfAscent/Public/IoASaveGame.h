#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "IoASaveGame.generated.h"

USTRUCT()
struct FIoASavedStack
{
	GENERATED_BODY()

	UPROPERTY()
	FSoftObjectPath Item;

	UPROPERTY()
	int32 Count = 0;

	/** Durability used up (0 = new, and older saves). */
	UPROPERTY()
	float Wear = 0.f;
};

/** One player's progress, keyed by PlayerKey (the host is "Host"). */
USTRUCT()
struct FIoAPlayerSave
{
	GENERATED_BODY()

	UPROPERTY()
	FString PlayerKey;

	UPROPERTY()
	FTransform Transform;

	/** The bed this character respawns at in this world (world save only). */
	UPROPERTY()
	bool bHasBed = false;

	UPROPERTY()
	FVector BedLocation = FVector::ZeroVector;

	/** The character picked on the character screen (empty until chosen). */
	UPROPERTY()
	FSoftObjectPath Body;

	UPROPERTY()
	TArray<FIoASavedStack> Items;

	/** Indexed by EIoAEquipSlot; empty paths for free slots. */
	UPROPERTY()
	TArray<FSoftObjectPath> Equipped;

	/** Durability used up of each equipped piece (missing in older saves: all new). */
	UPROPERTY()
	TArray<float> EquippedWear;

	UPROPERTY()
	TArray<FSoftObjectPath> Hotbar;

	UPROPERTY()
	int32 KnowledgePoints = 0;

	UPROPERTY()
	TArray<FSoftObjectPath> UnlockedRecipes;

	UPROPERTY()
	TArray<int32> UnlockedTiers;

	/** Thirst when saved; below 0 = full (older saves). */
	UPROPERTY()
	float Thirst = -1.f;

	/** Hunger when saved; below 0 = full (older saves). */
	UPROPERTY()
	float Hunger = -1.f;

	/** Body warmth when saved; below 0 = warm (older saves). */
	UPROPERTY()
	float Warmth = -1.f;
};

/** Something a player built. */
USTRUCT()
struct FIoASavedPiece
{
	GENERATED_BODY()

	UPROPERTY()
	FSoftObjectPath Recipe;

	UPROPERTY()
	FTransform Transform;

	/** Contents, for chests and for a crafting station's output store. */
	UPROPERTY()
	TArray<FIoASavedStack> Items;

	/** Stored amount of a piece that keeps one (water in a rain collector; 1 = an anchor that is down). */
	UPROPERTY()
	int32 Amount = 0;

	/** Seconds left on each running clock of a piece (hides curing in a tannery). */
	UPROPERTY()
	TArray<float> Timers;

	/** Index in BuiltBoats of the boat it is on (Transform is then on that boat's deck grid); -1 = on land. */
	UPROPERTY()
	int32 Boat = INDEX_NONE;

	/** Share of a boat's hull that is broken (0 = sound, and older saves). */
	UPROPERTY()
	float HullDamage = 0.f;
};

/** A stack lying on the ground. */
USTRUCT()
struct FIoASavedDrop
{
	GENERATED_BODY()

	UPROPERTY()
	FIoASavedStack Stack;

	UPROPERTY()
	FTransform Transform;
};

/** A used-up scattered instance and how long until it grows back. */
USTRUCT()
struct FIoASavedHarvest
{
	GENERATED_BODY()

	UPROPERTY()
	FString ActorName;

	UPROPERTY()
	FString ComponentName;

	UPROPERTY()
	int32 Index = INDEX_NONE;

	UPROPERTY()
	float SecondsLeft = 0.f;
};

/** Everything that survives quitting the game: players, constructions and harvested resources. */
UCLASS()
class ISLESOFASCENT_API UIoASaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TArray<FIoAPlayerSave> Players;

	UPROPERTY()
	TArray<FIoASavedPiece> Pieces;

	/** Where the deck grid of each boat put together from pieces is (older saves have none). */
	UPROPERTY()
	TArray<FTransform> BuiltBoats;

	/** Share of each one's hull that is broken, same indices (missing in older saves: sound). */
	UPROPERTY()
	TArray<float> BuiltBoatDamage;

	UPROPERTY()
	TArray<FIoASavedHarvest> Harvested;

	/** Older saves simply have none. */
	UPROPERTY()
	TArray<FIoASavedDrop> Drops;

	/** AIoADayCycle's clock; below 0 = morning of the first day (older saves). */
	UPROPERTY()
	double Clock = -1.0;
};
