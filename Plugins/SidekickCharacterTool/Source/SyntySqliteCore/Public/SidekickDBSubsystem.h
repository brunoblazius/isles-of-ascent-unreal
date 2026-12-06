// Copyright (c) 2026 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/EngineSubsystem.h"
#include "SQLiteDatabaseConnection.h"
#include "SKDBTables.h"
#include "SidekickDBSubsystem.generated.h"


/**
 * Runtime engine subsystem that owns the Sidekick SQLite connection. Lives for the whole
 * GEngine lifetime in both editor and packaged game; access via GEngine->GetEngineSubsystem<>().
 */
UCLASS()
class SYNTYSQLITECORE_API USidekickDBSubsystem : public UEngineSubsystem
{
	GENERATED_BODY()

private:
	// Owned connection. TUniquePtr so the handle is always freed with the subsystem (no manual delete).
	TUniquePtr<FSQLiteDatabaseConnection> SidekickConnDb;
	bool bConnected = false;

	// Lazily opens the database if it is not already open. Returns true when a usable connection exists.
	// This is the single open path used by every query so the .db file is only touched on demand.
	bool EnsureOpen();

public:

	// Skip subsystem creation during cook/commandlet runs so we never hold a handle on the
	// .db file (which lives under Content/) while the cooker stages it.
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

public:
	static FString GetSyntyDbPath();

	UFUNCTION(BlueprintCallable, Category = "Sidekick DB")
	void DatabaseExists(bool& bExists);

	UFUNCTION(BlueprintCallable, Category = "Sidekick DB")
	void OpenDatabase(bool& bSuccess);

	UFUNCTION(BlueprintCallable, Category = "Sidekick DB")
	void CloseDatabase();

	UFUNCTION(BlueprintCallable, Category = "Sidekick DB")
	void ConnectionExists(bool& Exists);

	// UFUNCTION(BlueprintCallable, Category = "Sidekick DB")
	// void ExecuteQuery(const FString& Query, FSQLiteResultSet*& result, bool& bSuccess);

	UFUNCTION(BlueprintCallable, Category = "Sidekick DB")
	void GetSpecies(TMap<FString, FSidekickSpecies>& result, bool& bSuccess);

	UFUNCTION(BlueprintCallable, Category = "Sidekick DB")
	void GetParts(TMap<FString, FSidekickPart>& result, bool& bSuccess);

	UFUNCTION(BlueprintCallable, Category = "Sidekick DB")
	void GetOutfitCollections(TMap<FString, FSidekickCollection>& CollectionMap, bool& bSuccess);

	UFUNCTION(BlueprintCallable, Category = "Sidekick DB")
	void GetAvailableOutfitsForSpecies(int32 SpeciesID, TMap<FString, int32>& AvailableOutfits, bool& bSuccess);

	UFUNCTION(BlueprintCallable, Category = "Sidekick DB")
	void SetPartsToNotExist(bool& bSuccess);

	UFUNCTION(BlueprintCallable, Category = "Sidekick DB")
	void SetPartsToExist(TArray<int32>& PartIDs, bool& bSuccess);

	UFUNCTION(BlueprintCallable, Category = "Sidekick DB")
	void GetSpecieParts(int32 SpeciesID, TArray<FString>& SpecieParts, bool& bSuccess);

	UFUNCTION(BlueprintCallable, Category = "Sidekick DB")
	void GetMorphTargetOffsets(TMap<int32, FMorphTargetPartOffset>& MorphTargetOffsets, bool& bSuccess);
	
	UFUNCTION(BlueprintCallable, Category = "Sidekick DB")
	void GetPartPresets(TArray<FSidekickPartPreset>& Result, bool& bSuccess);

	UFUNCTION(BlueprintCallable, Category = "Sidekick DB")
	void GetAvailablePartPresets(TArray<FSidekickPresetCollection>& Result, bool& bSuccess);
	
	UFUNCTION(BlueprintCallable, Category = "Sidekick DB")
	void GetBodyShapePresets(TMap<FString, FSidekickBodyShapePreset>& Result, bool& bSuccess);
	
	UFUNCTION(BlueprintCallable, Category = "Sidekick DB")
	void GetColorProperties(TMap<FString, FColorProperty>& Result, bool& bSuccess);

	UFUNCTION(BlueprintCallable, Category = "Sidekick DB")
	void GetColorPresets(TMap<int32, FColorPreset>& Result, bool& bSuccess, int32 SpeciesID=-1);

	UFUNCTION(BlueprintCallable, Category = "Sidekick DB")
	void GetColorPresetRows(TMap<int32, FSidekickColorPresetRow>& Result, bool& bSuccess, int32 ColorPresetID=-1);
};
