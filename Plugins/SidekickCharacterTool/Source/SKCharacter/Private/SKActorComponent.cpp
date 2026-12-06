// Copyright (c) 2024 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement
// 
// For additional details, see the LICENSE.MD file bundled with this software.


#include "SKActorComponent.h"

#include "SKBlueprintLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/CapsuleComponent.h"
#include "Containers/Array.h"
#include "Engine/Texture2D.h"
#include "Engine/Texture.h"

// Sets default values for this component's properties
USKActorComponent::USKActorComponent()
{
	// Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
	// off to improve performance if you don't need them.
	PrimaryComponentTick.bCanEverTick = true;
}


void USKActorComponent::BeginPlay()
{
	Super::BeginPlay();
	Rebuild();
}


void USKActorComponent::OnRegister()
{
	Super::OnRegister();
	BuildComponents();
}


void USKActorComponent::OnUnregister()
{
	ClearComponents();
	Super::OnUnregister();
}

void USKActorComponent::Rebuild()
{
	ClearComponents();
	BuildComponents();
}

// Called every frame
void USKActorComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

#if WITH_EDITOR
	bEvaluateMorphTargetPerTick = true;
#endif
	
	if (!SKPreset || !ExistingSkeletalMeshComponent) return;
	
	if (bEvaluateMorphTargetPerTick)
	{
		USKBlueprintLibrary::PositionAttachments(SKPreset, ExistingSkeletalMeshComponent, AttachmentParts);
		USKBlueprintLibrary::ApplyMorphTargets(SKPreset, ExistingSkeletalMeshComponent);
		for (auto& PartComp : GeneratedComponents)
		{
			if (!PartComp.Value) continue;
			
			USKBlueprintLibrary::ApplyMorphTargets(SKPreset, PartComp.Value);
		}
	}
}

USkeletalMeshComponent* USKActorComponent::GetGeneratedComponent(const FString& EntryName) const
{
	if (!SKPreset) return nullptr;
	
	// checks that the name exists as a part slot
	TArray<FString> PartSlots;
	SKPreset->SKMParts.GetKeys(PartSlots);
	if (!PartSlots.Num()) return nullptr;
	if (!PartSlots.Contains(EntryName)) return nullptr;
	
	const TObjectPtr<USkeletalMeshComponent>* Found = GeneratedComponents.Find(EntryName);
	return Found ? Found->Get() : nullptr;
}

USkeletalMeshComponent* USKActorComponent::SetGeneratedComponent(const FString& EntryName, USkeletalMesh* Part)
{
	USkeletalMeshComponent* PartComponent = GetGeneratedComponent(EntryName);
	
	// Generated Component exists, assign the skeletal mesh 
	if (PartComponent)
	{
		PartComponent->SetSkeletalMesh(Part);
		USKBlueprintLibrary::ApplyMorphTargets(SKPreset, PartComponent);
		USKBlueprintLibrary::PositionAttachments(SKPreset, ExistingSkeletalMeshComponent, AttachmentParts);
		return PartComponent;
	}
	
	return AddPartComponent(EntryName, Part);
}

USkeletalMeshComponent* USKActorComponent::AddPartComponent(const FString& EntryName, USkeletalMesh* Part)
{
	// if the generated component already exists, return it
	if (GeneratedComponents.Contains(EntryName))
	{
		return GeneratedComponents[EntryName];
	}
	
	// If the existing skeletal mesh component has not been populated then assign to it.
	if (!ExistingSkeletalMeshComponent->GetSkeletalMeshAsset())
	{
		ExistingSkeletalMeshComponent->SetSkeletalMesh(Part);
		SetMaterial(ExistingSkeletalMeshComponent, MaterialInstance);
		
		GeneratedComponents.Add(EntryName, ExistingSkeletalMeshComponent);
		
		USKBlueprintLibrary::ApplyMorphTargets(SKPreset, ExistingSkeletalMeshComponent);
		USKBlueprintLibrary::PositionAttachments(SKPreset, ExistingSkeletalMeshComponent, AttachmentParts);
		return ExistingSkeletalMeshComponent;
	}

	USkeletalMeshComponent* PartComp = AddGeneratedComponent(EntryName, Part);
	
	// Forces the Attatchment parts to position themselves correctly and updates all the morph targets on all parts
	if (PartComp)
	{
		USKBlueprintLibrary::ApplyMorphTargets(SKPreset, PartComp);
		USKBlueprintLibrary::PositionAttachments(SKPreset, ExistingSkeletalMeshComponent, AttachmentParts);
	}
	
	return PartComp;
}

