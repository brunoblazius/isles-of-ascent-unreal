// Copyright (c) 2026 Synty Studios Limited. All rights reserved.
//
// Use of this software is subject to the terms and conditions of the Synty Studios End User Licence Agreement (EULA)
// available at: https://syntystore.com/pages/end-user-licence-agreement

#include "MergeBPLibrary.h"

#include "AssetToolsModule.h"
#include "ContentBrowserModule.h"
#include "IContentBrowserSingleton.h"
#include "Animation/Skeleton.h"
#include "Engine/SkinnedAssetCommon.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Misc/EngineVersionComparison.h"
#include "PackageTools.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "RenderResource.h"
#include "Materials/MaterialInterface.h"
#include "Rendering/SkeletalMeshModel.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "ObjectTools.h"

#if (ENGINE_MINOR_VERSION > 6)
#include "Engine/SkeletalMeshSourceModel.h"
#endif

#include "MeshDescription.h"
#include "SkeletalMeshAttributes.h"
#include "BoneWeights.h"

#define LOCTEXT_NAMESPACE "FSKMergerModule"

/** keeps track of an existing section that need to be merged with another */
struct FMergeSectionInfo
{
	/** ptr to source skeletal mesh for this section */
	const USkeletalMesh* SkelMesh;
	/** ptr to source section for merging */
	const FSkelMeshRenderSection* Section;
	/** mapping from the original BoneMap for this sections chunk to the new MergedBoneMap */
	TArray<FBoneIndexType> BoneMapToMergedBoneMap;
	
	FMergeSectionInfo( const USkeletalMesh* InSkelMesh,const FSkelMeshRenderSection* InSection)
		:	SkelMesh(InSkelMesh)
		,	Section(InSection)
	{}
};


/** info needed to create a new merged section */
struct FNewSectionInfo
{
	/** array of existing sections to merge */
	TArray<FMergeSectionInfo> MergeSections;
	/** merged bonemap */
	TArray<FBoneIndexType> MergedBoneMap;
	/** material for use by this section */
	UMaterialInterface* Material;
	
	
	/** 
	* if -1 then we use the Material* to match new section entries
	* otherwise the MaterialId is used to find new section entries
	*/
	int32 MaterialId;

	/** material slot name, if multiple section use the same material we use the first slot name found */
	FName SlotName;

	/** Default UVChannelData for new sections. Will be recomputed if necessary */
	FMeshUVChannelInfo UVChannelData;

	/** The source that the seciton originated from */
	const USkeletalMesh* SkelMesh;
	
	FNewSectionInfo( UMaterialInterface* InMaterial, int32 InMaterialId, FName InSlotName, const FMeshUVChannelInfo& InUVChannelData, const USkeletalMesh* InSkelMesh )
		: Material(InMaterial)
		, MaterialId(InMaterialId)
		, SlotName(InSlotName)
		, UVChannelData(InUVChannelData)
		, SkelMesh(InSkelMesh)
	{}
};


/** Info about source mesh used in merge. */
struct FMergeMeshInfo
{
	/** Mapping from RefSkeleton bone index in source mesh to output bone index. */
	TArray<int32> SrcToDestRefSkeletonMap;
};

#if (ENGINE_MAJOR_VERSION == 5) && (ENGINE_MINOR_VERSION < 6)	
/**
 * Retrieves the World Transform, by walking up the hierarchy to the root.
 * 
 * @param RefSkeleton 
 * @param BoneIndex 
 * @return 
 */
FTransform GetWorldTransform(const FReferenceSkeleton& RefSkeleton, const int32 BoneIndex)
{
	const TArray<FTransform>& RefBonePoses = RefSkeleton.GetRefBonePose();
    
	FTransform BoneWorldTM = FTransform::Identity;
	
	int32 CurrentBoneIdx = BoneIndex;
	while (CurrentBoneIdx != INDEX_NONE)
	{
		BoneWorldTM = RefBonePoses[CurrentBoneIdx] * BoneWorldTM;
        
		// Get parent index for next iteration
		CurrentBoneIdx = RefSkeleton.GetParentIndex(CurrentBoneIdx);
	}

	return BoneWorldTM;
}
#endif

/**
 * 
 * NOTE: Helper function taken from the FBXSkeletalMeshImporter
 * 
 * @param PackageName 
 * @param AssetPackageName 
 * @param bIncrement Increment the package if the specified package if found to exist, else overwrite it.
 * @return 
 */
UPackage* CreatePackageForNode(FString PackageName, /**out*/ FString &AssetPackageName, bool bIncrement=false)
{
	FString PackageNameOfficial = UPackageTools::SanitizePackageName(PackageName);
	
	// We can not create assets that share the name of a map file in the same location
	bool IsPkgExist = FPackageName::DoesPackageExist(PackageNameOfficial);
	if (!IsPkgExist)
	{
		IsPkgExist = FindObject<UPackage>(nullptr, *PackageNameOfficial) != nullptr;
	}

	if (bIncrement) // if false, then we do not incrment the asset if it is found to exist, we use it
	{
		int32 tryCount = 1;
		while (IsPkgExist)
		{
			PackageNameOfficial = PackageName;
			PackageNameOfficial += TEXT("_");
			PackageNameOfficial += FString::FromInt(tryCount++);
			PackageNameOfficial = UPackageTools::SanitizePackageName(PackageNameOfficial);
			IsPkgExist = FPackageName::DoesPackageExist(PackageNameOfficial);
			if (!IsPkgExist)
			{
				IsPkgExist = FindObject<UPackage>(nullptr, *PackageNameOfficial) != nullptr;
			}
		}
	}
	
	UPackage* Pkg = CreatePackage( *PackageNameOfficial);
	if (!ensure(Pkg))
	{
		return nullptr;
	}
	Pkg->FullyLoad();

	AssetPackageName = FPackageName::GetLongPackageAssetName(Pkg->GetOutermost()->GetName());
	return Pkg;
}

/**
 * Copies Sockets from the provided list of sockets onto the specified Mesh.
 * 
 * @param MergeMesh will have sockets added to it
 * @param SocketsToCopy list of sockets that will be copied onto the SkeletalMesh's Skeleton
 * @param bAreSkeletonSockets The type of sockets to Add.
 */
void AddSockets(USkeletalMesh* MergeMesh, const TArray<USkeletalMeshSocket*>& SocketsToCopy, bool bAreSkeletonSockets)
{
	if(bAreSkeletonSockets)
	{
		for (const TObjectPtr<USkeletalMeshSocket>& MergeSocket : SocketsToCopy)
		{
			USkeletalMeshSocket* NewSocket = NewObject<USkeletalMeshSocket>(MergeMesh->Skeleton);
			if (NewSocket != nullptr)
			{
				// Copy over all socket information
				NewSocket->SocketName = MergeSocket->SocketName;
				NewSocket->BoneName = MergeSocket->BoneName;
				NewSocket->RelativeLocation = MergeSocket->RelativeLocation;
				NewSocket->RelativeRotation = MergeSocket->RelativeRotation;
				NewSocket->RelativeScale = MergeSocket->RelativeScale;
				NewSocket->bForceAlwaysAnimated = MergeSocket->bForceAlwaysAnimated;

				// only add the socket if a socket with a different name exists
				if (!MergeMesh->Skeleton->FindSocket(MergeSocket->SocketName))
				{
					MergeMesh->Skeleton->Sockets.Add(NewSocket);	
				}
			}
		}
	}
	else
	{
		for (const TObjectPtr<USkeletalMeshSocket>& MergeSocket : SocketsToCopy)
		{
			USkeletalMeshSocket* NewSocket = NewObject<USkeletalMeshSocket>(MergeMesh);
			if (NewSocket != nullptr)
			{				
				// Copy over all socket information
				NewSocket->SocketName = MergeSocket->SocketName;
				NewSocket->BoneName = MergeSocket->BoneName;
				NewSocket->RelativeLocation = MergeSocket->RelativeLocation;
				NewSocket->RelativeRotation = MergeSocket->RelativeRotation;
				NewSocket->RelativeScale = MergeSocket->RelativeScale;
				NewSocket->bForceAlwaysAnimated = MergeSocket->bForceAlwaysAnimated;
				
				MergeMesh->AddSocket(NewSocket, false);
			}
		}
	}
}

void BuildSockets(USkeletalMesh* MergeMesh, const TArray<USkeletalMesh*>& SkeletalMeshes)
{
	TArray<TObjectPtr<USkeletalMeshSocket>>& MeshSocketList = MergeMesh->GetMeshOnlySocketList();
	MeshSocketList.Empty();

	// Iterate through the all the source MESH sockets, only adding the new sockets.

	for (USkeletalMesh const * const SourceMesh : SkeletalMeshes)
	{
		if (SourceMesh)
		{
			const TArray<USkeletalMeshSocket*>& NewMeshSocketList = SourceMesh->GetMeshOnlySocketList();
			AddSockets(MergeMesh, NewMeshSocketList, false);
		}
	}

	// Iterate through the all the source SKELETON sockets, only adding the new sockets.

	for (USkeletalMesh const * const SourceMesh : SkeletalMeshes)
	{
		if (SourceMesh && SourceMesh->GetSkeleton())
		{
			const TArray<USkeletalMeshSocket*>& NewSkeletonSocketList = SourceMesh->GetSkeleton()->Sockets;
			AddSockets(MergeMesh, NewSkeletonSocketList, true);
		}
	}

	MergeMesh->RebuildSocketMap();
}

/**
 * 
 * @param SourceMeshList The parts list that will be read from to generate the new reference skeleton.
 * @param RefSkeleton 
 * @param Skeleton 
 */
void BuildReferenceSkeleton(const TArray<USkeletalMesh*>& SourceMeshList, FReferenceSkeleton& RefSkeleton, const USkeleton* Skeleton)
{
	RefSkeleton.Empty(); // Clears all data

	// Iterate through all source mesh reference skeletons and compose the merged reference skeleton

	FReferenceSkeletonModifier RefSkelModifier(RefSkeleton, Skeleton);

	for (int32 SKMIndex = 0; SKMIndex < SourceMeshList.Num(); SKMIndex++)
	{
		USkeletalMesh* SourceMesh = SourceMeshList[SKMIndex];

		if (!SourceMesh)
		{
			// SourceMesh entries can be empty
			continue;
		}

		// If the reference skeleton is the same skeleton as the SourceMesh then we skip any building
		if (&RefSkeleton == &SourceMesh->GetRefSkeleton())
		{
			continue;
		}
		
		// Initialise new RefSkeleton with first mesh.
		
		if (RefSkeleton.GetRawBoneNum() == 0)
		{
			RefSkeleton = SourceMesh->GetRefSkeleton();	// copies the returned reference data, not a reference binding.
			continue;
		}

		// For subsequent meshes, add any missing bones

		for (int32 i=1; i < SourceMesh->GetRefSkeleton().GetRawBoneNum(); ++i)
		{
			FName SourceBoneName = SourceMesh->GetRefSkeleton().GetBoneName(i);
			UE_LOG(LogTemp, Log, TEXT("%i - %s"), i, *SourceBoneName.ToString())
			int32 TargetBoneIndex = RefSkeleton.FindBoneIndex(SourceBoneName);

			// If the source bone is present in the new RefSkeleton, we skip it.

			if (TargetBoneIndex != INDEX_NONE)
			{
				continue;
			}

			// Add the source bone to the RefSkeleton
			
			int32 SourceParentIndex = SourceMesh->GetRefSkeleton().GetParentIndex(i);
			FName SourceParentName = SourceMesh->GetRefSkeleton().GetBoneName(SourceParentIndex);
			int32 TargetParentIndex = RefSkelModifier.FindBoneIndex(SourceParentName);

			if (TargetParentIndex == INDEX_NONE)
			{
				continue;
			}

			FMeshBoneInfo MeshBoneInfo = SourceMesh->GetRefSkeleton().GetRefBoneInfo()[i];
			MeshBoneInfo.ParentIndex = TargetParentIndex;

			// If the bone and parent already exist in refskel, dont add it.
			if (RefSkelModifier.FindBoneIndex(SourceBoneName) != INDEX_NONE)
			{
				UE_LOG(LogTemp, Display, TEXT("Skipping: Joint Name: %s  Parent Index: %i"), *MeshBoneInfo.Name.ToString(), MeshBoneInfo.ParentIndex);
				continue;
			}
			
			RefSkelModifier.Add(MeshBoneInfo, SourceMesh->GetRefSkeleton().GetRefBonePose()[i]);
			UE_LOG(LogTemp, Display, TEXT("Adding: Joint Name: %s  Parent Index: %i"), *MeshBoneInfo.Name.ToString(), MeshBoneInfo.ParentIndex);
		}
	}
}

/**
 * Copies the render data into the Mesh Model (import data), so it can be loaded up at the start of the next session.
 *
 * Without running this the data will not be persistant, and will disappear next session.
 */
