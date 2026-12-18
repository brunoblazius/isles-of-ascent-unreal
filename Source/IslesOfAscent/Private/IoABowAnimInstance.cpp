#include "IoABowAnimInstance.h"

#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/AnimSequence.h"
#include "BonePose.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "IoAInventoryComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	FCompactPoseBoneIndex FindBone(const FBoneContainer& Bones, const TCHAR* Name)
	{
		const int32 Index = Bones.GetPoseBoneIndexForBoneName(Name);
		return Index == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Index));
	}

	float Approach(float Current, float Target, float Step)
	{
		return Current < Target ? FMath::Min(Current + Step, Target) : FMath::Max(Current - Step, Target);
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
}

struct FIoABowAnimProxy : public FAnimInstanceProxy
{
	FIoABowAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	const UIoABowAnimInstance* Settings = nullptr;
	/** 0..1 through a step cycle of the aiming walk; shared by its four directions so blending keeps the feet in step. */
	float Phase = 0.f;
	float Speed = 0.f;
	/** Velocity direction in the character's frame (X forward, Y right), unit length when moving. */
	FVector2D Direction = FVector2D::ZeroVector;
	/** 0..1: the calmed bow arm (on the ground, not drawing, no other montage). */
	float CarryWeight = 0.f;
	/** 0..1: the aiming legs and the chest turned to the aim (while drawing, on the ground). */
	float AimWeight = 0.f;
	float AimPitch = 0.f;

	virtual void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override
	{
		FAnimInstanceProxy::PreUpdate(Instance, DeltaSeconds);
		Settings = CastChecked<UIoABowAnimInstance>(Instance);

		bool bDrawing = false;
		bool bOnGround = false;
		const ACharacter* Character = Cast<ACharacter>(Instance->TryGetPawnOwner());
		if (Character)
		{
			if (const UIoAInventoryComponent* Inventory = Character->FindComponentByClass<UIoAInventoryComponent>())
			{
				bDrawing = Inventory->IsDrawingBow();
			}
			bOnGround = Character->GetCharacterMovement() && Character->GetCharacterMovement()->IsMovingOnGround();
			// The camera's pitch; on other machines the replicated view pitch.
			AimPitch = FMath::Clamp(FRotator::NormalizeAxis(Character->GetBaseAimRotation().Pitch), -Settings->MaxAimPitch, Settings->MaxAimPitch);
			const FVector Local = Character->GetActorTransform().InverseTransformVectorNoScale(Character->GetVelocity());
			Speed = FVector2D(Local.X, Local.Y).Size();
			Direction = Speed > 1.f ? FVector2D(Local.X, Local.Y) / Speed : FVector2D::ZeroVector;
		}
		// Harvesting, eating, the shot's recoil...: their montage wins over the carry.
		const bool bOtherMontage = !bDrawing && Instance->IsAnyMontagePlaying();
		const float Step = DeltaSeconds * Settings->BlendSpeed;
		AimWeight = Approach(AimWeight, bDrawing ? 1.f : 0.f, Step);
		CarryWeight = Approach(CarryWeight, bOnGround && !bDrawing && !bOtherMontage ? 1.f : 0.f, Step);

		// One cycle covers a stride.
		const float Stride = Settings->WalkStride;
		Phase = FMath::Fmod(Phase + DeltaSeconds * Speed / FMath::Max(Stride, 1.f), 1.f);
	}

