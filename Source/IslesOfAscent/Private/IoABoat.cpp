#include "IoABoat.h"

#include "Components/CapsuleComponent.h"
#include "Components/SplineMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Components/SkeletalMeshComponent.h"
#include "IoAHelmAnimInstance.h"
#include "UObject/ConstructorHelpers.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "IoABoatData.h"
#include "IoACraftingStation.h"
#include "IoADroppedItem.h"
#include "IoAHitShake.h"
#include "IoAStorageComponent.h"
#include "IoATannery.h"
#include "Kismet/GameplayStatics.h"
#include "LandscapeProxy.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Sound/SoundBase.h"
#include "IoAInventoryComponent.h"
#include "IoAPlaceableData.h"
#include "IoARecipeData.h"
#include "IoAVitalsComponent.h"
#include "IoAWeather.h"
#include "Net/UnrealNetwork.h"
#include "WaterBodyActor.h"
#include "WaterBodyComponent.h"

namespace
{
	/** How many times faster than it speeds up a boat stops with its anchor down. */
	constexpr float AnchorBrake = 3.f;

	/** Seconds a boat takes to go down, and how fast it gathers way (cm/s2, halved). */
	constexpr float SinkSeconds = 10.f;
	constexpr float SinkPull = 14.f;
	/** Hammer blows a whole repair takes at most. */
	constexpr int32 RepairBlows = 10;
	constexpr EPhysicalSurface RockSurface = SurfaceType4;

	/** The ocean of this world (the first one found), remembered per world. */
	const UWaterBodyComponent* FindOcean(const UWorld* World)
	{
		static TWeakObjectPtr<const UWorld> CachedWorld;
		static TWeakObjectPtr<const UWaterBodyComponent> CachedOcean;
		if (CachedWorld.Get() != World || !CachedOcean.IsValid())
		{
			CachedWorld = World;
			CachedOcean = nullptr;
			for (TActorIterator<AWaterBody> It(const_cast<UWorld*>(World)); It; ++It)
			{
				const UWaterBodyComponent* Body = It->GetWaterBodyComponent();
				if (Body && It->GetWaterBodyType() == EWaterBodyType::Ocean)
				{
					CachedOcean = Body;
					break;
				}
			}
		}
		return CachedOcean.Get();
	}

	/** The tool in the pilot's hand is put away while they hold the steering board (same hand). */
	void ShowHeldTool(const ACharacter* Who, bool bShow)
	{
		TInlineComponentArray<UStaticMeshComponent*> Parts(Who);
		for (UStaticMeshComponent* Part : Parts)
		{
			if (Part->GetFName() == TEXT("HeldTool"))
			{
				Part->SetVisibility(bShow && Part->GetStaticMesh() != nullptr);
			}
		}
	}

	FVector2D Heading(float Yaw)
	{
		const float Radians = FMath::DegreesToRadians(Yaw);
		return FVector2D(FMath::Cos(Radians), FMath::Sin(Radians));
	}
}