void PopulateSKMImportModel(USkeletalMesh* SkeletalMesh, TArray<USkeletalMesh*> SrcMeshes)
{
	FSkeletalMeshModel* skMeshModel = SkeletalMesh->GetImportedModel();
	{
		FSkeletalMeshRenderData* renderData = SkeletalMesh->GetResourceForRendering();
		for (int32 lodIdx = 0; lodIdx < renderData->LODRenderData.Num(); lodIdx++)
		{
			FSkeletalMeshLODModel* skMeshLODModel = new FSkeletalMeshLODModel();
			{
				FSkeletalMeshLODRenderData* mainLODRenderData = &renderData->LODRenderData[lodIdx];

				TArray<uint32> indexBuffer;
				indexBuffer.Reserve(mainLODRenderData->MultiSizeIndexContainer.GetIndexBuffer()->Num());
				for (int32 i = 0; i < mainLODRenderData->MultiSizeIndexContainer.GetIndexBuffer()->Num(); i++)
				{
					indexBuffer.Add(mainLODRenderData->MultiSizeIndexContainer.GetIndexBuffer()->Get(i));
				}

				// On reload, FSkeletalMeshLODRenderData::BuildFromLODModel rebuilds the render data
				// from these LODModel sections (specifically from each section's SoftVertices and the
				// per-section flags). Anything we fail to copy here is lost on reload — observable as
				// "rendered data doesn't match the data that was merged" once the editor restarts.
				// Keep this loop a faithful render-section -> LODModel-section mirror.
				const bool bRenderHasVertexColors =
					mainLODRenderData->StaticVertexBuffers.ColorVertexBuffer.GetNumVertices() > 0;

				TArray<FSkelMeshSection> sections;
				sections.Reserve(mainLODRenderData->RenderSections.Num());
				for (int32 i = 0; i < mainLODRenderData->RenderSections.Num(); i++)
				{
					FSkelMeshRenderSection& renderSection = mainLODRenderData->RenderSections[i];
					FSkelMeshSection section;
					section.BaseIndex = renderSection.BaseIndex;
					section.BaseVertexIndex = renderSection.BaseVertexIndex;
					section.bCastShadow = renderSection.bCastShadow;
					section.bDisabled = renderSection.bDisabled;
					section.bVisibleInRayTracing = renderSection.bVisibleInRayTracing;
					section.BoneMap = renderSection.BoneMap;
					section.bRecomputeTangent = renderSection.bRecomputeTangent;
					section.RecomputeTangentsVertexMaskChannel = renderSection.RecomputeTangentsVertexMaskChannel;
					section.bSelected = false;
					section.ClothingData = renderSection.ClothingData;
					section.ClothMappingDataLODs = renderSection.ClothMappingDataLODs;
					section.CorrespondClothAssetIndex = renderSection.CorrespondClothAssetIndex;
					section.GenerateUpToLodIndex = -1;
					section.MaterialIndex = renderSection.MaterialIndex;
					// OriginalDataSectionIndex must match this section's position so SyncronizeUserSectionsDataArray
					// (called by USkeletalMesh::BuildLODModel's legacy branch) can pair sections with their
					// FSkelMeshSourceSectionUserData entries. INDEX_NONE here would orphan the section's user data.
					section.OriginalDataSectionIndex = i;

					//FSkeletalMeshMerge doesn't set the MaxBoneInfluences field correctly.
					//section.MaxBoneInfluences = renderSection.MaxBoneInfluences;
					section.MaxBoneInfluences = mainLODRenderData->GetSkinWeightVertexBuffer()->GetMaxBoneInfluences();
					// Preserve 16-bit bone index flag — without this, BuildFromLODModel's
					// DoSectionsUse16BitBoneIndex() returns false and the rebuilt skin weight buffer
					// silently truncates to 8-bit indices.
					section.bUse16BitBoneIndex = mainLODRenderData->GetSkinWeightVertexBuffer()->Use16BitBoneIndex();

					section.NumTriangles = renderSection.NumTriangles;
					section.NumVertices = renderSection.NumVertices;

					TArray<FSoftSkinVertex>& dstVertices{ section.SoftVertices };
					for (auto vertexIndex = renderSection.BaseVertexIndex; vertexIndex < renderSection.BaseVertexIndex + renderSection.GetNumVertices(); ++vertexIndex)
					{
						dstVertices.Emplace();
						auto& dstVertex = dstVertices.Last();

						dstVertex.Position = mainLODRenderData->StaticVertexBuffers.PositionVertexBuffer.VertexPosition(vertexIndex);
						dstVertex.TangentX = mainLODRenderData->StaticVertexBuffers.StaticMeshVertexBuffer.VertexTangentX(vertexIndex);
						dstVertex.TangentY = mainLODRenderData->StaticVertexBuffers.StaticMeshVertexBuffer.VertexTangentY(vertexIndex);
						dstVertex.TangentZ = mainLODRenderData->StaticVertexBuffers.StaticMeshVertexBuffer.VertexTangentZ(vertexIndex);
						FMemory::Memzero(dstVertex.UVs);
						for (uint32 j = 0; j < mainLODRenderData->StaticVertexBuffers.StaticMeshVertexBuffer.GetNumTexCoords(); j++)
						{
							dstVertex.UVs[j] = mainLODRenderData->StaticVertexBuffers.StaticMeshVertexBuffer.GetVertexUV(vertexIndex, j);
						}
						// Read the actual vertex colour when the colour buffer is populated. Hardcoding
						// FColor::White here previously caused vertex colours to be lost on reload because
						// BuildFromLODModel reseeds ColorVertexBuffer from these SoftVertices on PostLoad.
						dstVertex.Color = bRenderHasVertexColors
							? mainLODRenderData->StaticVertexBuffers.ColorVertexBuffer.VertexColor(vertexIndex)
							: FColor::White;
						
						FMemory::Memzero(dstVertex.InfluenceBones);
						FMemory::Memzero(dstVertex.InfluenceWeights);

						const auto& SrcSkinWeights{ mainLODRenderData->GetSkinWeightVertexBuffer()->GetVertexSkinWeights(vertexIndex) };

						for (uint32 l = 0; l < MAX_TOTAL_INFLUENCES; ++l)
						{
							dstVertex.InfluenceBones[l] = SrcSkinWeights.InfluenceBones[l];
							dstVertex.InfluenceWeights[l] = SrcSkinWeights.InfluenceWeights[l];
						}
#if (false)
						//overlapping vertices. This code IS working, but FSkeletalMeshMerge doesn't copy this data currently, because 
						//FDuplicatedVerticesBuffer::bHasOverlappingVertices is not serialized and therefore _always_ false.
						//In addition, FSkeletalMeshMerge has TWO additional bugs in that regard: It reads uninitialized data, and does not set the Length field in FIndexLengthPair.
						//
						//I decided against modifying the engine here, because we _currently_ do not use the OverlappingVertices data anyhow.
						//
						//If you feel inclined to fix FSkeletalMeshMerge's behaviour, here are some tips:
						//
						//instead of       *((uint32*)(VertData + i * sizeof(uint32))) += CurrentBaseVertexIndex - MergeSectionInfo.Section->BaseVertexIndex;
						//rather write     *((uint32*)(VertData + i * sizeof(uint32))) = *((uint32*)(SrcVertData + (i-StartIndex) * sizeof(uint32))) + CurrentBaseVertexIndex - MergeSectionInfo.Section->BaseVertexIndex;
						//where            const uint8* const SrcVertData = const_cast<FSkelMeshRenderSection *>(MergeSectionInfo.Section)->DuplicatedVerticesBuffer.DupVertData.GetDataPointer();
						//and instead of   ((FIndexLengthPair*)(IndexData + i * sizeof(FIndexLengthPair)))->Index += StartIndex;
						//better use       ((FIndexLengthPair*)(IndexData + i * sizeof(FIndexLengthPair)))->Index = ((FIndexLengthPair*)(SrcIndexData + (i - StartVertex) * sizeof(FIndexLengthPair)))->Index + StartIndex;
						//and              ((FIndexLengthPair*)(IndexData + i * sizeof(FIndexLengthPair)))->Length = ((FIndexLengthPair*)(SrcIndexData + (i - StartVertex) * sizeof(FIndexLengthPair)))->Length;
						//where            const uint8* const SrcIndexData = const_cast<FSkelMeshRenderSection *>(MergeSectionInfo.Section)->DuplicatedVerticesBuffer.DupVertIndexData.GetDataPointer();
						if (false)
						// if (renderSection.DuplicatedVerticesBuffer.bHasOverlappingVertices)
						{
							const auto vertexInSection{ dstVertices.Num() - 1 };
							const auto dupVertIndexStride{ renderSection.DuplicatedVerticesBuffer.DupVertIndexData.GetStride() };
							const auto * const dupVertIndexPtr{ renderSection.DuplicatedVerticesBuffer.DupVertIndexData.GetDataPointer() };

							auto indexAndCount{ reinterpret_cast<const FIndexLengthPair * const>(dupVertIndexPtr + vertexInSection * dupVertIndexStride) };
							for (uint32 m = 0; m < indexAndCount->Length; ++m)
							{
								const auto dupVertStride{ renderSection.DuplicatedVerticesBuffer.DupVertData.GetStride() };
								const auto dupVertPtr{ renderSection.DuplicatedVerticesBuffer.DupVertData.GetDataPointer() };
								section.OverlappingVertices.FindOrAdd(vertexInSection).Add(*reinterpret_cast<const uint32 * const>(dupVertPtr + (indexAndCount->Index + m) *dupVertStride));
							}
						}
#endif
					}
					sections.Add(section);
				}

				//------------------------------------
				skMeshLODModel->ActiveBoneIndices = mainLODRenderData->ActiveBoneIndices;
				skMeshLODModel->IndexBuffer = indexBuffer;
				skMeshLODModel->MaxImportVertex = mainLODRenderData->GetNumVertices();
				//skMeshLODModel->MeshToImportVertexMap = ;
				skMeshLODModel->NumTexCoords = mainLODRenderData->GetNumTexCoords();
				skMeshLODModel->NumVertices = mainLODRenderData->GetNumVertices();
				//skMeshLODModel->RawPointIndices = ;
				//skMeshLODModel->RawSkeletalMeshBulkData = ;
				skMeshLODModel->RequiredBones = mainLODRenderData->RequiredBones;
				skMeshLODModel->Sections = sections;

				TMap<FName, FImportedSkinWeightProfileData> mergedImportedSkinWeightProfile;
				for (auto& meshToMerge : SrcMeshes)
				{
					mergedImportedSkinWeightProfile.Append(meshToMerge->GetImportedModel()->LODModels[lodIdx].SkinWeightProfiles);
				}
				for (const FSkinWeightProfileInfo& profile : SkeletalMesh->GetSkinWeightProfiles())
				{
					skMeshLODModel->SkinWeightProfiles.Add(profile.Name, *mergedImportedSkinWeightProfile.Find(profile.Name));
				}
			}
			skMeshModel->LODModels.Add(skMeshLODModel);
		}
	}
}

#if (ENGINE_MINOR_VERSION > 6)
/**
 * 5.7+: Populates FSkeletalMeshSourceModel[LODIndex] (mesh description) from its LOD render data,
 * one-to-one:
 *   Geometry       — positions, tangents, normals, UVs (all channels), vertex colours
 *   Skeleton       — every bone from RefSkeleton: name, parent index, ref-pose transform
 *   Weights        — per-vertex bone indices + weights, remapped from section-local to
 *                    global RefSkeleton indices via each section's BoneMap
 *   Material slots — one polygon group per render section; slot name mirrors GetMaterials()
 *   Morph targets  — per-vertex position/normal deltas as mesh-description attributes so they
 *                    survive any render-data rebuild from the source model.
 *
 * 5.3 has no equivalent: its FSkeletalMeshAttributes has no morph-attribute API, and calling
 * USkeletalMesh::CommitMeshDescription would write FSkeletalMeshImportData (via
 * SetLODImportedDataVersions(Latest) + SetUseLegacyMeshDerivedDataKey(false)) — that makes import
 * data the authoritative source on next rebuild, which reorders vertices through the FBX-import
 * path and detaches UMorphTarget::SourceIdx values from their vertices. So on 5.3 we skip this
 * entirely and let PopulateSKMImportModel()'s legacy FSkeletalMeshLODModel remain the source.
 */
