#include "IoAClimbComponent.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "IoABuildComponent.h"
#include "IoABuildPiece.h"
#include "IoADoor.h"
#include "IoAPlaceableData.h"
#include "IoARecipeData.h"

namespace
{
	// The ladder mesh leans toward local -Y: its rungs are at Y = FootY at the floor and Y = TopY at the top.
	constexpr float FootY = -26.f;
	constexpr float TopY = -59.f;
	// Half the trapdoor opening: stepping off at the top lands beyond its -Y edge.
	constexpr float HatchHalf = 55.f;

	const UIoAPlaceableData* LadderData(const AIoABuildPiece* Piece)
	{
		const UIoARecipeData* Recipe = Piece ? Piece->GetRecipe() : nullptr;
		const UIoAPlaceableData* Placeable = Recipe ? Recipe->Placeable.Get() : nullptr;
		return Placeable && Placeable->Snap == EIoASnap::Ladder ? Placeable : nullptr;
	}

	/** Climbable height: the mesh height stretched by the piece's scale. */
	float HeightOf(const AIoABuildPiece* Piece)
	{
		const UIoAPlaceableData* Placeable = LadderData(Piece);
		return Placeable ? Placeable->Height * Piece->GetActorScale3D().Z : 0.f;
	}
}

UIoAClimbComponent::UIoAClimbComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// After the movement component, so the position set here is the one that sticks this frame.
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UIoAClimbComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	ACharacter* Character = Cast<ACharacter>(GetOwner());
	UCharacterMovementComponent* Move = Character ? Character->GetCharacterMovement() : nullptr;
	if (!Move || !Character->IsLocallyControlled() || !Character->GetCapsuleComponent())
	{
		return;
	}
	const float Radius = Character->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const float HalfHeight = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Feet = Character->GetActorLocation() - FVector(0.f, 0.f, HalfHeight);
	const bool bWas = Ladder.IsValid();

	// The ladder being held, or one the feet are at.
	AIoABuildPiece* On = Ladder.Get();
	FVector Local = FVector::ZeroVector;
	float Height = 0.f;
	if (On)
	{
		Height = HeightOf(On);
		Local = FRotator(0.f, On->GetActorRotation().Yaw, 0.f).UnrotateVector(Feet - On->GetActorLocation());
	}
	else
	{
		for (TActorIterator<AIoABuildPiece> It(GetWorld()); It; ++It)
		{
			const float H = HeightOf(*It);
			if (H <= 0.f)
			{
				continue;
			}
			const FVector L = FRotator(0.f, It->GetActorRotation().Yaw, 0.f).UnrotateVector(Feet - It->GetActorLocation());
			if (FMath::Abs(L.X) < 45.f && L.Y > -80.f && L.Y < 70.f && L.Z > -25.f && L.Z < H + 25.f)
			{
				On = *It;
				Local = L;
				Height = H;
				break;
			}
		}
	}
	if (!On || Height <= 0.f)
	{
		if (bWas)
		{
			LetGo(true);
		}
		return;
	}

	const FQuat Turn = FRotator(0.f, On->GetActorRotation().Yaw, 0.f).Quaternion();
	const FVector Toward = Turn.RotateVector(FVector(0.f, -1.f, 0.f));
	const FVector Input = Move->GetCurrentAcceleration().GetSafeNormal2D();
	const float Push = Input.IsNearlyZero() ? 0.f : FVector::DotProduct(Input, Toward);

	if (!bWas)
	{
		// From below: walk into it. From above: drop through the opening.
		const bool bGrab = (Local.Z < Height - 40.f && Push > 0.5f && !Move->IsFalling())
			|| (Move->IsFalling() && Local.Z < Height - 10.f && Local.Z > 20.f);
		if (!bGrab)
		{
			return;
		}
		Grab(On);
	}
	if (Character->bPressedJump)
	{
		LetGo(true);
		return;
	}

	const float Climb = Push > 0.3f ? 1.f : Push < -0.3f ? -1.f : 0.f;
	if (UAnimInstance* Anim = Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr)
	{
		if (ClimbMontage)
		{
			if (!Anim->Montage_IsPlaying(ClimbMontage))
			{
				Anim->Montage_Play(ClimbMontage, 1.f);
				const FName Section = ClimbMontage->GetSectionName(0);
				Anim->Montage_SetNextSection(Section, Section, ClimbMontage);
			}
			Anim->Montage_SetPlayRate(ClimbMontage, Climb * ClimbSpeed / MontageSpeed);
		}
	}
	Character->SetActorRotation(FRotator(0.f, Toward.Rotation().Yaw, 0.f));

	if (Climb > 0.f && Local.Z + HalfHeight * 2.f > Height - 25.f)
	{
		PushHatchOpen(On, Height);
	}

	float Z = Local.Z + Climb * ClimbSpeed * DeltaTime;
	if (Z <= 0.f)
	{
		LetGo(false);  // back on the floor below
		return;
	}
	if (Z >= Height + 2.f && Push > 0.3f)
	{
		// Over the top: step off onto the floor beyond the edge of the opening.
		LetGo(false);
		const FVector Off = On->GetActorLocation() + Turn.RotateVector(FVector(0.f, -HatchHalf - Radius - 12.f, Height)) + FVector(0.f, 0.f, HalfHeight + 3.f);
		Character->SetActorLocation(Off, false, nullptr, ETeleportType::TeleportPhysics);
		return;
	}
	Z = FMath::Min(Z, Height + 2.f);
	const float Line = FMath::Lerp(FootY, TopY, FMath::Clamp(Z / Height, 0.f, 1.f)) + Radius + 4.f;
	const FVector Target = On->GetActorLocation() + Turn.RotateVector(FVector(0.f, Line, Z)) + FVector(0.f, 0.f, HalfHeight);
	// Onto the ladder line first, then up or down swept, so a closed trapdoor stops the head.
	const FVector Now = Character->GetActorLocation();
	Character->SetActorLocation(FVector(Target.X, Target.Y, Now.Z), false, nullptr, ETeleportType::TeleportPhysics);
	Character->SetActorLocation(Target, true);
	Move->Velocity = FVector::ZeroVector;
}

