#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "BonePose.h"

/** Pose helpers shared by the animation classes that finish the body's pose in code. */
namespace IoAPose
{
	inline FCompactPoseBoneIndex FindBone(const FBoneContainer& Bones, const TCHAR* Name)
	{
		const int32 Index = Bones.GetPoseBoneIndexForBoneName(Name);
		return Index == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Index));
	}

	inline float Approach(float Current, float Target, float Step)
	{
		return Current < Target ? FMath::Min(Current + Step, Target) : FMath::Max(Current - Step, Target);
	}

	/** Index is Parent or hangs from it. */
	inline bool IsUnder(const FBoneContainer& Bones, FCompactPoseBoneIndex Index, FCompactPoseBoneIndex Parent)
	{
		for (FCompactPoseBoneIndex Walk = Index; Walk != INDEX_NONE; Walk = Bones.GetParentBoneIndex(Walk))
		{
			if (Walk == Parent)
			{
				return true;
			}
		}
		return false;
	}

	/** A's bones move toward B's by Weight (parent-relative), only where Use says so. */
	template <typename FilterType>
	void BlendInto(FCompactPose& A, const FCompactPose& B, float Weight, FilterType Use)
	{
		if (Weight <= KINDA_SMALL_NUMBER)
		{
			return;
		}
		for (FCompactPoseBoneIndex Index : A.ForEachBoneIndex())
		{
			if (Use(Index))
			{
				FTransform& T = A[Index];
				const FTransform& To = B[Index];
				T.SetRotation(FQuat::Slerp(T.GetRotation(), To.GetRotation(), Weight).GetNormalized());
				T.SetTranslation(FMath::Lerp(T.GetTranslation(), To.GetTranslation(), Weight));
			}
		}
	}

	/** Anim's pose at Time. The retargeted Mixamo clips keep the hips' height on the root (locked at the first frame):
	 *  it is folded into the pelvis, since the root itself is left to the capsule. */
	inline void Sample(const FPoseContext& Like, const UAnimSequence* Anim, float Time, FCompactPose& Out)
	{
		FPoseContext Context(Like);
		FAnimationPoseData Data(Context);
		Anim->GetAnimationPose(Data, FAnimExtractContext(static_cast<double>(Time), false));
		const FBoneContainer& Bones = Context.Pose.GetBoneContainer();
		const FCompactPoseBoneIndex Root = FindBone(Bones, TEXT("root"));
		const FCompactPoseBoneIndex Pelvis = FindBone(Bones, TEXT("pelvis"));
		if (Root != INDEX_NONE && Pelvis != INDEX_NONE && Bones.GetParentBoneIndex(Pelvis) == Root)
		{
			Context.Pose[Pelvis] = Context.Pose[Pelvis] * Context.Pose[Root];
			Context.Pose[Root] = Like.Pose[Root];
			Context.Pose[Pelvis] = Context.Pose[Pelvis].GetRelativeTransform(Like.Pose[Root]);
		}
		Out = MoveTemp(Context.Pose);
	}
}