void PopulateSourceModelFromRenderData(
	USkeletalMesh*                       MergeMesh,
	const FSkeletalMeshLODRenderData&    LODData,
	int32                                LODIndex)
{
	if (!MergeMesh)
		return;

	if (MergeMesh->GetNumSourceModels() <= LODIndex)
		MergeMesh->SetNumSourceModels(LODIndex + 1);

	FSkeletalMeshSourceModel& SourceModel = MergeMesh->GetSourceModel(LODIndex);
	FMeshDescription* MeshDescPtr = SourceModel.CreateMeshDescription();
	if (!MeshDescPtr)
	{
		UE_LOG(LogTemp, Warning, TEXT("PopulateSourceModelFromRenderData: failed to create mesh description for LOD %d."), LODIndex);
		return;
	}
	FMeshDescription& MeshDescRef = *MeshDescPtr;
	FMeshDescription* MeshDesc = MeshDescPtr;

	FSkeletalMeshAttributes Attrs(MeshDescRef);
	Attrs.Register();

	// ---- Skeleton ----
	{
		const FReferenceSkeleton& RefSkel = MergeMesh->GetRefSkeleton();
		const int32 NumBones = RefSkel.GetRawBoneNum();
		Attrs.ReserveNewBones(NumBones);
		auto BoneNames   = Attrs.GetBoneNames();
		auto BoneParents = Attrs.GetBoneParentIndices();
		auto BonePoses   = Attrs.GetBonePoses();
		for (int32 b = 0; b < NumBones; ++b)
		{
			FBoneID BID      = Attrs.CreateBone();
			BoneNames[BID]   = RefSkel.GetBoneName(b);
			BoneParents[BID] = RefSkel.GetParentIndex(b);
			BonePoses[BID]   = RefSkel.GetRefBonePose()[b];
		}
	}

	// ---- Index buffer ----
	const int32 NumIndices = LODData.MultiSizeIndexContainer.GetIndexBuffer()->Num();
	TArray<uint32> IndexBuffer;
	IndexBuffer.Reserve(NumIndices);
	for (int32 i = 0; i < NumIndices; ++i)
		IndexBuffer.Add(LODData.MultiSizeIndexContainer.GetIndexBuffer()->Get(i));

	// ---- Vertices + vertex instances ----
	// One FVertexID + one FVertexInstanceID per render vertex in render order so that
	// FVertexID(N) == render vertex N — keeps morph target SourceIdx values valid.
	const uint32 NumVerts     = LODData.StaticVertexBuffers.PositionVertexBuffer.GetNumVertices();
	const uint32 NumTexCoords = LODData.StaticVertexBuffers.StaticMeshVertexBuffer.GetNumTexCoords();
	const uint32 NumColors    = LODData.StaticVertexBuffers.ColorVertexBuffer.GetNumVertices();
	const bool   bHasColors   = (NumColors > 0);

	MeshDesc->ReserveNewVertices(NumVerts);
	MeshDesc->ReserveNewVertexInstances(NumVerts);

	auto VertPositions   = Attrs.GetVertexPositions();
	auto VITangents      = Attrs.GetVertexInstanceTangents();
	auto VIBinormalSigns = Attrs.GetVertexInstanceBinormalSigns();
	auto VINormals       = Attrs.GetVertexInstanceNormals();
	auto VIColors        = Attrs.GetVertexInstanceColors();
	auto VIUVs           = Attrs.GetVertexInstanceUVs();
	VIUVs.SetNumChannels(NumTexCoords);

	FSkinWeightsVertexAttributesRef SkinWeightsAttr = Attrs.GetVertexSkinWeights();

	// Build vertex-to-section map so each vertex's section-local bone indices can be
	// remapped to global RefSkeleton indices via that section's BoneMap.
	const int32 NumSections = LODData.RenderSections.Num();
	TArray<int32> VertexToSection;
	VertexToSection.SetNumZeroed(NumVerts);
	for (int32 s = 0; s < NumSections; ++s)
	{
		const FSkelMeshRenderSection& Sec = LODData.RenderSections[s];
		for (uint32 v = 0; v < Sec.NumVertices; ++v)
		{
			const uint32 GlobalV = Sec.BaseVertexIndex + v;
			if (VertexToSection.IsValidIndex((int32)GlobalV))
				VertexToSection[GlobalV] = s;
		}
	}

	TArray<FVertexID>         VertIDs;  VertIDs.SetNum(NumVerts);
	TArray<FVertexInstanceID> VIIDs;    VIIDs.SetNum(NumVerts);

	for (uint32 i = 0; i < NumVerts; ++i)
	{
		// Geometry
		VertIDs[i] = MeshDesc->CreateVertex();
		VertPositions[VertIDs[i]] = LODData.StaticVertexBuffers.PositionVertexBuffer.VertexPosition(i);

		VIIDs[i] = MeshDesc->CreateVertexInstance(VertIDs[i]);

		const FVector4f TangentZ  = LODData.StaticVertexBuffers.StaticMeshVertexBuffer.VertexTangentZ(i);
		VITangents[VIIDs[i]]      = FVector3f(LODData.StaticVertexBuffers.StaticMeshVertexBuffer.VertexTangentX(i));
		VINormals[VIIDs[i]]       = FVector3f(TangentZ.X, TangentZ.Y, TangentZ.Z);
		VIBinormalSigns[VIIDs[i]] = TangentZ.W < 0.f ? -1.f : 1.f;

		for (uint32 UVIdx = 0; UVIdx < NumTexCoords; ++UVIdx)
		{
			VIUVs.Set(VIIDs[i], UVIdx,
				FVector2f(LODData.StaticVertexBuffers.StaticMeshVertexBuffer.GetVertexUV(i, UVIdx)));
		}

		// Vertex colours — read from colour buffer when present, otherwise default to white
		if (bHasColors && i < NumColors)
		{
			const FColor& C = LODData.StaticVertexBuffers.ColorVertexBuffer.VertexColor(i);
			VIColors[VIIDs[i]] = FVector4f(C.R / 255.f, C.G / 255.f, C.B / 255.f, C.A / 255.f);
		}
		else
		{
			VIColors[VIIDs[i]] = FVector4f(1.f, 1.f, 1.f, 1.f);
		}

		// Weights — render data stores section-local bone indices; remap to global RefSkeleton indices
		const auto& SrcWeights = LODData.GetSkinWeightVertexBuffer()->GetVertexSkinWeights(i);
		const TArray<FBoneIndexType>& BoneMap = LODData.RenderSections[VertexToSection[i]].BoneMap;
		TArray<UE::AnimationCore::FBoneWeight> BoneWeights;
		for (uint32 Inf = 0; Inf < MAX_TOTAL_INFLUENCES; ++Inf)
		{
			if (SrcWeights.InfluenceWeights[Inf] > 0)
			{
				const FBoneIndexType LocalIdx  = SrcWeights.InfluenceBones[Inf];
				const FBoneIndexType GlobalIdx = BoneMap.IsValidIndex(LocalIdx) ? BoneMap[LocalIdx] : LocalIdx;
				BoneWeights.Add(UE::AnimationCore::FBoneWeight(GlobalIdx, SrcWeights.InfluenceWeights[Inf]));
			}
		}
		SkinWeightsAttr.Set(VertIDs[i], BoneWeights);
	}

	// ---- Material slots — one polygon group per render section ----
	MeshDesc->ReserveNewPolygonGroups(NumSections);
	TArray<FPolygonGroupID> PGIDs;
	PGIDs.SetNum(NumSections);
	auto SlotNames = Attrs.GetPolygonGroupMaterialSlotNames();
	for (int32 s = 0; s < NumSections; ++s)
	{
		FPolygonGroupID PGID = MeshDesc->CreatePolygonGroup();
		PGIDs[s]             = PGID;
		const int32 MatIdx   = LODData.RenderSections[s].MaterialIndex;
		if (MergeMesh->GetMaterials().IsValidIndex(MatIdx))
			SlotNames[PGID] = MergeMesh->GetMaterials()[MatIdx].MaterialSlotName;
	}

	// ---- Triangles ----
	const uint32 TotalTris = (uint32)IndexBuffer.Num() / 3;
	MeshDesc->ReserveNewTriangles(TotalTris);
	MeshDesc->ReserveNewPolygons(TotalTris);

	for (int32 s = 0; s < NumSections; ++s)
	{
		const FSkelMeshRenderSection& Sec = LODData.RenderSections[s];
		for (uint32 t = 0; t < Sec.NumTriangles; ++t)
		{
			const uint32 Base = Sec.BaseIndex + t * 3;
			const TArray<FVertexInstanceID> TriVIs = {
				VIIDs[IndexBuffer[Base + 0]],
				VIIDs[IndexBuffer[Base + 1]],
				VIIDs[IndexBuffer[Base + 2]]
			};
			MeshDesc->CreatePolygon(PGIDs[s], TriVIs);
		}
	}

	// ---- Morph targets ----
	// Morph deltas live on the UMorphTarget sub-objects of the mesh and persist
	// independently of the mesh description (saved as USkeletalMesh sub-objects).
	// We deliberately do NOT register morph attributes on the mesh description here.
	//
	// Why: when both the LODModel AND the mesh description carry morph data, the
	// engine has two sources of truth for the same morph and on reload it can
	// reconcile them by rebuilding UMorphTarget deltas from the mesh description's
	// morph attributes — using FVertexID-based indexing that doesn't match the
	// merged-render-buffer SourceIdx values our merge produces. The visible result
	// is geometry that re-loads as an entirely different character.
	//
	// Leaving morph data only on the UMorphTargets keeps a single source of truth.

	// false = do not trigger a render-data rebuild; morph targets already on the mesh are preserved
	SourceModel.CommitMeshDescription(false);
}
#endif


void SetupMorphTargets(TArray<USkeletalMesh*> SKMSources)
{
	// To add a Morph Target to a USkeletonMesh
	// RegisterMorphTarget(UMorphTarget* MorphTarget, bool bInvalidateRenderData)

	for (int32 i = 0; i < SKMSources.Num(); i++)
	{
		USkeletalMesh* SourceSKM{ SKMSources[i] };

		TArray<TObjectPtr<UMorphTarget>> MorphTargets = SourceSKM->GetMorphTargets();

		for (int32 MTIndex = 0; MTIndex < MorphTargets.Num(); MTIndex++)
		{
			auto MTName = MorphTargets[MTIndex]->GetName();
			auto MorphLODs = MorphTargets[MTIndex]->GetMorphLODModels();
			
			UE_LOG(LogTemp, Warning, TEXT("Morph Target Name: %s -- Vertex Count: %d"), *MTName, MorphLODs[0].NumVertices);

			if (MorphLODs.Num() == 0)
			{
				continue;
			}
			else if (MorphLODs.Num() > 1)
			{
				UE_LOG(LogTemp, Error, TEXT("Current SK design only takes into account LOD 0, other lods are ignored."));
			}

			FMorphTargetLODModel MTLOD = MorphLODs[0];
		}
		
	}
}

using VertexDataType = TGPUSkinVertexFloat16Uvs<1>;


/**
* Merge a bonemap with an existing bonemap and keep track of remapping
* (a bonemap is a list of indices of bones in the USkeletalMesh::RefSkeleton array)
* @param MergedBoneMap - out merged bonemap
* @param BoneMapToMergedBoneMap - out of mapping from original bonemap to new merged bonemap 
* @param BoneMap - input bonemap to merge
*/
void MergeBoneMap( TArray<FBoneIndexType>& MergedBoneMap, TArray<FBoneIndexType>& BoneMapToMergedBoneMap, const TArray<FBoneIndexType>& BoneMap )
{
	BoneMapToMergedBoneMap.AddUninitialized( BoneMap.Num() );
	for( int32 IdxB=0; IdxB < BoneMap.Num(); IdxB++ )
	{
		BoneMapToMergedBoneMap[IdxB] = MergedBoneMap.AddUnique( BoneMap[IdxB] );
	}
}


/**
 * Updates the Skeleton joint of an attachment, by offsetting it.
 *
 * Note: The reason most data is converted to Matrices, is they are easier to work with as transforms
 * Add location data after the rotation, which can result in very perculiar results.
 * 
 * @param InSourceMesh Attachment Part
 
 * @param MorphTargetOffsets Offset transforms for each attachment type.
 */
void ApplySkeletonAttachmentOffset(USkeletalMesh* InSourceMesh, TMap<FString, FTransform> MorphTargetOffsets)
{
	TMap<FString, FString> AttachmentCodes = {
		{"AttachmentBack","Attachment Back"},
		{"AttachmentShoulderLeft", "Attachment Shoulder Left"},
		{"AttachmentShoulderRight","Attachment Shoulder Right"},		
		{"AttachmentElbowLeft", "Attachment Elbow Left"},
		{"AttachmentElbowRight","Attachment Elbow Right"},
		{"AttachmentHipsFront","Attachment Hips Front"},
		{"AttachmentHipsBack","Attachment Hips Back"},
		{"AttachmentHipsLeft","Attachment Hips Left"},
		{"AttachmentHipsRight","Attachment Hips Right"},
		{"AttachmentKneeLeft","Attachment Knee Left"},
		{"AttachmentKneeRight","Attachment Knee Right"}
	};

	TMap<FString, FVector> ConversionMultiplier = {
		{"AttachmentBack",FVector(1,1,-1)},
		{"AttachmentShoulderLeft",FVector(1,1,1)},
		{"AttachmentShoulderRight",FVector(-1,-1,1)},		
		{"AttachmentHipsFront",FVector(1,1,1)},
		{"AttachmentElbowLeft",FVector(1.0,1.0,-1.0)},
		{"AttachmentElbowRight",FVector(1,-1,1)},
		{"AttachmentHipsBack",FVector(1,1,1)},
		{"AttachmentHipsLeft",FVector(1,1,1)},
		{"AttachmentHipsRight",FVector(1,1,1)},
		{"AttachmentKneeLeft",FVector(-1,1,-1)},
		{"AttachmentKneeRight",FVector(1,1,-1)}
	};
	
	const TArray<USkeletalMeshSocket*>& SocketList = InSourceMesh->GetSkeleton()->Sockets;

	FReferenceSkeletonModifier RefSkelModifier(InSourceMesh->GetRefSkeleton(), InSourceMesh->Skeleton);
	
	for (const TObjectPtr<USkeletalMeshSocket>& AttachSocket : SocketList)
	{
		FString AttachName = AttachSocket->SocketName.ToString();

		if (!AttachmentCodes.Contains(AttachName))
		{
			continue;
		}
		
		FName BoneName = AttachSocket->BoneName;
		int32 BoneIndex = InSourceMesh->GetRefSkeleton().FindBoneIndex(BoneName);
		// Gets the Offset transform for the part for the morph target.
		FTransform OffsetTrans = MorphTargetOffsets[AttachmentCodes[AttachName]];
		// The transform conversion, this is required due to the space going from
		// Local Unity bone rotation to Unreal.
		FVector ConversionVector = ConversionMultiplier[AttachName];
		
		FVector BoneOffset = OffsetTrans.GetLocation() * ConversionVector;
		FTransform BoneOffsetTrans;
		BoneOffsetTrans.SetLocation(BoneOffset);
		FMatrix BoneOffsetMtx = BoneOffsetTrans.ToMatrixNoScale();
		
		FTransform LocalBoneTransform = InSourceMesh->GetRefSkeleton().GetRefBonePose()[BoneIndex];
		FMatrix LocalMtx = LocalBoneTransform.ToMatrixNoScale();

		// Offsets the position of the Bone by the offset amount from the morph target offset dictionary.
		BoneOffsetMtx = BoneOffsetMtx * LocalMtx;
		
		// Converts the Matrix into a transform.
		LocalBoneTransform = FTransform::Identity;
		LocalBoneTransform.SetFromMatrix(BoneOffsetMtx);

		RefSkelModifier.UpdateRefPoseTransform(BoneIndex, LocalBoneTransform);
	}
}


/**
 * Bakes all blendshape data onto the vertex provided 
 * 
 * @param InSourceMesh 
 * @param VertexIndex Index position of the blendshape delta that will be read 
 * @param OutVertex Vertex Data that will have the offset applied to it
 * @param Weight Blendshape names and there associated weight's that will be applied. 
 */
void ApplyMorphTarget(const USkeletalMesh* InSourceMesh, uint32 VertexIndex, VertexDataType& OutVertex, TMap<FString,float> MorphWeights)
{
	if (MorphWeights.IsEmpty())
	{
		return;
	}

	TMap<FName, int32> MorphIndexMap = InSourceMesh->GetMorphTargetIndexMap();
	
	for (auto WeightEntry : MorphWeights)
	{
		if (WeightEntry.Value == 0.f)
		{
			continue;
		}
		
		FName MorphTargetName = FName(WeightEntry.Key);
	
		if (MorphIndexMap.IsEmpty() || !MorphIndexMap.Find(MorphTargetName))
		{
			UE_LOG(LogTemp,Warning, TEXT("[%s] Morph Target not found: %s"), *InSourceMesh->GetName(), *MorphTargetName.ToString());
			continue;
		}

		int32 MTIndex = MorphIndexMap[MorphTargetName];
		
		TArray<TObjectPtr<UMorphTarget>> MorphTargets = InSourceMesh->GetMorphTargets();
		
		auto MTName = MorphTargets[MTIndex]->GetName();
		auto MorphLODs = MorphTargets[MTIndex]->GetMorphLODModels();
			
		UE_LOG(LogTemp, Warning, TEXT("Morph Target Name: %s -- Vertex Count: %d"), *MTName, MorphLODs[0].NumVertices);

		if (MorphLODs.Num() == 0)
		{
			UE_LOG(LogTemp, Warning, TEXT("No Morph LODs found."));
			continue;
		}
		else if (MorphLODs.Num() > 1)
		{
			UE_LOG(LogTemp, Warning, TEXT("Current SK design only takes into account LOD 0, other lods are ignored."));
		}

		FMorphTargetLODModel MTLOD = MorphLODs[0];

		for (auto VertMorph : MTLOD.Vertices)
		{
			if (VertMorph.SourceIdx == VertexIndex)
			{
				OutVertex.Position += VertMorph.PositionDelta * WeightEntry.Value;
				break;		
			}
		}		
	}
}

