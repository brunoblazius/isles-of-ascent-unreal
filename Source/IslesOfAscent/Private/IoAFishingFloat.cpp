#include "IoAFishingFloat.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "IoABoat.h"
#include "IoAInventoryComponent.h"
#include "IoAItemData.h"
#include "IoAVitalsComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "WaterBodyActor.h"

namespace
{
	constexpr float CastDelay = 0.45f;    // the rod swings before the float leaves (s)
	constexpr float CastFlightSeconds = 0.8f;
	constexpr float FlightHeight = 220.f; // top of the arc (cm)
	constexpr float ReelSeconds = 0.55f;
	constexpr float FloatScale = 2.2f;    // larger than life, to be seen from the rod
	constexpr float FloatRise = 3.f;      // its middle above the sea: the sea is drawn about 5 cm below the wave query (cm)
	constexpr float LineWidth = 1.5f;     // times StringMesh's
	constexpr int32 LinePieces = 8;
	constexpr float MinDepth = 35.f;      // shallower than this is not worth a cast (cm)

	FAutoConsoleVariable CVarFastBites(TEXT("IoA.FishFast"), 0, TEXT("1: fish bite after a second; 2: the same, but never let go (server, tests)."));

	bool SeaAt(const UWorld* World, const FVector& Where, bool bWaves, float& OutZ)
	{
		return AIoABoat::WaterSurfaceAt(World, Where, bWaves, OutZ);
	}
}

AIoAFishingFloat::AIoAFishingFloat()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;  // after the hands: the line starts at this frame's rod tip
	bReplicates = true;
	bAlwaysRelevant = true;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Fish = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Fish"));
	Fish->SetupAttachment(RootComponent);
	Fish->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Fish->SetVisibility(false);
}

void AIoAFishingFloat::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIoAFishingFloat, Rod);
	DOREPLIFETIME(AIoAFishingFloat, Caught);
	DOREPLIFETIME(AIoAFishingFloat, Spot);
	DOREPLIFETIME(AIoAFishingFloat, State);
}

bool AIoAFishingFloat::FindSpot(const AActor* Angler, const UIoAItemData* Rod, const FVector& Aim, FVector& OutSpot, float& OutDepth)
{
	const UWorld* World = Angler ? Angler->GetWorld() : nullptr;
	if (!World || !Rod)
	{
		return false;
	}
	const FVector Here = Angler->GetActorLocation();
	const FVector Out = (Aim - Here).GetSafeNormal2D();
	const float Distance = FVector::Dist2D(Aim, Here);
	if (Out.IsNearlyZero() || Distance < 150.f)
	{
		return false;
	}
	OutSpot = Here + Out * FMath::Min(Distance, Rod->CastRange);
	float Sea = 0.f;
	// Too far below (a cliff) is out of reach too.
	if (!SeaAt(World, OutSpot, false, Sea) || Here.Z - Sea > Rod->CastRange)
	{
		return false;
	}
	OutSpot.Z = Sea;

	// The first solid thing from above: the sea bed, or something in the way (sand, a rock, a boat).
	FCollisionObjectQueryParams Solid;
	Solid.AddObjectTypesToQuery(ECC_WorldStatic);
	Solid.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(IoAFishing), false, Angler);
	TArray<FHitResult> Hits;
	World->LineTraceMultiByObjectType(Hits, OutSpot + FVector(0.f, 0.f, 300.f), OutSpot - FVector(0.f, 0.f, 5000.f), Solid, Params);
	float Bed = Sea - 5000.f;
	for (const FHitResult& Hit : Hits)
	{
		const AActor* Other = Hit.GetActor();
		if (Hit.bBlockingHit || Hit.GetComponent())
		{
			if (!Other || Other->IsA<AWaterBody>() || Other->IsA<APawn>() || Other->IsA<AIoAFishingFloat>()
				|| Hit.GetComponent()->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block)
			{
				continue;
			}
			Bed = FMath::Max(Bed, static_cast<float>(Hit.ImpactPoint.Z));
		}
	}
	OutDepth = Sea - Bed;
	return OutDepth >= MinDepth;
}

AIoAFishingFloat* AIoAFishingFloat::CastLine(APawn* Angler, UIoAItemData* Rod, const FVector& Spot, float Depth)
{
	const FTransform Where(Angler->GetActorLocation());
	AIoAFishingFloat* Float = Angler->GetWorld()->SpawnActorDeferred<AIoAFishingFloat>(StaticClass(), Where, Angler, Angler, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Float)
	{
		Float->Rod = Rod;
		Float->Spot = Spot;
		Float->Depth = Depth;
		Float->FinishSpawning(Where);
	}
	return Float;
}

