#include "IoAStaminaComponent.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "IoAInventoryComponent.h"
#include "IoAVitalsComponent.h"
#include "Net/UnrealNetwork.h"

UIoAStaminaComponent::UIoAStaminaComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

void UIoAStaminaComponent::BeginPlay()
{
	Super::BeginPlay();
	Stamina = MaxStamina;
	// From the class: the live values change while aiming, sprinting or guarding.
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		const UCharacterMovementComponent* Defaults = Character->GetClass()->GetDefaultObject<ACharacter>()->GetCharacterMovement();
		RunSpeed = Defaults->MaxWalkSpeed;
		bOrientToMovement = Defaults->bOrientRotationToMovement;
	}
}

void UIoAStaminaComponent::BindInput(UEnhancedInputComponent* Input)
{
	if (SprintAction)
	{
		Input->BindAction(SprintAction, ETriggerEvent::Started, this, &UIoAStaminaComponent::OnSprintPressed);
		Input->BindAction(SprintAction, ETriggerEvent::Completed, this, &UIoAStaminaComponent::OnSprintReleased);
	}
	if (GuardAction)
	{
		Input->BindAction(GuardAction, ETriggerEvent::Started, this, &UIoAStaminaComponent::OnGuardPressed);
		Input->BindAction(GuardAction, ETriggerEvent::Completed, this, &UIoAStaminaComponent::OnGuardReleased);
	}
	if (DodgeAction)
	{
		Input->BindAction(DodgeAction, ETriggerEvent::Started, this, &UIoAStaminaComponent::Dodge);
	}
}

bool UIoAStaminaComponent::IsDodging() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() < DodgeUntil;
}

bool UIoAStaminaComponent::CanAct() const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UIoAInventoryComponent* Inv = GetOwner()->FindComponentByClass<UIoAInventoryComponent>();
	const UIoAVitalsComponent* Vitals = GetOwner()->FindComponentByClass<UIoAVitalsComponent>();
	return Character && Character->GetCharacterMovement()->IsMovingOnGround() && Inv && !Inv->IsDrawingBow() && !Inv->PilotedBoat()
		&& !(Vitals && Vitals->IsDead()) && !(Character->IsLocallyControlled() && Inv->IsAnyScreenOpen());
}

bool UIoAStaminaComponent::CanGuard() const
{
	const UIoAInventoryComponent* Inv = GetOwner()->FindComponentByClass<UIoAInventoryComponent>();
	const UIoAItemData* Tool = Inv ? Inv->GetEquipped(EIoAEquipSlot::Hand) : nullptr;
	return Tool && Tool->CanGuard();
}

void UIoAStaminaComponent::SetSprintHeld(bool bHeld)
{
	if (bWantsSprint != bHeld)
	{
		bWantsSprint = bHeld;
		if (!GetOwner()->HasAuthority())
		{
			Server_SetWants(bWantsSprint, bWantsGuard);
		}
	}
}

void UIoAStaminaComponent::SetGuardHeld(bool bHeld)
{
	if (bWantsGuard != bHeld)
	{
		bWantsGuard = bHeld;
		if (!GetOwner()->HasAuthority())
		{
			Server_SetWants(bWantsSprint, bWantsGuard);
		}
	}
}

void UIoAStaminaComponent::Server_SetWants_Implementation(bool bSprint, bool bGuard)
{
	bWantsSprint = bSprint;
	bWantsGuard = bGuard;
}

void UIoAStaminaComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return;
	}
	if (Character->IsLocallyControlled())
	{
		// A screen opened with the button down swallows its release.
		const UIoAInventoryComponent* Inv = GetOwner()->FindComponentByClass<UIoAInventoryComponent>();
		if (Inv && Inv->IsAnyScreenOpen())
		{
			SetSprintHeld(false);
			SetGuardHeld(false);
		}
	}
	if (GetOwner()->HasAuthority() || Character->IsLocallyControlled())
	{
		UpdateStates();
	}
	// The run animation is made for the normal run: its steps keep up with the sprint. Montages never play during it.
	Character->GetMesh()->GlobalAnimRateScale = bSprinting ? SprintScale : 1.f;

	if (GetOwner()->HasAuthority())
	{
		if (bSprinting && Character->GetCharacterMovement()->IsMovingOnGround())
		{
			Spend(MaxStamina / SprintSeconds * DeltaTime);
		}
		else if (GetWorld()->GetTimeSeconds() - LastSpendTime >= RegenDelay)
		{
			Stamina = FMath::Min(MaxStamina, Stamina + MaxStamina / RegenSeconds * DeltaTime);
		}
		if (Stamina >= RecoverStamina)
		{
			bExhausted = false;
		}
	}
}

