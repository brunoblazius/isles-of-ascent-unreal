#include "IoASaveFiles.h"

#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"

namespace
{
	TAutoConsoleVariable<int32> CVarTestSaves(TEXT("IoA.TestSaves"), 0, TEXT("1: read the real saves but write Teste_ copies (automated tests never touch the player's files)."));

	const TCHAR* TestPrefix = TEXT("Teste_");
	/** Fixed when the game instance starts, so turning the cvar off mid-session (or while the game is
	 *  shutting down and saving) cannot send that session's saves to the real files. */
	bool bSessionTestMode = false;
	/** A new backup at most this often while playing (autosave runs every minute). */
	const FTimespan BackupInterval = FTimespan::FromMinutes(10.0);
	/** Backups kept per slot. */
	constexpr int32 BackupsKept = 30;

	FString SaveDir()
	{
		return FPaths::ProjectSavedDir() / TEXT("SaveGames");
	}

	FString FileOf(const FString& Slot)
	{
		return SaveDir() / Slot + TEXT(".sav");
	}

	FString WrittenSlot(const FString& Slot)
	{
		return IoASaveFiles::IsTestMode() ? TestPrefix + Slot : Slot;
	}

	/** The backups of a slot, newest first. */
	TArray<FString> BackupsOf(const FString& Dir)
	{
		TArray<FString> Files;
		IFileManager::Get().FindFiles(Files, *(Dir / TEXT("*.sav")), true, false);
		for (FString& File : Files)
		{
			File = Dir / File;
		}
		Files.Sort([](const FString& A, const FString& B) { return IFileManager::Get().GetTimeStamp(*A) > IFileManager::Get().GetTimeStamp(*B); });
		return Files;
	}

	void Backup(const FString& Slot, bool bForce)
	{
		const FString Source = FileOf(Slot);
		if (!IFileManager::Get().FileExists(*Source))
		{
			return;
		}
		const FString Dir = SaveDir() / TEXT("Backups") / Slot;
		TArray<FString> Existing = BackupsOf(Dir);
		const FDateTime Now = FDateTime::UtcNow();
		if (!bForce && !Existing.IsEmpty() && Now - IFileManager::Get().GetTimeStamp(*Existing[0]) < BackupInterval)
		{
			return;
		}
		const FString Target = Dir / FString::Printf(TEXT("%s_%s.sav"), *Slot, *FDateTime::Now().ToString(TEXT("%Y-%m-%d_%H-%M-%S")));
		if (IFileManager::Get().Copy(*Target, *Source) == COPY_OK)
		{
			Existing.Insert(Target, 0);
		}
		for (int32 i = BackupsKept; i < Existing.Num(); ++i)
		{
			IFileManager::Get().Delete(*Existing[i]);
		}
	}
}

bool IoASaveFiles::IsTestMode()
{
	return bSessionTestMode;
}

USaveGame* IoASaveFiles::Load(const FString& Slot)
{
	if (IsTestMode() && UGameplayStatics::DoesSaveGameExist(TestPrefix + Slot, 0))
	{
		return UGameplayStatics::LoadGameFromSlot(TestPrefix + Slot, 0);
	}
	return UGameplayStatics::LoadGameFromSlot(Slot, 0);
}

bool IoASaveFiles::Save(USaveGame* SaveGame, const FString& Slot, bool bForceBackup)
{
	const FString Written = WrittenSlot(Slot);
	if (!SaveGame || !UGameplayStatics::SaveGameToSlot(SaveGame, Written, 0))
	{
		return false;
	}
	Backup(Written, bForceBackup);
	return true;
}

void IoASaveFiles::BeginSession()
{
	bSessionTestMode = FParse::Param(FCommandLine::Get(), TEXT("IoATestSaves")) || CVarTestSaves.GetValueOnGameThread() > 0;
	if (!IsTestMode())
	{
		return;
	}
	// Old test copies are kept (moved into the backups), never deleted: someone may have played in that test.
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(SaveDir() / (FString(TestPrefix) + TEXT("*.sav"))), true, false);
	for (const FString& File : Files)
	{
		const FString Slot = FPaths::GetBaseFilename(File);
		const FString Target = SaveDir() / TEXT("Backups") / Slot / FString::Printf(TEXT("%s_%s.sav"), *Slot, *FDateTime::Now().ToString(TEXT("%Y-%m-%d_%H-%M-%S")));
		IFileManager::Get().Move(*Target, *(SaveDir() / File));
	}
}