bool IsPartAttachment(FString PartName)
{
	if (PartName.IsEmpty())
	{
		return false;
	}

	TArray<FString> AttachmentNames = {
		"22AHED",
		"23AFAC",
		"24ABAC",
		"29ASHL", "30ASHR",		
		"31AEBL", "32AEBR",
		"25AHPF",
		"26AHPB",
		"27AHPL", "28AHPR",
		"33AKNL", "34AKNR"
	};

	for (auto AttachCode : AttachmentNames)
	{
		if (PartName.Contains(AttachCode))
		{
			return true;
		}
	}
	return false;
}


/**
 * Copies Morph Targets from one SKM to another.
 *
 * VertexOffset is required to make sure that the merged SKM's have the vertex index aligned correctly.
 * 
 * @param SourceMesh The Mesh that will have the MorphTargets that will be copied.
 * @param OutMesh Will have new Morph Targets added to it
 * @param CurrentBaseVertexIndex where this section's verts start in merged buffer
 * @param SectionBaseVertexIndex Section->BaseVertexIndex from source mesh
 * @param SectionNumVertices Section->NumVertices
 * @param IgnoreNames Names of Morph Targets that will not get added
 */
void GetMorphTargets( const USkeletalMesh* SourceMesh, USkeletalMesh* OutMesh, int32 CurrentBaseVertexIndex, uint32 SectionBaseVertexIndex, uint32 SectionNumVertices, const TArray<FString> IgnoreNames)
{
    if (SourceMesh->MorphTargets.IsEmpty())
    {
        return;
    }

    const uint32 SectionVertStart = SectionBaseVertexIndex;
    const uint32 SectionVertEnd   = (SectionBaseVertexIndex + SectionNumVertices);

    int32 LODIndex = 0;

    auto SourceMorphTargets = SourceMesh->GetMorphTargets();
    for (int MorphIndex = 0; MorphIndex < SourceMorphTargets.Num(); ++MorphIndex)
    {
        UMorphTarget* SourceMorphTarget = SourceMorphTargets[MorphIndex];
        UMorphTarget* ToUpdateMorphTarget = nullptr;

        if (!IgnoreNames.IsEmpty() && IgnoreNames.Contains(SourceMorphTarget->GetName()))
        {
            continue;
        }

        // Check if morph target already exists on the output mesh
        for (UMorphTarget* MorphTarget : OutMesh->GetMorphTargets())
        {
            if (MorphTarget->GetName() == SourceMorphTarget->GetName())
            {
                ToUpdateMorphTarget = MorphTarget;
                break;
            }
        }

        if (!ToUpdateMorphTarget)
        {
            ToUpdateMorphTarget = NewObject<UMorphTarget>(
                OutMesh->GetOuter(), FName(SourceMorphTarget->GetName()));
            check(ToUpdateMorphTarget);
            ToUpdateMorphTarget->BaseSkelMesh = OutMesh;
            OutMesh->GetMorphTargets().Add(ToUpdateMorphTarget);
        }

        FSkeletalMeshLODModel& LODModel = OutMesh->GetImportedModel()->LODModels[0];

        int32 DeltaNum = -1;
        const FMorphTargetDelta* SrcDeltas = SourceMorphTarget->GetMorphTargetDelta(LODIndex, DeltaNum);

        if (DeltaNum <= 0)
        {
            continue;
        }

        // Only include deltas that belong to this section's vertex range,
        // and remap each one precisely using the per-vertex formula:
        //   mergedIdx = CurrentBaseVertexIndex + (SourceIdx - SectionBaseVertexIndex)
        TArray<FMorphTargetDelta> MorphDeltas;
        for (int32 i = 0; i < DeltaNum; ++i)
        {
            const FMorphTargetDelta& SrcDelta = SrcDeltas[i];
            if (SrcDelta.SourceIdx >= SectionVertStart && SrcDelta.SourceIdx < SectionVertEnd)
            {
                FMorphTargetDelta NewDelta = SrcDelta;
                NewDelta.SourceIdx = (uint32)CurrentBaseVertexIndex + (SrcDelta.SourceIdx - SectionVertStart);
                MorphDeltas.Add(NewDelta);
            }
        }

        if (MorphDeltas.Num() == 0)
        {
            continue;
        }

        // Append to any deltas already registered for this morph target
        // (from previous sections of other meshes)
        int32 ExistingDeltaNum = -1;
        const FMorphTargetDelta* ExistingDeltasPtr = ToUpdateMorphTarget->GetMorphTargetDelta(LODIndex, ExistingDeltaNum);

        if (ExistingDeltaNum > 0)
        {
            TArray<FMorphTargetDelta> ExistingDeltas;
            ExistingDeltas.AddUninitialized(ExistingDeltaNum);
            FMemory::Memcpy(ExistingDeltas.GetData(), ExistingDeltasPtr, sizeof(FMorphTargetDelta) * ExistingDeltaNum);
            ExistingDeltas.Append(MorphDeltas);
            ToUpdateMorphTarget->PopulateDeltas(ExistingDeltas, LODIndex, LODModel.Sections, true);
        }
        else
        {
            ToUpdateMorphTarget->PopulateDeltas(MorphDeltas, LODIndex, LODModel.Sections, true);
        }

        ToUpdateMorphTarget->MarkPackageDirty();
    }
}


void GenerateSectionArray(TArray<FNewSectionInfo>& NewSectionArray, TArray<USkeletalMesh*>& SKMParts, const TArray<FMergeMeshInfo>& SrcMeshInfo)
{
	int LODIndex = 0;
	
	for (int32 MeshIdx=0; MeshIdx < SKMParts.Num(); MeshIdx++)
	{
		USkeletalMesh* SrcMesh = SKMParts[MeshIdx];
		
		FSkeletalMeshRenderData* SrcResource = SrcMesh->GetResourceForRendering();
		FSkeletalMeshLODRenderData& SrcLODData = SrcResource->LODRenderData[LODIndex];
		FSkeletalMeshLODInfo& SrcLODInfo = *(SrcMesh->GetLODInfo(LODIndex));

		// iterate over each section of this LOD
		for ( int32 SectionIdx=0; SectionIdx < SrcLODData.RenderSections.Num(); SectionIdx++)
		{
			int32 MaterialId = -1;

			FSkelMeshRenderSection& Section = SrcLODData.RenderSections[SectionIdx];

			// Convert Chunk.BoneMap from src to dest bone indices
			TArray<FBoneIndexType> DestChunkBoneMap;
			DestChunkBoneMap.Empty();
			DestChunkBoneMap.AddUninitialized(Section.BoneMap.Num());
			for(int32 i=0; i<Section.BoneMap.Num(); i++)
			{
				check(Section.BoneMap[i] < SrcMeshInfo[MeshIdx].SrcToDestRefSkeletonMap.Num());
				DestChunkBoneMap[i] = SrcMeshInfo[MeshIdx].SrcToDestRefSkeletonMap[Section.BoneMap[i]];
			}


			// get the material for this section
			int32 MaterialIndex = Section.MaterialIndex;
			// use the remapping of material indices if there is a valid value
			if(SrcLODInfo.LODMaterialMap.IsValidIndex(SectionIdx) && SrcLODInfo.LODMaterialMap[SectionIdx] != INDEX_NONE && SrcMesh->GetMaterials().Num() > 0)
			{
				MaterialIndex = FMath::Clamp<int32>( SrcLODInfo.LODMaterialMap[SectionIdx],0, SrcMesh->GetMaterials().Num() - 1);
			}

			const FSkeletalMaterial& SkeletalMaterial = SrcMesh->GetMaterials()[MaterialIndex];
			UMaterialInterface* Material = SkeletalMaterial.MaterialInterface;

			// see if there is an existing entry in the array of new sections that matches its material
			// if there is a match then the source section can be added to its list of sections to merge
			int32 FoundIdx = INDEX_NONE;

			// new section entries will be created if the material for the source section was not found
			// or merging it with an existing entry would go over the bone limit for the GPU Skinning
			if ( FoundIdx == INDEX_NONE )
			{
				// create a new section entry
				const FName& MaterialSlotName = FName(SrcMesh->GetName()); // sets the Material Slot's name to be Part name.
				const FMeshUVChannelInfo& UVChannelData = SkeletalMaterial.UVChannelData;
				FNewSectionInfo& NewSectionInfo = *new(NewSectionArray) FNewSectionInfo(Material, MaterialId, MaterialSlotName, UVChannelData, SrcMesh);
				// initialize the merged bonemap to simply use the original chunk bonemap
				NewSectionInfo.MergedBoneMap = DestChunkBoneMap;
				
				// add a new merge section entry
				FMergeSectionInfo& MergeSectionInfo = *new(NewSectionInfo.MergeSections) FMergeSectionInfo(
					SrcMesh,
					&SrcLODData.RenderSections[SectionIdx]);
				// since merged bonemap == chunk.bonemap then remapping is just a pass-through
				MergeSectionInfo.BoneMapToMergedBoneMap.Empty(DestChunkBoneMap.Num());
				for (int32 i=0; i<DestChunkBoneMap.Num(); i++)
				{
					MergeSectionInfo.BoneMapToMergedBoneMap.Add((FBoneIndexType)i);
				}
			}
		}
	}
}

void GenerateSectionArray(TArray<FNewSectionInfo>& NewSectionArray, TArray<USkeletalMesh*>& SKMParts, const TArray<FMergeMeshInfo>& SrcMeshInfo, bool bMergeSlots)
{
	if (!bMergeSlots)
	{
		GenerateSectionArray(NewSectionArray, SKMParts, SrcMeshInfo);
		return;
	}
	
	const int32 MaxGPUSkinBones = FGPUBaseSkinVertexFactory::GetMaxGPUSkinBones();
	int LODIndex = 0;
	NewSectionArray.Empty();

	for (int32 MeshIdx = 0; MeshIdx < SKMParts.Num(); MeshIdx++)
	{
		USkeletalMesh* SrcMesh = SKMParts[MeshIdx];
		if (!SrcMesh) continue;
		
		FSkeletalMeshRenderData* SrcResource = SrcMesh->GetResourceForRendering();
		FSkeletalMeshLODRenderData& SrcLODData = SrcResource->LODRenderData[LODIndex];
		FSkeletalMeshLODInfo& SrcLODInfo = *(SrcMesh->GetLODInfo(LODIndex));

		for (int32 SectionIdx = 0; SectionIdx < SrcLODData.RenderSections.Num(); SectionIdx++)
		{
			FSkelMeshRenderSection& Section = SrcLODData.RenderSections[SectionIdx];

			// Convert BoneMap from src to dest bone indices
			TArray<FBoneIndexType> DestChunkBoneMap;
			DestChunkBoneMap.AddUninitialized(Section.BoneMap.Num());
			for (int32 i = 0; i < Section.BoneMap.Num(); i++)
			{
				check(Section.BoneMap[i] < SrcMeshInfo[MeshIdx].SrcToDestRefSkeletonMap.Num());
				DestChunkBoneMap[i] = SrcMeshInfo[MeshIdx].SrcToDestRefSkeletonMap[Section.BoneMap[i]];
			}

			// Get material for this section (used only when creating the first FNewSectionInfo)
			int32 MaterialIndex = Section.MaterialIndex;
			if (SrcLODInfo.LODMaterialMap.IsValidIndex(SectionIdx) 
				&& SrcLODInfo.LODMaterialMap[SectionIdx] != INDEX_NONE 
				&& SrcMesh->GetMaterials().Num() > 0)
			{
				MaterialIndex = FMath::Clamp<int32>(
					SrcLODInfo.LODMaterialMap[SectionIdx], 0, SrcMesh->GetMaterials().Num() - 1);
			}
			const FSkeletalMaterial& SkeletalMaterial = SrcMesh->GetMaterials()[MaterialIndex];

			// Always try to merge into the single existing entry if one exists
			bool bMerged = false;
			if (NewSectionArray.Num() > 0)
			{
				FNewSectionInfo& ExistingSection = NewSectionArray[0];

				TArray<FBoneIndexType> TempMergedBoneMap(ExistingSection.MergedBoneMap);
				TArray<FBoneIndexType> TempBoneMapToMergedBoneMap;
				MergeBoneMap(TempMergedBoneMap, TempBoneMapToMergedBoneMap, DestChunkBoneMap);

				if (TempMergedBoneMap.Num() <= MaxGPUSkinBones)
				{
					FMergeSectionInfo& MergeSectionInfo = *new(ExistingSection.MergeSections) FMergeSectionInfo(
						SrcMesh,
						&SrcLODData.RenderSections[SectionIdx]);
					MergeSectionInfo.BoneMapToMergedBoneMap = TempBoneMapToMergedBoneMap;
					ExistingSection.MergedBoneMap = TempMergedBoneMap;
					bMerged = true;
				}
			}

			// Only create a new entry if no entry exists yet, or bone limit was exceeded
			if (!bMerged)
			{
				const FName& MaterialSlotName = FName(SrcMesh->GetName());
				const FMeshUVChannelInfo& UVChannelData = SkeletalMaterial.UVChannelData;

				// MaterialId set to 0 for all so they are treated as the same slot
				FNewSectionInfo& NewSectionInfo = *new(NewSectionArray) FNewSectionInfo(
					SkeletalMaterial.MaterialInterface, 0, MaterialSlotName, UVChannelData, SrcMesh);
				NewSectionInfo.MergedBoneMap = DestChunkBoneMap;

				FMergeSectionInfo& MergeSectionInfo = *new(NewSectionInfo.MergeSections) FMergeSectionInfo(
					SrcMesh,
					&SrcLODData.RenderSections[SectionIdx]);
				MergeSectionInfo.BoneMapToMergedBoneMap.Empty(DestChunkBoneMap.Num());
				for (int32 i = 0; i < DestChunkBoneMap.Num(); i++)
				{
					MergeSectionInfo.BoneMapToMergedBoneMap.Add((FBoneIndexType)i);
				}
			}
		}
	}
}

