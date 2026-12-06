// Copyright (c) 2026 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement

#pragma once

#include "CoreMinimal.h"
#include "Interfaces/IHttpRequest.h"

/** Fired after the on-disk database has been replaced with a newer release and the stamp written. */
DECLARE_MULTICAST_DELEGATE(FOnSidekickDatabaseUpdated);

/** Fired when a check or download fails. The reason is a human readable message. */
DECLARE_MULTICAST_DELEGATE_OneParam(FOnSidekickDatabaseUpdateFailed, const FString& /*Reason*/);

/**
 * Keeps the project's Sidekick database (Synty_Sidekick.db) in sync with the latest GitHub release.
 *
 * Flow:
 *   1. Query the latest release of SyntyStudios/SidekicksToolRelease.
 *   2. Compare its tag / asset timestamp against the local version stamp stored next to the .db.
 *   3. If they differ (or no database / stamp exists) download the release asset to a temp file,
 *      close every SQLite connection, swap the file into place, delete the old one and write the stamp.
 *
 * Owned by FSidekickCharacterToolModule and triggered once at editor startup. Widgets can also call
 * CheckForUpdates(true) to force a download when the database file is missing.
 *
 * HTTP callbacks are bound with BindSP so a pending request becomes a no-op if the owner is destroyed.
 */
class SIDEKICKCHARACTERTOOL_API FSKDatabaseUpdater : public TSharedFromThis<FSKDatabaseUpdater>
{
public:
	/**
	 * Starts an asynchronous check against GitHub. Ignored while a previous check is still running.
	 * @param bForce Skip the version comparison and always download the latest database.
	 */
	void CheckForUpdates(bool bForce = false);

	/** True while a check / download is in flight. */
	bool IsChecking() const { return bIsChecking; }

	/** Does the project's Synty_Sidekick.db exist on disk. */
	static bool DatabaseFileExists();

	/** Path of the JSON sidecar that records which release the local database came from. */
	static FString GetVersionStampPath();

	FOnSidekickDatabaseUpdated OnDatabaseUpdated;
	FOnSidekickDatabaseUpdateFailed OnUpdateFailed;

private:
	void OnReleaseInfoReceived(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void OnDatabaseDownloaded(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);

	/** Extracts the release tag and the Synty_Sidekick.db asset details from the GitHub release JSON. */
	static bool ParseReleaseInfo(const FString& Json, FString& OutTag, FString& OutAssetUrl, FString& OutAssetUpdatedAt);

	/** Reads the local stamp. Returns false when it is missing or unreadable. */
	bool ReadStamp(FString& OutTag, FString& OutAssetUpdatedAt) const;

	/** Writes the local stamp. */
	bool WriteStamp(const FString& Tag, const FString& AssetUpdatedAt) const;

	/**
	 * Closes all connections, removes stale journal files, moves the old database aside,
	 * moves the download into place and deletes the old file. Rolls back on failure.
	 * Fully synchronous; nothing may reopen the database while this runs.
	 */
	bool SwapDatabaseFile(const FString& DownloadPath, FString& OutError);

	static bool IsValidSqliteFile(const TArray<uint8>& Data);

	void Succeed(const FString& Tag);
	void Fail(const FString& Reason, bool bNotifyUser);

	static void ShowNotification(const FText& Text, bool bSuccess);

	bool bIsChecking = false;
	bool bForceUpdate = false;

	/** Release details captured between the two HTTP requests. */
	FString PendingTag;
	FString PendingAssetUpdatedAt;
};
