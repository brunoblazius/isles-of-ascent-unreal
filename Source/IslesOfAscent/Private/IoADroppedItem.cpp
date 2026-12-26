#include "IoADroppedItem.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "IoAArrow.h"
#include "IoABoat.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "WaterBodyActor.h"

namespace
{
	constexpr float ThrowDistance = 130.f;  // in front of the thrower (cm)
	constexpr float FlightSeconds = 0.35f;
	constexpr float PileRadius = 100.f;     // an equal pile this close takes the new ones (cm)
	constexpr float WadingDepth = 9.f;      // water shallower than this doesn't lift it (cm)
	constexpr float DrawnWaterDrop = 5.f; // the water is drawn about this much below what the wave query says (cm)
	constexpr float SunkenPart = 0.4f;      // how much of its height is under the water when floating
	constexpr float SettleSeconds = 1.f;

}

AIoADroppedItem::AIoADroppedItem()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = true;
	SetReplicateMovement(true);

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Bundle(TEXT("/Game/IoA/Items/Meshes/SM_Trouxa.SM_Trouxa"));
	Mesh->SetStaticMesh(Bundle.Object);
}

void AIoADroppedItem::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIoADroppedItem, Stack);
	DOREPLIFETIME(AIoADroppedItem, ThrownFrom);
	DOREPLIFETIME(AIoADroppedItem, bFloating);
}

AIoADroppedItem* AIoADroppedItem::Throw(AActor* Thrower, UIoAItemData* Item, int32 Count, float Wear)
{
	UWorld* World = Thrower ? Thrower->GetWorld() : nullptr;
	if (!World || !Item || Count <= 0)
	{
		return nullptr;
	}
	const FVector Hands = Thrower->GetActorLocation() + FVector(0.f, 0.f, 20.f);
	const FVector Ahead = Thrower->GetActorForwardVector().GetSafeNormal2D();
	FVector Spot = Hands + Ahead.RotateAngleAxis(FMath::FRandRange(-25.f, 25.f), FVector::UpVector) * ThrowDistance;
	// Not through a wall.
	FHitResult Wall;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(IoAThrowItem), true, Thrower);
	if (World->LineTraceSingleByChannel(Wall, Hands, Spot, ECC_Visibility, Params))
	{
		Spot = Hands + (Spot - Hands) * FMath::Max(0.f, Wall.Time - 0.2f);
	}

	const FTransform Where(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Spot);
	AIoADroppedItem* Dropped = World->SpawnActorDeferred<AIoADroppedItem>(StaticClass(), Where, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Dropped)
	{
		return nullptr;
	}
	Dropped->Stack = {Item, Count, Wear};
	Dropped->ThrownFrom = Hands;
	Dropped->FinishSpawning(Where);

	// The same thing already lying there: one pile, as long as it fits a stack.
	for (TActorIterator<AIoADroppedItem> It(World); It; ++It)
	{
		if (*It != Dropped && It->GetItem() == Item && It->GetWear() == Wear && It->GetCount() + Count <= Item->MaxStack
			&& FVector::Dist(It->GetActorLocation(), Dropped->GetActorLocation()) < PileRadius)
		{
			It->Stack.Count += Count;
			Dropped->Destroy();
			return *It;
		}
	}
	return Dropped;
}

AIoADroppedItem* AIoADroppedItem::Place(UWorld* World, UIoAItemData* Item, int32 Count, const FTransform& Where, float Wear)
{
	AIoADroppedItem* Dropped = World && Item && Count > 0
		? World->SpawnActorDeferred<AIoADroppedItem>(StaticClass(), Where, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn) : nullptr;
	if (Dropped)
	{
		Dropped->Stack = {Item, Count, Wear};
		Dropped->FinishSpawning(Where);
	}
	return Dropped;
}

void AIoADroppedItem::BeginPlay()
{
	Super::BeginPlay();
	UpdateLook();
	if (HasAuthority())
	{
		// A loaded one waits for the timer: the world around it (its boat, its floor) may still be coming.
		if (!ThrownFrom.IsZero())
		{
			Settle();
		}
		GetWorldTimerManager().SetTimer(Timer, this, &AIoADroppedItem::SettleTimer, SettleSeconds, true);
	}
	if (!ThrownFrom.IsZero() && GetNetMode() != NM_DedicatedServer)
	{
		FlightTime = 0.f;
		Tick(0.f);
	}
	SetActorTickEnabled(true);
}

void AIoADroppedItem::Take(int32 Count)
{
	Stack.Count -= Count;
	if (Stack.Count <= 0)
	{
		Destroy();
	}
}

void AIoADroppedItem::OnRep_Stack()
{
	UpdateLook();
}