AIoABoat::AIoABoat()
{
	PrimaryActorTick.bCanEverTick = true;
	SetReplicateMovement(false);  // the boat's own state replicates instead; height and tilt come from the local waves
	SetNetUpdateFrequency(30.f);
	Mesh->SetMobility(EComponentMobility::Movable);

	Rudder = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Rudder"));
	Rudder->SetupAttachment(Mesh);
	Rudder->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Rudder->SetCanEverAffectNavigation(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> RudderMesh(TEXT("/Game/IoA/Items/Meshes/SM_Leme_Jangada.SM_Leme_Jangada"));
	if (RudderMesh.Succeeded())
	{
		Rudder->SetStaticMesh(RudderMesh.Object);
	}

	Sail = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Sail"));
	Sail->SetupAttachment(Mesh);
	Sail->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sail->SetCanEverAffectNavigation(false);
	Sail->SetVisibility(false);

	Pennant = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pennant"));
	Wheel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Wheel"));
	Sheet = CreateDefaultSubobject<USplineMeshComponent>(TEXT("Sheet"));
	SheetTail = CreateDefaultSubobject<USplineMeshComponent>(TEXT("SheetTail"));
	Jib = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Jib"));
	for (UStaticMeshComponent* Part : { Pennant.Get(), Jib.Get(), Wheel.Get(), static_cast<UStaticMeshComponent*>(Sheet.Get()), static_cast<UStaticMeshComponent*>(SheetTail.Get()) })
	{
		Part->SetupAttachment(Mesh);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetVisibility(false);
	}
}

bool AIoABoat::WaterSurfaceAt(const UWorld* World, const FVector& Location, bool bWaves, float& OutZ)
{
	const UWaterBodyComponent* Ocean = World ? FindOcean(World) : nullptr;
	if (!Ocean)
	{
		return false;
	}
	EWaterBodyQueryFlags Flags = EWaterBodyQueryFlags::ComputeLocation | EWaterBodyQueryFlags::IgnoreExclusionVolumes;
	if (bWaves)
	{
		Flags |= EWaterBodyQueryFlags::IncludeWaves;
	}
	const TValueOrError<FWaterBodyQueryResult, EWaterBodyQueryError> Result = Ocean->TryQueryWaterInfoClosestToWorldLocation(Location, Flags);
	if (Result.HasError())
	{
		return false;
	}
	OutZ = bWaves ? Result.GetValue().GetWaterSurfaceLocation().Z : Result.GetValue().GetWaterPlaneLocation().Z;
	return true;
}

const UIoABoatData* AIoABoat::GetBoatData() const
{
	const UIoARecipeData* Built = GetRecipe();
	return Built && Built->Placeable ? Built->Placeable->Boat.Get() : nullptr;
}

UIoARecipeData* AIoABoat::GetUpgradeRecipe() const
{
	const UIoABoatData* Data = GetBoatData();
	return Data && Data->UpgradeTo && Data->UpgradeTo->Placeable && Data->UpgradeTo->Placeable->Boat ? Data->UpgradeTo.Get() : nullptr;
}

AIoABoat* AIoABoat::Under(const AActor* Actor)
{
	for (const AActor* Next = Actor; Next; Next = Next->GetAttachParentActor())
	{
		if (const AIoABoat* Boat = Cast<AIoABoat>(Next))
		{
			return const_cast<AIoABoat*>(Boat);
		}
	}
	return nullptr;
}

FVector AIoABoat::GetBoardSpot(const ACharacter* Who) const
{
	const UIoABoatData* Data = GetBoatData();
	return Data ? Data->BoardSpot : FVector::ZeroVector;
}

void AIoABoat::Recentre(const FVector2D& Position, float Yaw)
{
	Local.Position = Position;
	Local.Yaw = FRotator::NormalizeAxis(Yaw);
	if (HasAuthority())
	{
		Net = Local;
		ForceNetUpdate();
	}
	bFloatReady = false;
	Float(0.f);
}

int32 AIoABoat::GetCapacity() const
{
	const UIoARecipeData* Built = GetRecipe();
	return Built && Built->Placeable ? Built->Placeable->StorageSlots : 0;
}

FVector AIoABoat::GetOpenLocation() const
{
	return GetActorTransform().TransformPosition(CargoSpot);
}

void AIoABoat::OnRecipeApplied()
{
	ApplyBoatData();
}

void AIoABoat::ApplyBoatData()
{
	if (const UIoABoatData* Data = GetBoatData())
	{
		HullScale = Data->HullScale;
		MaxSpeed = Data->MaxSpeed;
		Acceleration = Data->Acceleration;
		TurnSpeed = Data->TurnSpeed;
		Draft = Data->Draft;
		MinDepth = Data->MinDepth;
		BaseHalfSize = Data->HalfSize;
		PilotSpot = Data->PilotSpot;
		RudderSpot = Data->RudderSpot;
		CargoSpot = Data->CargoSpot;
		SeatHeight = Data->SeatHeight;
		RudderTilt = Data->RudderTilt;
		PaddleStroke = Data->PaddleStroke;
		RudderSwing = Data->RudderSwing;
		SailSwing = Data->SailSwing;
		HeadwindSpeed = Data->SailMesh ? Data->HeadwindSpeed : 0.f;
		Rudder->SetStaticMesh(Data->RudderMesh ? Data->RudderMesh.Get() : GetDefault<AIoABoat>()->Rudder->GetStaticMesh().Get());
		Pennant->SetStaticMesh(Data->PennantMesh);
		Pennant->SetRelativeLocation(Data->PennantSpot);
		Pennant->SetVisibility(Data->PennantMesh != nullptr);
		Wheel->SetStaticMesh(Data->WheelMesh);
		Wheel->SetRelativeLocation(Data->WheelSpot);
		Wheel->SetVisibility(Data->WheelMesh != nullptr);
		Jib->SetStaticMesh(Data->JibMesh);
		Jib->SetRelativeLocation(Data->JibSpot);
		Jib->SetVisibility(Data->JibMesh != nullptr);
		Sheet->SetStaticMesh(Data->SheetMesh);
		SheetTail->SetStaticMesh(Data->SheetMesh);
		Sheet->SetVisibility(Data->SheetMesh != nullptr);
		WindBoost = Data->SailMesh ? Data->WindBoost : 0.f;
		Sail->SetStaticMesh(Data->SailMesh);
		Sail->SetRelativeLocation(Data->SailSpot);
		Sail->SetVisibility(Data->SailMesh != nullptr);
	}
	// Absolute, not multiplied: the save stores the actor transform (scale included), so a loaded boat arrives
	// already scaled and multiplying again would grow it on every save and load.
	Mesh->SetWorldScale3D(FVector(HullScale));
	HalfSize = BaseHalfSize * HullScale;
	// PilotSpot is not scaled here: the hull is the root, so its transform already scales it.
	// The board rides on the hull, but keeps its own size (2.4 m) when the hull is scaled up.
	const FVector HullScale3D = Mesh->GetRelativeScale3D();
	Rudder->SetRelativeLocation(RudderSpot);
	Rudder->SetRelativeScale3D(FVector(1.f / HullScale3D.X, 1.f / HullScale3D.Y, 1.f / HullScale3D.Z));
	UpdateRudder(0.f);
	if (Pilot)
	{
		SeatPilot(Pilot, true);
	}
}

bool AIoABoat::ApplyUpgrade(UIoARecipeData* Upgrade)
{
	if (!HasAuthority() || !Upgrade || Pilot)
	{
		return false;
	}
	// Whoever stands on the deck is lifted a little, so the new (taller) deck does not swallow their feet.
	TArray<ACharacter*> Riders;
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		const UCharacterMovementComponent* Move = It->GetCharacterMovement();
		if (Move && Move->GetMovementBaseObject() == Mesh)
		{
			Riders.Add(*It);
		}
	}
	Setup(Upgrade);
	for (ACharacter* Rider : Riders)
	{
		Rider->SetActorLocation(Rider->GetActorLocation() + FVector(0.f, 0.f, 40.f), false, nullptr, ETeleportType::TeleportPhysics);
		Rider->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	}
	ForceNetUpdate();
	return true;
}

FText AIoABoat::GetDisplayName() const
{
	const UIoARecipeData* Built = GetRecipe();
	return Built && Built->Result && !Built->Result->DisplayName.IsEmpty() ? Built->Result->DisplayName : FText::FromString(TEXT("Jangada"));
}

bool AIoABoat::HasMasculineName() const
{
	const UIoABoatData* Data = GetBoatData();
	return Data && Data->bMasculineName;
}

void AIoABoat::BeginPlay()
{
	Super::BeginPlay();
	ApplyBoatData();
	Local.Position = FVector2D(GetActorLocation());
	Local.Yaw = GetActorRotation().Yaw;
	if (HasAuthority())
	{
		Net = Local;
		bNetReceived = true;
	}
}

