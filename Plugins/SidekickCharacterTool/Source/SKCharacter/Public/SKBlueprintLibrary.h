// Copyright (c) 2024 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement
// 
// For additional details, see the LICENSE.MD file bundled with this software.
#pragma once

#include "CoreMinimal.h"
#include "SKCharacterPreset.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Components/SkeletalMeshComponent.h"
#include "SKBlueprintLibrary.generated.h"

class USKCharacterPreset;
static FTransform PositionTransform(const FVector& OrientationScale, const FTransform& Transform);

/**
 * 
 */
UCLASS()
class SKCHARACTER_API USKBlueprintLibrary : public UBlueprintFunctionLibrary
{
public:
	GENERATED_BODY()
	
	/**
	 * Positions all Attachments Parts according to the activated morph target amount.
	 * 
	 * Applies blendshapes to specific head/face attachments, as they are designed to deform with the
	 * body.
	 * 
	 * @param SidekickPreset 
	 * @param MeshComponent 
	 * @param AttachmentParts 
	 */
	UFUNCTION(BlueprintCallable, Category = "Sidekick|CharacterPreset")
	static void PositionAttachments(USKCharacterPreset* SidekickPreset, USkeletalMeshComponent* MeshComponent, TMap<FString, USkeletalMeshComponent*> AttachmentParts);
	
	// Calculates the transform of the attachment based on the socketname
	UFUNCTION(BlueprintCallable, Category = "Sidekick|CharacterPreset")
	static void CalculateAttachmentTransform(USkeletalMeshComponent* RootMeshComponent, USkeletalMeshComponent* DrivenMeshComponent, const FName SocketName, FTransform ShapeOffset, FTransform& ModifiedTransform /* Out */ );
	
	/** Checks if there is at least one assigned sidekick part exists in the Preset.
	 *
	 * If no presets are found then it clears the skeletal mesh components's SKM preperty.	
	 * Note: If this is not performed, then you can end up with lingering parts. 
	 *
	 * @param SidekickPreset Preset that will checked to contain parts.
	 * @param Mesh Will have its SKM unassigned if no Parts exist.
	 * @param bValidPartExists status if any part was found.
	 */
	UFUNCTION(BlueprintCallable, Category = "Sidekick|CharacterPreset")
	static void ValidateAvailableMeshPart(USKCharacterPreset* SidekickPreset, USkeletalMeshComponent* Mesh, bool& bValidPartExists);

	/**
	 * Applies the morph target settings from the sidekick preset onto the specified skeletal mesh component.
	 * @param SidekickPreset 
	 * @param Mesh 
	 */
	UFUNCTION(BlueprintCallable, Category = "Sidekick|CharacterPreset")
	static void ApplyMorphTargets(USKCharacterPreset* SidekickPreset, USkeletalMeshComponent* Mesh);
};


// Helper function to take a transform and change its position accoring to a orientation scale value.
static FTransform PositionTransform(const FVector& OrientationScale, const FTransform& Transform)
{
	FTransform ModifiedTransform;
	ModifiedTransform = Transform;
	
	FVector Position = Transform.GetLocation();
	
	ModifiedTransform.SetLocation(Position * OrientationScale);
	
	return ModifiedTransform;
}