void AIoADroppedItem::UpdateLook()
{
	if (!Stack.Item)
	{
		return;
	}
	UStaticMesh* Own = Stack.Item->HeldMesh ? Stack.Item->HeldMesh.Get() : Stack.Item->ProjectileMesh.Get();
	if (!Own)
	{
		const UStaticMesh* Bundle = Mesh->GetStaticMesh();
		Rest = FVector(0.f, 0.f, Bundle ? -Bundle->GetBoundingBox().Min.Z : 0.f);
		Mesh->SetRelativeLocation(Rest);
		return;
	}
	Mesh->SetStaticMesh(Own);
	// Longest side along the ground, thinnest side up.
	const FBox Box = Own->GetBoundingBox();
	const FVector Size = Box.GetSize();
	int32 Long = 0, Thin = 0;
	for (int32 Axis = 1; Axis < 3; ++Axis)
	{
		Long = Size[Axis] > Size[Long] ? Axis : Long;
		Thin = Size[Axis] < Size[Thin] ? Axis : Thin;
	}
	if (Long == Thin)
	{
		Thin = (Long + 1) % 3;
	}
	FVector Along = FVector::ZeroVector, Up = FVector::ZeroVector;
	Along[Long] = 1.f;
	Up[Thin] = 1.f;
	const FQuat Lay = FRotationMatrix::MakeFromXZ(Along, Up).ToQuat().Inverse();
	Rest = FVector(0.f, 0.f, Size[Thin] * 0.5f) - Lay.RotateVector(Box.GetCenter());
	Mesh->SetRelativeLocationAndRotation(Rest, Lay);
}

void AIoADroppedItem::SettleTimer()
{
	ThrownFrom = FVector::ZeroVector;
	Settle();
}

void AIoADroppedItem::Settle()
{
	const FVector Here = GetActorLocation();
	const FVector Top = Here + FVector(0.f, 0.f, 45.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(IoASettleItem), true, this);
	FHitResult Ground;
	bool bGround = false;
	for (int32 Try = 0; Try < 8; ++Try)
	{
		bGround = GetWorld()->LineTraceSingleByChannel(Ground, Top, Here - FVector(0.f, 0.f, 20000.f), ECC_Visibility, Params);
		const AActor* Hit = bGround ? Ground.GetActor() : nullptr;
		if (!Hit || !(Hit->IsA<APawn>() || Hit->IsA<AWaterBody>() || Hit->IsA<AIoAArrow>()))
		{
			break;
		}
		Params.AddIgnoredActor(Hit);
		bGround = false;
	}

	float Sea = 0.f;
	const bool bSea = AIoABoat::WaterSurfaceAt(GetWorld(), Here, false, Sea);
	AIoABoat* Boat = bGround ? AIoABoat::Under(Ground.GetActor()) : nullptr;
	const bool bWet = !Boat && bSea && Here.Z < Sea + 400.f && (!bGround || Ground.ImpactPoint.Z < Sea - WadingDepth);
	if (!Boat && GetAttachParentActor())
	{
		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	}
	bFloating = bWet;
	const FRotator Facing(0.f, GetActorRotation().Yaw, 0.f);
	if (bWet)
	{
		SetActorLocationAndRotation(FVector(Here.X, Here.Y, Sea), Facing);
	}
	else if (bGround)
	{
		// Leaning with the slope, but not up on a wall.
		const FVector Normal = Ground.ImpactNormal.Z > 0.6f ? Ground.ImpactNormal : FVector::UpVector;
		SetActorLocationAndRotation(Ground.ImpactPoint, FRotationMatrix::MakeFromZX(Normal, Facing.Vector()).ToQuat());
		if (Boat && GetAttachParentActor() != Boat)
		{
			AttachToActor(Boat, FAttachmentTransformRules::KeepWorldTransform);
		}
	}
}

void AIoADroppedItem::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	FVector At = GetActorLocation();
	if (bFloating)
	{
		float Wave = At.Z;
		if (AIoABoat::WaterSurfaceAt(GetWorld(), At, true, Wave))
		{
			At.Z = Wave - DrawnWaterDrop - Mesh->Bounds.BoxExtent.Z * 2.f * SunkenPart;
		}
	}
	if (FlightTime >= 0.f)
	{
		FlightTime += DeltaSeconds;
		const float T = FMath::Clamp(FlightTime / FlightSeconds, 0.f, 1.f);
		At = FMath::Lerp(FVector(ThrownFrom.IsZero() ? At : FVector(ThrownFrom)), At, T) + FVector(0.f, 0.f, 45.f * 4.f * T * (1.f - T));
		if (T >= 1.f)
		{
			FlightTime = -1.f;
		}
	}
	Mesh->SetRelativeLocation(GetActorTransform().InverseTransformPosition(At) + Rest);
}