void AIoABoat::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Taken down or unloaded with someone at the paddle: let them go first.
	if (Pilot)
	{
		SeatPilot(Pilot, false);
		Pilot = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void AIoABoat::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIoABoat, Pilot);
	DOREPLIFETIME(AIoABoat, Net);
	DOREPLIFETIME(AIoABoat, HullDamage);
	DOREPLIFETIME(AIoABoat, bSinking);
}

float AIoABoat::DistanceTo(const FVector& Location) const
{
	const FVector Local3D = FRotator(0.f, GetActorRotation().Yaw, 0.f).UnrotateVector(Location - GetActorLocation());
	return FVector2D(FMath::Max(0.f, FMath::Abs(Local3D.X) - HalfSize.X), FMath::Max(0.f, FMath::Abs(Local3D.Y) - HalfSize.Y)).Size();
}

bool AIoABoat::NeedsToClimb(const ACharacter* Who) const
{
	const UIoABoatData* Data = GetBoatData();
	if (!Who || !Who->GetCapsuleComponent() || !Data || Data->BoardSpot.IsZero())
	{
		return false;
	}
	const FVector Feet = Who->GetActorLocation() - FVector(0.f, 0.f, Who->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	return DistanceTo(Feet) > 0.f || GetActorTransform().InverseTransformPosition(Feet).Z < Data->BoardSpot.Z - 60.f;
}

bool AIoABoat::IsHelmNear(const FVector& Location) const
{
	const UIoABoatData* Data = GetBoatData();
	return !Data || !Data->WheelMesh || FVector::Dist2D(GetActorTransform().TransformPosition(PilotSpot), Location) < 220.f;
}

void AIoABoat::ClimbAboard(ACharacter* Who)
{
	if (!HasAuthority() || !NeedsToClimb(Who))
	{
		return;
	}
	const float HalfHeight = Who->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Deck = GetActorTransform().TransformPosition(GetBoardSpot(Who));
	Who->SetActorLocationAndRotation(Deck + FVector(0.f, 0.f, HalfHeight + 5.f), FRotator(0.f, GetActorRotation().Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	if (UCharacterMovementComponent* Move = Who->GetCharacterMovement())
	{
		Move->StopMovementImmediately();
		Move->SetMovementMode(MOVE_Falling);
	}
}

bool AIoABoat::IsLocallyPiloted() const
{
	return Pilot && Pilot->IsLocallyControlled();
}

bool AIoABoat::Board(ACharacter* Who)
{
	if (!Who || bSinking || (Pilot && Pilot != Who))
	{
		return false;
	}
	Pilot = Who;
	Net = Local;
	SeatPilot(Who, true);
	ForceNetUpdate();
	return true;
}

void AIoABoat::Leave()
{
	if (ACharacter* Old = Pilot)
	{
		Pilot = nullptr;
		SeatPilot(Old, false);
		ForceNetUpdate();
	}
}

void AIoABoat::OnRep_Pilot(ACharacter* OldPilot)
{
	if (OldPilot && OldPilot != Pilot)
	{
		SeatPilot(OldPilot, false);
	}
	if (Pilot)
	{
		SeatPilot(Pilot, true);
	}
}

void AIoABoat::OnRep_Net()
{
	NetAge = 0.f;
	if (!bNetReceived)
	{
		Local = Net;
		bNetReceived = true;
	}
}

void AIoABoat::ReceiveState(const FIoABoatState& InState)
{
	// One update covers a fraction of a second: anything farther than a second of top speed is refused.
	const float Top = MaxSpeed * (1.f + WindBoost);
	if (FVector2D::Distance(InState.Position, Net.Position) > Top + 200.f)
	{
		return;
	}
	// It slows down little by little by itself: stopping dead means something was in the way. Rock breaks the hull.
	if (const float Before = FMath::Abs(Net.Speed); Before - FMath::Abs(InState.Speed) > 100.f && FMath::Abs(InState.Speed) < 60.f)
	{
		const FVector2D Dir = Heading(InState.Yaw) * FMath::Sign(Net.Speed);
		for (const float Ahead : { 0.f, 30.f, 60.f })
		{
			bool bRock = false;
			if (!IsDeepEnough(InState.Position + Dir * (HalfSize.X + Ahead), &bRock))
			{
				if (bRock)
				{
					HitRock(Before);
				}
				break;
			}
		}
	}
	Net = InState;
	Net.Speed = FMath::Clamp(Net.Speed, -Top, Top);
	NetAge = 0.f;
}

void AIoABoat::SeatPilot(ACharacter* Who, bool bSeat)
{
	if (!Who)
	{
		return;
	}
	UCharacterMovementComponent* Move = Who->GetCharacterMovement();
	const float HalfHeight = Who->GetCapsuleComponent() ? Who->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
	if (bSeat)
	{
		if (Move)
		{
			// The boat carries the pilot; their movement keys only pile up input for Steer to read.
			Move->StopMovementImmediately();
			Move->DisableMovement();
			Move->SetComponentTickEnabled(false);
		}
		Who->MoveIgnoreActorAdd(this);
		Mesh->IgnoreActorWhenMoving(Who, true);
		Who->AttachToComponent(Mesh, FAttachmentTransformRules::KeepWorldTransform);
		// Relative to the (scaled) hull: keep the character's own height by undoing the hull scale on it.
		const float HullZ = FMath::Max(Mesh->GetRelativeScale3D().Z, KINDA_SMALL_NUMBER);
		Who->SetActorRelativeLocation(PilotSpot + FVector(0.f, 0.f, HalfHeight / HullZ));
		Who->SetActorRelativeRotation(FRotator::ZeroRotator);
	}
	else
	{
		if (Who->GetAttachParentActor() == this)
		{
			Who->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		}
		// Stand up on the deck (or on the bench), upright.
		const FVector Deck = GetActorTransform().TransformPosition(PilotSpot + FVector(0.f, 0.f, SeatHeight));
		Who->SetActorLocationAndRotation(Deck + FVector(0.f, 0.f, HalfHeight + 5.f), FRotator(0.f, GetActorRotation().Yaw, 0.f));
		Who->MoveIgnoreActorRemove(this);
		ShowHeldTool(Who, true);
		if (USkeletalMeshComponent* Leader = Who->GetMesh(); Leader && PilotAnimBefore
			&& Leader->GetAnimClass() == UIoAHelmAnimInstance::StaticClass())
		{
			Leader->SetAnimInstanceClass(PilotAnimBefore);
		}
		Mesh->IgnoreActorWhenMoving(Who, false);
		if (Move)
		{
			Move->SetComponentTickEnabled(true);
			Move->SetMovementMode(MOVE_Falling);
		}
	}
}

bool AIoABoat::IsAboard(const ACharacter* Who) const
{
	const UCharacterMovementComponent* Move = Who ? Who->GetCharacterMovement() : nullptr;
	const UPrimitiveComponent* Base = Move ? Cast<UPrimitiveComponent>(Move->GetMovementBaseObject()) : nullptr;
	return Who && (Who == Pilot || (Base && Under(Base->GetOwner()) == this));
}

void AIoABoat::NoticeAboard(const FText& Message) const
{
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		UIoAInventoryComponent* Inv = IsAboard(*It) ? It->FindComponentByClass<UIoAInventoryComponent>() : nullptr;
		if (Inv && It->IsPlayerControlled())
		{
			Inv->SendNotice(Message);
		}
	}
}

void AIoABoat::GetRepairStep(float& OutShare, int32& OutCost) const
{
	const UIoABoatData* Data = GetBoatData();
	const int32 Units = FMath::Max(1, Data ? Data->RepairUnits + Data->RepairUnitsPerSquare * GetSquares() : 1);
	OutCost = FMath::DivideAndRoundUp(Units, RepairBlows);
	OutShare = float(OutCost) / Units;
}

void AIoABoat::DamageHull(float Share)
{
	if (!HasAuthority() || bSinking || !IsUsable())
	{
		return;
	}
	const float Before = HullDamage;
	HullDamage = FMath::Clamp(HullDamage + Share, 0.f, 1.f);
	if (Share < 0.f && HullDamage < 0.001f)
	{
		HullDamage = 0.f;
	}
	if (HullDamage >= 1.f)
	{
		Sink();
	}
	else if (Before < 0.75f && HullDamage >= 0.75f)
	{
		NoticeAboard(FText::FromString(TEXT("O casco está quase abrindo! Conserte com o martelo")));
	}
}

void AIoABoat::HitRock(float Speed)
{
	const UIoABoatData* Data = GetBoatData();
	const float Now = GetWorld()->GetTimeSeconds();
	if (!HasAuthority() || !Data || bSinking || Now - LastRockTime < 1.f || Speed <= Data->SafeBumpSpeed)
	{
		return;
	}
	LastRockTime = Now;
	const float Hard = FMath::Clamp((Speed - Data->SafeBumpSpeed) / FMath::Max(1.f, MaxSpeed - Data->SafeBumpSpeed), 0.f, 1.f);
	const float Share = FMath::Max(0.02f, Data->RockDamage * Hard);
	Multicast_HullSound(GetActorLocation() + GetActorForwardVector() * HalfSize.X, true);
	NoticeAboard(FText::Format(FText::FromString(TEXT("O casco bateu na pedra: -{0}%")), FMath::RoundToInt(Share * 100.f)));
	DamageHull(Share);
}

void AIoABoat::WeatherHull(float DeltaSeconds)
{
	const AIoAWeather* Weather = AIoAWeather::Get(this);
	const UIoABoatData* Data = GetBoatData();
	// Once the storm is at its height; the shore is a shelter.
	if (!Weather || !Data || !Weather->IsStorming() || Weather->GetRainAmount() < 0.8f)
	{
		OpenSeaTimer = 0.f;
		return;
	}
	if ((OpenSeaTimer -= DeltaSeconds) <= 0.f)
	{
		OpenSeaTimer = 3.f;
		const bool bWas = bOpenSea;
		bOpenSea = Weather->IsOpenSea(Local.Position);
		if (bOpenSea && !bWas)
		{
			NoticeAboard(FText::FromString(TEXT("As ondas estão quebrando o casco: volte para perto da praia")));
		}
	}
	if (bOpenSea)
	{
		DamageHull(DeltaSeconds / FMath::Max(1.f, Data->StormSeconds + Data->StormSecondsPerSquare * GetSquares()));
	}
}

void AIoABoat::Sink()
{
	NoticeAboard(FText::Format(FText::FromString(HasMasculineName() ? TEXT("O {0} afundou! A carga está boiando") : TEXT("A {0} afundou! A carga está boiando")), GetDisplayName()));
	Leave();
	bSinking = true;
	OnRep_Sinking();
	SpillCargo();
	ForceNetUpdate();
}

void AIoABoat::SpillCargo()
{
	TArray<FIoAItemStack> Cargo = GetItems();
	SetItems({});
	TArray<AActor*> Aboard;
	GetAttachedActors(Aboard, true, true);
	for (AActor* Actor : Aboard)
	{
		if (AIoADroppedItem* Drop = Cast<AIoADroppedItem>(Actor))
		{
			Drop->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);  // it finds the water by itself
		}
		else if (AIoAChest* Chest = Cast<AIoAChest>(Actor))
		{
			Cargo.Append(Chest->GetItems());
			Chest->SetItems({});
		}
		else if (AIoACraftingStation* Station = Cast<AIoACraftingStation>(Actor); Station && Station->Storage)
		{
			Cargo.Append(Station->Storage->GetItems());
			Station->Storage->SetItems({});
			if (AIoATannery* Tannery = Cast<AIoATannery>(Station); Tannery && Tannery->GetCuring() > 0)
			{
				if (Tannery->RawHide)
				{
					Cargo.Add({Tannery->RawHide, Tannery->GetCuring() * Tannery->RawPerBatch, 0.f});
				}
				if (Tannery->Fuel && Tannery->FuelPerBatch > 0)
				{
					Cargo.Add({Tannery->Fuel, Tannery->GetCuring() * Tannery->FuelPerBatch, 0.f});
				}
				Tannery->TakeHidesBack();
			}
		}
	}
	// Spread in a spiral over the place it went down.
	float Sea = GetActorLocation().Z;
	WaterSurfaceAt(GetWorld(), GetActorLocation(), false, Sea);
	int32 Index = 0;
	for (const FIoAItemStack& Stack : Cargo)
	{
		if (Stack.Item && Stack.Count > 0)
		{
			const float Angle = Index * 2.4f;
			const FVector2D At = Local.Position + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * (120.f + 95.f * FMath::Sqrt(float(Index)));
			AIoADroppedItem::Place(GetWorld(), Stack.Item, Stack.Count, FTransform(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), FVector(At, Sea)), Stack.Wear);
			++Index;
		}
	}
}