/**
 * Sets all slots on the ExistingSkeletalMeshComponent to be the Material provided.
 * 
 * @param Material 
 */
void USKActorComponent::SetMaterial(USkeletalMeshComponent* MeshComp, UMaterialInterface* Material)
{
	if (!MeshComp || !Material) return;

	UMaterialInstance* MatInst = Cast<UMaterialInstance>(Material);
	
	if (!MatInst) return;
	
	// updates every material slot with the material instance
	for (int i = 0; i < MeshComp->GetMaterials().Num(); ++i)
	{
		MeshComp->SetMaterial(i, MatInst);
	}
}

USkeletalMeshComponent* USKActorComponent::AddGeneratedComponent(const FString& EntryName, USkeletalMesh* Part)
{
	AActor* Owner = GetOwner();
	if (!Owner) return nullptr;
	
	// No existing SKM available or already consumed — create a new one
	USkeletalMeshComponent* NewSKM = NewObject<USkeletalMeshComponent>(Owner, *FString::Printf(TEXT("SidekickPart_%s"), *EntryName));
	GeneratedComponents.Add(EntryName, NewSKM);
		
	NewSKM->SetSkeletalMesh(Part);
	NewSKM->SetupAttachment(ExistingSkeletalMeshComponent);
	NewSKM->SetWorldTransform(ExistingSkeletalMeshComponent->GetComponentTransform(), false, nullptr, ETeleportType::TeleportPhysics);
	SetMaterial(NewSKM, MaterialInstance);
	NewSKM->bUseAttachParentBound = 1;
	NewSKM->RegisterComponent();
		
	// If Part is an attachment, add it to the attachment list
	FString SlotName = EntryName.Replace(TEXT(" "), TEXT(""), ESearchCase::CaseSensitive);
	FName SocketName = FName(SlotName);
	if (ExistingSkeletalMeshComponent->DoesSocketExist(SocketName))
	{
		// Part is an Attachment
		bool bAttached = NewSKM->AttachToComponent(ExistingSkeletalMeshComponent, FAttachmentTransformRules::KeepRelativeTransform, SocketName);
			
		// Failed to attach to socket
		if (!bAttached)
		{
			UE_LOG(LogTemp, Error, TEXT("Unable to attach SKMComponent to Socket"))
			return nullptr;
		}
		AttachmentParts.Add(EntryName, NewSKM);
	}
	else 
	{
		// Part is not an Attachment
		// Drive the component
		NewSKM->AttachToComponent(ExistingSkeletalMeshComponent, FAttachmentTransformRules::KeepRelativeTransform);
		NewSKM->SetLeaderPoseComponent(ExistingSkeletalMeshComponent, false, true);
	}
	
	return NewSKM;
}


void USKActorComponent::SetupMaterialInstance()
{
	if (!ExistingSkeletalMeshComponent) return;
	
	if (!MaterialInstance)
	{
		MaterialInstance = ExistingSkeletalMeshComponent->CreateDynamicMaterialInstance(0, SKPreset->BaseMaterial);
	}
	
	if (SKPreset->TemporaryTexture)
	{
		UTexture* Texture = SKPreset->TemporaryTexture;
		MaterialInstance->SetTextureParameterValue(TEXT("texture"), Texture);
	}
	else if (SKPreset->SourceTexture)
	{
		UTexture* Texture = SKPreset->TemporaryTexture;
		MaterialInstance->SetTextureParameterValue(TEXT("texture"), Texture);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("Error no texture found to apply to"));
	}
}

