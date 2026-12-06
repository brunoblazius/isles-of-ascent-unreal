#include "IoAAnimal.h"

#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "IoAInventoryComponent.h"
#include "IoAVitalsComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

namespace
{
	/** Ground lower than this is the beach or the sea: animals keep away from it. */
	constexpr float MinGroundZ = 80.f;
	constexpr float LookInterval = 0.25f;
}

AIoAAnimal::AIoAAnimal()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	bUseControllerRotationYaw = false;
	GetCapsuleComponent()->InitCapsuleSize(38.f, 42.f);
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.f, 300.f, 0.f);
	Movement->MaxWalkSpeed = WalkSpeed;
	GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
}

void AIoAAnimal::BeginPlay()
{
	Super::BeginPlay();
	Health = MaxHealth;
	if (HasAuthority())
	{
		if (Home.IsZero())
		{
			Home = GetActorLocation();
		}
		StartRest();
	}
}

void AIoAAnimal::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority() && !bDead)
	{
		ThinkServer(DeltaSeconds);
	}
	UpdateAnimation();
}

void AIoAAnimal::ThinkServer(float DeltaSeconds)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now < OneShotUntil)
	{
		// Mid attack or flinch: stand.
		return;
	}

	// Who is around (a few times a second).
	if (Now >= NextLookTime)
	{
		NextLookTime = Now + LookInterval;
		const bool bAngry = Now < AngryUntil && Health > MaxHealth * 0.3f;
		AActor* Near = NearestPlayer(bAngry ? NoticeRange * 3.f : NoticeRange);
		if (Near)
		{
			Threat = Near;
			if (bAngry)
			{
				Mood = EMood::Charge;
			}
			else if (Mood != EMood::Flee)
			{
				Mood = EMood::Flee;
				MoodUntil = Now + 5.f;
				bEating = false;
			}
		}
		else if (Mood == EMood::Charge || (Mood == EMood::Flee && Now >= MoodUntil))
		{
			Threat.Reset();
			StartRest();
		}
	}

	switch (Mood)
	{
	case EMood::Rest:
		if (Now >= MoodUntil)
		{
			PickWanderPoint();
		}
		break;
	case EMood::Wander:
		if (FVector::Dist2D(GetActorLocation(), WanderPoint) < 90.f || Now >= MoodUntil)
		{
			StartRest();
		}
		else
		{
			MoveTowards(WanderPoint, WalkSpeed);
		}
		break;
	case EMood::Flee:
		if (const AActor* From = Threat.Get())
		{
			FVector Away = (GetActorLocation() - From->GetActorLocation()).GetSafeNormal2D();
			// Running into the sea is no escape: bend back towards home when the ground ahead is too low.
			FVector Ground;
			if (!IsGoodGround(GetActorLocation() + Away * 300.f, Ground))
			{
				Away = (Away + (Home - GetActorLocation()).GetSafeNormal2D() * 1.5f).GetSafeNormal2D();
			}
			MoveTowards(GetActorLocation() + Away * 500.f, RunSpeed);
		}
		break;
	case EMood::Charge:
		if (AActor* Victim = Threat.Get())
		{
			if (FVector::Dist2D(GetActorLocation(), Victim->GetActorLocation()) <= AttackRange)
			{
				if (Now - LastAttackTime >= AttackCooldown)
				{
					Attack(Victim);
				}
			}
			else
			{
				MoveTowards(Victim->GetActorLocation(), RunSpeed);
			}
		}
		break;
	}
}

void AIoAAnimal::PickWanderPoint()
{
	for (int32 Try = 0; Try < 8; ++Try)
	{
		const FVector Candidate = Home + FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).Vector() * FMath::FRandRange(200.f, WanderRadius);
		FVector Ground;
		if (IsGoodGround(Candidate, Ground))
		{
			WanderPoint = Ground;
			Mood = EMood::Wander;
			MoodUntil = GetWorld()->GetTimeSeconds() + 20.f;
			bEating = false;
			return;
		}
	}
	StartRest();
}

void AIoAAnimal::StartRest()
{
	Mood = EMood::Rest;
	MoodUntil = GetWorld()->GetTimeSeconds() + FMath::FRandRange(3.f, 9.f);
	bEating = FMath::FRand() < 0.5f;
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
}

void AIoAAnimal::MoveTowards(const FVector& Point, float Speed)
{
	GetCharacterMovement()->MaxWalkSpeed = Speed;
	const FVector Direction = (Point - GetActorLocation()).GetSafeNormal2D();
	if (!Direction.IsNearlyZero())
	{
		AddMovementInput(Direction);
	}
}