void AIoABoat::OnRep_Sinking()
{
	if (!bSinking)
	{
		return;
	}
	// Nobody rides it down: whoever is on deck falls into the water.
	SetActorEnableCollision(false);
	TArray<AActor*> Aboard;
	GetAttachedActors(Aboard, true, true);
	for (AActor* Actor : Aboard)
	{
		if (Actor->IsA<AIoABuildPiece>())
		{
			Actor->SetActorEnableCollision(false);
		}
	}
	Multicast_HullSound_Implementation(GetActorLocation(), true);
}

void AIoABoat::Multicast_HullSound_Implementation(FVector_NetQuantize Where, bool bCrash)
{
	const UIoABoatData* Data = GetBoatData();
	if (!Data || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (USoundBase* Sound = Data->HullSounds.IsEmpty() ? nullptr : Data->HullSounds[FMath::RandRange(0, Data->HullSounds.Num() - 1)].Get())
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Where, bCrash ? 1.3f : 0.7f, (bCrash ? 0.6f : 1.1f) * FMath::FRandRange(0.95f, 1.05f));
	}
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (bCrash && PC && PC->PlayerCameraManager && IsAboard(Cast<ACharacter>(PC->GetPawn())))
	{
		PC->PlayerCameraManager->StartCameraShake(UIoAHitShake::StaticClass(), 2.5f);
	}
}

