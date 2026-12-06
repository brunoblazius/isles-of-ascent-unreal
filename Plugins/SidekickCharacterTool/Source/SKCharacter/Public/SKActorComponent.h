// Copyright (c) 2024 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement
// 
// For additional details, see the LICENSE.MD file bundled with this software.

#pragma once

#include "CoreMinimal.h"
#include "SKCharacterPreset.h"
#include "Components/ActorComponent.h"
#include "Components/CapsuleComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SKActorComponent.generated.h"


UCLASS( Blueprintable, BlueprintType, ClassGroup=(Custom), meta=(BlueprintSpawnableComponent), DisplayName="SidekickActorComponent")
class SKCHARACTER_API USKActorComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	// Sets default values for this component's properties
	USKActorComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mesh", DisplayName="Sidekick Preset")
	TObjectPtr<USKCharacterPreset> SKPreset;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mesh")
	bool bEvaluateMorphTargetPerTick = true;
	
	// Get a SkeletalMesh Component by name.
	UFUNCTION(BlueprintCallable, Category = "Sidekick|Component")
	USkeletalMeshComponent* GetGeneratedComponent(const FString& EntryName) const;
	
	// Sets the specific Component Slot with a Sidekicks SkeletalMesh Part. 
	UFUNCTION(BlueprintCallable, Category = "Sidekick|Component")
	USkeletalMeshComponent* SetGeneratedComponent(const FString& EntryName, USkeletalMesh* Part);
	
	// Regenerates all the Skeletal Mesh Components and populates them with Sidekick Parts from the Preset
	UFUNCTION(BlueprintCallable, Category = "Sidekick|Component")
	void Rebuild();
	
	void SetMaterial(USkeletalMeshComponent* MeshComp, UMaterialInterface* Material);
	
protected:
	// Called when the game starts
	virtual void BeginPlay() override;
	
	// Called when adding to or removing from an Actor
	virtual void OnRegister() override;
	virtual void OnUnregister() override;
	
# if WITH_EDITOR
	virtual void PostEditChangeProperty(struct FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

private:
	
	UPROPERTY()
	TMap<FString, TObjectPtr<USkeletalMeshComponent>> GeneratedComponents;
	// Parts that are attachments as they will have slightly different functionality.
	UPROPERTY()
	TMap<FString, USkeletalMeshComponent*> AttachmentParts;
	
	// Cached reference to the Actor's pre-existing SKM if we found one
	// We do NOT own this — never destroy it
	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> ExistingSkeletalMeshComponent;
	
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> MaterialInstance;
	
	void BuildComponents();
	void ClearComponents();
	
	// Creates the default material instance for the character and assigns 
	// it the current texture
	void SetupMaterialInstance();
	
	void PositionCharacterAtCapsuleBase();
	
	USkeletalMeshComponent* FindExistingSkeletalMeshComponent() const;
	UCapsuleComponent* FindExistingCapsuleComponent() const;
	
	/** Adds a Part to the Actor
	 * 
	 * - If the main Mesh component is not populated, populates it.
	 * - If the SKMComponent does not exist for the Entry name, adds it.
	**/
	USkeletalMeshComponent* AddPartComponent(const FString& EntryName, USkeletalMesh* Part);
	// Creates a new SkeletalMeshComponent on the Actor and adds it to the GeneratedComponents Map.
	USkeletalMeshComponent* AddGeneratedComponent(const FString& EntryName, USkeletalMesh* Part);

	
public:
	// Called every frame
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* ThisTickFunction) override;
};