void GenerateMergeRenderData(USkeletalMesh* MergeMesh, TArray<USkeletalMesh*> SKMParts, UMaterialInterface* BaseMaterial, bool bKeepFacialMorphTargets, bool bKeepBodyMorphTargets, const TMap<FString, float>& MorphWeights, USKCharacterPreset* SKPreset, bool bMergeMaterialsSlots)
{
	/** Array of source mesh info structs. */
	TArray<FMergeMeshInfo> SrcMeshInfo;

	/** Store all the new sections that will need to be added*/
	TArray<FNewSectionInfo> NewSectionArray;
	NewSectionArray.Empty();
	
	FReferenceSkeleton NewReferenceSkeleton;
	USkeleton* MergeSkeleton = MergeMesh->GetSkeleton();
	
	// Release the rendering resources.
	MergeMesh->ReleaseResources();
	MergeMesh->ReleaseResourcesFence.Wait();
	
	// Build the reference skeleton and sockets
	BuildReferenceSkeleton(SKMParts, NewReferenceSkeleton, MergeSkeleton);
	MergeMesh->SetRefSkeleton(NewReferenceSkeleton);
	
	BuildSockets(MergeMesh, SKMParts);
	
	// Rebuild inverse ref pose matrices here as some access patterns 
	// may need to access these matrices before FinalizeMesh is called
	// (which would *normally* rebuild the inv ref matrices).
	MergeMesh->GetRefBasesInvMatrix().Empty();
	MergeMesh->CalculateInvRefMatrices();

	// Release any resources the merge mesh might be holding.
	
	FSkeletalMeshRenderData* Resource = MergeMesh->GetResourceForRendering();
	if (Resource)
	{
		Resource->LODRenderData.Empty(1); // keep one as we only need the top most LOD
	}

	MergeMesh->ResetLODInfo();
	MergeMesh->GetMaterials().Empty();


	// -- Create bone mapping

	SrcMeshInfo.Empty();
	SrcMeshInfo.AddZeroed(SKMParts.Num());
	
	for (int32 MeshIdx=0; MeshIdx < SKMParts.Num(); MeshIdx++)
	{
		USkeletalMesh* SrcMesh = SKMParts[MeshIdx];

		if (SrcMesh->GetHasVertexColors())
		{
			MergeMesh->SetHasVertexColors(true);
			MergeMesh->SetVertexColorGuid(FGuid::NewGuid());
		}

		FMergeMeshInfo& MeshInfo = SrcMeshInfo[MeshIdx];
		MeshInfo.SrcToDestRefSkeletonMap.AddUninitialized(SrcMesh->GetRefSkeleton().GetRawBoneNum());

		for (int32 i = 0; i < SrcMesh->GetRefSkeleton().GetRawBoneNum(); i++)
		{
			FName SrcBoneName = SrcMesh->GetRefSkeleton().GetBoneName(i);
			int32 DestBoneIndex = NewReferenceSkeleton.FindBoneIndex(SrcBoneName);

			if (DestBoneIndex == INDEX_NONE)
			{
				// Missing bones shouldn't be possible, but can happen with invalid meshes;
				// map any bone we are missing to the 'root'.

				DestBoneIndex = 0;
			}

			MeshInfo.SrcToDestRefSkeletonMap[i] = DestBoneIndex;
		}
	}


	// -- UV data

	uint32 LODIndex = 0;
	uint32 NumUVSets = 0;
	uint32 MaxBoneInfluences = 0;
	bool bUse16BitBoneIndex = false;

	for (int32 MeshIdx=0; MeshIdx < SKMParts.Num(); MeshIdx++)
	{
		USkeletalMesh* SrcMesh = SKMParts[MeshIdx];

		FSkeletalMeshRenderData* SrcResource = SrcMesh->GetResourceForRendering();

		if (SrcResource->LODRenderData.IsValidIndex(LODIndex))
		{
			NumUVSets = FMath::Max(NumUVSets, SrcResource->LODRenderData[LODIndex].GetNumTexCoords());

			MaxBoneInfluences = FMath::Max(MaxBoneInfluences, SrcResource->LODRenderData[LODIndex].GetVertexBufferMaxBoneInfluences());
			bUse16BitBoneIndex |= SrcResource->LODRenderData[LODIndex].DoesVertexBufferUse16BitBoneIndex();
		}
	}


	// -- process each LOD for the new merged mesh
	
	MergeMesh->AllocateResourceForRendering();

	const FSkeletalMeshLODInfo* LODInfoPtr = MergeMesh->GetLODInfo(LODIndex);
	bool bUseFullPrecisionUVs = LODInfoPtr ? LODInfoPtr->BuildSettings.bUseFullPrecisionUVs : false;
	
	// -- Start of GenerateLODModel
	
	// add the new LOD model entry
	FSkeletalMeshRenderData* MergeResource = MergeMesh->GetResourceForRendering();
	check(MergeResource);

	FSkeletalMeshLODRenderData& MergeLODData = *new FSkeletalMeshLODRenderData;
	MergeResource->LODRenderData.Add(&MergeLODData);
	// add the new LOD info entry
	FSkeletalMeshLODInfo& MergeLODInfo = MergeMesh->AddLODInfo();
	MergeLODInfo.ScreenSize = MergeLODInfo.LODHysteresis = UE_MAX_FLT;

	MergeLODInfo.MorphTargetPositionErrorTolerance = 0.1f; // required for blendshapes to appear on reload
	MergeLODInfo.bAllowCPUAccess = true;// required for blendshapes to appear on reload
	MergeLODInfo.BuildSettings.bRecomputeNormals = false;
	MergeLODInfo.BuildSettings.bRecomputeTangents = false;
	
	// generate an array with info about new sections that need to be created
	const int32 MaxGPUSkinBones = FGPUBaseSkinVertexFactory::GetMaxGPUSkinBones();
	
	GenerateSectionArray(NewSectionArray, SKMParts, SrcMeshInfo, bMergeMaterialsSlots);
	
	// -- back in GenerateLODModel


	// using VertexDataType = TGPUSkinVertexFloat16Uvs<1>;
	
	uint32 MaxIndex = 0;
	// merged vertex buffer
	TArray< VertexDataType > MergedVertexBuffer; // 1 = 1 UV set
	// merged skin weight buffer
	TArray< FSkinWeightInfo > MergedSkinWeightBuffer;
	// merged vertex color buffer
	TArray< FColor > MergedColorBuffer;
	// merged index buffer
	TArray< uint32 > MergedIndexBuffer;

	// the total number of UV sets for this LOD model
	uint32 TotalNumUVs = 0;

	uint32 SourceMaxBoneInfluences = 0;
	bool bSourceUse16BitBoneIndex = false;

	// Vertex Index Offset for each Section
	TArray<TArray<uint32>> SectionVertexOffset;
	
	for ( int32 CreateIdx=0; CreateIdx < NewSectionArray.Num(); CreateIdx++)
	{
		FNewSectionInfo& NewSectionInfo = NewSectionArray[CreateIdx];

		// ActiveBoneIndices contains all the bones used by the verts from all the sections of this LOD model
		// Add the bones used by this new section
		for ( int32 Idx=0; Idx < NewSectionInfo.MergedBoneMap.Num(); Idx++)
		{
			MergeLODData.ActiveBoneIndices.AddUnique( NewSectionInfo.MergedBoneMap[Idx] );
		}
		
		// add the new section entry
		FSkelMeshRenderSection& Section = *new(MergeLODData.RenderSections) FSkelMeshRenderSection;

		// set the new bonemap from the merged sections
		// these are the bones that will be used by this new section
		Section.BoneMap = NewSectionInfo.MergedBoneMap;

		// init vert totals
		Section.NumVertices = 0;

		// keep track of the current base vertex for this section in the merged vertex buffer
		Section.BaseVertexIndex = MergedVertexBuffer.Num();

		// find existing material index
		int32 MatIndex = INDEX_NONE;

		if (MatIndex == INDEX_NONE)
		{
			// Set the Section to use the BaseMaterial
			FSkeletalMaterial SkeletalMaterial(BaseMaterial, true,false, NewSectionInfo.SlotName);
			SkeletalMaterial.UVChannelData = NewSectionInfo.UVChannelData;
			MergeMesh->GetMaterials().Add(SkeletalMaterial);

			Section.MaterialIndex = MergeMesh->GetMaterials().Num()-1;
		}

		// init tri totals
		Section.NumTriangles = 0;
		// keep track of the current base index for section in the merged index buffer
		Section.BaseIndex = MergedIndexBuffer.Num();

		FMeshUVChannelInfo& MergedUVData = MergeMesh->GetMaterials()[Section.MaterialIndex].UVChannelData;

		bool bIsAttachment = IsPartAttachment(NewSectionInfo.SkelMesh->GetName());

		// stores the vertex offset for the current Section
		TArray<uint32> TempVertexOffsets;
		
		// iterate over all sections that need to be merged together
		for ( int32 MergeIdx=0; MergeIdx < NewSectionInfo.MergeSections.Num(); MergeIdx++)
		{
			FMergeSectionInfo& MergeSectionInfo = NewSectionInfo.MergeSections[MergeIdx]; // array of new section to add, as each mesh sould be made up of multiple sections 
			int32 SourceLODIdx = LODIndex;

			// Take the max UV density for each UVChannel between all sections that are being merged.
			const int32 NewSectionMatId = MergeSectionInfo.Section->MaterialIndex;
			if(MergeSectionInfo.SkelMesh->GetMaterials().IsValidIndex(NewSectionMatId))
			{
				const FMeshUVChannelInfo& NewSectionUVData = MergeSectionInfo.SkelMesh->GetMaterials()[NewSectionMatId].UVChannelData;
				for (int32 i = 0; i < MAX_TEXCOORDS; i++)
				{
					const float NewSectionUVDensity = NewSectionUVData.LocalUVDensities[i];
					float& UVDensity = MergedUVData.LocalUVDensities[i];

					UVDensity = FMath::Max(UVDensity, NewSectionUVDensity);
				}
			}

			// get the source skeleton LOD info from this merge entry
			const FSkeletalMeshLODInfo& SrcLODInfo = *(MergeSectionInfo.SkelMesh->GetLODInfo(LODIndex));

			// keep track of the lowest LOD displayfactor and hysteresis
			MergeLODInfo.ScreenSize.Default = FMath::Min<float>(MergeLODInfo.ScreenSize.Default, SrcLODInfo.ScreenSize.Default);
#if WITH_EDITORONLY_DATA
			for(const TPair<FName, float>& PerPlatform : SrcLODInfo.ScreenSize.PerPlatform)
			{
				float* Value = MergeLODInfo.ScreenSize.PerPlatform.Find(PerPlatform.Key);
				if(Value)
				{
					*Value = FMath::Min<float>(PerPlatform.Value, *Value);	
				}
				else
				{
					MergeLODInfo.ScreenSize.PerPlatform.Add(PerPlatform.Key, PerPlatform.Value);
				}
			}
#endif
			MergeLODInfo.BuildSettings.bUseFullPrecisionUVs |= SrcLODInfo.BuildSettings.bUseFullPrecisionUVs;
			MergeLODInfo.BuildSettings.bUseBackwardsCompatibleF16TruncUVs |= SrcLODInfo.BuildSettings.bUseBackwardsCompatibleF16TruncUVs;
			MergeLODInfo.BuildSettings.bUseHighPrecisionTangentBasis |= SrcLODInfo.BuildSettings.bUseHighPrecisionTangentBasis;

			MergeLODInfo.LODHysteresis = FMath::Min<float>(MergeLODInfo.LODHysteresis,SrcLODInfo.LODHysteresis);

			// get the source skeleton LOD model from this merge entry
			const FSkeletalMeshLODRenderData& SrcLODData = MergeSectionInfo.SkelMesh->GetResourceForRendering()->LODRenderData[SourceLODIdx];

			// add required bones from this source model entry to the merge model entry
			for (int32 Idx=0; Idx < SrcLODData.RequiredBones.Num(); Idx++)
			{
				FName SrcLODBoneName = MergeSectionInfo.SkelMesh->GetRefSkeleton().GetBoneName(SrcLODData.RequiredBones[Idx]);
				int32 MergeBoneIndex = NewReferenceSkeleton.FindBoneIndex(SrcLODBoneName);

				if (MergeBoneIndex != INDEX_NONE)
				{
					MergeLODData.RequiredBones.AddUnique(MergeBoneIndex);
				}
			}

			// update vert total
			Section.NumVertices += MergeSectionInfo.Section->NumVertices;

			// update total number of vertices
			const int32 NumTotalVertices = MergeSectionInfo.Section->NumVertices;

			// add the vertices from the original source mesh to the merged vertex buffer
			const int32 MaxVertIdx = FMath::Min<int32>(
				MergeSectionInfo.Section->BaseVertexIndex + NumTotalVertices,
				SrcLODData.StaticVertexBuffers.PositionVertexBuffer.GetNumVertices());

			// The amount of colour vertices that currently exist on the 'source skm lod's section'
			const int32 MaxColorIdx = SrcLODData.StaticVertexBuffers.ColorVertexBuffer.GetNumVertices();

			// update max number of influences
			MaxBoneInfluences = SrcLODData.GetSkinWeightVertexBuffer()->GetMaxBoneInfluences();
			bUse16BitBoneIndex = SrcLODData.GetSkinWeightVertexBuffer()->Use16BitBoneIndex();
			
			SourceMaxBoneInfluences = FMath::Max(SourceMaxBoneInfluences, MaxBoneInfluences);
			bSourceUse16BitBoneIndex |= bUse16BitBoneIndex;

			// update RenderSection number of max influences
			Section.MaxBoneInfluences = MaxBoneInfluences;

			// update total number of TexCoords
			const uint32 LODNumTexCoords = SrcLODData.StaticVertexBuffers.StaticMeshVertexBuffer.GetNumTexCoords();
			if (TotalNumUVs < LODNumTexCoords)
			{
				TotalNumUVs = LODNumTexCoords;
			}

			// keep track of the current base vertex index before adding any new vertices
			// this will be needed to remap the index buffer values to the new range
			const int32 CurrentBaseVertexIndex = MergedVertexBuffer.Num();
			
			for ( int32 VertexIdx=MergeSectionInfo.Section->BaseVertexIndex; VertexIdx < MaxVertIdx; VertexIdx++)
			{
				// add the new vertex
				VertexDataType& DestVert = MergedVertexBuffer[MergedVertexBuffer.AddUninitialized()];
				FSkinWeightInfo& DestWeight = MergedSkinWeightBuffer[MergedSkinWeightBuffer.AddUninitialized()];

				// -- CopyVertexFromSource<VertexDataType>(DestVert, SrcLODData, VertIdx, MergeSectionInfo);
				{
					DestVert.Position = SrcLODData.StaticVertexBuffers.PositionVertexBuffer.VertexPosition(VertexIdx);
					DestVert.TangentX = SrcLODData.StaticVertexBuffers.StaticMeshVertexBuffer.VertexTangentX(VertexIdx);
					DestVert.TangentZ = SrcLODData.StaticVertexBuffers.StaticMeshVertexBuffer.VertexTangentZ(VertexIdx);
					
					ApplyMorphTarget(MergeSectionInfo.SkelMesh, VertexIdx, DestVert, MorphWeights);
					
					// Copy all UVs that are available
					uint32 NumTexCoords = SrcLODData.StaticVertexBuffers.StaticMeshVertexBuffer.GetNumTexCoords();
					const uint32 ValidLoopCount = FMath::Min(VertexDataType::NumTexCoords, NumTexCoords);
					for (uint32 UVIndex=0; UVIndex<ValidLoopCount; UVIndex++)
					{
						FVector2D UVs = FVector2D(SrcLODData.StaticVertexBuffers.StaticMeshVertexBuffer.GetVertexUV_Typed<VertexDataType::StaticMeshVertexUVType>(VertexIdx, UVIndex));
						DestVert.UVs[UVIndex] = FVector2f(UVs);
					}

					// now just fill up zero value if we didn't reach the end
					for (uint32 UVIndex=ValidLoopCount; UVIndex < VertexDataType::NumTexCoords; UVIndex++)
					{
						DestVert.UVs[UVIndex] = FVector2f::ZeroVector;
					}
					// -- end
				}


				DestWeight = SrcLODData.GetSkinWeightVertexBuffer()->GetVertexSkinWeights(VertexIdx);

				// if the mesh uses vertex colors, copy the source color if possible or default to white
				if( MergeMesh->GetHasVertexColors() )
				{
					if( VertexIdx < MaxColorIdx )
					{
						const FColor& SrcColor = SrcLODData.StaticVertexBuffers.ColorVertexBuffer.VertexColor(VertexIdx);
						MergedColorBuffer.Add(SrcColor);
					}
					else
					{
						const FColor ColorWhite(255,255,255);
						MergedColorBuffer.Add(ColorWhite);
					}
				}

				// remap the bone index used by this vertex to match the mergedbonemap
				for ( uint32 Idx=0; Idx < MAX_TOTAL_INFLUENCES; Idx++)
				{
					if (DestWeight.InfluenceWeights[Idx] > 0)
					{
						checkSlow(MergeSectionInfo.BoneMapToMergedBoneMap.IsValidIndex(DestWeight.InfluenceBones[Idx]));
						DestWeight.InfluenceBones[Idx] = (FBoneIndexType)MergeSectionInfo.BoneMapToMergedBoneMap[DestWeight.InfluenceBones[Idx]];
					}
				}
			}

			// update total number of triangles
			Section.NumTriangles += MergeSectionInfo.Section->NumTriangles;

			// add the indices from the original source mesh to the merged index buffer
			const int32 MaxIndexIdx = FMath::Min<int32>(
				MergeSectionInfo.Section->BaseIndex + MergeSectionInfo.Section->NumTriangles * 3,
				SrcLODData.MultiSizeIndexContainer.GetIndexBuffer()->Num()
				);
			for (int32 IndexIdx = MergeSectionInfo.Section->BaseIndex; IndexIdx < MaxIndexIdx; IndexIdx++)
			{
				uint32 SrcIndex = SrcLODData.MultiSizeIndexContainer.GetIndexBuffer()->Get(IndexIdx);

				// add offset to each index to match the new entries in the merged vertex buffer
				checkSlow(SrcIndex >= MergeSectionInfo.Section->BaseVertexIndex);
				uint32 DstIndex = SrcIndex - MergeSectionInfo.Section->BaseVertexIndex + CurrentBaseVertexIndex;
				checkSlow(DstIndex < (uint32)MergedVertexBuffer.Num());
				
				// add the new index to the merged vertex buffer
				MergedIndexBuffer.Add(DstIndex);
				if (MaxIndex < DstIndex)
				{
					MaxIndex = DstIndex;
				}
			}
			
			// Stores the Vertex offset
			TempVertexOffsets.Add(CurrentBaseVertexIndex);
			
			{
                if (MergeSectionInfo.Section->DuplicatedVerticesBuffer.bHasOverlappingVertices)
                {
                    if (Section.DuplicatedVerticesBuffer.bHasOverlappingVertices)
                    {
                        // Merge
                        int32 StartIndex = Section.DuplicatedVerticesBuffer.DupVertData.Num();
                        int32 StartVertex = Section.DuplicatedVerticesBuffer.DupVertIndexData.Num();
                        Section.DuplicatedVerticesBuffer.DupVertData.ResizeBuffer(StartIndex + MergeSectionInfo.Section->DuplicatedVerticesBuffer.DupVertData.Num());
                        Section.DuplicatedVerticesBuffer.DupVertIndexData.ResizeBuffer(Section.NumVertices);
                    
                        uint8* VertData = Section.DuplicatedVerticesBuffer.DupVertData.GetDataPointer();
                        uint8* IndexData = Section.DuplicatedVerticesBuffer.DupVertIndexData.GetDataPointer();
                        for (int32 i = StartIndex; i < Section.DuplicatedVerticesBuffer.DupVertData.Num(); ++i)
                        {
                            *((uint32*)(VertData + i * sizeof(uint32))) += CurrentBaseVertexIndex - MergeSectionInfo.Section->BaseVertexIndex;
                        }
                        for (uint32 i = StartVertex; i < Section.NumVertices; ++i)
                        {
                            ((FIndexLengthPair*)(IndexData + i * sizeof(FIndexLengthPair)))->Index += StartIndex;
                        }
                    }
                    else
                    {
                        Section.DuplicatedVerticesBuffer.DupVertData = MergeSectionInfo.Section->DuplicatedVerticesBuffer.DupVertData;
                        Section.DuplicatedVerticesBuffer.DupVertIndexData = MergeSectionInfo.Section->DuplicatedVerticesBuffer.DupVertIndexData;
                        uint8* VertData = Section.DuplicatedVerticesBuffer.DupVertData.GetDataPointer();
                        for (int32 i = 0; i < Section.DuplicatedVerticesBuffer.DupVertData.Num(); ++i)
                        {
                            *((uint32*)(VertData + i * sizeof(uint32))) += CurrentBaseVertexIndex - MergeSectionInfo.Section->BaseVertexIndex;
                        }
                    }
                    Section.DuplicatedVerticesBuffer.bHasOverlappingVertices = true;
                }
                else
                {
                    Section.DuplicatedVerticesBuffer.DupVertData.ResizeBuffer(1);
                    Section.DuplicatedVerticesBuffer.DupVertIndexData.ResizeBuffer(Section.NumVertices);

                    uint8* VertData = Section.DuplicatedVerticesBuffer.DupVertData.GetDataPointer();
                    uint8* IndexData = Section.DuplicatedVerticesBuffer.DupVertIndexData.GetDataPointer();
                    
                    FMemory::Memzero(IndexData, Section.NumVertices * sizeof(FIndexLengthPair));
                    FMemory::Memzero(VertData, sizeof(uint32));
                }
            }
		}
		
		SectionVertexOffset.Add(TempVertexOffsets);
	}
	
	// The asset will need to be accessed by the CPU
	const bool bNeedsCPUAccess = true;

	// sort required bone array in strictly increasing order
	MergeLODData.RequiredBones.Sort();
	MergeMesh->GetRefSkeleton().EnsureParentsExistAndSort(MergeLODData.ActiveBoneIndices);

	// copy the new vertices and indices to the vertex buffer for the new model
	MergeLODData.StaticVertexBuffers.StaticMeshVertexBuffer.SetUseFullPrecisionUVs(MergeLODInfo.BuildSettings.bUseFullPrecisionUVs);

	MergeLODData.StaticVertexBuffers.PositionVertexBuffer.Init(MergedVertexBuffer.Num(), bNeedsCPUAccess);
	MergeLODData.StaticVertexBuffers.StaticMeshVertexBuffer.Init(MergedVertexBuffer.Num(), TotalNumUVs, bNeedsCPUAccess);

	bool bUseBackwardsCompatibleF16TruncUVS = MergeLODInfo.BuildSettings.bUseBackwardsCompatibleF16TruncUVs;

	for (int i=0; i < MergedVertexBuffer.Num(); i++)
	{
		MergeLODData.StaticVertexBuffers.PositionVertexBuffer.VertexPosition(i) = MergedVertexBuffer[i].Position;
		MergeLODData.StaticVertexBuffers.StaticMeshVertexBuffer.SetVertexTangents(i, MergedVertexBuffer[i].TangentX.ToFVector3f(), MergedVertexBuffer[i].GetTangentY(), MergedVertexBuffer[i].TangentZ.ToFVector3f());
		for (uint32 j=0; j < TotalNumUVs; j++)
		{
			MergeLODData.StaticVertexBuffers.StaticMeshVertexBuffer.SetVertexUV(i,j,MergedVertexBuffer[i].UVs[j], bUseBackwardsCompatibleF16TruncUVS);
		}
	}

	MergeLODData.SkinWeightVertexBuffer.SetMaxBoneInfluences(SourceMaxBoneInfluences);
	MergeLODData.SkinWeightVertexBuffer.SetUse16BitBoneIndex(bSourceUse16BitBoneIndex);
	MergeLODData.SkinWeightVertexBuffer.SetNeedsCPUAccess(bNeedsCPUAccess);

	// copy vertex resource arrays
	MergeLODData.SkinWeightVertexBuffer = MergedSkinWeightBuffer;

	if ( MergeMesh->GetHasVertexColors() )
	{
		MergeLODData.StaticVertexBuffers.ColorVertexBuffer.InitFromColorArray(MergedColorBuffer);
	}

	const uint8 DataTypeSize = (MaxIndex < MAX_uint16) ? sizeof(uint16) : sizeof(uint32);
	MergeLODData.MultiSizeIndexContainer.RebuildIndexBuffer(DataTypeSize, MergedIndexBuffer);
	
	// -- end of GerenateLODModel
	
	// copy settings and bone info from src meshes
	bool bNeedsInit=true;

	for( int32 MeshIdx=0; MeshIdx < SKMParts.Num(); MeshIdx++ )
	{
		USkeletalMesh* SrcMesh = SKMParts[MeshIdx];
		if( SrcMesh )
		{
			if( bNeedsInit )
			{
				// initialize the merged mesh with the first src mesh entry used
				MergeMesh->SetImportedBounds(SrcMesh->GetImportedBounds());
				// only initialize once
				bNeedsInit = false;
			}
			else
			{
				// add bounds
				MergeMesh->SetImportedBounds(MergeMesh->GetImportedBounds() + SrcMesh->GetImportedBounds());
			}
		}
	}
	// Rebuild inverse ref pose matrices.
	MergeMesh->GetRefBasesInvMatrix().Empty();
	MergeMesh->CalculateInvRefMatrices();
	
	// Reinitialize the mesh's render resources.
	MergeMesh->InitResources();
	
	// //We need to have a valid render data to create physic asset
	// MergeMesh->Build();
	
	// Newly generated mesh, that will have the two SKMs merged
	if (!MergeMesh->GetSkeleton())
	{
		MergeMesh->SetSkeleton(MergeSkeleton);
	}
	
	MergeSkeleton->MergeAllBonesToBoneTree(MergeMesh);
	MergeSkeleton->SetPreviewMesh(MergeMesh);
	MergeSkeleton->PostEditChange();
	
	PopulateSKMImportModel(MergeMesh, SKMParts);
	
	// -- Morph Target Merge
	
	MergeMesh->PreEditChange(nullptr);
	
	for ( int32 CreateIdx=0; CreateIdx < NewSectionArray.Num(); CreateIdx++)
	{
		FNewSectionInfo& NewSectionInfo = NewSectionArray[CreateIdx];
		for (int i = 0; i < NewSectionInfo.MergeSections.Num(); ++i)
		{
			FMergeSectionInfo MergeSectionInfo = NewSectionInfo.MergeSections[i];
			
			TArray<FString> IgnoreNames;
			bool bShouldCopyMorphs = true;
			
			if (!bKeepFacialMorphTargets && !bKeepBodyMorphTargets)
			{
				// Remove all Morph Targets
				bShouldCopyMorphs = false;
			}
			if (!bKeepFacialMorphTargets)
			{
				IgnoreNames = {
					"browFrownLeft",
					"eyeBlinkLowerLeft",
					"eyeWideLowerRight",
					"eyeSquintRight",
					"eyeWideUpperRight",
					"eyeWideLowerLeft",
					"eyeBlinkLowerRight",
					"eyeBlinkUpperLeft",
					"noseSneerLeft",
					"eyeBlinkUpperRight",
					"noseSneerRight",
					"browInnerUpRight",
					"browInnerUpLeft",
					"eyeSquintLeft",
					"mouthLeft",
					"jawRight",
					"jawOpen",
					"jawLeft",
					"jawForward",
					"browInnerDownLeft",
					"jawBackward",
					"mouthRight",
					"mouthClose",
					"browRaiseLeft",
					"browOuterUpLeft",
					"browOuterDownLeft",
					"browInnerDownRight",
					"eyeWideUpperLeft",
					"browFrownRight",
					"jawBackward",
					"mouthRight",
					"mouthClose",
					"mouthLeft",
					"jawForward",
					"jawLeft",
					"jawOpen",
					"jawRight",
					"cheekPuffLeft",
					"cheekPuffRight",
					"cheekSquintLeft",
					"eyeLookOutLeft",
					"cheekSquintRight",
					"mouthDimpleLeft",
					"mouthDimpleRight",
					"mouthFrownLeft",
					"eyeLookOutRight",
					"mouthFrownRight",
					"mouthFunnel",
					"eyeLookInRight",
					"mouthLowerDownLeft",
					"mouthLowerDownRight",
					"mouthPressLeft",
					"mouthPressRight",
					"mouthPucker",
					"eyeLookUpLeft",
					"mouthRollLower",
					"browOuterDownRight",
					"mouthRollOutLower",
					"mouthRollOutUpper",
					"mouthRollUpper",
					"mouthShrugLower",
					"mouthShrugUpper",
					"mouthSmileLeft",
					"mouthSmileRight",
					"mouthStretchLeft",
					"eyeLookUpRight",
					"mouthStretchRight",
					"mouthUpperUpLeft",
					"mouthUpperUpRight",
					"browOuterUpRight",
					"eyeLookDownLeft",
					"eyeLookDownRight",
					"eyeLookInLeft",
					"browRaiseRight",
					"cheekHollowLeft",
					"cheekHollowRight",
					"browOuterDownRight",
					"browOuterUpRight",
					"browRaiseRight",
					"irisSmallLeft",
					"irisSmallRight",
					"mouthRollOutUpper",
					"mouthShrugUpper",
					"mouthUpperUpLeft",
					"mouthUpperUpRight",
					"cheekHollowLeft",
					"cheekHollowRight",
					"cheekPuffLeft",
					"cheekPuffRight",
					"cheekSquintLeft",
					"cheekSquintRight",
					"mouthDimpleLeft",
					"mouthDimpleRight",
					"mouthFrownLeft",
					"mouthFrownRight",
					"mouthFunnel",
					"mouthLowerDownLeft",
					"mouthLowerDownRight",
					"mouthPressLeft",
					"mouthPressRight",
					"mouthPucker",
					"mouthRollLower",
					"mouthRollOutLower",
					"mouthRollUpper",
					"mouthShrugLower",
					"mouthSmileLeft",
					"mouthSmileRight",
					"mouthStretchLeft",
					"mouthStretchRight",
					"tongueCurlUp",
					"tongueDown",
					"tongueIn",
					"tongueLower",
					"tongueOut",
					"tongueRaise",
					"tongueSideCurlDown",
					"tongueSideCurlUp",
					"tongueTwistLeft",
					"tongueTwistRight",
					"tongueUp",
					"tongueCurlDown",
					"tongueCurlLeft",
					"tongueCurlRight",
				};
			}
			if (!bKeepBodyMorphTargets)
			{
				IgnoreNames = {"defaultBuff", "defaultSkinny", "defaultHeavy", "masculineFeminine"};
			}
			
			if (bShouldCopyMorphs)
			{
				GetMorphTargets(
					MergeSectionInfo.SkelMesh, 
					MergeMesh,
					SectionVertexOffset[CreateIdx][i],
					MergeSectionInfo.Section->BaseVertexIndex,
					MergeSectionInfo.Section->NumVertices,
					IgnoreNames);
			}
		}
	}

	// Build the morph target GPU resources now that all UMorphTarget objects have been
	// populated. InitResources() was called before morph targets existed, so
	// FMorphTargetVertexInfoBuffers was never built. We call InitMorphResources() directly
	// on each LOD rather than re-calling InitResources(), because calling InitResources()
	// a second time would hit an editor sanity check that requires UserSectionsData entries
	// (OriginalDataSectionIndex == INDEX_NONE by default → FindChecked crash).
	MergeMesh->InitMorphTargets();
	{
		const TArray<TObjectPtr<UMorphTarget>>& ObjMorphTargets = MergeMesh->GetMorphTargets();
		if (!ObjMorphTargets.IsEmpty())
		{
			TArray<UMorphTarget*> RawMorphTargets;
			RawMorphTargets.Reserve(ObjMorphTargets.Num());
			for (const TObjectPtr<UMorphTarget>& MT : ObjMorphTargets)
			{
				if (MT) { RawMorphTargets.Add(MT.Get()); }
			}

			FSkeletalMeshRenderData* MergeRD = MergeMesh->GetResourceForRendering();
			for (int32 MorphLODIdx = 0; MorphLODIdx < MergeRD->LODRenderData.Num(); ++MorphLODIdx)
			{
				FSkeletalMeshLODRenderData& MorphLODData = MergeRD->LODRenderData[MorphLODIdx];
				const FSkeletalMeshLODInfo* MorphLODInfo = MergeMesh->GetLODInfo(MorphLODIdx);
				const float Tolerance = MorphLODInfo ? MorphLODInfo->MorphTargetPositionErrorTolerance : 0.01f;

				MorphLODData.MorphTargetVertexInfoBuffers.InitMorphResources(
					GMaxRHIShaderPlatform,
					MorphLODData.RenderSections,
					RawMorphTargets,
					MorphLODData.StaticVertexBuffers.StaticMeshVertexBuffer.GetNumVertices(),
					MorphLODIdx,
					Tolerance
				);

				// 5.3 / 5.4 misspell the accessor as IsRHIIntialized; 5.5+ fixed it to IsRHIInitialized.
#if (ENGINE_MINOR_VERSION >= 4)
				const bool bRHIAlreadyInitialized = MorphLODData.MorphTargetVertexInfoBuffers.IsRHIInitialized();
#else
				const bool bRHIAlreadyInitialized = MorphLODData.MorphTargetVertexInfoBuffers.IsRHIIntialized();
#endif
				if (!bRHIAlreadyInitialized
					&& MorphLODData.MorphTargetVertexInfoBuffers.IsMorphCPUDataValid()
					&& MorphLODData.MorphTargetVertexInfoBuffers.GetNumBatches() > 0)
				{
					BeginInitResource(&MorphLODData.MorphTargetVertexInfoBuffers);
				}
			}
		}
	}


	// Update Socket Bone positions
	ApplySkeletonAttachmentOffset(MergeMesh, SKPreset->MorphTargetOffsets);

	MergeSkeleton->MarkPackageDirty();
	MergeMesh->MarkPackageDirty();

	/**
	 * Force USkeletalMesh::BuildLODModel to take the legacy SyncronizeUserSectionsDataArray()
	 * path on rebuild, preserving our manually-built FSkeletalMeshLODModel verbatim.
	 *
	 * BuildLODModel branches on:
	 *     bIsGeneratedLodNotInline = bHasBeenSimplified
	 *                              && IsReductionActive(LODIndex)
	 *                              && ReductionSettings.BaseLOD < LODIndex;
	 *     if (!bIsGeneratedLodNotInline && HasMeshDescription(LODIndex))
	 *         MeshBuilderModule.BuildSkeletalMesh(...)            // FBX-style rebuild — DESTRUCTIVE
	 *     else
	 *         LODModels[LODIndex].SyncronizeUserSectionsDataArray() // legacy path — preserves data
	 *
	 * To always land in the legacy branch we make bIsGeneratedLodNotInline = true:
	 *  - bHasBeenSimplified = true                       (literal flag)
	 *  - NumOfTrianglesPercentage = 0.5f                 (any value < 1.0 makes the reduction module
	 *                                                     report IsReductionActive = true; the actual
	 *                                                     reduction never runs because we're routed
	 *                                                     through the legacy path)
	 *  - ReductionSettings.BaseLOD = INDEX_NONE (-1)     (-1 < LODIndex (0) for the merged LOD;
	 *                                                     also disables bInlineReduction in
	 *                                                     PostLoadRecoverConvertLODModelsToMeshDescription
	 *                                                     so the engine doesn't try to extract a
	 *                                                     mesh description from our LODModel and
	 *                                                     re-commit it on PostLoad)
	 *  - bRemapMorphTargets = true                        (insurance if any reduction code ever runs)
	 *
	 * 5.7+ additionally needs a committed FSkeletalMeshSourceModel — without one, the editor
	 * crashes when inspecting the asset (it accesses GetSourceModel(0) which assert-checks the
	 * SourceModels array). PopulateSourceModelFromRenderData below fills that in. With the
	 * BaseLOD trick above, BuildLODModel still takes the legacy branch even though
	 * HasMeshDescription(0) returns true, so the committed mesh description is purely for
	 * editor introspection (Persona "Edit Skeleton", FBX export, etc.) and never drives a
	 * destructive rebuild.
	 *
	 * 5.3-5.6 don't have FSkeletalMeshSourceModel; the editor inspects via the legacy
	 * FSkeletalMeshLODModel directly, so no commit is needed.
	 */
	MergeMesh->GetLODInfo(LODIndex)->ReductionSettings.bRemapMorphTargets = true;
	MergeMesh->GetLODInfo(LODIndex)->bHasBeenSimplified = true;

#if (ENGINE_MINOR_VERSION > 6)
	// 5.7+ ONLY: force bIsGeneratedLodNotInline = true so BuildLODModel takes the legacy
	// SyncronizeUserSectionsDataArray branch even though we commit a mesh description.
	// Without this, BuildLODModel would take the destructive MeshBuilder branch on reload.
	MergeMesh->GetLODInfo(LODIndex)->ReductionSettings.NumOfTrianglesPercentage = 0.5f;
	MergeMesh->GetLODInfo(LODIndex)->ReductionSettings.BaseLOD = INDEX_NONE;
#elif (ENGINE_MINOR_VERSION == 3)
	// 5.3-5.6: keep reduction inactive and BaseLOD at default (0). The legacy branch is
	// taken automatically because HasMeshDescription is false (no source-model commit on
	// these versions). Each version-specific failure mode is documented below.
	//
	//  - 5.3 with NumOfTrianglesPercentage = 0.5f: morph-target reduction pipeline strips
	//    UMorphTarget data on save/PostLoad — morphs stop persisting between editor
	//    launches (confirmed 2026-04-30).
	MergeMesh->GetLODInfo(LODIndex)->ReductionSettings.NumOfTrianglesPercentage = 1.0f;
#else
	// 5.3-5.6: keep reduction inactive and BaseLOD at default (0). The legacy branch is
	// taken automatically because HasMeshDescription is false (no source-model commit on
	// these versions). Each version-specific failure mode is documented below.
	//
	//  - 5.4 with BaseLOD = -1: cannot open the merged mesh after a restart (confirmed
	//    2026-04-30). Likely the LODModels[-1] dereference in
	//    PostLoadValidateUserSectionData where 5.4 lacks the IsValidIndex guard that
	//    5.6 added.
	//  - 5.5/5.6: untested with BaseLOD = -1; presumed similar to 5.4. Gate at <= 5.6 to
	//    keep them on the safe legacy path.
	MergeMesh->GetLODInfo(LODIndex)->ReductionSettings.NumOfTrianglesPercentage = 1.0f;
#endif

#if WITH_EDITOR && (ENGINE_MINOR_VERSION > 6)
	// 5.7+: commit a mesh description so the editor's asset-inspection paths (which
	// dereference GetSourceModel(0)) don't crash. The BaseLOD/bHasBeenSimplified flags
	// above guarantee that this committed mesh description is read-only as far as the
	// rebuild pipeline is concerned — see comment block above.
	//
	// Use the engine's own FSkeletalMeshLODModel::GetMeshDescription converter rather
	// than a hand-rolled equivalent (see PopulateSourceModelFromRenderData below).
	// Hand-rolling produced a mesh description that the 5.7 engine reconciled against
	// our LODModel on reload in a way that loaded an entirely different character.
	// The engine's converter is exactly the same one PostLoadRecoverConvertLODModelsToMeshDescription
	// uses to recover from missing mesh descriptions, so there is no path where the
	// engine can decide our committed mesh description and our LODModel disagree.
	{
		FSkeletalMeshModel* SkelMeshModel = MergeMesh->GetImportedModel();
		if (SkelMeshModel && SkelMeshModel->LODModels.IsValidIndex(LODIndex))
		{
			MergeMesh->SetNumSourceModels(MergeMesh->GetLODNum());

			FMeshDescription MeshDescription;
			SkelMeshModel->LODModels[LODIndex].GetMeshDescription(MergeMesh, LODIndex, MeshDescription);
			MergeMesh->CreateMeshDescription(LODIndex, MoveTemp(MeshDescription));
			MergeMesh->CommitMeshDescription(LODIndex);
		}
	}
#endif

	FAssetRegistryModule::AssetCreated(MergeSkeleton);
	FAssetRegistryModule::AssetCreated(MergeMesh);
}

