// Copyright (c) 2024 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement
// 
// For additional details, see the LICENSE.MD file bundled with this software.

#include "SKBlueprintLibrary.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"

namespace MorphTargets
{
	static const FName MasculineFeminine(TEXT("MasculineFeminine"));
	static const FName DefaultBuff(TEXT("DefaultBuff"));
	static const FName DefaultSkinny(TEXT("DefaultSkinny"));
	static const FName DefaultHeavy(TEXT("DefaultHeavy"));
}

/**
 * Reads the morphtarget data from the main mesh component, and then assigns it to the face and head Attachments
 * 
 * @param AttachmentName 
 * @param MeshComponent 
 * @param AttachmentComponent 
 */
void DriveHeadAndFaceAttachmentMorphTargets(FString AttachmentName, USkeletalMeshComponent* MeshComponent, USkeletalMeshComponent* AttachmentComponent)
{
	TArray<FString> ValidAttachments;
	ValidAttachments.Add("AttachmentHead");
	ValidAttachments.Add("AttachmentFace");
	
	if (ValidAttachments.Contains(AttachmentName))
	{
		for (const FName& MTName : { MorphTargets::MasculineFeminine, MorphTargets::DefaultBuff, MorphTargets::DefaultSkinny, MorphTargets::DefaultHeavy })
		{
			AttachmentComponent->SetMorphTarget(MTName, MeshComponent->GetMorphTarget(MTName), true);
		}
	}
}

void USKBlueprintLibrary::PositionAttachments(USKCharacterPreset* SidekickPreset, USkeletalMeshComponent* MeshComponent, TMap<FString, USkeletalMeshComponent*> AttachmentParts)
{
	FTransform IdentityTransform = FTransform::Identity;
	
	for (auto PartPair : AttachmentParts)
	{
		USkeletalMeshComponent* AttachmentMesh = PartPair.Value;
		
		if (AttachmentMesh && MeshComponent && SidekickPreset)
		{
			// Position the attachment part to the mesh transofms location
			FTransform ComponentWorldTransform = MeshComponent->GetComponentTransform();
			// FTransform ComponentWorldTransform = MeshComponent->GetOwner()->GetActorTransform();
			
			AttachmentMesh->SetWorldTransform(ComponentWorldTransform, false, nullptr, ETeleportType::TeleportPhysics);
			
			// Convert Socket name and check if it exists on the MeshComponet
			FString AttachmentName = PartPair.Key.Replace(TEXT(" "),  TEXT(""));
			FName SocketName = FName(AttachmentName);
			
			if (MeshComponent->DoesSocketExist(SocketName))
			{
				FTransform ModifiedTransform;
				FTransform* OffsetTransform = SidekickPreset->MorphTargetOffsets.Find(PartPair.Key);
				
				// If no offset transform is found then fallback to an identity matrix
				if (OffsetTransform == nullptr)
				{
					OffsetTransform = &IdentityTransform;
				}
				
				CalculateAttachmentTransform(MeshComponent, AttachmentMesh, SocketName, *OffsetTransform, ModifiedTransform);
				
				AttachmentMesh->SetWorldTransform(ModifiedTransform,false, nullptr, ETeleportType::TeleportPhysics);
				
				DriveHeadAndFaceAttachmentMorphTargets(AttachmentName, MeshComponent, AttachmentMesh);
			}
		}
	}
}

