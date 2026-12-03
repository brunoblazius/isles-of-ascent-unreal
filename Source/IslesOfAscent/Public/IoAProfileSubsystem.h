#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "IoAProfileSubsystem.generated.h"

class UIoABodyData;
class UIoACharacterSave;
class UIoAInventoryComponent;
class UIoAProfileIndex;

/**
 * The local player's characters and worlds (Valheim style: a character can enter any world).
 * Lives for the whole session: the main menu picks a character and a world here, then reloads the island
 * with that world, and the save subsystem and the player's inventory read them back.
 */
UCLASS()
class ISLESOFASCENT_API UIoAProfileSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	const TArray<TObjectPtr<UIoACharacterSave>>& GetCharacters() const { return Characters; }
	const TArray<FString>& GetWorlds() const;
	UIoACharacterSave* FindCharacter(const FString& Id) const;
	UIoACharacterSave* GetLastCharacter() const;
	FString GetLastWorld() const;

	UIoACharacterSave* CreateCharacter(const FString& Name, UIoABodyData* Body);

	/** Adds a world with this name (made unique); its file is written the first time the game saves it. */
	FString CreateWorld(const FString& Name);

	/** Starts playing: remembers the choice and reloads the island with that world. */
	void Play(UIoACharacterSave* Character, const FString& World);

	/** No world chosen yet: the island is showing the main menu. */
	bool IsInMenu() const { return ActiveWorld.IsEmpty(); }

	UIoACharacterSave* GetActiveCharacter() const { return ActiveCharacter; }

	/** Chooses the character this machine plays when it joins someone else's game without the menu. */
	void SetActiveCharacter(UIoACharacterSave* Character);

	const FString& GetActiveWorld() const { return ActiveWorld; }

	/** Save slot of a world. */
	static FString WorldSlot(const FString& World);

	/** Writes the active character from its owner's (replicated) inventory. */
	void SaveActiveCharacter(const UIoAInventoryComponent* Inventory);

	/** Highest evolution stage unlocked (shown on the character cards). */
	static int32 Stage(const UIoACharacterSave* Character);

private:
	void SaveIndex();
	void MigrateOldSave();
	static FString CharacterSlot(const FString& Id);

	UPROPERTY(Transient)
	TObjectPtr<UIoAProfileIndex> Index = nullptr;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UIoACharacterSave>> Characters;

	UPROPERTY(Transient)
	TObjectPtr<UIoACharacterSave> ActiveCharacter = nullptr;

	FString ActiveWorld;
};