void AIoAAnimal::Attack(AActor* Victim)
{
	LastAttackTime = GetWorld()->GetTimeSeconds();
	const FVector ToVictim = (Victim->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	SetActorRotation(ToVictim.Rotation());
	PlayOnce(AttackAnim);
	// The tusks land partway through; a victim who stepped away by then is missed.
	TWeakObjectPtr<AActor> WeakVictim = Victim;
	FTimerHandle Timer;
	GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(this, [this, WeakVictim]
	{
		AActor* Target = WeakVictim.Get();
		UIoAVitalsComponent* Vitals = Target ? Target->FindComponentByClass<UIoAVitalsComponent>() : nullptr;
		if (!bDead && Vitals && FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) <= AttackRange * 1.3f)
		{
			Vitals->ApplyDamage(AttackDamage);
		}
	}), FMath::Max(AttackImpactDelay, 0.01f), false);
}

void AIoAAnimal::TakeHit(float Damage, AActor* From)
{
	if (!HasAuthority() || bDead || Damage <= 0.f)
	{
		return;
	}
	Health -= Damage;
	if (Health <= 0.f)
	{
		Die();
		return;
	}
	PlayOnce(HitAnim);
	Threat = From;
	bEating = false;
	if (FMath::FRand() < ChargeChance && Health > MaxHealth * 0.3f)
	{
		Mood = EMood::Charge;
		AngryUntil = GetWorld()->GetTimeSeconds() + 12.f;
	}
	else
	{
		Mood = EMood::Flee;
		MoodUntil = GetWorld()->GetTimeSeconds() + 6.f;
	}
}

void AIoAAnimal::Die()
{
	bDead = true;
	bEating = false;
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	// Players walk over the carcass.
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	OnRep_Dead();
	SetLifeSpan(CarcassLifetime);
	OnDied.Broadcast(this);
}

void AIoAAnimal::OnRep_Dead()
{
	if (bDead && DeathAnim)
	{
		// Stays on the last frame (lying on its side).
		GetMesh()->PlayAnimation(DeathAnim, false);
		CurrentLoop = nullptr;
		OneShotUntil = TNumericLimits<float>::Max();
	}
}

bool AIoAAnimal::Skin(UIoAInventoryComponent* Inventory)
{
	if (!HasAuthority() || !bDead || !Inventory || IsActorBeingDestroyed())
	{
		return false;
	}
	for (const FIoAItemStack& Stack : Loot)
	{
		if (Stack.Item && Stack.Count > 0)
		{
			Inventory->AddItem(Stack.Item, Stack.Count);
		}
	}
	Destroy();
	return true;
}

AActor* AIoAAnimal::NearestPlayer(float Range) const
{
	AActor* Best = nullptr;
	float BestDistance = Range;
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		const UIoAVitalsComponent* Vitals = It->FindComponentByClass<UIoAVitalsComponent>();
		if (!Vitals || Vitals->IsDead())
		{
			continue;
		}
		const float Distance = FVector::Dist2D(It->GetActorLocation(), GetActorLocation());
		if (Distance < BestDistance)
		{
			Best = *It;
			BestDistance = Distance;
		}
	}
	return Best;
}

bool AIoAAnimal::IsGoodGround(const FVector& Point, FVector& OutGround) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(IoAAnimalGround), false, this);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Point + FVector(0.f, 0.f, 3000.f), Point - FVector(0.f, 0.f, 3000.f), ECC_Visibility, Params))
	{
		return false;
	}
	OutGround = Hit.ImpactPoint;
	return Hit.ImpactPoint.Z > MinGroundZ && Hit.ImpactNormal.Z > 0.75f;
}

void AIoAAnimal::PlayOnce(UAnimSequence* Anim)
{
	if (Anim)
	{
		Multicast_PlayOnce(Anim);
	}
}

void AIoAAnimal::Multicast_PlayOnce_Implementation(UAnimSequence* Anim)
{
	if (bDead || !Anim)
	{
		return;
	}
	GetMesh()->PlayAnimation(Anim, false);
	GetMesh()->SetPlayRate(1.f);
	CurrentLoop = nullptr;
	OneShotUntil = GetWorld()->GetTimeSeconds() + Anim->GetPlayLength();
}

void AIoAAnimal::UpdateAnimation()
{
	if (bDead || GetWorld()->GetTimeSeconds() < OneShotUntil)
	{
		return;
	}
	const float Speed = GetVelocity().Size2D();
	UAnimSequence* Want = Speed > WalkSpeed * 1.4f ? RunAnim.Get() : Speed > 15.f ? WalkAnim.Get() : (bEating && EatAnim ? EatAnim.Get() : IdleAnim.Get());
	if (Want && Want != CurrentLoop)
	{
		GetMesh()->PlayAnimation(Want, true);
		CurrentLoop = Want;
	}
	// The legs keep pace with the ground.
	float Rate = 1.f;
	if (Want == WalkAnim && WalkAnimSpeed > 0.f)
	{
		Rate = FMath::Clamp(Speed / WalkAnimSpeed, 0.6f, 2.5f);
	}
	else if (Want == RunAnim && RunAnimSpeed > 0.f)
	{
		Rate = FMath::Clamp(Speed / RunAnimSpeed, 0.6f, 2.f);
	}
	GetMesh()->SetPlayRate(Rate);
}

void AIoAAnimal::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIoAAnimal, bDead);
	DOREPLIFETIME(AIoAAnimal, bEating);
}