void USKBlueprintLibrary::CalculateAttachmentTransform(USkeletalMeshComponent* RootMeshComponent, USkeletalMeshComponent* DrivenMeshComponent, const FName SocketName, const FTransform ShapeOffset, FTransform& ModifiedTransform /* Out */ )
{
	
	if (!RootMeshComponent || !DrivenMeshComponent) return;
	
	if (!RootMeshComponent->DoesSocketExist(SocketName) || !DrivenMeshComponent->DoesSocketExist(SocketName))
	{
		return;
	}
	
	FTransform DrivenSocketTRansform = DrivenMeshComponent->GetSocketTransform(SocketName, RTS_World);
	FTransform MasterSocketTransform = RootMeshComponent->GetSocketTransform(SocketName, RTS_World);
	FTransform MasterRootTransform = RootMeshComponent->GetSocketTransform("root", RTS_World);

	FTransform TempShapeOffset;
	
	if (SocketName == "AttachmentBack")
	{
		TempShapeOffset = PositionTransform(FVector(1,1,1), ShapeOffset);
	}
	else if (SocketName == "AttachmentHipsFront")
	{
		TempShapeOffset = PositionTransform(FVector(1,-1,-1), ShapeOffset);
	}
	else if (SocketName == "AttachmentElbowLeft")
	{
		TempShapeOffset = PositionTransform(FVector(1,1,1), ShapeOffset);
	}
	else if (SocketName == "AttachmentElbowRight")
	{
		TempShapeOffset = PositionTransform(FVector(1,-1,-1), ShapeOffset);
	}
	else if (SocketName == "AttachmentShoulderLeft")
	{
		TempShapeOffset = PositionTransform(FVector(-1,-1,-1), ShapeOffset);
	}
	else if (SocketName == "AttachmentShoulderRight")
	{
		TempShapeOffset = PositionTransform(FVector(1,1,1), ShapeOffset);
	}
	else if (SocketName == "AttachmentHipsBack")
	{
		TempShapeOffset = PositionTransform(FVector(1,-1,-1), ShapeOffset);
	}
	else if (SocketName == "AttachmentHipsLeft")
	{
		TempShapeOffset = PositionTransform(FVector(-1,1,1), ShapeOffset);
	}
	else if (SocketName == "AttachmentHipsRight")
	{
		TempShapeOffset = PositionTransform(FVector(-1,1,1), ShapeOffset);
	}
	else if (SocketName == "AttachmentKneeLeft")
	{
		TempShapeOffset = PositionTransform(FVector(-1,1,1), ShapeOffset);
	}
	else if (SocketName == "AttachmentKneeRight")
	{
		TempShapeOffset = PositionTransform(FVector(1,1,1), ShapeOffset);
	}
	else if (SocketName == "AttachmentHead")
	{
		TempShapeOffset = PositionTransform(FVector(1,1,1), ShapeOffset);
	}
	
	// NOTE: 
	// If the attachment is detected to have morph targets then we assume that all offset data was applied in 
	// the blendshape, so we dont use any Shape Offset.
	if (DrivenMeshComponent->GetSkeletalMeshAsset()->MorphTargets.Num() > 0)
	{
		TempShapeOffset = FTransform::Identity;
	}
	
	// Multiply all the transforms together to get the correctly aligned position
	
	FMatrix InverseOrientedMtx = (TempShapeOffset.ToMatrixWithScale() * DrivenSocketTRansform.ToMatrixWithScale()).Inverse();

	ModifiedTransform.SetFromMatrix( MasterRootTransform.ToMatrixWithScale() * (InverseOrientedMtx * MasterSocketTransform.ToMatrixWithScale()) );
}
 
void USKBlueprintLibrary::ValidateAvailableMeshPart(USKCharacterPreset* SidekickPreset, USkeletalMeshComponent* Mesh, bool& bValidPartExists)
{
	bValidPartExists = false;
		
	for (auto PartPair : SidekickPreset->SKMParts)
	{
		if (PartPair.Value != nullptr)
		{
			bValidPartExists = true;
			break;
		}
	}
		
	if (!bValidPartExists)
	{
		Mesh->SetSkeletalMesh(nullptr);
	}
}

void USKBlueprintLibrary::ApplyMorphTargets(USKCharacterPreset* SidekickPreset, USkeletalMeshComponent* Mesh)
{
	if (!SidekickPreset || !Mesh->GetSkeletalMeshAsset()) return;
	
	if (SidekickPreset->MTBodySize < 0 )
	{
		Mesh->SetMorphTarget(TEXT("defaultSkinny"), -SidekickPreset->MTBodySize, false);
		Mesh->SetMorphTarget(TEXT("defaultHeavy"), 0, false);
	}
	else
	{
		Mesh->SetMorphTarget(TEXT("defaultHeavy"), SidekickPreset->MTBodySize, false);
		Mesh->SetMorphTarget(TEXT("defaultSkinny"), 0, false);
	}
	
	Mesh->SetMorphTarget(TEXT("masculineFeminine"), SidekickPreset->MTBodyType, false);
	Mesh->SetMorphTarget(TEXT("defaultBuff"), SidekickPreset->MTBodyMusculature, false);
}