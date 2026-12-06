#pragma once

#include "CoreMinimal.h"

class USaveGame;

/**
 * Every save file goes through here.
 *  - Backups: after a file is written, a copy goes to SaveGames/Backups/<slot>/ (at most one every few minutes, always
 *    when leaving a world), keeping the newest ones, so a world or character can be brought back from earlier.
 *  - Test saves: with IoA.TestSaves 1 (or -IoATestSaves) the game reads the player's saves but writes "Teste_" copies,
 *    so automated tests never touch the real files. The HUD shows when this is on.
 */
namespace IoASaveFiles
{
	/** Test saves are on for this session (decided in BeginSession, when the game instance starts). */
	ISLESOFASCENT_API bool IsTestMode();

	/** Loads a slot (in test mode, its test copy when there is one, else the real file). */
	ISLESOFASCENT_API USaveGame* Load(const FString& Slot);

	/** Writes a slot (in test mode, its test copy) and backs it up; bForceBackup ignores the minimum interval. */
	ISLESOFASCENT_API bool Save(USaveGame* SaveGame, const FString& Slot, bool bForceBackup = false);

	/** When the game instance starts: fixes test mode for the session; in test mode, earlier test copies are moved
	 *  into the backups, so the test starts from the real saves. */
	ISLESOFASCENT_API void BeginSession();
}
