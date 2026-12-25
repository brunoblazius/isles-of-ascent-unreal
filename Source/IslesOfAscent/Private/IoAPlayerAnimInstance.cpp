#include "IoAPlayerAnimInstance.h"

#include "Animation/AnimInstanceProxy.h"
#include "GameFramework/Character.h"
#include "IoAPoseTools.h"
#include "IoAStaminaComponent.h"
#include "UObject/ConstructorHelpers.h"

struct FIoAPlayerAnimProxy : public FAnimInstanceProxy
{
	FIoAPlayerAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	const UIoAPlayerAnimInstance* Settings = nullptr;
	float Weight = 0.f;
	float PoseTime = 0.f;
	/** Seconds since the guard last stopped a blow. */
	float SinceHit = 100.f;
	float Speed = 0.f;
	/** 0..1 through a step cycle, shared by the four walks so blending keeps the feet in step. */
	float Phase = 0.f;
	/** Velocity direction in the character's frame (X forward, Y right). */
	FVector2D Direction = FVector2D::ZeroVector;

	virtual void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override
	{
		FAnimInstanceProxy::PreUpdate(Instance, DeltaSeconds);
		Settings = CastChecked<UIoAPlayerAnimInstance>(Instance);
		const ACharacter* Character = Cast<ACharacter>(Instance->TryGetPawnOwner());
		const UIoAStaminaComponent* Stamina = Character ? Character->FindComponentByClass<UIoAStaminaComponent>() : nullptr;
		Weight = IoAPose::Approach(Weight, Stamina && Stamina->IsGuarding() ? 1.f : 0.f, DeltaSeconds * Settings->BlendSpeed);
		if (!Stamina || Weight <= 0.f)
		{
			return;
		}
		SinceHit = Character->GetWorld()->GetTimeSeconds() - Stamina->GetLastBlockTime();
		PoseTime = Settings->GuardPose ? FMath::Fmod(PoseTime + DeltaSeconds, Settings->GuardPose->GetPlayLength()) : 0.f;
		const FVector Local = Character->GetActorTransform().InverseTransformVectorNoScale(Character->GetVelocity());
		Speed = FVector2D(Local.X, Local.Y).Size();
		if (Speed > 1.f)
		{
			Direction = FVector2D(Local.X, Local.Y) / Speed;
		}
		Phase = FMath::Fmod(Phase + DeltaSeconds * Speed / FMath::Max(Settings->WalkStride, 1.f), 1.f);
	}

	virtual bool Evaluate_WithRoot(FPoseContext& Output, FAnimNode_Base* InRootNode) override
	{
		// Only the main graph; linked layers evaluate as usual.
		const UIoAPlayerAnimInstance* S = Settings;
		if (InRootNode != GetRootNode() || !S || Weight <= 0.f || !S->GuardPose || !S->WalkForward || !S->WalkBackward || !S->WalkLeft || !S->WalkRight)
		{
			return false;
		}
		EvaluateAnimationNode_WithRoot(Output, InRootNode);
		const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
		const FCompactPoseBoneIndex Root = IoAPose::FindBone(Bones, TEXT("root"));
		const FCompactPoseBoneIndex Spine = IoAPose::FindBone(Bones, TEXT("spine_01"));
		if (Spine == INDEX_NONE)
		{
			return true;
		}

		FCompactPose Guard;
		IoAPose::Sample(Output, S->GuardPose, PoseTime, Guard);
		if (S->GuardHit && SinceHit < S->GuardHit->GetPlayLength())
		{
			FCompactPose Hit;
			IoAPose::Sample(Output, S->GuardHit, SinceHit, Hit);
			const float Left = S->GuardHit->GetPlayLength() - SinceHit;
			IoAPose::BlendInto(Guard, Hit, FMath::Clamp(FMath::Min(SinceHit / 0.05f, Left / 0.12f), 0.f, 1.f), [](FCompactPoseBoneIndex) { return true; });
		}
		auto SpineTurn = [Spine](const FCompactPose& From)
		{
			FCSPose<FCompactPose> Pose;
			Pose.InitPose(From);
			return Pose.GetComponentSpaceTransform(Spine).GetRotation();
		};
		const FQuat Chest = SpineTurn(Guard);

		// Walking: hips and legs toward where the body moves; two directions at most, by how much of each.
		const float Moving = FMath::Clamp(Speed / 75.f, 0.f, 1.f);
		if (Moving > KINDA_SMALL_NUMBER)
		{
			const float Ahead = FMath::Abs(Direction.X), Side = FMath::Abs(Direction.Y);
			const UAnimSequence* Straight = Direction.X >= 0.f ? S->WalkForward.Get() : S->WalkBackward.Get();
			const UAnimSequence* Sideways = Direction.Y >= 0.f ? S->WalkRight.Get() : S->WalkLeft.Get();
			FCompactPose Legs, Strafe;
			IoAPose::Sample(Output, Straight, Phase * Straight->GetPlayLength(), Legs);
			IoAPose::Sample(Output, Sideways, Phase * Sideways->GetPlayLength(), Strafe);
			IoAPose::BlendInto(Legs, Strafe, Side / FMath::Max(Ahead + Side, KINDA_SMALL_NUMBER), [](FCompactPoseBoneIndex) { return true; });
			IoAPose::BlendInto(Guard, Legs, Moving, [&Bones, Spine](FCompactPoseBoneIndex Index) { return !IoAPose::IsUnder(Bones, Index, Spine); });
			// The hips turn with the steps; the chest stays square behind the guard.
			FCSPose<FCompactPose> Pose;
			Pose.InitPose(Guard);
			FTransform T = Pose.GetComponentSpaceTransform(Spine);
			T.SetRotation(Chest);
			Pose.SetComponentSpaceTransform(Spine, T);
			FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(Pose), Guard);
		}
		IoAPose::BlendInto(Output.Pose, Guard, FMath::SmoothStep(0.f, 1.f, Weight), [Root](FCompactPoseBoneIndex Index) { return Index != Root; });
		return true;
	}
};

UIoAPlayerAnimInstance::UIoAPlayerAnimInstance()
{
	auto Find = [](const TCHAR* Folder, const TCHAR* Name) -> UAnimSequence*
	{
		ConstructorHelpers::FObjectFinder<UAnimSequence> Finder(*FString::Printf(TEXT("%s/%s.%s"), Folder, Name, Name));
		return Finder.Object;
	};
	const TCHAR* Spear = TEXT("/Game/SpearCombatAnimationV1/Animation/IP");
	GuardPose = Find(Spear, TEXT("A_SpearCombatAnimationV1_BlockConstant_IP"));
	GuardHit = Find(Spear, TEXT("A_SpearCombatAnimationV1_BlockConstantHit_IP"));
	const TCHAR* Bow = TEXT("/Game/IoA/Animations/Arco");
	WalkForward = Find(Bow, TEXT("A_Arco_MirarAndar_Fwd"));
	WalkBackward = Find(Bow, TEXT("A_Arco_MirarAndar_Bwd"));
	WalkLeft = Find(Bow, TEXT("A_Arco_MirarAndar_Left"));
	WalkRight = Find(Bow, TEXT("A_Arco_MirarAndar_Right"));
}

FAnimInstanceProxy* UIoAPlayerAnimInstance::CreateAnimInstanceProxy()
{
	return new FIoAPlayerAnimProxy(this);
}