bool AIoABoat::IsDeepEnough(const FVector2D& At, bool* bOutRock) const
{
	float Sea = 0.f;
	if (!WaterSurfaceAt(GetWorld(), FVector(At, 0.f), false, Sea))
	{
		return true;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(IoABoatDepth), false, this);
	Params.bReturnPhysicalMaterial = bOutRock != nullptr;
	TArray<AActor*> Aboard;
	GetAttachedActors(Aboard, true, true);
	Params.AddIgnoredActors(Aboard);
	if (Pilot)
	{
		Params.AddIgnoredActor(Pilot);
	}
	// Look for the sea bed, past the water surface itself, pawns and other boats.
	for (int32 Attempt = 0; Attempt < 6; ++Attempt)
	{
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByChannel(Hit, FVector(At, Sea + 200.f), FVector(At, Sea - 3000.f), ECC_Visibility, Params))
		{
			return true;
		}
		const AActor* Other = Hit.GetActor();
		if (Other && (Other->IsA<AWaterBody>() || Other->IsA<APawn>() || Under(Other)))
		{
			Params.AddIgnoredActor(Other);
			continue;
		}
		const bool bDeep = Sea - Hit.ImpactPoint.Z >= MinDepth;
		if (!bDeep && bOutRock)
		{
			// Sand and piers only stop it. Loose rocks have no surface of their own.
			const EPhysicalSurface Surface = Hit.PhysMaterial.IsValid() ? Hit.PhysMaterial->SurfaceType.GetValue() : SurfaceType_Default;
			*bOutRock = Surface == RockSurface || (Surface == SurfaceType_Default && Other && !Other->IsA<ALandscapeProxy>() && !Other->IsA<AIoABuildPiece>());
		}
		return bDeep;
	}
	return true;
}

void AIoABoat::Steer(float DeltaSeconds)
{
	// The character Blueprint adds movement along the camera: turn it back into the keys (W/S paddle, A/D turn).
	const FVector Input = Pilot->ConsumeMovementInputVector();
	const FVector Keys = FRotator(0.f, Pilot->GetControlRotation().Yaw, 0.f).UnrotateVector(Input);
	const bool bHeld = IsAnchored();
	const float Throttle = bHeld ? 0.f : FMath::Clamp(Keys.X, -1.f, 1.f);
	const float Turn = bHeld ? 0.f : FMath::Clamp(Keys.Y, -1.f, 1.f);

	const float Target = Throttle >= 0.f ? Throttle * GetWindSpeed() : Throttle * MaxSpeed * 0.4f;
	const float Rate = bHeld ? Acceleration * AnchorBrake : FMath::Abs(Target) < FMath::Abs(Local.Speed) ? Acceleration * 1.5f : Acceleration;
	Local.Speed = FMath::FInterpConstantTo(Local.Speed, Target, DeltaSeconds, Rate);
	// Paddling turns it even when it is still, a bit faster once it moves.
	const float Grip = FMath::Lerp(0.5f, 1.f, FMath::Clamp(FMath::Abs(Local.Speed) / (MaxSpeed * 0.5f), 0.f, 1.f));
	Local.TurnRate = Turn * TurnSpeed * Grip;
}

void AIoABoat::Advance(float DeltaSeconds)
{
	Local.Yaw = FRotator::NormalizeAxis(Local.Yaw + Local.TurnRate * DeltaSeconds);
	if (FMath::Abs(Local.Speed) < 1.f)
	{
		return;
	}
	const FVector2D Dir = Heading(Local.Yaw);
	const FVector2D Next = Local.Position + Dir * Local.Speed * DeltaSeconds;
	// The bow (or the stern, backing up) is what runs aground.
	const FVector2D Front = Next + Dir * HalfSize.X * FMath::Sign(Local.Speed);
	bool bRock = false;
	if (IsDeepEnough(Front, HasAuthority() ? &bRock : nullptr))
	{
		Local.Position = Next;
	}
	else
	{
		if (bRock)
		{
			HitRock(FMath::Abs(Local.Speed));
		}
		Local.Speed = 0.f;
	}
}