/**
 * Popus up a dialog entry UI, allowing the user to specify where the generated SKM and SK files will go and there name.
 * 
 * @param SKPreset that will be used for its name and source location.
 * @param OutSaveObjectPath custom populated full name.
 */
void UMergeBPLibrary::SelectSkeletalPackagePath(USKCharacterPreset* SKPreset, FString& OutSaveObjectPath)
{
	if (!SKPreset)
	{
		return;
	}
	
	FAssetToolsModule& AssetToolsModule = FModuleManager::Get().LoadModuleChecked<FAssetToolsModule>("AssetTools");

	// Create an appropriate and unique name 
	FString SKMName;
	FString SKMPackageName;

	FString Prefix = "SKM_";
	AssetToolsModule.Get().CreateUniqueAssetName(Prefix + SKPreset->GetOutermost()->GetName(), "", /*out*/ SKMPackageName, /*out*/ SKMName);
	
	// const FString DefaultPath = FPackageName::GetLongPackagePath(DefaultPackageName);
	// const FString DefaultName = FPackageName::GetShortName(DefaultPackageName);
	
	FSaveAssetDialogConfig SaveAssetDialogConfig;
	SaveAssetDialogConfig.DialogTitleOverride = LOCTEXT("CreateMergedSidekickCharacter", "Create Merged Sidekick Character");
	SaveAssetDialogConfig.DefaultPath = SKMPackageName;
	SaveAssetDialogConfig.DefaultAssetName = Prefix + SKMName;
	SaveAssetDialogConfig.ExistingAssetPolicy = ESaveAssetDialogExistingAssetPolicy::AllowButWarn;
	SaveAssetDialogConfig.AssetClassNames.Add(USkeletalMesh::StaticClass()->GetClassPathName());

	FContentBrowserModule& ContentBrowserModule = FModuleManager::LoadModuleChecked<FContentBrowserModule>("ContentBrowser");
	FString SaveObjectPath = ContentBrowserModule.Get().CreateModalSaveAssetDialog(SaveAssetDialogConfig);
	OutSaveObjectPath = SaveObjectPath;
}

