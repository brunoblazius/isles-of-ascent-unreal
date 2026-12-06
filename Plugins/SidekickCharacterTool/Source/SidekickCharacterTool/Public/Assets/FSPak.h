// Copyright (c) 2026 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement

#pragma once

#include "CoreMinimal.h"

/**
 * Sidekick Pack - Object that contains tools to interact with the Sidekick Asset Packs
 */
class SIDEKICKCHARACTERTOOL_API FSPak
{
public:
	static void ImportSidekickPak(const FString& SourceFolder, TArray<FString>& OutFiles);
	static void FindUAssets(const TArray<FString>& SourceFolders, TArray<FString>& OutFiles);
};