void AIoABoat::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bSinking)
	{
		SinkTime += DeltaSeconds;
		if (HasAuthority() && SinkTime > SinkSeconds)
		{
			TArray<AActor*> Aboard;
			GetAttachedActors(Aboard, true, true);
			for (AActor* Actor : Aboard)
			{
				if (Actor->IsA<AIoABuildPiece>())
				{
					Actor->Destroy();
				}
			}
			Destroy();
			return;
		}
	}
	else if (HasAuthority())
	{
		WeatherHull(DeltaSeconds);
	}

	if (HasAuthority() && Pilot)
	{
		// The pilot died or left the game: the boat is free again.
		const UIoAVitalsComponent* Vitals = IsValid(Pilot) ? Pilot->FindComponentByClass<UIoAVitalsComponent>() : nullptr;
		if (!IsValid(Pilot) || (Vitals && Vitals->IsDead()) || Pilot->GetAttachParentActor() != this)
		{
			Leave();
		}
	}

	if (IsLocallyPiloted())
	{
		Steer(DeltaSeconds);
		Advance(DeltaSeconds);
		if (HasAuthority())
		{
			Net = Local;
		}
		else if ((SendTimer -= DeltaSeconds) <= 0.f)
		{
			SendTimer = 1.f / 15.f;
			if (UIoAInventoryComponent* Inv = Pilot->FindComponentByClass<UIoAInventoryComponent>())
			{
				Inv->SendBoatState(this, Local);
			}
		}
	}
	else if (HasAuthority() && !Pilot)
	{
		// Nobody paddling: it glides to a stop.
		Local.Speed = FMath::FInterpConstantTo(Local.Speed, 0.f, DeltaSeconds, IsAnchored() ? Acceleration * AnchorBrake : Acceleration);
		Local.TurnRate = FMath::FInterpConstantTo(Local.TurnRate, 0.f, DeltaSeconds, TurnSpeed * 2.f);
		Advance(DeltaSeconds);
		Net = Local;
	}
	else if (bNetReceived)
	{
		// Someone else steers: follow their last report, carried forward a little so it doesn't lag behind.
		NetAge += DeltaSeconds;
		const float Ahead = FMath::Min(NetAge, 0.5f);
		const FVector2D Target = Net.Position + Heading(Net.Yaw) * Net.Speed * Ahead;
		const float TargetYaw = Net.Yaw + Net.TurnRate * Ahead;
		if (FVector2D::Distance(Local.Position, Target) > 800.f)
		{
			Local.Position = Target;
			Local.Yaw = TargetYaw;
		}
		const float Alpha = 1.f - FMath::Exp(-8.f * DeltaSeconds);
		Local.Position = FMath::Lerp(Local.Position, Target, Alpha);
		Local.Yaw = FRotator::NormalizeAxis(Local.Yaw + FMath::FindDeltaAngleDegrees(Local.Yaw, TargetYaw) * Alpha);
		Local.Speed = Net.Speed;
		Local.TurnRate = Net.TurnRate;
	}

	Float(DeltaSeconds);
	UpdateRudder(DeltaSeconds);
	UpdateSail(DeltaSeconds);
	UpdatePilotPose();
	UpdateSheet();
}

void AIoABoat::UpdatePilotPose()
{
	USkeletalMeshComponent* Leader = Pilot ? Pilot->GetMesh() : nullptr;
	if (Pilot)
	{
		ShowHeldTool(Pilot, false);  // every tick: equipping something shows it again
	}
	if (!Leader || Leader->GetAnimClass() == UIoAHelmAnimInstance::StaticClass())
	{
		return;
	}
	PilotAnimBefore = Leader->GetAnimClass();
	Leader->SetAnimInstanceClass(UIoAHelmAnimInstance::StaticClass());
	if (UIoAHelmAnimInstance* Helm = Cast<UIoAHelmAnimInstance>(Leader->GetAnimInstance()))
	{
		const UIoABoatData* Data = GetBoatData();
		const bool bWheel = Data && Data->WheelMesh;
		Helm->Board = bWheel ? Wheel : Rudder;
		Helm->bWheel = bWheel;
		Helm->bTiller = Data && (bWheel || Data->RudderMesh);
		Helm->TillerGrip = !Data ? FVector::ZeroVector : bWheel ? Data->WheelGrip : Data->TillerGrip;
		Helm->Sail = Data && Data->SheetMesh && !bWheel ? Sail.Get() : nullptr;
		Helm->SailClew = Data ? Data->SailClew : FVector::ZeroVector;
		Helm->SeatHeight = SeatHeight * Mesh->GetRelativeScale3D().Z;
	}
}

