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
 * hands players their saved position and the harvest manager its state, and saves every AutosaveSeconds
 * and when the world is torn down. One slot per world chosen in the main menu (none while the menu shows);
 * the characters themselves are saved apart by UIoAProfileSubsystem.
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

	/** This character's record in the world (its position), or null if it never played here. */
	const FIoAPlayerSave* FindPlayer(const FString& CharacterId) const;

	/** Saved harvested instances (read once by the harvest manager). */
	const TArray<FIoASavedHarvest>* GetHarvested() const;

	/** Saved time of the world's clock (AIoADayCycle), below 0 when there is none. */
	double GetSavedClock() const;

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