/**
 * Generates an SkeletalMesh and a Skeleton from the Sidekick character data
 * 
 * @param SKPreset 
 * @param bMergeSection Merges all the material slots \ Sections together
 * @param bKeepFacialMorphTargets 
 * @param bKeepBodyMorphTargets 
 * @param bCustomMergeLocation 
 */
void UMergeBPLibrary::GenerateSkeletalMesh(USKCharacterPreset* SKPreset, bool bMergeSection, bool bKeepFacialMorphTargets, bool bKeepBodyMorphTargets, bool bCustomMergeLocation)
{
	UE_LOG(LogTemp, Display, TEXT("GenerateSkeletalMesh"));

	FString SKName;
	FString SKMName;
	FString SKPackagePath;
	FString SKMPackagePath;
	
	if (SKPreset->MorphTargetOffsets.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("MorphTargetOffsets is empty, could not perform merge, please restart Sidekicks UI"));
		return;
	}
	
	// formatting asset paths for output
	
	if (bCustomMergeLocation)
	{
		// Asks User for filename input.
		FString ObjectPath = "";
		SelectSkeletalPackagePath(SKPreset, ObjectPath);

		if (ObjectPath.IsEmpty())
		{
			return;
		}
		
		SKName = FPaths::GetBaseFilename(ObjectPath);
		SKMName = FPaths::GetBaseFilename(ObjectPath);
		SKPackagePath = FPaths::GetPath(ObjectPath);
		SKMPackagePath = FPaths::GetPath(ObjectPath);

		if (SKMName.Contains("SKM_") || SKMName.Contains("_SKM"))
		{
			SKName = SKMName.Replace(TEXT("_SKM"), TEXT("_SK"));
			SKName = SKName.Replace(TEXT("SKM_"), TEXT("SK_"));
		}
		else
		{
			SKName = "SK_" + SKName;
			SKMName = "SKM_" + SKMName;
		}
	}
	else
	{
		// Generates skm and sk details from the SKPreset.
		SKName = "SK_" + SKPreset->GetName();
		SKMName = "SKM_" + SKPreset->GetName();
		SKPackagePath = FPaths::GetPath(SKPreset->GetPathName());
		SKMPackagePath = FPaths::GetPath(SKPreset->GetPathName());
	}
	
	FString TextureName = "MERGE_T_" + SKMName.Replace(TEXT("SKM_"), TEXT(""));
	FString MaterialName = "MERGE_MI_" + SKMName.Replace(TEXT("SKM_"), TEXT(""));
	SKName = "MERGE_" + SKName;
	SKMName = "MERGE_" + SKMName;
	
	// Check if assets already exists, exits early if it does.
	bool SKPkgExist = FPackageName::DoesPackageExist(SKPackagePath + "/" + SKName);
	bool SKMPkgExist = FPackageName::DoesPackageExist(SKMPackagePath + "/" + SKMName);
	
	// Check if assets already exists with the name, is so exit early and spawn a message
	bool TexturePkgExist = FPackageName::DoesPackageExist(SKPackagePath + "/" + TextureName);
	bool MaterialInPkgExist = FPackageName::DoesPackageExist(SKMPackagePath + "/" + MaterialName);
	
	if (TexturePkgExist || MaterialInPkgExist)
	{
		FString SrcBaseMatPath =  SKPreset->BaseMaterial->GetOutermost()->GetName();
		FString SrcBaseTexPath =  SKPreset->SourceTexture->GetOutermost()->GetName();
		if (( SKPackagePath + "/" + MaterialName == SrcBaseMatPath) || ( SKMPackagePath + "/" + TextureName == SrcBaseTexPath))
		{
			UE_LOG(LogTemp, Error, TEXT("Can not merge into a folder that contains source Texture and Materials assets"));
			return;	
		}
	}
	
	if (SKPkgExist || SKMPkgExist)
	{
		// If the skeleton or mesh exists, then we delete them.
		IAssetRegistry& AssetRegistry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get();
		
		FString SKSanitizedPkgName = UPackageTools::SanitizePackageName(SKPackagePath + "/" + SKName +"."+ SKName);
		FString SKMSanitizedPkgName = UPackageTools::SanitizePackageName(SKPackagePath + "/" + SKMName +"."+ SKMName);
		
		FAssetData SKAssetData = AssetRegistry.GetAssetByObjectPath(FSoftObjectPath(SKSanitizedPkgName));
		FAssetData SKMAssetData = AssetRegistry.GetAssetByObjectPath(FSoftObjectPath(SKMSanitizedPkgName));
		TArray<UObject*> ObjectsToDelete = {};
		if (SKMAssetData.GetAsset())
		{
			ObjectsToDelete.Add(SKMAssetData.GetAsset());
		} 
		if (SKAssetData.GetAsset())
		{
			ObjectsToDelete.Add(SKAssetData.GetAsset());
		}
		
		ObjectTools::ForceDeleteObjects(ObjectsToDelete,false);
	}

	// Generate New Package for SK and SKM
	FString AssetPackageName;
	UPackage* NewPackage_SK = CreatePackageForNode(SKPackagePath + "/" + SKName, AssetPackageName);
	UPackage* NewPackage_SKM = CreatePackageForNode(SKMPackagePath + "/" + SKMName, AssetPackageName);
	
	// Generate New Assets for the new packages
	USkeleton* MergeSkeleton;
	USkeletalMesh* MergeMesh;
	MergeSkeleton = NewObject<USkeleton>(NewPackage_SK->GetOutermost(), *SKName, RF_Public | RF_Standalone );
	MergeMesh = NewObject<USkeletalMesh>(NewPackage_SKM->GetOutermost(), *SKMName, RF_Public | RF_Standalone );
	
	MergeMesh->SetSkeleton(MergeSkeleton);

	TArray<USkeletalMesh*> Parts;
	SKPreset->SKMParts.GenerateValueArray(Parts);

	// Removes all empty pointers in the Parts list. These are entries that have not been populated with parts.
	Parts.RemoveAll([](const UObject* Item)
	{
		return Item == nullptr;
	});

	// Morph weights that will be baked down
	TMap<FString, float> MorphWeights = SKCharacterPresetUtilities::GetMorphTargetWeights(SKPreset);
	
	// Duplicate Material and apply texture, then use it as the default material 
	// Assing Texture to newly created default material
	GenerateMergeRenderData(MergeMesh, Parts, SKPreset->BaseMaterial, bKeepFacialMorphTargets, bKeepBodyMorphTargets, MorphWeights, SKPreset, bMergeSection);
	
	NewPackage_SK->MarkPackageDirty();
	NewPackage_SKM->MarkPackageDirty();
	
	if (!MergeMesh->GetSkeleton()->IsCompatibleMesh(MergeMesh))
	{
		UE_LOG(LogTemp, Error, TEXT("SKM and Skeleton Failed to be compatible"));
	}
	
	// Assign a new skeleton to the merged mesh
	
	// ============= TEST =============
	// In setting the Skeleton to be that of the default skeleton being used, animation playback started working
	for (auto PartPair : SKPreset->SKMParts)
	{
		if (PartPair.Value)
		{
			MergeMesh->SetSkeleton(PartPair.Value->GetSkeleton());
			break;
		}
	}
	// ============= END =============
	
