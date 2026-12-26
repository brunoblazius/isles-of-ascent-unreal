#include "IoAHelmAnimInstance.h"

#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "TwoBoneIK.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Mannequin component space: +X is the character's left, +Y forward, Z up.
	constexpr float FootSpread = 14.f;   // each foot, outwards (cm)
	constexpr float Crouch = 4.f;        // knees slightly bent (cm)
	constexpr float Lean = 4.f;          // forward, on each of three spine bones (deg)
	constexpr float HandleInset = 6.f;   // grip centre below the top of the board (cm)
	constexpr float SeatedHip = 11.f;    // hip joint above the bench (cm)
	constexpr float SeatedLegs = 70.f;   // feet in front of the hips (cm)
	constexpr float SeatedFeet = 15.f;   // each foot, outwards from the middle (cm)
	constexpr float SeatedToes = 8.f;    // toes outwards (deg)
	constexpr float HandOnThigh = 13.5f; // wrist of the free hand above the thigh bone (cm)
	constexpr float SailCrouch = 9.f;    // braced against the sheet: knees bent (cm)
	constexpr float SailStride = 19.f;   // left foot forward, right foot back (cm)
	constexpr float SheetReach = 51.f;   // left fist in front of its shoulder (cm)
	constexpr float SheetDrop = 6.f;    // and below it (cm)
	constexpr float KnucklesOnThigh = 11.f;  // the same for the visible body's knuckles (cm)

	FCompactPoseBoneIndex Bone(const FBoneContainer& Bones, const TCHAR* Name)
	{
		const int32 Index = Bones.GetPoseBoneIndexForBoneName(Name);
		return Index == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Index));
	}

	/** Two-bone IK on an arm or leg. The end keeps its rotation (flat feet) or turns with the lower bone (wrist). */
	void Reach(FCSPose<FCompactPose>& Pose, FCompactPoseBoneIndex Upper, FCompactPoseBoneIndex Lower,
		FCompactPoseBoneIndex End, const FVector& Target, const FVector& PoleOffset, bool bEndFollows)
	{
		if (Upper == INDEX_NONE || Lower == INDEX_NONE || End == INDEX_NONE)
		{
			return;
		}
		FTransform A = Pose.GetComponentSpaceTransform(Upper);
		FTransform B = Pose.GetComponentSpaceTransform(Lower);
		FTransform C = Pose.GetComponentSpaceTransform(End);
		const FQuat OldLower = B.GetRotation();
		AnimationCore::SolveTwoBoneIK(A, B, C, B.GetLocation() + PoleOffset, Target, false, 1.f, 1.f);
		if (bEndFollows)
		{
			C.SetRotation(B.GetRotation() * OldLower.Inverse() * C.GetRotation());
		}
		Pose.SetComponentSpaceTransform(Upper, A);
		Pose.SetComponentSpaceTransform(Lower, B);
		Pose.SetComponentSpaceTransform(End, C);
	}

	/** Lays the left hand palm down, fingers along Direction. */
	void LayHand(FCSPose<FCompactPose>& Pose, FCompactPoseBoneIndex Hand, FCompactPoseBoneIndex Middle,
		FCompactPoseBoneIndex Index, FCompactPoseBoneIndex Pinky, const FVector& Direction)
	{
		if (Hand == INDEX_NONE || Middle == INDEX_NONE || Index == INDEX_NONE || Pinky == INDEX_NONE)
		{
			return;
		}
		FTransform T = Pose.GetComponentSpaceTransform(Hand);
		const FVector Fingers = Pose.GetComponentSpaceTransform(Middle).GetLocation() - T.GetLocation();
		const FVector Thumbwards = Pose.GetComponentSpaceTransform(Index).GetLocation() - Pose.GetComponentSpaceTransform(Pinky).GetLocation();
		const FQuat Now = FRotationMatrix::MakeFromXY(Fingers, Thumbwards).ToQuat();
		const FQuat Wanted = FRotationMatrix::MakeFromXY(Direction, FVector(-Direction.Y, Direction.X, 0.f)).ToQuat();
		T.SetRotation(Wanted * Now.Inverse() * T.GetRotation());
		Pose.SetComponentSpaceTransform(Hand, T);
	}

	/** Turns a flat foot so its toes point forward, Out degrees to the character's left. */
	void PointToes(FCSPose<FCompactPose>& Pose, FCompactPoseBoneIndex Foot, FCompactPoseBoneIndex Ball, float Out)
	{
		if (Foot == INDEX_NONE || Ball == INDEX_NONE)
		{
			return;
		}
		FTransform T = Pose.GetComponentSpaceTransform(Foot);
		const FVector Toes = Pose.GetComponentSpaceTransform(Ball).GetLocation() - T.GetLocation();
		const float Now = FMath::Atan2(Toes.X, Toes.Y);  // 0 = straight ahead (+Y), positive to the left (+X)
		T.SetRotation(FQuat(FVector::UpVector, Now - FMath::DegreesToRadians(Out)) * T.GetRotation());
		Pose.SetComponentSpaceTransform(Foot, T);
	}
}