	float MoveWeight() const { return FMath::Clamp(Speed / FMath::Max(Settings->WalkSpeed * 0.5f, 1.f), 0.f, 1.f); }
	void Sample(const FPoseContext& Like, const UAnimSequence* Anim, float Time, FCompactPose& Out) const
	{
		FPoseContext Context(Like);
		FAnimationPoseData Data(Context);
		Anim->GetAnimationPose(Data, FAnimExtractContext(static_cast<double>(Time), false));
		// The retargeted Mixamo clips keep the hips' height on the root (locked at the first frame): fold it into the
		// pelvis, since the root itself is left to the capsule.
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

	float Cycle(const UAnimSequence* Anim) const { return Phase * Anim->GetPlayLength(); }

	virtual bool Evaluate_WithRoot(FPoseContext& Output, FAnimNode_Base* InRootNode) override
	{
		// Only the main graph; linked layers evaluate as usual.
		if (InRootNode != GetRootNode() || !Settings)
		{
			return false;
		}
		EvaluateAnimationNode_WithRoot(Output, InRootNode);
		const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
		const FCompactPoseBoneIndex Root = FindBone(Bones, TEXT("root"));
		const FCompactPoseBoneIndex Spine = FindBone(Bones, TEXT("spine_01"));
		auto UnderSpine = [&Bones, Spine](FCompactPoseBoneIndex Index)
		{
			for (FCompactPoseBoneIndex Walk = Index; Walk != INDEX_NONE; Walk = Bones.GetParentBoneIndex(Walk))
			{
				if (Walk == Spine)
				{
					return true;
				}
			}
			return false;
		};

		// Carrying: the game's own idle, walk and run, with the bow arm calmer: it leans toward the relaxed idle arm, so
		// the long bow does not swing about. The hand and fingers keep the grip.
		const UIoABowAnimInstance* S = Settings;
		const FCompactPoseBoneIndex Clavicle = FindBone(Bones, TEXT("clavicle_l"));
		const FCompactPoseBoneIndex Hand = FindBone(Bones, TEXT("hand_l"));
		auto Under = [&Bones](FCompactPoseBoneIndex Index, FCompactPoseBoneIndex Parent)
		{
			for (FCompactPoseBoneIndex Walk = Index; Walk != INDEX_NONE; Walk = Bones.GetParentBoneIndex(Walk))
			{
				if (Walk == Parent)
				{
					return true;
				}
			}
			return false;
		};
		const float Calm = CarryWeight * S->CarryArmHold;
		if (Calm > KINDA_SMALL_NUMBER && S->CarryArmPose && Clavicle != INDEX_NONE && Hand != INDEX_NONE)
		{
			FCompactPose Arm;
			Sample(Output, S->CarryArmPose, 0.f, Arm);
			BlendInto(Output.Pose, Arm, Calm, [&Under, Clavicle, Hand](FCompactPoseBoneIndex Index)
			{
				return Under(Index, Clavicle) && (Index == Hand || !Under(Index, Hand));
			});
		}
		// The bow lies front to back through the fist, at the hip: the arm opens a little so it clears the thigh.
		const FCompactPoseBoneIndex UpperArm = FindBone(Bones, TEXT("upperarm_l"));
		if (CarryWeight > KINDA_SMALL_NUMBER && UpperArm != INDEX_NONE && S->CarryArmOut != 0.f)
		{
			FCSPose<FCompactPose> Pose;
			Pose.InitPose(Output.Pose);
			FTransform T = Pose.GetComponentSpaceTransform(UpperArm);
			// The mannequin's +X is its left: about +Y by a negative angle, a hanging arm swings out to +X.
			const FQuat Out(FVector(0.f, 1.f, 0.f), FMath::DegreesToRadians(-S->CarryArmOut * CarryWeight));
			T.SetRotation((Out * T.GetRotation()).GetNormalized());
			Pose.SetComponentSpaceTransform(UpperArm, T);
			FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(Pose), Output.Pose);
		}

		// Drawing: hips and legs from the archer's stance, or the aiming walk toward where the body moves.
		if (AimWeight > KINDA_SMALL_NUMBER && Spine != INDEX_NONE && S->DrawStance && S->AimWalkForward && S->AimWalkBackward
			&& S->AimWalkLeft && S->AimWalkRight)
		{
			FCompactPose Legs;
			Sample(Output, S->DrawStance, S->DrawStance->GetPlayLength(), Legs);
			if (MoveWeight() > KINDA_SMALL_NUMBER)
			{
				// Two directions at most: forward or back, and left or right, by how much of each.
				const float Ahead = FMath::Abs(Direction.X), Side = FMath::Abs(Direction.Y);
				const UAnimSequence* Straight = Direction.X >= 0.f ? S->AimWalkForward.Get() : S->AimWalkBackward.Get();
				const UAnimSequence* Sideways = Direction.Y >= 0.f ? S->AimWalkRight.Get() : S->AimWalkLeft.Get();
				FCompactPose Move;
				Sample(Output, Straight, Cycle(Straight), Move);
				if (Side > KINDA_SMALL_NUMBER)
				{
					FCompactPose Strafe;
					Sample(Output, Sideways, Cycle(Sideways), Strafe);
					BlendInto(Move, Strafe, Side / FMath::Max(Ahead + Side, KINDA_SMALL_NUMBER), [](FCompactPoseBoneIndex) { return true; });
				}
				BlendInto(Legs, Move, MoveWeight(), [](FCompactPoseBoneIndex) { return true; });
			}
			BlendInto(Output.Pose, Legs, AimWeight, [Root, &UnderSpine](FCompactPoseBoneIndex Index)
			{
				return Index != Root && !UnderSpine(Index);
			});
		}

		// The drawn bow follows the camera: yaw to cancel the animation's offset, then the pitch, spread over the spine.
		if (AimWeight > KINDA_SMALL_NUMBER)
		{
			// The mannequin faces +Y: +Z turns it right, about -X it leans forward (down).
			const FQuat Yaw(FVector::UpVector, FMath::DegreesToRadians(S->AimYawOffset * AimWeight));
			const FQuat Pitch(FVector(-1.f, 0.f, 0.f), FMath::DegreesToRadians(-AimPitch * AimWeight));
			const FQuat Turn = Pitch * Yaw;
			const TCHAR* Chest[] = { TEXT("spine_02"), TEXT("spine_03"), TEXT("spine_04") };
			const FQuat Share = FQuat::Slerp(FQuat::Identity, Turn, 1.f / UE_ARRAY_COUNT(Chest));

			FCSPose<FCompactPose> Pose;
			Pose.InitPose(Output.Pose);
			for (const TCHAR* Name : Chest)
			{
				const FCompactPoseBoneIndex Index = FindBone(Bones, Name);
				if (Index != INDEX_NONE)
				{
					FTransform T = Pose.GetComponentSpaceTransform(Index);
					T.SetRotation((Share * T.GetRotation()).GetNormalized());
					Pose.SetComponentSpaceTransform(Index, T);
				}
			}
			FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(Pose), Output.Pose);
		}
		return true;
	}
};

UIoABowAnimInstance::UIoABowAnimInstance()
{
	auto Find = [](const TCHAR* Name) -> UAnimSequence*
	{
		ConstructorHelpers::FObjectFinder<UAnimSequence> Finder(*FString::Printf(TEXT("/Game/IoA/Animations/Arco/%s.%s"), Name, Name));
		return Finder.Object;
	};
	static ConstructorHelpers::FObjectFinder<UAnimSequence> RelaxedArm(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"));
	CarryArmPose = RelaxedArm.Object;
	DrawStance = Find(TEXT("A_Arco_Puxar"));
	AimWalkForward = Find(TEXT("A_Arco_MirarAndar_Fwd"));
	AimWalkBackward = Find(TEXT("A_Arco_MirarAndar_Bwd"));
	AimWalkLeft = Find(TEXT("A_Arco_MirarAndar_Left"));
	AimWalkRight = Find(TEXT("A_Arco_MirarAndar_Right"));
}

FAnimInstanceProxy* UIoABowAnimInstance::CreateAnimInstanceProxy()
{
	return new FIoABowAnimProxy(this);
}