#if WITH_EDITOR
	// Create new Texture
	FAssetToolsModule& AssetToolsModule = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools");
	
	FString PackageNameOfficial = UPackageTools::SanitizePackageName(SKPackagePath + "/" +TextureName);
	bool IsPkgExist = FPackageName::DoesPackageExist(PackageNameOfficial);
	
	UTexture2D* DuplicateTexture = nullptr;
	
	if (IsPkgExist)
	{
		DuplicateTexture = LoadObject<UTexture2D>(nullptr, *PackageNameOfficial);
	}
	else
	{
		DuplicateTexture = Cast<UTexture2D>(AssetToolsModule.Get().DuplicateAsset(TextureName, SKPackagePath, SKPreset->SourceTexture));
		// Deep copies the colour data for each Mip.
		DuplicateTexture->Source.Init(32, 32, 1, SKPreset->SourceTexture->Source.GetNumMips(), TSF_BGRA8);
	}
	
	for (int32 MipIndex = 0; MipIndex < SKPreset->SourceTexture->Source.GetNumMips(); ++MipIndex)
	{
		const uint8* SrcData = SKPreset->SourceTexture->Source.LockMipReadOnly(MipIndex);
		uint8* DstData = DuplicateTexture->Source.LockMip(MipIndex);
    
		const int32 MipSize = SKPreset->SourceTexture->Source.CalcMipSize(MipIndex);
		FMemory::Memcpy(DstData, SrcData, MipSize);
    
		SKPreset->SourceTexture->Source.UnlockMip(MipIndex);
		DuplicateTexture->Source.UnlockMip(MipIndex);
	}

	DuplicateTexture->UpdateResource();
	
	// Create new Material Instance
	UMaterialInterface* DuplicateMaterial = Cast<UMaterialInterface>(AssetToolsModule.Get().DuplicateAsset(MaterialName, SKPackagePath, SKPreset->BaseMaterial));

	// Assign the Texture
	UMaterialInstanceConstant* MatInst = Cast<UMaterialInstanceConstant>(DuplicateMaterial);
	if (MatInst)
	{
		MatInst->SetTextureParameterValueEditorOnly(FName("texture"), DuplicateTexture);
	}
	
	// Assign Material
	MergeMesh->GetMaterials()[0].MaterialInterface = DuplicateMaterial;
	
	
	// Save out the Material Instance, Texture, Skeleton, Skeletal Mesh

	FAssetRegistryModule& AssetRegistry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");

	// Helper lambda to save a single package
	auto SaveAsset = [&](UObject* Asset) -> bool
	{
		if (!Asset) return false;
    
		UPackage* Package = Asset->GetOutermost();
		Package->MarkPackageDirty();
    
		FString PackageFileName = FPackageName::LongPackageNameToFilename(
			Package->GetName(),
			FPackageName::GetAssetPackageExtension()
		);
    
#if (ENGINE_MAJOR_VERSION == 5) && (ENGINE_MINOR_VERSION < 6)	
		
		bool bSaved = UPackage::SavePackage(
			Package,
			Asset,
			RF_Public | RF_Standalone,
			*PackageFileName,
			GError,
			nullptr,
			false,
			true,
			SAVE_NoError
		);
#else
		
		FSavePackageArgs SaveArgs;
		SaveArgs.TopLevelFlags = RF_Public | RF_Standalone,
		SaveArgs.SaveFlags = SAVE_NoError;
		SaveArgs.bWarnOfLongFilename = true;
		SaveArgs.bForceByteSwapping = false;
		SaveArgs.Error = GError;
		
		bool bSaved = UPackage::SavePackage(
			Package,
			Asset,
			*PackageFileName,
			SaveArgs
		);
		
#endif
		
		if (bSaved)
		{
			AssetRegistry.Get().AssetCreated(Asset);
			Asset->PostEditChange();
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("Failed to save asset: %s"), *Asset->GetName());
		}
    
		return bSaved;
	};

	// GenerateMorphTargetCurves(MergeMesh);
	
	SaveAsset(DuplicateTexture);
	SaveAsset(MatInst);
	SaveAsset(MergeSkeleton);
	SaveAsset(MergeMesh);

	
#endif
	
}

/**
 * Generates Curves on the Skeletal that match the Morph targets, allowing the MT to be driven by AnimationGraph 
 * and Control Rig.
 * 
 * Note: Generating the Curves on the SkeletalMesh does not make the Curves appear in the ControlRig. They need to be 
 * generated on both Skeleton and SkeletalMesh in order for the Curves to appear in ControlRig and work in game.
 * 
 * @param SkeletalMesh SkeletalMesh that will have its curves updated
 */
void UMergeBPLibrary::GenerateMorphTargetCurves(USkeletalMesh* SkeletalMesh)
{
	// Get all MorphTargets available on SkeletalMesh
	const TArray<TObjectPtr<UMorphTarget>>& MorphTargets = SkeletalMesh->GetMorphTargets();
	if (MorphTargets.Num() == 0)
	{
		UE_LOG(LogTemp, Log, TEXT("No MorphTargets found on, %s"), *SkeletalMesh->GetName());
		return;
	}
	
	SkeletalMesh->GetSkeleton()->Modify();
	
	// Get-or-create the per-mesh curve metadata object (mirrors the FBX importer).
	UAnimCurveMetaData* AnimCurveMetaData = SkeletalMesh->GetSkeleton()->GetAssetUserData<UAnimCurveMetaData>();
	if (AnimCurveMetaData == nullptr)
	{
		AnimCurveMetaData = NewObject<UAnimCurveMetaData>(SkeletalMesh->GetSkeleton(), NAME_None, RF_Transactional);
		SkeletalMesh->GetSkeleton()->AddAssetUserData(AnimCurveMetaData);
	}

	int32 NumAdded = 0;
	for (const UMorphTarget* MorphTarget : MorphTargets)
	{
		if (!MorphTarget)
		{
			continue;
		}

		// Curve name MUST match the morph target name exactly — use the morph's own FName.
		const FName CurveName = MorphTarget->GetFName();

		// AddCurveMetaData returns true only when a new entry is created.
		if (AnimCurveMetaData->AddCurveMetaData(CurveName))
		{
			++NumAdded;
		}
		
		// Flag it as a morph-target curve so it drives the morph (and shows correctly in editors).
		AnimCurveMetaData->SetCurveMetaDataMorphTarget(CurveName, true);
		
		UE_LOG(LogTemp, Log, TEXT("Added Curve Metadata for %s"), *CurveName.ToString());
	}

	SkeletalMesh->GetSkeleton()->MarkPackageDirty();
}