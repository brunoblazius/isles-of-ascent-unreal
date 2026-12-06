// Copyright (c) 2026 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SKCharacter/Public/SKCharacterPreset.h"
#include "MergeBPLibrary.generated.h"


/**
 * 
 */
UCLASS()
class SKMERGER_API UMergeBPLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	
	UFUNCTION(BlueprintCallable, Category = "Synty Merge")
	static void SelectSkeletalPackagePath(USKCharacterPreset* SKPreset, FString& OutSaveObjectPath);

	UFUNCTION(BlueprintCallable, Category = "Synty Merge")
	static void GenerateSkeletalMesh(USKCharacterPreset* SKPreset, bool bMergeSection, bool bKeepFacialMorphTargets, bool bKeepBodyMorphTargets, bool bCustomMergeLocation);
	
	UFUNCTION(BlueprintCallable, Category = "Synty Merge")
	static void GenerateMorphTargetCurves(USkeletalMesh* SkeletalMesh);
};