void UIoAStaminaComponent::UpdateStates()
{
	const ACharacter* Character = CastChecked<ACharacter>(GetOwner());
	UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	const UAnimInstance* Anim = Character->GetMesh()->GetAnimInstance();
	// A swing, a flinch or a roll first plays out.
	const bool bFree = CanAct() && !bExhausted && !IsDodging() && !(Anim && Anim->IsAnyMontagePlaying());
	SetGuarding(bWantsGuard && bFree && CanGuard());

	// A jump out of a sprint keeps its speed.
	const bool bJumping = bSprinting && Movement->IsFalling();
	bSprinting = bWantsSprint && !bGuarding && (bFree || bJumping) && Movement->Velocity.SizeSquared2D() > FMath::Square(50.f);

	const UIoAInventoryComponent* Inv = GetOwner()->FindComponentByClass<UIoAInventoryComponent>();
	if (!(Inv && Inv->IsDrawingBow()))
	{
		Movement->MaxWalkSpeed = RunSpeed * (bGuarding ? GuardWalkScale : bSprinting ? SprintScale : 1.f);
	}
}

void UIoAStaminaComponent::SetGuarding(bool bNew)
{
	if (bGuarding == bNew)
	{
		return;
	}
	bGuarding = bNew;
	// Behind the guard the player faces where the camera looks and steps in any direction.
	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		Character->bUseControllerRotationYaw = bGuarding;
		Character->GetCharacterMovement()->bOrientRotationToMovement = !bGuarding && bOrientToMovement;
	}
	OnRep_Guarding();
}

void UIoAStaminaComponent::OnRep_Guarding()
{
	if (UIoAInventoryComponent* Inv = GetOwner()->FindComponentByClass<UIoAInventoryComponent>())
	{
		Inv->SetGuardGrip(bGuarding);
	}
}

void UIoAStaminaComponent::Spend(float Amount)
{
	Stamina = FMath::Max(0.f, Stamina - Amount);
	LastSpendTime = GetWorld()->GetTimeSeconds();
	if (Stamina <= 0.f)
	{
		bExhausted = true;
	}
}

bool UIoAStaminaComponent::TrySpend(float Cost)
{
	if (Stamina < Cost)
	{
		return false;
	}
	Spend(Cost);
	return true;
}

void UIoAStaminaComponent::SetStamina(float Value)
{
	Stamina = FMath::Clamp(Value, 0.f, MaxStamina);
	LastSpendTime = GetWorld()->GetTimeSeconds();
	bExhausted = Stamina <= 0.f;
}

float UIoAStaminaComponent::TakeOnGuard(float Amount, const AActor* Attacker, bool& bOutBlocked)
{
	bOutBlocked = false;
	if (GetWorld()->GetTimeSeconds() < SafeUntil)
	{
		return 0.f;
	}
	if (!bGuarding || !Attacker)
	{
		return Amount;
	}
	const FVector ToAttacker = (Attacker->GetActorLocation() - GetOwner()->GetActorLocation()).GetSafeNormal2D();
	if (FVector::DotProduct(GetOwner()->GetActorForwardVector(), ToAttacker) < FMath::Cos(FMath::DegreesToRadians(GuardAngle)))
	{
		return Amount;
	}
	if (!TrySpend(GuardCost))
	{
		// Too tired to hold it: the guard opens and the blow lands whole.
		Spend(Stamina);
		SetGuarding(false);
		return Amount;
	}
	bOutBlocked = true;
	Multicast_Blocked();
	return Amount * (1.f - GuardProtection);
}

void UIoAStaminaComponent::Multicast_Blocked_Implementation()
{
	LastBlockTime = GetWorld()->GetTimeSeconds();
}

