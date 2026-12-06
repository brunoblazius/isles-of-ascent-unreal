// Copyright (c) 2026 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement

#include "Assets/SKDatabaseUpdater.h"

#include "SidekickDBSubsystem.h"

#include "Engine/Engine.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Notifications/NotificationManager.h"
#include "Widgets/Notifications/SNotificationList.h"

#define LOCTEXT_NAMESPACE "SKDatabaseUpdater"

DEFINE_LOG_CATEGORY_STATIC(LogSidekickDBUpdate, Log, All);

namespace SKDatabaseUpdaterPrivate
{
	static const TCHAR* ReleaseApiUrl = TEXT("https://api.github.com/repos/SyntyStudios/SidekicksToolRelease/releases/latest");
	static const TCHAR* DatabaseAssetName = TEXT("Synty_Sidekick.db");
	static const TCHAR* StampSuffix = TEXT(".version.json");
	static const TCHAR* DownloadSuffix = TEXT(".download");
	static const TCHAR* OldSuffix = TEXT(".old");

	static constexpr float ReleaseInfoTimeoutSeconds = 30.f;
	static constexpr float DownloadTimeoutSeconds = 120.f;

	// Every SQLite 3 database starts with this 16 byte header (15 characters + NUL).
	static const uint8 SqliteHeader[16] = { 'S', 'Q', 'L', 'i', 't', 'e', ' ', 'f', 'o', 'r', 'm', 'a', 't', ' ', '3', 0 };
}

bool FSKDatabaseUpdater::DatabaseFileExists()
{
	return FPaths::FileExists(USidekickDBSubsystem::GetSyntyDbPath());
}

FString FSKDatabaseUpdater::GetVersionStampPath()
{
	return USidekickDBSubsystem::GetSyntyDbPath() + SKDatabaseUpdaterPrivate::StampSuffix;
}

void FSKDatabaseUpdater::CheckForUpdates(bool bForce)
{
	if (bIsChecking)
	{
		UE_LOG(LogSidekickDBUpdate, Verbose, TEXT("Database update check already in progress, ignoring request."));
		return;
	}

	bIsChecking = true;
	bForceUpdate = bForce;
	PendingTag.Reset();
	PendingAssetUpdatedAt.Reset();

	UE_LOG(LogSidekickDBUpdate, Log, TEXT("Checking GitHub for the latest Sidekick database release..."));

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(SKDatabaseUpdaterPrivate::ReleaseApiUrl);
	Request->SetVerb(TEXT("GET"));
	Request->SetHeader(TEXT("Accept"), TEXT("application/vnd.github+json"));
	Request->SetHeader(TEXT("X-GitHub-Api-Version"), TEXT("2022-11-28"));
	Request->SetHeader(TEXT("User-Agent"), TEXT("SyntySidekick-PackageManager"));
	Request->SetTimeout(SKDatabaseUpdaterPrivate::ReleaseInfoTimeoutSeconds);
	Request->OnProcessRequestComplete().BindSP(this, &FSKDatabaseUpdater::OnReleaseInfoReceived);

	if (!Request->ProcessRequest())
	{
		Fail(TEXT("Could not start the GitHub release request."), false);
	}
}

void FSKDatabaseUpdater::OnReleaseInfoReceived(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	if (!bWasSuccessful || !Response.IsValid())
	{
		Fail(TEXT("Could not reach GitHub to check for a database update."), false);
		return;
	}

	const int32 ResponseCode = Response->GetResponseCode();
	if (ResponseCode != EHttpResponseCodes::Ok)
	{
		Fail(FString::Printf(TEXT("GitHub release request returned HTTP %d."), ResponseCode), false);
		return;
	}

	FString Tag;
	FString AssetUrl;
	FString AssetUpdatedAt;
	if (!ParseReleaseInfo(Response->GetContentAsString(), Tag, AssetUrl, AssetUpdatedAt))
	{
		Fail(FString::Printf(TEXT("The latest release does not contain a '%s' asset."), SKDatabaseUpdaterPrivate::DatabaseAssetName), false);
		return;
	}

	PendingTag = Tag;
	PendingAssetUpdatedAt = AssetUpdatedAt;

	FString LocalTag;
	FString LocalAssetUpdatedAt;
	const bool bHasStamp = ReadStamp(LocalTag, LocalAssetUpdatedAt);

	const bool bUpToDate = bHasStamp
		&& DatabaseFileExists()
		&& LocalTag == Tag
		&& LocalAssetUpdatedAt == AssetUpdatedAt;

	if (bUpToDate && !bForceUpdate)
	{
		UE_LOG(LogSidekickDBUpdate, Log, TEXT("Sidekick database is up to date (release %s)."), *Tag);
		bIsChecking = false;
		return;
	}

	UE_LOG(LogSidekickDBUpdate, Log, TEXT("Sidekick database update available: local '%s' -> release '%s'. Downloading %s"),
		bHasStamp ? *LocalTag : TEXT("<none>"), *Tag, *AssetUrl);

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> DownloadRequest = FHttpModule::Get().CreateRequest();
	DownloadRequest->SetURL(AssetUrl);
	DownloadRequest->SetVerb(TEXT("GET"));
	DownloadRequest->SetHeader(TEXT("User-Agent"), TEXT("SyntySidekick-PackageManager"));
	DownloadRequest->SetTimeout(SKDatabaseUpdaterPrivate::DownloadTimeoutSeconds);
	DownloadRequest->OnProcessRequestComplete().BindSP(this, &FSKDatabaseUpdater::OnDatabaseDownloaded);

	if (!DownloadRequest->ProcessRequest())
	{
		Fail(TEXT("Could not start the database download."), false);
	}
}