void AIoAFishingFloat::BeginPlay()
{
	Super::BeginPlay();
	if (Rod)
	{
		Mesh->SetStaticMesh(Rod->FloatMesh);
		Mesh->SetRelativeScale3D(FVector(FloatScale));
		for (int32 Index = 0; Index < LinePieces && Rod->StringMesh && GetNetMode() != NM_DedicatedServer; ++Index)
		{
			UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
			Piece->SetStaticMesh(Rod->StringMesh);
			Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Piece->SetCastShadow(false);
			Piece->SetUsingAbsoluteLocation(true);
			Piece->SetUsingAbsoluteRotation(true);
			Piece->SetUsingAbsoluteScale(true);
			Piece->SetupAttachment(RootComponent);
			Piece->RegisterComponent();
			Line.Add(Piece);
		}
	}
	if (HasAuthority())
	{
		WaitForBite();
		NextTime += CastDelay + CastFlightSeconds;
	}
}

void AIoAFishingFloat::WaitForBite()
{
	const bool bFast = CVarFastBites->GetInt() > 0;
	NextTime = GetWorld()->GetTimeSeconds() + (bFast || !Rod ? 1.f : FMath::FRandRange(Rod->BiteMinSeconds, FMath::Max(Rod->BiteMinSeconds, Rod->BiteMaxSeconds)));
}

bool AIoAFishingFloat::IsFlying() const
{
	return State == EIoAFishing::Waiting && Age < CastDelay + CastFlightSeconds;
}

void AIoAFishingFloat::SetState(EIoAFishing NewState)
{
	State = NewState;
	OnRep_State();
	ForceNetUpdate();
}

void AIoAFishingFloat::OnRep_State()
{
	StateAge = 0.f;
	if (State == EIoAFishing::Bite)
	{
		PlayWaterSound(Rod ? Rod->BiteSound : nullptr, 1.f);
	}
	else if (State == EIoAFishing::Reeling)
	{
		ReelFrom = GetActorLocation();
		// An empty line barely stirs the water.
		PlayWaterSound(Rod ? Rod->ReelSound : nullptr, Caught ? 1.f : 0.35f);
		if (Caught && Caught->HeldMesh)
		{
			Fish->SetStaticMesh(Caught->HeldMesh);
			// Hangs by its mouth below the float, which no longer has to be seen from afar.
			Fish->SetRelativeLocation(FVector(0.f, 0.f, -14.f));
			Mesh->SetRelativeScale3D(FVector(1.f));
			Fish->SetVisibility(true);
		}
	}
}

void AIoAFishingFloat::PlayWaterSound(USoundBase* Sound, float Volume) const
{
	if (Sound && GetNetMode() != NM_DedicatedServer)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation(), Volume, FMath::FRandRange(0.9f, 1.1f));
	}
}

bool AIoAFishingFloat::StillFishing() const
{
	const ACharacter* Angler = Cast<ACharacter>(GetOwner());
	const UIoAInventoryComponent* Inv = Angler ? Angler->FindComponentByClass<UIoAInventoryComponent>() : nullptr;
	const UIoAVitalsComponent* Vitals = Angler ? Angler->FindComponentByClass<UIoAVitalsComponent>() : nullptr;
	return Inv && Rod && Inv->GetEquipped(EIoAEquipSlot::Hand) == Rod && !(Vitals && Vitals->IsDead())
		&& !Inv->PilotedBoat() && !Angler->GetCharacterMovement()->IsSwimming()
		&& FVector::Dist2D(Angler->GetActorLocation(), Spot) < Rod->CastRange + 400.f;
}

void AIoAFishingFloat::Reel()
{
	if (State == EIoAFishing::Reeling)
	{
		return;
	}
	if (State == EIoAFishing::Bite && Rod)
	{
		const bool bBig = Rod->DeepCatch && Depth >= Rod->DeepWater && FMath::FRand() < Rod->DeepChance;
		Caught = bBig ? Rod->DeepCatch : Rod->Catch;
	}
	SetState(EIoAFishing::Reeling);
	NextTime = GetWorld()->GetTimeSeconds() + ReelSeconds;
}

