// Copyright (c) 2026 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement

#pragma once

#include "CoreMinimal.h"

struct SKFileData
{
	int32 SpecieID;
	TMap<FString, FString> Parts;
	TMap<FString, float> MorphTargets;

	// Material Colour properties
	TMap<int32, FString> MainColor;
	TMap<int32, FString> Metallic;
	TMap<int32, FString> Smoothness;
	TMap<int32, FString> Reflection;
	TMap<int32, FString> Emission;
	TMap<int32, FString> Opacity;
};

class FSKCharacterFile
{
public:
	/** Converts the file into a usable SKFileData */
	static SKFileData ReadSKFile(const FString FilePath);
	/** Converts the SKFileData into a file */
	static bool WriteSKFile(const SKFileData SKData, const FString FilePath);
	/** Open Dialog to select .sk file */
	static bool OpenFileDialog(FString& OutPath);
	/** Open Dialog to save .sk file */
	static bool SaveFileDialog(FString& OutPath);
};