void UIoAStaminaComponent::Dodge()
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !CanAct() || IsDodging())
	{
		return;
	}
	if (Stamina < DodgeCost)
	{
		if (UIoAInventoryComponent* Inv = GetOwner()->FindComponentByClass<UIoAInventoryComponent>())
		{
			Inv->OnNotice.Broadcast(FText::FromString(TEXT("Sem fôlego")));
		}
		return;
	}
	FVector Direction = Character->GetLastMovementInputVector().GetSafeNormal2D();
	if (Direction.IsNearlyZero())
	{
		Direction = Character->GetActorForwardVector().GetSafeNormal2D();
	}
	if (GetOwner()->HasAuthority())
	{
		Server_Dodge_Implementation(Direction);
	}
	else
	{
		StartDodge(Direction);
		PlayDodge();
		Server_Dodge(Direction);
	}
}

void UIoAStaminaComponent::Server_Dodge_Implementation(FVector_NetQuantizeNormal Direction)
{
	const FVector Flat = FVector(Direction).GetSafeNormal2D();
	if (Flat.IsNearlyZero() || !CanAct() || IsDodging() || !TrySpend(DodgeCost))
	{
		return;
	}
	SafeUntil = GetWorld()->GetTimeSeconds() + DodgeSafeTime;
	if (UIoAInventoryComponent* Inv = GetOwner()->FindComponentByClass<UIoAInventoryComponent>())
	{
		Inv->CancelAttack(DodgeTime);
	}
	StartDodge(Flat);
	Multicast_Dodge();
}

void UIoAStaminaComponent::Multicast_Dodge_Implementation()
{
	// The rolling player's own machine already showed it (the host's plays it here).
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (Character && (GetOwner()->HasAuthority() || !Character->IsLocallyControlled()))
	{
		PlayDodge();
	}
}

void UIoAStaminaComponent::PlayDodge()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (Character && DodgeMontage)
	{
		Character->PlayAnimMontage(DodgeMontage);
		if (UIoAInventoryComponent* Inv = GetOwner()->FindComponentByClass<UIoAInventoryComponent>())
		{
			Inv->RestoreCarryGrip();
		}
	}
}

void UIoAStaminaComponent::StartDodge(const FVector& Direction)
{
	ACharacter* Character = CastChecked<ACharacter>(GetOwner());
	DodgeUntil = GetWorld()->GetTimeSeconds() + DodgeTime;
	SetGuarding(false);
	bSprinting = false;
	Character->SetActorRotation(Direction.Rotation());

	const TSharedPtr<FRootMotionSource_ConstantForce> Push = MakeShared<FRootMotionSource_ConstantForce>();
	Push->InstanceName = TEXT("IoADodge");
	Push->AccumulateMode = ERootMotionAccumulateMode::Override;
	// Gravity still pulls, so the roll follows slopes instead of floating.
	Push->Settings.SetFlag(ERootMotionSourceSettingsFlags::IgnoreZAccumulate);
	Push->Priority = 6;
	Push->Force = Direction * (DodgeDistance / DodgeTime);
	Push->Duration = DodgeTime;
	Push->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::ClampVelocity;
	Push->FinishVelocityParams.ClampVelocity = RunSpeed * 0.5f;
	UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	Movement->RemoveRootMotionSource(TEXT("IoALunge"));
	Movement->ApplyRootMotionSource(Push);
}

void UIoAStaminaComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UIoAStaminaComponent, Stamina, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UIoAStaminaComponent, bExhausted, COND_OwnerOnly);
	// The owner predicts these.
	DOREPLIFETIME_CONDITION(UIoAStaminaComponent, bSprinting, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(UIoAStaminaComponent, bGuarding, COND_SkipOwner);
}

namespace
{
	// Tests: IoA.Stamina 20 sets every player's stamina (server).
	FAutoConsoleCommandWithWorldAndArgs GStaminaCommand(
		TEXT("IoA.Stamina"),
		TEXT("IoA.Stamina <0-100>: sets every player's stamina, 0 = exhausted (server, tests)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (!World || Args.Num() == 0)
			{
				return;
			}
			for (TActorIterator<ACharacter> It(World); It; ++It)
			{
				if (UIoAStaminaComponent* Found = It->FindComponentByClass<UIoAStaminaComponent>(); Found && It->HasAuthority())
				{
					Found->SetStamina(FCString::Atof(*Args[0]));
				}
			}
		}));
}