void USKActorComponent::BuildComponents()
{
	if (!SKPreset) return;
	
	AActor* Owner = GetOwner();
	if (!Owner) return;
	
	USceneComponent* AttachTarget = Owner->GetRootComponent();
	if (!AttachTarget) return;
	
	// Look for an existing SKM on the Actor before we create anything
	// This is stored separately so we never accidentally destroy it in ClearComponents
	ExistingSkeletalMeshComponent = FindExistingSkeletalMeshComponent();
	
	SetupMaterialInstance();
	
	bool bExistingSKMUsed = false;
	
	for (auto PartSKM : SKPreset->SKMParts)
	{
		USkeletalMesh* Entry = PartSKM.Value;
		const FString Key = PartSKM.Key;
		
		// We do not add a SkeletalMeshComponent for an empty Asset Part
		if (!Entry) continue;
		
		// Use the existing SKM for the first skeletal entry if available
		if (ExistingSkeletalMeshComponent && !bExistingSKMUsed)
		{
			ExistingSkeletalMeshComponent->SetSkeletalMesh(Entry);
			SetMaterial(ExistingSkeletalMeshComponent, MaterialInstance);
			
			GeneratedComponents.Add(Key, ExistingSkeletalMeshComponent);
			bExistingSKMUsed = true;
			continue;
		}
		
		AddGeneratedComponent(Key, Entry);
	}
	
	PositionCharacterAtCapsuleBase();
	
	// Forces the Attatchment parts to position themselves correctly and updates all the morph targets on all parts
	
	USKBlueprintLibrary::PositionAttachments(SKPreset, ExistingSkeletalMeshComponent, AttachmentParts);
	USKBlueprintLibrary::ApplyMorphTargets(SKPreset, ExistingSkeletalMeshComponent);
	for (auto PartComp : GeneratedComponents)
	{
		if (!PartComp.Value || !PartComp.Value->GetSkeletalMeshAsset()) continue;
		
		USKBlueprintLibrary::ApplyMorphTargets(SKPreset, PartComp.Value);
	}
	
}

void USKActorComponent::ClearComponents()
{
	AttachmentParts.Empty();
	
	for (TPair<FString, TObjectPtr<USkeletalMeshComponent>>& Pair : GeneratedComponents)
	{
		if (!Pair.Value) continue;

		// If this is the Actor's own SKM, just clear the mesh — never destroy it
		if (Pair.Value == ExistingSkeletalMeshComponent)
		{
			Pair.Value->SetSkeletalMesh(nullptr);
		}
		else
		{
			Pair.Value->DestroyComponent();
		}
	}
	GeneratedComponents.Empty();
	ExistingSkeletalMeshComponent = nullptr;
	MaterialInstance = nullptr;
}

USkeletalMeshComponent* USKActorComponent::FindExistingSkeletalMeshComponent() const
{
	AActor* Owner = GetOwner();
	if (!Owner) return nullptr;

	// GetComponentByClass finds the first component of this type on the Actor
	// We deliberately ignore components WE created since we don't own those yet
	// at the point this is called (BuildComponents hasn't run yet after a Clear)
	return Owner->FindComponentByClass<USkeletalMeshComponent>();
}

UCapsuleComponent* USKActorComponent::FindExistingCapsuleComponent() const
{
	AActor* Owner = GetOwner();
	if (!Owner) return nullptr;

	// GetComponentByClass finds the first component of this type on the Actor
	// We deliberately ignore components WE created since we don't own those yet
	// at the point this is called (BuildComponents hasn't run yet after a Clear)
	return Owner->FindComponentByClass<UCapsuleComponent>();
}

void USKActorComponent::PositionCharacterAtCapsuleBase()
{
	if (!ExistingSkeletalMeshComponent) return;
	
	FTransform OriginalTransform = ExistingSkeletalMeshComponent->GetRelativeTransform();
	
	FVector OriginalPosition = OriginalTransform.GetLocation();
	OriginalPosition.Z = FindExistingCapsuleComponent()->GetScaledCapsuleHalfHeight() * -1;
	
	OriginalTransform.SetLocation(OriginalPosition);
	OriginalTransform.SetRotation(FRotator(0.0f, -90.0f, 0.0f).Quaternion());
	ExistingSkeletalMeshComponent->SetRelativeTransform(OriginalTransform);
}

#if WITH_EDITOR
void USKActorComponent::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	
	const FName PropertyName = PropertyChangedEvent.GetPropertyName();

	if (PropertyName == GET_MEMBER_NAME_CHECKED(USKActorComponent, SKPreset))
	{
		UE_LOG(LogTemp, Warning, TEXT("USKActorComponent: SKPreset changed, rebuilding."));
		Rebuild();
	}
}
#endif