void AIoABoat::UpdateRudder(float DeltaSeconds)
{
	// Like a tiller: the handle goes the opposite way of the turn (left to turn right). Everyone has TurnRate.
	const float Turn = TurnSpeed > 0.f ? FMath::Clamp(Local.TurnRate / TurnSpeed, -1.f, 1.f) : 0.f;
	RudderAngle = DeltaSeconds > 0.f ? FMath::FInterpTo(RudderAngle, -Turn * RudderSwing, DeltaSeconds, 6.f) : -Turn * RudderSwing;
	if (const UIoABoatData* Data = GetBoatData(); Data && Data->RudderMesh)
	{
		Rudder->SetRelativeRotation(FRotator(0.f, RudderAngle, 0.f));  // hinged on the sternpost: it only turns
		if (Data->WheelMesh)
		{
			// Turned the way the boat goes, clockwise to starboard.
			Wheel->SetRelativeRotation(FRotator(0.f, 0.f, RudderSwing > 0.f ? -RudderAngle / RudderSwing * Data->WheelSwing : 0.f));
		}
		return;
	}
	// The board stands up along Z with its blade across Y: turn the blade along the keel, lean the handle forward
	// towards the pilot, then swing it around the lashing.
	const FQuat Blade(FVector::UpVector, UE_HALF_PI);
	float Tilt = RudderTilt;
	if (PaddleStroke > 0.f)
	{
		// Speed and turn are known on every machine, so everyone sees the same paddling.
		const float Effort = Pilot ? FMath::Clamp(FMath::Max(FMath::Abs(Local.Speed) / FMath::Max(MaxSpeed, 1.f), FMath::Abs(Turn) * 0.6f), 0.f, 1.f) : 0.f;
		StrokeAmount = FMath::FInterpTo(StrokeAmount, Effort, DeltaSeconds, 3.f);
		StrokePhase = FMath::Fmod(StrokePhase + DeltaSeconds * FMath::Lerp(2.5f, 5.f, StrokeAmount), UE_TWO_PI);
		Tilt += FMath::Sin(StrokePhase) * PaddleStroke * StrokeAmount;
	}
	const FQuat Lean(FVector::RightVector, FMath::DegreesToRadians(Tilt));
	const FQuat Swing(FVector::UpVector, FMath::DegreesToRadians(RudderAngle));
	Rudder->SetRelativeRotation(Swing * Lean * Blade);
}

void AIoABoat::WindOnBoat(float& OutAngle, float& OutStrength) const
{
	OutAngle = 0.f;
	OutStrength = 0.f;
	if (const AIoAWeather* Weather = AIoAWeather::Get(this))
	{
		const FVector Wind = Weather->GetWind();
		// The wind vector points where the air goes: 0 means it pushes from right behind.
		OutAngle = FMath::FindDeltaAngleDegrees(Local.Yaw, Wind.Rotation().Yaw);
		OutStrength = FMath::Clamp(Wind.Size2D() / 650.f, 0.f, 1.f);
	}
}

float AIoABoat::SailPull(float Angle)
{
	// Off: how far the bow is from pointing straight into the wind.
	const float Off = 180.f - FMath::Abs(FRotator::NormalizeAxis(Angle));
	// Nothing within 30 degrees of the wind (hence the zigzag), full from the side, a little less from right behind.
	return FMath::SmoothStep(30.f, 85.f, Off) * FMath::GetMappedRangeValueClamped(FVector2D(135.f, 180.f), FVector2D(1.f, 0.88f), Off);
}

float AIoABoat::GetWindSpeed() const
{
	if (IsSailboat())
	{
		float Angle, Strength;
		WindOnBoat(Angle, Strength);
		return FMath::Lerp(HeadwindSpeed, MaxSpeed * (1.f + WindBoost * Strength), SailPull(Angle));
	}
	if (WindBoost <= 0.f)
	{
		return MaxSpeed;
	}
	float Angle, Strength;
	WindOnBoat(Angle, Strength);
	// cos: full push from behind, nothing across, drag from ahead (half as strong).
	const float Push = FMath::Cos(FMath::DegreesToRadians(Angle));
	return MaxSpeed * (1.f + WindBoost * Strength * (Push >= 0.f ? Push : Push * 0.5f));
}

void AIoABoat::UpdateSail(float DeltaSeconds)
{
	if (!Sail->GetStaticMesh() || !Sail->IsVisible())
	{
		return;
	}
	float Angle, Strength;
	WindOnBoat(Angle, Strength);
	SailTime += DeltaSeconds;
	if (Pennant->IsVisible())
	{
		Pennant->SetRelativeRotation(FRotator(-14.f * (1.f - Strength), Angle + FMath::Sin(SailTime * (4.f + 5.f * Strength)) * 7.f, 0.f));
	}
	if (IsSailboat())
	{
		UpdateBoom(DeltaSeconds, Angle, Strength);
		return;
	}
	// A square sail turns round the mast to catch the wind, as far as the rigging lets it.
	const float Target = FMath::Clamp(Angle, -SailSwing, SailSwing);
	SailYaw = FMath::FInterpTo(SailYaw, Target, DeltaSeconds, 1.2f);
	// Wind from ahead: the sail can't fill and flaps; otherwise it only stirs a little with the gusts.
	const float Luff = FMath::GetMappedRangeValueClamped(FVector2D(100.f, 150.f), FVector2D(0.f, 1.f), FMath::Abs(Angle));
	const float Flap = FMath::Sin(SailTime * 9.f) * 4.f * Luff * (0.4f + Strength)
		+ FMath::Sin(SailTime * 1.7f) * 1.5f * Strength * (1.f - Luff);
	// Full: it bellies forward a little (pitch), more with a stronger wind.
	const float Belly = -4.f * Strength * (1.f - Luff);
	Sail->SetRelativeRotation(FRotator(Belly, SailYaw + Flap, 0.f));
}