void UIoAClimbComponent::Grab(AIoABuildPiece* InLadder)
{
	Ladder = InLadder;
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	UCharacterMovementComponent* Move = Character->GetCharacterMovement();
	Move->StopMovementImmediately();
	Move->SetMovementMode(MOVE_Flying);
}

void UIoAClimbComponent::LetGo(bool bFalling)
{
	Ladder = nullptr;
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (UAnimInstance* Anim = Character && Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr)
	{
		if (ClimbMontage)
		{
			Anim->Montage_Stop(0.2f, ClimbMontage);
		}
	}
	if (UCharacterMovementComponent* Move = Character ? Character->GetCharacterMovement() : nullptr)
	{
		Move->SetMovementMode(bFalling ? MOVE_Falling : MOVE_Walking);
	}
}

void UIoAClimbComponent::PushHatchOpen(const AIoABuildPiece* OnLadder, float Height)
{
	const double Now = GetWorld()->GetTimeSeconds();
	UIoABuildComponent* Build = GetOwner()->FindComponentByClass<UIoABuildComponent>();
	if (!Build || Now - LastHatchPush < 1.0)
	{
		return;
	}
	const FVector Top = OnLadder->GetActorLocation() + FVector(0.f, 0.f, Height);
	for (TActorIterator<AIoATrapdoor> It(GetWorld()); It; ++It)
	{
		if (!It->IsOpen() && FVector::Dist(It->GetActorLocation(), Top) < 60.f)
		{
			LastHatchPush = Now;
			Build->RequestToggle(*It);
			return;
		}
	}
}