void FSKDatabaseUpdater::OnDatabaseDownloaded(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	if (!bWasSuccessful || !Response.IsValid())
	{
		Fail(TEXT("Failed to download the Sidekick database from GitHub."), false);
		return;
	}

	const int32 ResponseCode = Response->GetResponseCode();
	if (ResponseCode != EHttpResponseCodes::Ok)
	{
		Fail(FString::Printf(TEXT("Database download returned HTTP %d."), ResponseCode), false);
		return;
	}

	const TArray<uint8>& Data = Response->GetContent();
	if (!IsValidSqliteFile(Data))
	{
		Fail(TEXT("The downloaded database is not a valid SQLite file. The existing database was kept."), true);
		return;
	}

	const FString DbPath = USidekickDBSubsystem::GetSyntyDbPath();
	const FString DownloadPath = DbPath + SKDatabaseUpdaterPrivate::DownloadSuffix;

	IFileManager& FileManager = IFileManager::Get();
	FileManager.MakeDirectory(*FPaths::GetPath(DbPath), true);

	if (!FFileHelper::SaveArrayToFile(Data, *DownloadPath))
	{
		Fail(FString::Printf(TEXT("Could not write the downloaded database to '%s'."), *DownloadPath), true);
		return;
	}

	FString SwapError;
	if (!SwapDatabaseFile(DownloadPath, SwapError))
	{
		FileManager.Delete(*DownloadPath, false, true, true);
		Fail(SwapError, true);
		return;
	}

	if (!WriteStamp(PendingTag, PendingAssetUpdatedAt))
	{
		// Not fatal: the database is already in place. The next startup will simply download it again.
		UE_LOG(LogSidekickDBUpdate, Warning, TEXT("Database updated but the version stamp could not be written to '%s'."), *GetVersionStampPath());
	}

	Succeed(PendingTag);
}

bool FSKDatabaseUpdater::ParseReleaseInfo(const FString& Json, FString& OutTag, FString& OutAssetUrl, FString& OutAssetUpdatedAt)
{
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		return false;
	}

	if (!Root->TryGetStringField(TEXT("tag_name"), OutTag) || OutTag.IsEmpty())
	{
		return false;
	}

	const TArray<TSharedPtr<FJsonValue>>* Assets = nullptr;
	if (!Root->TryGetArrayField(TEXT("assets"), Assets) || Assets == nullptr)
	{
		return false;
	}

	for (const TSharedPtr<FJsonValue>& AssetValue : *Assets)
	{
		const TSharedPtr<FJsonObject> Asset = AssetValue.IsValid() ? AssetValue->AsObject() : nullptr;
		if (!Asset.IsValid())
		{
			continue;
		}

		FString Name;
		if (Asset->TryGetStringField(TEXT("name"), Name) && Name == SKDatabaseUpdaterPrivate::DatabaseAssetName)
		{
			Asset->TryGetStringField(TEXT("browser_download_url"), OutAssetUrl);
			Asset->TryGetStringField(TEXT("updated_at"), OutAssetUpdatedAt);
			return !OutAssetUrl.IsEmpty();
		}
	}

	return false;
}

bool FSKDatabaseUpdater::ReadStamp(FString& OutTag, FString& OutAssetUpdatedAt) const
{
	FString Json;
	if (!FFileHelper::LoadFileToString(Json, *GetVersionStampPath()))
	{
		return false;
	}

	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		UE_LOG(LogSidekickDBUpdate, Warning, TEXT("Database version stamp '%s' is unreadable; treating the local database as unknown."), *GetVersionStampPath());
		return false;
	}

	if (!Root->TryGetStringField(TEXT("tag_name"), OutTag) || OutTag.IsEmpty())
	{
		return false;
	}

	Root->TryGetStringField(TEXT("asset_updated_at"), OutAssetUpdatedAt);
	return true;
}

bool FSKDatabaseUpdater::WriteStamp(const FString& Tag, const FString& AssetUpdatedAt) const
{
	const TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetStringField(TEXT("tag_name"), Tag);
	Root->SetStringField(TEXT("asset_updated_at"), AssetUpdatedAt);
	Root->SetStringField(TEXT("downloaded_at"), FDateTime::UtcNow().ToIso8601());

	FString Json;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Json);
	if (!FJsonSerializer::Serialize(Root, Writer))
	{
		return false;
	}

	return FFileHelper::SaveStringToFile(Json, *GetVersionStampPath());
}