struct FIoAHelmAnimProxy : public FAnimInstanceProxy
{
	FIoAHelmAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	const UAnimSequence* Idle = nullptr;
	float Time = 0.f;
	/** Where the handle is, and where the visible fist closes, in the mannequin's hand_r space. */
	FVector Handle = FVector::ZeroVector;
	FVector Grip = FVector(-8.f, 0.f, 0.f);
	bool bHasHandle = false;
	bool bTiller = false;
	/** Direction from the pilot to the sail's corner (component space), and the left fist like Grip and Correction. */
	FVector ToSail = FVector(0.f, 1.f, 0.f);
	bool bHoldsSheet = false;
	/** A steering wheel instead: the left fist goes to LeftHandle. */
	bool bWheel = false;
	FVector LeftHandle = FVector::ZeroVector;
	FVector SheetGrip = FVector(8.f, 0.f, 0.f);
	FVector SheetFist = FVector::ZeroVector;
	bool bSheetMeasured = false;
	FVector SheetAim = FVector::ZeroVector;
	FVector SheetCorrection = FVector::ZeroVector;
	float SeatHeight = 0.f;
	/** Added to the aim until the visible fist is on the handle: the retarget does not copy positions exactly. */
	FVector Correction = FVector::ZeroVector;
	/** The same for the free hand on the thigh, and how far it still has to turn to lie along it (rad). */
	FVector RestCorrection = FVector::ZeroVector;
	float RestTurn = 0.f;

