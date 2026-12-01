#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "IoASaveSubsystem.generated.h"

class APawn;
class UIoASaveGame;
struct FIoAPlayerSave;
struct FIoASavedHarvest;

/**
 * Saves and restores a game world on the server: loads the slot when play begins (rebuilding the constructions),
 * hands players and the harvest manager their saved state as they appear, and saves every AutosaveSeconds
 * and when the world is torn down. One slot per map.
 */
UCLASS()
class ISLESOFASCENT_API UIoASaveSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** Writes everything to disk now (server only). */
	UFUNCTION(BlueprintCallable, Category = "Save")
	void SaveNow();

	/** Saved progress for this pawn's player, or null for a new player. */
	const FIoAPlayerSave* FindPlayer(const APawn* Pawn) const;

	/** Saved harvested instances (read once by the harvest manager). */
	const TArray<FIoASavedHarvest>* GetHarvested() const;

	static FString PlayerKey(const APawn* Pawn);

	static constexpr float AutosaveSeconds = 60.f;

private:
	void OnTearDown(UWorld* World);
	FString SlotName() const;

	UPROPERTY(Transient)
	TObjectPtr<UIoASaveGame> Loaded = nullptr;

	FTimerHandle AutosaveTimer;
	FDelegateHandle TearDownHandle;
	bool bSavedOnTearDown = false;
};