void AIoABoat::UpdateBoom(float DeltaSeconds, float Angle, float Strength)
{
	// The boom points aft (180): the wind pushes it to leeward and the sheet holds it about halfway there.
	const float Free = FRotator::NormalizeAxis(Angle - 180.f);
	float Target = FMath::Clamp(Free * 0.45f, -SailSwing, SailSwing);
	if (FMath::Abs(Free) > 165.f && Target * SailYaw < 0.f)
	{
		Target = -Target;  // wind from right behind: stay on this side instead of slamming across at every gust
	}
	SailYaw = FMath::FInterpTo(SailYaw, Target, DeltaSeconds, 1.6f);
	const float Luff = FMath::GetMappedRangeValueClamped(FVector2D(20.f, 45.f), FVector2D(1.f, 0.f), FMath::Abs(Free));
	const float Flap = FMath::Sin(SailTime * 9.f) * 3.5f * Luff * (0.4f + Strength)
		+ FMath::Sin(SailTime * 1.7f) * 1.2f * Strength * (1.f - Luff);
	// The mesh bellies to port (-Y), where the boom goes with a positive yaw; mirrored on the other tack.
	const float Side = FMath::Abs(SailYaw) < 1.f ? SailSide : FMath::Sign(SailYaw);
	SailSide = FMath::FInterpConstantTo(SailSide, Side, DeltaSeconds, 3.f);
	const float Width = FMath::Abs(SailSide) < 0.1f ? (Side < 0.f ? -0.1f : 0.1f) : SailSide;
	const UIoABoatData* Data = GetBoatData();
	const float Lean = FMath::DegreesToRadians(Data ? Data->MastLean : 0.f);
	const FVector Mast(-FMath::Sin(Lean), 0.f, FMath::Cos(Lean));
	Sail->SetRelativeRotation(FQuat(Mast, FMath::DegreesToRadians(SailYaw + Flap)));
	auto Belly = [](UStaticMeshComponent* Cloth, float NewWidth)
	{
		const bool bMirrored = Cloth->GetRelativeScale3D().Y * NewWidth < 0.f;
		Cloth->SetRelativeScale3D(FVector(1.f, NewWidth, 1.f));
		if (bMirrored)
		{
			Cloth->MarkRenderStateDirty();  // its cached draw commands keep the old winding: the ropes would show inside out
		}
	};
	Belly(Sail, Width);
	if (Jib->IsVisible())
	{
		// Shivers with the wind in front, and is fuller the stronger it blows.
		Belly(Jib, Width * (0.8f + 0.45f * Strength) * (1.f - 0.5f * Luff + 0.12f * Luff * FMath::Sin(SailTime * 13.f)));
	}
}

void AIoABoat::UpdateSheet()
{
	const UIoABoatData* Data = GetBoatData();
	if (!Data || !Data->SheetMesh)
	{
		SheetTail->SetVisibility(false);
		return;
	}
	const FTransform& Hull = Mesh->GetComponentTransform();
	const FVector Clew = Hull.InverseTransformPosition(Sail->GetComponentTransform().TransformPosition(Data->SailClew));
	FVector Hand = Data->SheetRest, Waist = Data->SheetRest;
	bool bHeld = false;
	if (Pilot && !Data->WheelMesh)  // both hands on a wheel: the rope stays made fast
	{
		TInlineComponentArray<USkeletalMeshComponent*> Bodies(Pilot);
		for (const USkeletalMeshComponent* Body : Bodies)
		{
			if (Body->GetFName() == TEXT("StylizedMesh") && Body->DoesSocketExist(TEXT("middle_02_l")))
			{
				Hand = Hull.InverseTransformPosition(UIoAHelmAnimInstance::FistLocation(Body, TEXT("l")));
				Waist = Hull.InverseTransformPosition(Body->GetSocketLocation(TEXT("pelvis"))) + FVector(15.f, 0.f, 8.f);
				if (!Data->SheetBlock.IsZero())
				{
					Waist = Data->SheetBlock;
				}
				bHeld = true;
				break;
			}
		}
	}
	auto Lay = [](USplineMeshComponent* Rope, const FVector& From, const FVector& To, float Sag)
	{
		const FVector Along = To - From;
		const FVector Down(0.f, 0.f, -Sag * 4.f);
		Rope->SetStartAndEnd(From, Along + Down, To, Along - Down, true);
	};
	// Taut while it is held, hanging a little when it is only made fast.
	Lay(Sheet, Clew, Hand, bHeld ? 4.f : 14.f);
	SheetTail->SetVisibility(bHeld);
	if (bHeld)
	{
		Lay(SheetTail, Hand, Waist, 9.f);
	}
}

void AIoABoat::Float(float DeltaSeconds)
{
	const UWorld* World = GetWorld();
	const FRotator Facing(0.f, Local.Yaw, 0.f);
	const FVector Center(Local.Position, 0.f);
	const FVector Fwd = Facing.RotateVector(FVector::ForwardVector) * HalfSize.X;
	const FVector Side = Facing.RotateVector(FVector::RightVector) * HalfSize.Y;
	float Mid = 0.f, Bow = 0.f, Stern = 0.f, Port = 0.f, Starboard = 0.f;
	if (!WaterSurfaceAt(World, Center, true, Mid))
	{
		SetActorLocationAndRotation(FVector(Local.Position, GetActorLocation().Z), Facing);
		return;
	}
	WaterSurfaceAt(World, Center + Fwd, true, Bow);
	WaterSurfaceAt(World, Center - Fwd, true, Stern);
	WaterSurfaceAt(World, Center - Side, true, Port);
	WaterSurfaceAt(World, Center + Side, true, Starboard);

	// A raft sits on the average of the water under it and leans with the slope, softened so it doesn't jitter.
	const float Height = (Mid + Bow + Stern + Port + Starboard) / 5.f;
	const float Pitch = FMath::RadiansToDegrees(FMath::Atan2(Bow - Stern, 2.f * HalfSize.X)) * 0.7f;
	const float Roll = -FMath::RadiansToDegrees(FMath::Atan2(Starboard - Port, 2.f * HalfSize.Y)) * 0.7f;
	if (!bFloatReady)
	{
		FloatZ = Height;
		FloatTilt = FRotator(Pitch, 0.f, Roll);
		bFloatReady = true;
	}
	FloatZ = FMath::FInterpTo(FloatZ, Height, DeltaSeconds, 3.f);
	FloatTilt.Pitch = FMath::FInterpTo(FloatTilt.Pitch, Pitch, DeltaSeconds, 3.f);
	FloatTilt.Roll = FMath::FInterpTo(FloatTilt.Roll, Roll, DeltaSeconds, 3.f);
	// Going down: slowly at first, bow up and leaning over.
	const float Down = bSinking ? SinkPull * FMath::Square(SinkTime) : 0.f;
	const float Lean = bSinking ? FMath::Min(SinkTime / 5.f, 1.f) : 0.f;
	SetActorLocationAndRotation(FVector(Local.Position, FloatZ - Draft - Down), FRotator(FloatTilt.Pitch + 18.f * Lean, Local.Yaw, FloatTilt.Roll + 14.f * Lean));
}