	virtual void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override
	{
		FAnimInstanceProxy::PreUpdate(Instance, DeltaSeconds);
		const UIoAHelmAnimInstance* Helm = CastChecked<UIoAHelmAnimInstance>(Instance);
		Idle = Helm->Idle;
		SeatHeight = Helm->SeatHeight;
		if (Idle && Idle->GetPlayLength() > 0.f)
		{
			Time = FMath::Fmod(Time + DeltaSeconds, Idle->GetPlayLength());
		}

		const USkeletalMeshComponent* Leader = Instance->GetSkelMeshComponent();
		const UStaticMeshComponent* Board = Helm->Board.Get();
		bHasHandle = Leader && Board && Board->GetStaticMesh();
		if (!bHasHandle)
		{
			return;
		}
		bTiller = Helm->bTiller;
		const float Top = Board->GetStaticMesh()->GetBoundingBox().Max.Z - HandleInset;
		const FVector World = Board->GetComponentTransform().TransformPosition(bTiller ? Helm->TillerGrip : FVector(0.f, 0.f, Top));
		Handle = Leader->GetComponentTransform().InverseTransformPosition(World);

		bHoldsSheet = false;
		bWheel = Helm->bWheel;
		if (bWheel)
		{
			LeftHandle = Leader->GetComponentTransform().InverseTransformPosition(
				Board->GetComponentTransform().TransformPosition(Helm->TillerGrip * FVector(1.f, -1.f, 1.f)));
			bHoldsSheet = true;
		}
		else if (const UStaticMeshComponent* Sail = Helm->Sail.Get())
		{
			const FVector Clew = Leader->GetComponentTransform().InverseTransformPosition(Sail->GetComponentTransform().TransformPosition(Helm->SailClew));
			// The arm follows the rope, but not across the body nor far behind the shoulder.
			const float Side = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(Clew.X, FMath::Max(Clew.Y, 1.f))), -30.f, 45.f);
			const FVector Wanted(FMath::Sin(FMath::DegreesToRadians(Side)), FMath::Cos(FMath::DegreesToRadians(Side)), 0.f);
			ToSail = FMath::Lerp(ToSail, Wanted, FMath::Min(1.f, DeltaSeconds * 5.f)).GetSafeNormal();
			bHoldsSheet = true;
		}

		// The visible body is another skeleton: measure where its curled fingers really are.
		TInlineComponentArray<USkeletalMeshComponent*> Meshes(Leader->GetOwner());
		for (const USkeletalMeshComponent* Body : Meshes)
		{
			if (Body->GetFName() == TEXT("StylizedMesh") && Body->DoesSocketExist(TEXT("middle_02_r")))
			{
				const FVector Fist = UIoAHelmAnimInstance::FistLocation(Body, TEXT("r"));
				const FVector Measured = Leader->GetSocketTransform(TEXT("hand_r")).InverseTransformPositionNoScale(Fist);
				if (Measured.Size() < 25.f)
				{
					Grip = Measured;
					const FVector Miss = Handle - Leader->GetComponentTransform().InverseTransformPosition(Fist);
					Correction = (Correction + Miss * FMath::Min(1.f, DeltaSeconds * 8.f)).GetClampedToMaxSize(20.f);
				}
				if (bHoldsSheet)
				{
					const FVector Left = UIoAHelmAnimInstance::FistLocation(Body, TEXT("l"));
					const FVector InHand = Leader->GetSocketTransform(TEXT("hand_l")).InverseTransformPositionNoScale(Left);
					if (InHand.Size() < 25.f)
					{
						SheetGrip = InHand;
						if (bSheetMeasured)
						{
							const FVector Miss = SheetAim - Leader->GetComponentTransform().InverseTransformPosition(Left);
							SheetCorrection = (SheetCorrection + Miss * FMath::Min(1.f, DeltaSeconds * 6.f)).GetClampedToMaxSize(15.f);
						}
					}
				}
				if (SeatHeight > 0.f)
				{
					const FTransform& Space = Leader->GetComponentTransform();
					const FVector Hip = Space.InverseTransformPosition(Body->GetSocketLocation(TEXT("thigh_l")));
					const FVector Knee = Space.InverseTransformPosition(Body->GetSocketLocation(TEXT("calf_l")));
					const FVector Wrist = Space.InverseTransformPosition(Body->GetSocketLocation(TEXT("hand_l")));
					const FVector Knuckles = Space.InverseTransformPosition(Body->GetSocketLocation(TEXT("middle_01_l")));
					const float Gain = FMath::Min(1.f, DeltaSeconds * 6.f);
					const FVector RestMiss = FMath::Lerp(Hip, Knee, 0.65f) + FVector(0.f, 0.f, KnucklesOnThigh) - Knuckles;
					RestCorrection = (RestCorrection + RestMiss * Gain).GetClampedToMaxSize(20.f);
					const FVector Along = Knee - Hip, Fingers = Knuckles - Wrist;
					const float Off = FMath::FindDeltaAngleRadians(FMath::Atan2(Fingers.Y, Fingers.X), FMath::Atan2(Along.Y, Along.X));
					RestTurn = FMath::Clamp(RestTurn + Off * Gain, -1.2f, 1.2f);
				}
			}
		}
	}

	virtual bool Evaluate(FPoseContext& Output) override
	{
		if (!Idle)
		{
			Output.ResetToRefPose();
			return true;
		}
		FAnimationPoseData Data(Output);
		Idle->GetAnimationPose(Data, FAnimExtractContext(static_cast<double>(Time), false));

		const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
		const FCompactPoseBoneIndex Pelvis = Bone(Bones, TEXT("pelvis"));
		const FCompactPoseBoneIndex FootL = Bone(Bones, TEXT("foot_l")), FootR = Bone(Bones, TEXT("foot_r"));
		const FCompactPoseBoneIndex UpperR = Bone(Bones, TEXT("upperarm_r")), LowerR = Bone(Bones, TEXT("lowerarm_r"));
		const FCompactPoseBoneIndex HandR = Bone(Bones, TEXT("hand_r"));
		if (Pelvis == INDEX_NONE || FootL == INDEX_NONE || FootR == INDEX_NONE || HandR == INDEX_NONE
			|| UpperR == INDEX_NONE || LowerR == INDEX_NONE)
		{
			return true;
		}

		FVector LeftFoot, RightFoot;
		float Drop = Crouch;
		float Turned = 0.f;  // how far the idle turns the hips (rad)
		{
			FCSPose<FCompactPose> Before;
			Before.InitPose(Output.Pose);
			LeftFoot = Before.GetComponentSpaceTransform(FootL).GetLocation() + FVector(FootSpread, 0.f, 0.f);
			RightFoot = Before.GetComponentSpaceTransform(FootR).GetLocation() - FVector(FootSpread, 0.f, 0.f);
			if (SeatHeight > 0.f)
			{
				// Hips down onto the bench, feet on the floor in front.
				Drop = Before.GetComponentSpaceTransform(Pelvis).GetLocation().Z - SeatHeight - SeatedHip;
				const FVector Hips = Before.GetComponentSpaceTransform(Pelvis).GetLocation();
				LeftFoot = FVector(Hips.X + SeatedFeet, Hips.Y + SeatedLegs, LeftFoot.Z);
				RightFoot = FVector(Hips.X - SeatedFeet, Hips.Y + SeatedLegs, RightFoot.Z);
				// Measured here: reading the thighs in the pose being changed would leave them where they were.
				const FCompactPoseBoneIndex ThighL = Bone(Bones, TEXT("thigh_l")), ThighR = Bone(Bones, TEXT("thigh_r"));
				if (ThighL != INDEX_NONE && ThighR != INDEX_NONE)
				{
					const FVector Across = Before.GetComponentSpaceTransform(ThighL).GetLocation() - Before.GetComponentSpaceTransform(ThighR).GetLocation();
					Turned = FMath::Atan2(Across.Y, Across.X);
				}
			}
			// A low handle out of the arm's reach: bend the knees more.
			else if (bHasHandle)
			{
				const FVector Shoulder = Before.GetComponentSpaceTransform(UpperR).GetLocation();
				const FVector Elbow = Before.GetComponentSpaceTransform(LowerR).GetLocation();
				const FVector Wrist = Before.GetComponentSpaceTransform(HandR).GetLocation();
				const float Arm = FVector::Dist(Shoulder, Elbow) + FVector::Dist(Elbow, Wrist) + Grip.Size();
				Drop += FMath::Clamp(FVector::Dist(Shoulder, Handle) - Arm, 0.f, 18.f);
				if (bHoldsSheet && !bWheel)
				{
					Drop += SailCrouch - Crouch;
					LeftFoot.Y += SailStride;
					RightFoot.Y -= SailStride;
				}
			}
		}

		// Hips down and back leaning, then feet and hand are solved on the result.
		{
			FCSPose<FCompactPose> Pose;
			Pose.InitPose(Output.Pose);
			FTransform Hips = Pose.GetComponentSpaceTransform(Pelvis);
			Hips.AddToTranslation(FVector(0.f, 0.f, -Drop));
			FQuat Forward(FVector(-1.f, 0.f, 0.f), FMath::DegreesToRadians(Lean));
			if (Turned != 0.f)
			{
				// Square the hips to the bench, and give the turn back along the spine.
				Hips.SetRotation(FQuat(FVector::UpVector, -Turned) * Hips.GetRotation());
				Forward = FQuat(FVector::UpVector, Turned / 3.f) * Forward;
			}
			Pose.SetComponentSpaceTransform(Pelvis, Hips);
			for (const TCHAR* Name : { TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03") })
			{
				const FCompactPoseBoneIndex Spine = Bone(Bones, Name);
				if (Spine != INDEX_NONE)
				{
					FTransform T = Pose.GetComponentSpaceTransform(Spine);
					T.SetRotation(Forward * T.GetRotation());
					Pose.SetComponentSpaceTransform(Spine, T);
				}
			}
			FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(Pose), Output.Pose);
		}

		FCSPose<FCompactPose> Pose;
		Pose.InitPose(Output.Pose);
		// Knees bend forward standing, and up when seated (or the thighs would go down through the bench).
		const bool bSeated = SeatHeight > 0.f;
		const FVector Knee = bSeated ? FVector(4.f, 40.f, 200.f) : FVector(10.f, 60.f, 0.f);
		Reach(Pose, Bone(Bones, TEXT("thigh_l")), Bone(Bones, TEXT("calf_l")), FootL, LeftFoot, Knee, false);
		Reach(Pose, Bone(Bones, TEXT("thigh_r")), Bone(Bones, TEXT("calf_r")), FootR, RightFoot, FVector(-Knee.X, Knee.Y, Knee.Z), false);
		if (bSeated)
		{
			PointToes(Pose, FootL, Bone(Bones, TEXT("ball_l")), SeatedToes);
			PointToes(Pose, FootR, Bone(Bones, TEXT("ball_r")), -SeatedToes);
			// The free hand rests on its thigh.
			const FCompactPoseBoneIndex ThighL = Bone(Bones, TEXT("thigh_l")), CalfL = Bone(Bones, TEXT("calf_l"));
			if (ThighL != INDEX_NONE && CalfL != INDEX_NONE)
			{
				const FCompactPoseBoneIndex HandL = Bone(Bones, TEXT("hand_l"));
				const FVector Hip = Pose.GetComponentSpaceTransform(ThighL).GetLocation();
				const FVector KneeL = Pose.GetComponentSpaceTransform(CalfL).GetLocation();
				Reach(Pose, Bone(Bones, TEXT("upperarm_l")), Bone(Bones, TEXT("lowerarm_l")), HandL,
					FMath::Lerp(Hip, KneeL, 0.5f) + FVector(2.f, 0.f, HandOnThigh) + RestCorrection, FVector(40.f, -40.f, 0.f), true);
				LayHand(Pose, HandL, Bone(Bones, TEXT("middle_01_l")), Bone(Bones, TEXT("index_01_l")), Bone(Bones, TEXT("pinky_01_l")),
					FQuat(FVector::UpVector, RestTurn).RotateVector(KneeL - Hip));
			}
		}
		const FCompactPoseBoneIndex UpperL = Bone(Bones, TEXT("upperarm_l")), LowerL = Bone(Bones, TEXT("lowerarm_l"));
		const FCompactPoseBoneIndex HandL = Bone(Bones, TEXT("hand_l"));
		if (bHoldsSheet && !bSeated && UpperL != INDEX_NONE && LowerL != INDEX_NONE && HandL != INDEX_NONE)
		{
			SheetAim = bWheel ? LeftHandle : Pose.GetComponentSpaceTransform(UpperL).GetLocation() + ToSail * SheetReach - FVector(0.f, 0.f, SheetDrop);
			bSheetMeasured = true;
			// Elbow out and down; twice, like the other hand.
			for (int32 Pass = 0; Pass < 2; ++Pass)
			{
				const FVector Wrist = SheetAim + SheetCorrection - Pose.GetComponentSpaceTransform(HandL).GetRotation().RotateVector(SheetGrip);
				Reach(Pose, UpperL, LowerL, HandL, Wrist, FVector(30.f, -10.f, -30.f), true);
			}
		}
		if (bHasHandle)
		{
			// Elbow out to the right and back. Twice: the wrist turns with the forearm, moving the fist.
			const FVector Pole(-30.f, -30.f, -5.f);
			FVector Wrist = Handle + Correction - Pose.GetComponentSpaceTransform(HandR).GetRotation().RotateVector(Grip);
			Reach(Pose, UpperR, LowerR, HandR, Wrist, Pole, true);
			Wrist = Handle + Correction - Pose.GetComponentSpaceTransform(HandR).GetRotation().RotateVector(Grip);
			Reach(Pose, UpperR, LowerR, HandR, Wrist, Pole, true);
		}
		FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(Pose), Output.Pose);
		return true;
	}
};

FVector UIoAHelmAnimInstance::FistLocation(const USkeletalMeshComponent* Body, const TCHAR* Side)
{
	FVector Sum = FVector::ZeroVector;
	for (int32 Joint = 1; Joint <= 3; ++Joint)
	{
		Sum += Body->GetSocketLocation(*FString::Printf(TEXT("middle_%02d_%s"), Joint, Side));
	}
	return Sum / 3.f;
}

UIoAHelmAnimInstance::UIoAHelmAnimInstance()
{
	static ConstructorHelpers::FObjectFinder<UAnimSequence> IdleAnim(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"));
	Idle = IdleAnim.Object;
}

FAnimInstanceProxy* UIoAHelmAnimInstance::CreateAnimInstanceProxy()
{
	return new FIoAHelmAnimProxy(this);
}