bool FSKDatabaseUpdater::SwapDatabaseFile(const FString& DownloadPath, FString& OutError)
{
	using namespace SKDatabaseUpdaterPrivate;

	IFileManager& FileManager = IFileManager::Get();
	const FString DbPath = USidekickDBSubsystem::GetSyntyDbPath();
	const FString OldPath = DbPath + OldSuffix;

	// 1. Release every handle on the current database. Queries reopen lazily on next use.
	if (GEngine != nullptr)
	{
		if (USidekickDBSubsystem* Subsystem = GEngine->GetEngineSubsystem<USidekickDBSubsystem>())
		{
			Subsystem->CloseDatabase();
		}
	}

	// 2. Remove stale journal files. A hot journal left next to a new database would be rolled back into it.
	static const TCHAR* JournalSuffixes[] = { TEXT("-journal"), TEXT("-wal"), TEXT("-shm") };
	for (const TCHAR* Suffix : JournalSuffixes)
	{
		const FString JournalPath = DbPath + Suffix;
		if (FileManager.FileExists(*JournalPath))
		{
			FileManager.Delete(*JournalPath, false, true, true);
		}
	}

	// Leftover from a previous interrupted swap.
	if (FileManager.FileExists(*OldPath))
	{
		FileManager.Delete(*OldPath, false, true, true);
	}

	// 3. Move the current database aside so it can be restored if the swap fails.
	//    bDoNotRetryOrError = true so a locked file fails immediately instead of stalling on retries.
	const bool bHadExisting = FileManager.FileExists(*DbPath);
	if (bHadExisting && !FileManager.Move(*OldPath, *DbPath, true, false, false, true))
	{
		OutError = FString::Printf(TEXT("Could not replace '%s'. Is it open in another program?"), *DbPath);
		return false;
	}

	// 4. Move the download into place.
	if (!FileManager.Move(*DbPath, *DownloadPath, true, false, false, true))
	{
		OutError = FString::Printf(TEXT("Could not move the downloaded database into '%s'."), *DbPath);

		if (bHadExisting && !FileManager.Move(*DbPath, *OldPath, true, false, false, true))
		{
			OutError += FString::Printf(TEXT(" The previous database could not be restored and is at '%s'."), *OldPath);
		}
		return false;
	}

	// 5. Delete the old database.
	if (bHadExisting)
	{
		FileManager.Delete(*OldPath, false, true, true);
	}

	UE_LOG(LogSidekickDBUpdate, Log, TEXT("Replaced Sidekick database at '%s'."), *DbPath);
	return true;
}

bool FSKDatabaseUpdater::IsValidSqliteFile(const TArray<uint8>& Data)
{
	using namespace SKDatabaseUpdaterPrivate;

	if (Data.Num() <= UE_ARRAY_COUNT(SqliteHeader))
	{
		return false;
	}

	return FMemory::Memcmp(Data.GetData(), SqliteHeader, UE_ARRAY_COUNT(SqliteHeader)) == 0;
}

void FSKDatabaseUpdater::Succeed(const FString& Tag)
{
	bIsChecking = false;

	UE_LOG(LogSidekickDBUpdate, Log, TEXT("Sidekick database updated to release %s."), *Tag);

	ShowNotification(FText::Format(LOCTEXT("DatabaseUpdated", "Sidekick database updated to {0}"), FText::FromString(Tag)), true);

	OnDatabaseUpdated.Broadcast();
}

void FSKDatabaseUpdater::Fail(const FString& Reason, bool bNotifyUser)
{
	bIsChecking = false;

	UE_LOG(LogSidekickDBUpdate, Warning, TEXT("Sidekick database update failed: %s"), *Reason);

	if (bNotifyUser)
	{
		ShowNotification(FText::Format(LOCTEXT("DatabaseUpdateFailed", "Sidekick database update failed: {0}"), FText::FromString(Reason)), false);
	}

	OnUpdateFailed.Broadcast(Reason);
}

void FSKDatabaseUpdater::ShowNotification(const FText& Text, bool bSuccess)
{
	if (!FSlateApplication::IsInitialized())
	{
		return;
	}

	FNotificationInfo Info(Text);
	Info.ExpireDuration = bSuccess ? 6.f : 12.f;
	Info.bFireAndForget = true;
	Info.bUseSuccessFailIcons = true;

	const TSharedPtr<SNotificationItem> Item = FSlateNotificationManager::Get().AddNotification(Info);
	if (Item.IsValid())
	{
		Item->SetCompletionState(bSuccess ? SNotificationItem::CS_Success : SNotificationItem::CS_Fail);
	}
}

#undef LOCTEXT_NAMESPACE