FVector AIoAFishingFloat::RodTip() const
{
	const AActor* Angler = GetOwner();
	if (!Angler)
	{
		return GetActorLocation();
	}
	TInlineComponentArray<UStaticMeshComponent*> Parts(Angler);
	for (const UStaticMeshComponent* Part : Parts)
	{
		if (Part->GetFName() == TEXT("HeldTool") && Rod)
		{
			return Part->GetComponentTransform().TransformPosition(Rod->RodTip);
		}
	}
	return Angler->GetActorLocation() + FVector(0.f, 0.f, 80.f);
}

void AIoAFishingFloat::DrawLine(const FVector& From, const FVector& To)
{
	// Hangs a little while nothing pulls on it.
	const float Sag = State == EIoAFishing::Waiting ? FVector::Dist(From, To) * 0.07f : 0.f;
	FVector Last = From;
	for (int32 Index = 0; Index < Line.Num(); ++Index)
	{
		const float T = static_cast<float>(Index + 1) / Line.Num();
		FVector Next = FMath::Lerp(From, To, T) - FVector(0.f, 0.f, Sag * 4.f * T * (1.f - T));
		Next.Z = FMath::Max(Next.Z, FMath::Min(From.Z, Spot.Z + 6.f));  // lies on the sea instead of sinking
		const FVector Along = Next - Last;
		Line[Index]->SetWorldTransform(FTransform(Along.Rotation(), Last, FVector(Along.Size() / 100.f, LineWidth, LineWidth)));
		Last = Next;
	}
}

void AIoAFishingFloat::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	StateAge += DeltaSeconds;

	if (HasAuthority())
	{
		const float Now = GetWorld()->GetTimeSeconds();
		APawn* Angler = Cast<APawn>(GetOwner());
		UIoAInventoryComponent* Inv = Angler ? Angler->FindComponentByClass<UIoAInventoryComponent>() : nullptr;
		if (State != EIoAFishing::Reeling && !StillFishing())
		{
			Destroy();
			return;
		}
		if (Now >= NextTime)
		{
			if (State == EIoAFishing::Reeling)
			{
				if (Caught && Inv)
				{
					Inv->AddItemOrDrop(Caught, 1);
					if (Rod && Inv->GetEquipped(EIoAEquipSlot::Hand) == Rod)
					{
						Inv->WearEquipped(EIoAEquipSlot::Hand, 1.f);
					}
				}
				Destroy();
				return;
			}
			if (State == EIoAFishing::Waiting)
			{
				SetState(EIoAFishing::Bite);
				NextTime = Now + (CVarFastBites->GetInt() > 1 ? 60.f : Rod->BiteWindow);
			}
			else
			{
				SetState(EIoAFishing::Waiting);
				WaitForBite();
				if (Inv)
				{
					Inv->SendNotice(FText::FromString(TEXT("O peixe escapou")));
				}
			}
		}
	}
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	const FVector Tip = RodTip();
	FVector Where = Spot;
	if (State == EIoAFishing::Reeling)
	{
		const float T = FMath::Clamp(StateAge / ReelSeconds, 0.f, 1.f);
		const FVector Hands = GetOwner() ? GetOwner()->GetActorLocation() + GetOwner()->GetActorForwardVector() * 45.f : FVector(Spot);
		Where = FMath::Lerp(ReelFrom, Hands, T) + FVector(0.f, 0.f, 120.f * FMath::Sin(T * UE_PI));
		Fish->SetRelativeRotation(FRotator(70.f + 25.f * FMath::Sin(StateAge * 38.f), 0.f, 0.f));
	}
	else if (Age < CastDelay)
	{
		Where = Tip - FVector(0.f, 0.f, 25.f);
	}
	else if (IsFlying())
	{
		const float T = (Age - CastDelay) / CastFlightSeconds;
		Where = FMath::Lerp(Tip, FVector(Spot), T) + FVector(0.f, 0.f, FlightHeight * 4.f * T * (1.f - T));
	}
	else
	{
		float Sea = Spot.Z;
		SeaAt(GetWorld(), Spot, true, Sea);
		Where.Z = Sea + FloatRise;
		if (State == EIoAFishing::Bite)
		{
			// Pulled under in jerks.
			Where.Z -= 20.f + 13.f * FMath::Sin(StateAge * 20.f);
			Where.X += 9.f * FMath::Sin(StateAge * 13.f);
		}
		if (!bLanded)
		{
			bLanded = true;
			SetActorLocation(Where);
			PlayWaterSound(Rod ? Rod->SplashSound : nullptr, 1.f);
		}
	}
	SetActorLocation(Where);
	DrawLine(Tip, State == EIoAFishing::Reeling ? Where : Where + FVector(0.f, 0.f, 10.f * FloatScale));
}
