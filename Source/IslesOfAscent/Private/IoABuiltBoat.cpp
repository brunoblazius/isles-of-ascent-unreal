#include "IoABuiltBoat.h"

#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "IoABoatData.h"
#include "IoADayCycle.h"
#include "IoAPlaceableData.h"
#include "IoARecipeData.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float G = AIoABuiltBoat::Grid;
	/** How far a side or bow may be aimed from the edge it goes on. */
	constexpr float AimReach = 330.f;
	/** The square sails and booms of these masts swing this far (deg). */
	constexpr float MastSwing = 35.f;

	const UIoAPlaceableData* DataOf(const AIoABuildPiece* Piece)
	{
		const UIoARecipeData* Recipe = Piece ? Piece->GetRecipe() : nullptr;
		return Recipe ? Recipe->Placeable.Get() : nullptr;
	}

	FIntPoint CellAt(const FVector& At)
	{
		return FIntPoint(FMath::FloorToInt(At.X / G), FMath::FloorToInt(At.Y / G));
	}

	FVector CellCentre(const FIntPoint& Cell)
	{
		return FVector((Cell.X + 0.5f) * G, (Cell.Y + 0.5f) * G, 0.f);
	}

	const FIntPoint Sides[4] = {FIntPoint(1, 0), FIntPoint(0, 1), FIntPoint(-1, 0), FIntPoint(0, -1)};

	FTransform RelativeOf(const AIoABuildPiece* Piece)
	{
		return Piece->GetRootComponent()->GetRelativeTransform();
	}

	/** Middles of the square edges a side, bow or stern closes. */
	TArray<FVector> EdgesOf(const FTransform& At, int32 Span)
	{
		TArray<FVector> Edges;
		const FVector Along = At.GetRotation().RotateVector(FVector::RightVector);
		for (int32 Index = 0; Index < Span; ++Index)
		{
			FVector Edge = At.GetLocation() + Along * (Index - (Span - 1) * 0.5f) * G;
			Edge.Z = 0.f;
			Edges.Add(Edge);
		}
		return Edges;
	}
}

AIoABuiltBoat::AIoABuiltBoat()
{
	Deck = CreateDefaultSubobject<USceneComponent>(TEXT("Deck"));
	Deck->SetupAttachment(Mesh);
	HullScale = 1.f;
	Rudder->SetStaticMesh(nullptr);
}

AIoABuiltBoat* AIoABuiltBoat::Start(UWorld* World, const FTransform& DeckTransform)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FTransform Level(FRotator(0.f, DeckTransform.Rotator().Yaw, 0.f), DeckTransform.GetLocation());
	return World ? World->SpawnActor<AIoABuiltBoat>(StaticClass(), Level, Params) : nullptr;
}

AIoABuiltBoat* AIoABuiltBoat::Of(const AActor* Piece)
{
	return Piece ? Cast<AIoABuiltBoat>(Piece->GetAttachParentActor()) : nullptr;
}

FTransform AIoABuiltBoat::GetDeckTransform() const
{
	return Deck->GetComponentTransform();
}

const UIoABoatData* AIoABuiltBoat::GetBoatData() const
{
	for (const AIoABuildPiece* Piece : GetPieces())
	{
		const UIoAPlaceableData* Data = DataOf(Piece);
		if (Data && Data->Snap == EIoASnap::BoatBase && Data->Boat)
		{
			return Data->Boat;
		}
	}
	return nullptr;
}

TArray<AIoABuildPiece*> AIoABuiltBoat::GetPieces() const
{
	TArray<AIoABuildPiece*> Pieces;
	for (const USceneComponent* Child : Deck->GetAttachChildren())
	{
		AIoABuildPiece* Piece = Child ? Cast<AIoABuildPiece>(Child->GetOwner()) : nullptr;
		if (Piece && Piece != this && !Piece->IsActorBeingDestroyed())
		{
			Pieces.Add(Piece);
		}
	}
	return Pieces;
}

void AIoABuiltBoat::Take(AIoABuildPiece* Piece, const FTransform& Relative)
{
	if (!HasAuthority() || !Piece)
	{
		return;
	}
	Piece->RideBoat();
	Piece->AttachToComponent(Deck, FAttachmentTransformRules::KeepRelativeTransform);
	Piece->SetActorRelativeTransform(Relative);
	Piece->ForceNetUpdate();
}

uint32 AIoABuiltBoat::LayoutKey() const
{
	uint32 Key = 0;
	for (const AIoABuildPiece* Piece : GetPieces())
	{
		const UIoAPlaceableData* Data = DataOf(Piece);
		if (Data && (Data->Snap == EIoASnap::BoatBase || Data->Snap == EIoASnap::BoatEnd || Data->Snap == EIoASnap::BoatHelm))
		{
			// A sum, so the order the pieces arrive in does not matter.
			const FTransform At = RelativeOf(Piece);
			Key += HashCombine(GetTypeHash(FIntVector(At.GetLocation())), GetTypeHash(FMath::RoundToInt(At.Rotator().Yaw)) + uint32(Data->Snap));
		}
	}
	return Key;
}

void AIoABuiltBoat::RebuildLayout()
{
	BuiltKey = LayoutKey();
	const bool bFirst = Cells.IsEmpty();
	Cells.Reset();
	FBox Hull(ForceInit);
	const AIoABuildPiece* Helm = nullptr;
	for (const AIoABuildPiece* Piece : GetPieces())
	{
		const UIoAPlaceableData* Data = DataOf(Piece);
		if (!Data)
		{
			continue;
		}
		const FTransform At = RelativeOf(Piece);
		if (Data->Snap == EIoASnap::BoatBase)
		{
			Cells.Add(CellAt(At.GetLocation()));
		}
		if (Data->Snap == EIoASnap::BoatHelm)
		{
			Helm = Piece;
		}
		if ((Data->Snap == EIoASnap::BoatBase || Data->Snap == EIoASnap::BoatEnd) && Data->Mesh)
		{
			Hull += Data->Mesh->GetBoundingBox().TransformBy(At);
		}
	}
	bHasHelm = Helm != nullptr;
	const UIoABoatData* Data = GetBoatData();
	if (Cells.IsEmpty() || !Data)
	{
		return;
	}

	// The bow is where the helm looks. Move the actor to the middle of the hull, turned that way, and the grid back.
	const float BowYaw = Helm ? RelativeOf(Helm).Rotator().Yaw : Deck->GetRelativeRotation().GetInverse().Yaw;
	const FVector Middle(Hull.GetCenter().X, Hull.GetCenter().Y, 0.f);
	const FTransform Before = Deck->GetComponentTransform();
	const FTransform ActorOnDeck(FRotator(0.f, BowYaw, 0.f), Middle);
	const FVector NewPlace = Before.TransformPosition(Middle);
	const float NewYaw = Before.Rotator().Yaw + BowYaw;
	ApplyBoatData();
	Rudder->SetVisibility(false);  // the stern piece has its own
	Deck->SetRelativeTransform(ActorOnDeck.Inverse());
	if (HasAuthority() || !bFirst)
	{
		Recentre(FVector2D(NewPlace), NewYaw);  // a client gets the finished boat with its middle already right
	}

	// All built boats sail the same: the sails are only for the looks.
	HeadwindSpeed = Data->HeadwindSpeed;
	WindBoost = Data->WindBoost;
	const bool bAcross = FMath::Abs(FMath::Sin(FMath::DegreesToRadians(BowYaw))) > 0.7f;
	const FVector Half = Hull.GetExtent();
	HalfSize = bAcross ? FVector2D(Half.Y, Half.X) : FVector2D(Half.X, Half.Y);

	Wheel->SetVisibility(Helm != nullptr);
	if (Helm)
	{
		const FTransform OnBoat = RelativeOf(Helm) * Deck->GetRelativeTransform();
		PilotSpot = OnBoat.TransformPosition(Data->PilotSpot);
		Wheel->SetRelativeLocation(OnBoat.TransformPosition(Data->WheelSpot));
	}
	if (GetPilot())
	{
		SeatPilot(GetPilot(), true);  // the helm moved within the boat
	}
}

void AIoABuiltBoat::BeginPlay()
{
	Super::BeginPlay();
	// A loaded boat gets its pieces before this, and the base class has just put the plain boat's helm spot back.
	if (!GetPieces().IsEmpty())
	{
		RebuildLayout();
	}
}

void AIoABuiltBoat::Tick(float DeltaSeconds)
{
	LayoutTimer -= DeltaSeconds;
	if (LayoutTimer <= 0.f)
	{
		LayoutTimer = 0.2f;
		if (LayoutKey() != BuiltKey)
		{
			RebuildLayout();
		}
		RefreshAnchored();
		// Whoever stands on a piece must move after this actor has moved it, or they shake.
		for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
		{
			UCharacterMovementComponent* Move = It->GetCharacterMovement();
			const UPrimitiveComponent* Base = Move ? Cast<UPrimitiveComponent>(Move->GetMovementBaseObject()) : nullptr;
			if (Move && Base && Of(Base->GetOwner()) == this)
			{
				Move->PrimaryComponentTick.AddPrerequisite(this, PrimaryActorTick);
			}
		}
	}
	if (Cells.IsEmpty())
	{
		if (HasAuthority() && GetPieces().IsEmpty() && GetGameTimeSinceCreation() > 1.f)
		{
			Destroy();
		}
		return;
	}
	Super::Tick(DeltaSeconds);
}

void AIoABuiltBoat::RefreshAnchored()
{
	bAnchored = GetPieces().ContainsByPredicate([](const AIoABuildPiece* Piece)
	{
		const AIoABoatAnchor* Anchor = Cast<AIoABoatAnchor>(Piece);
		return Anchor && Anchor->IsDown();
	});
}

bool AIoABuiltBoat::IsHelmNear(const FVector& Location) const
{
	const FVector There = GetActorTransform().TransformPosition(PilotSpot);
	return bHasHelm && FVector::Dist2D(There, Location) < 220.f && FMath::Abs(Location.Z - There.Z) < 220.f;
}

FVector AIoABuiltBoat::GetBoardSpot(const ACharacter* Who) const
{
	const UIoABoatData* Data = GetBoatData();
	const float DeckZ = Data ? Data->BoardSpot.Z : 200.f;
	const FVector Here = Deck->GetComponentTransform().InverseTransformPosition(Who->GetActorLocation());
	const UCapsuleComponent* Capsule = Who->GetCapsuleComponent();
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight());
	FCollisionQueryParams Params(SCENE_QUERY_STAT(IoABoatBoard), false, Who);
	// The nearest free place on the hull squares, a step in from their edges.
	FVector Best = CellCentre(*Cells.CreateConstIterator()) + FVector(0.f, 0.f, DeckZ);
	float BestDistance = TNumericLimits<float>::Max();
	for (const FIntPoint& Cell : Cells)
	{
		for (int32 X = -1; X <= 1; ++X)
		{
			for (int32 Y = -1; Y <= 1; ++Y)
			{
				const FVector Spot = CellCentre(Cell) + FVector(X * 95.f, Y * 95.f, DeckZ);
				const float Distance = FVector::DistSquared2D(Spot, Here);
				if (Distance < BestDistance && !GetWorld()->OverlapBlockingTestByChannel(Deck->GetComponentTransform().TransformPosition(Spot)
					+ FVector(0.f, 0.f, Shape.GetCapsuleHalfHeight() + 8.f), FQuat::Identity, ECC_Pawn, Shape, Params))
				{
					Best = Spot;
					BestDistance = Distance;
				}
			}
		}
	}
	return GetActorTransform().InverseTransformPosition(Deck->GetComponentTransform().TransformPosition(Best));
}

bool AIoABuiltBoat::FindSpot(const UIoAPlaceableData* Placeable, const FVector& Aim, float InYaw, FTransform& Out, FText& Reason) const
{
	auto Refuse = [&](const TCHAR* Why)
	{
		Reason = FText::FromString(Why);
		return false;
	};
	const FVector Flat(Aim.X, Aim.Y, 0.f);
	const float Turned = FMath::RoundToFloat(InYaw / 90.f) * 90.f;
	Out = FTransform(FRotator(0.f, Turned, 0.f), Flat);

	// What is there now (from the pieces themselves: Cells can be a moment old).
	TSet<FIntPoint> Bases;
	struct FClosed { FVector Edge; const UIoAPlaceableData* Data; };
	TArray<FClosed> Closed;
	TArray<FVector> Corners;
	TArray<FVector> Masts;
	bool bHelm = false;
	for (const AIoABuildPiece* Piece : GetPieces())
	{
		const UIoAPlaceableData* Data = DataOf(Piece);
		if (!Data)
		{
			continue;
		}
		const FTransform At = RelativeOf(Piece);
		const FVector There(At.GetLocation().X, At.GetLocation().Y, 0.f);
		switch (Data->Snap)
		{
		case EIoASnap::BoatBase: Bases.Add(CellAt(There)); break;
		case EIoASnap::BoatEdge:
		case EIoASnap::BoatEnd:
			for (const FVector& Edge : EdgesOf(At, FMath::Max(1, Data->Span)))
			{
				Closed.Add({Edge, Data});
			}
			break;
		case EIoASnap::BoatCorner: Corners.Add(There); break;
		case EIoASnap::BoatMast: Masts.Add(There); break;
		case EIoASnap::BoatHelm: bHelm = true; break;
		default: break;
		}
	}
	auto ClosedAt = [&Closed](const FVector& Edge)
	{
		const FClosed* Found = Closed.FindByPredicate([&Edge](const FClosed& C) { return FVector::Dist2D(C.Edge, Edge) < 30.f; });
		return Found ? Found->Data : nullptr;
	};
	auto EdgeOf = [](const FIntPoint& Cell, const FIntPoint& Side) { return CellCentre(Cell) + FVector(Side.X, Side.Y, 0.f) * G * 0.5f; };
	auto CornerTaken = [&Corners](const FVector& At) { return Corners.ContainsByPredicate([&At](const FVector& C) { return FVector::Dist2D(C, At) < 30.f; }); };

	switch (Placeable->Snap)
	{
	case EIoASnap::BoatBase:
	{
		// The free square beside the hull nearest the cursor.
		FIntPoint Best(0, 0);
		float BestDistance = TNumericLimits<float>::Max();
		for (const FIntPoint& Cell : Bases)
		{
			for (const FIntPoint& Side : Sides)
			{
				const FIntPoint Next = Cell + Side;
				const float Distance = FVector::Dist2D(CellCentre(Next), Flat);
				if (!Bases.Contains(Next) && Distance < BestDistance)
				{
					Best = Next;
					BestDistance = Distance;
				}
			}
		}
		if (BestDistance > G)
		{
			return Refuse(TEXT("Mire na água, ao lado do barco"));
		}
		Out = FTransform(FRotator(0.f, Turned, 0.f), CellCentre(Best));
		if (Bases.Num() >= MaxBases)
		{
			Reason = FText::Format(FText::FromString(TEXT("O barco já tem {0} bases, o máximo")), FText::AsNumber(MaxBases));
			return false;
		}
		for (const FIntPoint& Side : Sides)
		{
			const FIntPoint Turn(-Side.Y, Side.X);
			if (ClosedAt(EdgeOf(Best, Side)) || CornerTaken(CellCentre(Best) + FVector(Side.X + Turn.X, Side.Y + Turn.Y, 0.f) * G * 0.5f))
			{
				return Refuse(TEXT("Desmonte antes a borda que está aqui"));
			}
		}
		return true;
	}
	case EIoASnap::BoatEdge:
	case EIoASnap::BoatEnd:
	case EIoASnap::BoatLadder:
	{
		// The run of open edges nearest the cursor, as long as the piece.
		const int32 Span = FMath::Max(1, Placeable->Span);
		const bool bLadder = Placeable->Snap == EIoASnap::BoatLadder;
		float BestDistance = AimReach + (Span - 1) * G * 0.25f;
		bool bFound = false;
		FIntPoint First(0, 0), Facing(1, 0);
		for (const FIntPoint& Cell : Bases)
		{
			for (const FIntPoint& Side : Sides)
			{
				const FIntPoint Along(-Side.Y, Side.X);
				bool bOpen = true;
				for (int32 Index = 0; Index < Span; ++Index)
				{
					const FIntPoint Here = Cell + Along * Index;
					bOpen &= Bases.Contains(Here) && !Bases.Contains(Here + Side);
				}
				const FVector At = (EdgeOf(Cell, Side) + EdgeOf(Cell + Along * (Span - 1), Side)) * 0.5f;
				const float Distance = FVector::Dist2D(At, Flat);
				if (bOpen && Distance < BestDistance)
				{
					bFound = true;
					BestDistance = Distance;
					First = Cell;
					Facing = Side;
				}
			}
		}
		if (!bFound)
		{
			Reason = Span > 1 ? FText::Format(FText::FromString(TEXT("Mire numa borda com {0} bases lado a lado")), FText::AsNumber(Span)) : FText::FromString(TEXT("Mire na borda de uma base"));
			return false;
		}
		const FIntPoint Along(-Facing.Y, Facing.X);
		const FIntPoint Last = First + Along * (Span - 1);
		const FVector Outward(Facing.X, Facing.Y, 0.f);
		const FVector At = (EdgeOf(First, Facing) + EdgeOf(Last, Facing)) * 0.5f;
		const float Yaw = Outward.Rotation().Yaw;
		if (bLadder)
		{
			// Through an entrance in the side, or on a bare edge.
			const UIoAPlaceableData* Side = ClosedAt(At);
			Out = FTransform(FRotator(0.f, Yaw + Placeable->YawOffset, 0.f), At + Outward * (Side ? 52.f : -15.f) + FVector(0.f, 0.f, Placeable->LocalOffset.Z));
			return !Side || Side->bBoatEntrance ? true : Refuse(TEXT("A escada vai no Costado com Entrada ou numa borda aberta"));
		}
		Out = FTransform(FRotator(0.f, Yaw + Placeable->YawOffset, 0.f), At);
		for (int32 Index = 0; Index < Span; ++Index)
		{
			if (ClosedAt(EdgeOf(First + Along * Index, Facing)))
			{
				return Refuse(TEXT("Espaço ocupado"));
			}
		}
		if (Placeable->Snap == EIoASnap::BoatEnd)
		{
			// A bow or stern flares past its squares and closes the corners itself.
			const FVector Half = FVector(Along.X, Along.Y, 0.f) * G * Span * 0.5f;
			if (CornerTaken(At + Half) || CornerTaken(At - Half))
			{
				return Refuse(TEXT("Desmonte antes o canto que está aqui"));
			}
			if (Bases.Contains(First - Along + Facing) || Bases.Contains(Last + Along + Facing))
			{
				return Refuse(TEXT("Sem espaço: há uma base logo ao lado"));
			}
		}
		return true;
	}
	case EIoASnap::BoatCorner:
	{
		float BestDistance = AimReach;
		bool bFound = false;
		for (const FIntPoint& Cell : Bases)
		{
			for (int32 Index = 0; Index < 4; ++Index)
			{
				const FIntPoint A = Sides[Index], B = Sides[(Index + 1) % 4];
				const FVector At = CellCentre(Cell) + FVector(A.X + B.X, A.Y + B.Y, 0.f) * G * 0.5f;
				if (Bases.Contains(Cell + A) || Bases.Contains(Cell + B) || Bases.Contains(Cell + A + B) || FVector::Dist2D(At, Flat) >= BestDistance)
				{
					continue;
				}
				const UIoAPlaceableData* OnA = ClosedAt(EdgeOf(Cell, A));
				const UIoAPlaceableData* OnB = ClosedAt(EdgeOf(Cell, B));
				if ((OnA && OnA->Snap == EIoASnap::BoatEnd) || (OnB && OnB->Snap == EIoASnap::BoatEnd))
				{
					continue;  // the bow or stern already closes this one
				}
				bFound = true;
				BestDistance = FVector::Dist2D(At, Flat);
				// The mesh fills the quarter from side A round to side B.
				Out = FTransform(FRotator(0.f, Index * 90.f + Placeable->YawOffset, 0.f), At);
			}
		}
		if (!bFound)
		{
			return Refuse(TEXT("Mire numa quina aberta do casco"));
		}
		return CornerTaken(Out.GetLocation()) ? Refuse(TEXT("Espaço ocupado")) : true;
	}
	case EIoASnap::BoatMast:
	{
		const FIntPoint Cell = CellAt(Flat);
		const UIoABoatData* Data = GetBoatData();
		Out = FTransform(FRotator(0.f, Turned + Placeable->YawOffset, 0.f), CellCentre(Cell) + FVector(0.f, 0.f, Data ? Data->BoardSpot.Z : 200.f));
		if (!Bases.Contains(Cell))
		{
			return Refuse(TEXT("O mastro vai no meio de uma base"));
		}
		return Masts.ContainsByPredicate([&](const FVector& M) { return CellAt(M) == Cell; }) ? Refuse(TEXT("Espaço ocupado")) : true;
	}
	case EIoASnap::BoatAnchor:
	{
		// Slides along the outer edge nearest the cursor, always facing the sea.
		const UIoABoatData* Data = GetBoatData();
		float BestDistance = G * 0.75f;
		bool bFound = false;
		for (const FIntPoint& Cell : Bases)
		{
			for (const FIntPoint& Side : Sides)
			{
				const FVector Edge = EdgeOf(Cell, Side);
				const UIoAPlaceableData* On = ClosedAt(Edge);
				if (Bases.Contains(Cell + Side) || (On && On->Snap == EIoASnap::BoatEnd))
				{
					continue;  // over the deck, or over a bow or stern
				}
				const FVector Along(-Side.Y, Side.X, 0.f);
				const FVector At = Edge + Along * FMath::Clamp(FVector::DotProduct(Flat - Edge, Along), -G * 0.32f, G * 0.32f);
				if (const float Distance = FVector::Dist2D(At, Flat); Distance < BestDistance)
				{
					bFound = true;
					BestDistance = Distance;
					const FVector Outward(Side.X, Side.Y, 0.f);
					Out = FTransform(FRotator(0.f, Outward.Rotation().Yaw + Placeable->YawOffset, 0.f), At + Outward * 5.f + FVector(0.f, 0.f, Data ? Data->BoardSpot.Z : 200.f));
				}
			}
		}
		return bFound ? true : Refuse(TEXT("A âncora vai na lateral do barco: mire perto de um costado"));
	}
	case EIoASnap::BoatHelm:
		Out = FTransform(FRotator(0.f, Turned + Placeable->YawOffset, 0.f), Aim);
		return bHelm ? Refuse(TEXT("O barco já tem um timão")) : true;
	default:
		return Refuse(TEXT("Não vai no barco"));
	}
}

bool AIoABuiltBoat::CanRemove(const AIoABuildPiece* Piece, FText& Reason) const
{
	const UIoAPlaceableData* Data = DataOf(Piece);
	auto Refuse = [&](const TCHAR* Why)
	{
		Reason = FText::FromString(Why);
		return false;
	};
	if (!Data)
	{
		return true;
	}
	if (Data->Snap == EIoASnap::BoatHelm && GetPilot())
	{
		return Refuse(TEXT("Alguém está no timão"));
	}
	const FTransform At = RelativeOf(Piece);
	const bool bBase = Data->Snap == EIoASnap::BoatBase;
	TSet<FIntPoint> Left;
	for (const AIoABuildPiece* Other : GetPieces())
	{
		const UIoAPlaceableData* OtherData = Other != Piece ? DataOf(Other) : nullptr;
		if (!OtherData)
		{
			continue;
		}
		const FTransform There = RelativeOf(Other);
		if (OtherData->Snap == EIoASnap::BoatBase)
		{
			Left.Add(CellAt(There.GetLocation()));
			continue;
		}
		if (OtherData->Snap == EIoASnap::Overlay && FVector::Dist2D(There.GetLocation(), At.GetLocation()) < 20.f && (Data->Snap == EIoASnap::BoatMast || Data->Snap == EIoASnap::BoatEnd))
		{
			return Refuse(TEXT("Desmonte antes o que está preso nesta peça"));
		}
		if (!bBase)
		{
			continue;
		}
		// Anything standing on this square or fixed to its edges and corners.
		const bool bLong = OtherData->Snap == EIoASnap::BoatEdge || OtherData->Snap == EIoASnap::BoatEnd;
		for (const FVector& Spot : bLong ? EdgesOf(There, FMath::Max(1, OtherData->Span)) : TArray<FVector>{There.GetLocation()})
		{
			const float Margin = OtherData->Snap == EIoASnap::BoatLadder ? 60.f : 10.f;
			if (FMath::Abs(Spot.X - At.GetLocation().X) < G * 0.5f + Margin && FMath::Abs(Spot.Y - At.GetLocation().Y) < G * 0.5f + Margin)
			{
				return Refuse(TEXT("Desmonte antes o que está nesta base"));
			}
		}
	}
	if (bBase && Left.Num() > 1)
	{
		// The rest must still hold together.
		TArray<FIntPoint> Open = {*Left.CreateConstIterator()};
		TSet<FIntPoint> Seen(Open);
		while (Open.Num() > 0)
		{
			const FIntPoint Cell = Open.Pop();
			for (const FIntPoint& Side : Sides)
			{
				if (Left.Contains(Cell + Side) && !Seen.Contains(Cell + Side))
				{
					Seen.Add(Cell + Side);
					Open.Add(Cell + Side);
				}
			}
		}
		if (Seen.Num() < Left.Num())
		{
			return Refuse(TEXT("O barco se partiria em dois"));
		}
	}
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------

AIoABoatMast::AIoABoatMast()
{
	PrimaryActorTick.bCanEverTick = true;
	Cloth = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cloth"));
	Pennant = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pennant"));
	for (UStaticMeshComponent* Part : {Cloth.Get(), Pennant.Get()})
	{
		Part->SetupAttachment(Mesh);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
	}
}

void AIoABoatMast::OnRecipeApplied()
{
	if (const UIoAPlaceableData* Data = DataOf(this))
	{
		Cloth->SetStaticMesh(Data->SailMesh);
		Pennant->SetStaticMesh(Data->PennantMesh);
		Pennant->SetRelativeLocation(FVector(0.f, 0.f, Data->Height));
	}
}

void AIoABoatMast::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const AIoABuiltBoat* Boat = AIoABuiltBoat::Of(this);
	const UIoAPlaceableData* Data = DataOf(this);
	if (!Boat || !Data || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	float Angle, Strength;
	Boat->WindOnBoat(Angle, Strength);
	// From the bow to the way this mast was put up.
	Angle = FRotator::NormalizeAxis(Angle - FMath::FindDeltaAngleDegrees(Boat->GetActorRotation().Yaw, GetActorRotation().Yaw));
	Time += DeltaSeconds;
	Pennant->SetRelativeRotation(FRotator(-14.f * (1.f - Strength), Angle + FMath::Sin(Time * (4.f + 5.f * Strength)) * 7.f, 0.f));
	if (!Data->SailMesh)
	{
		return;
	}
	if (!Data->bBoomSail)
	{
		// Square: faces the wind as far as the rigging lets it, and flaps when it comes from ahead.
		ClothYaw = FMath::FInterpTo(ClothYaw, FMath::Clamp(Angle, -MastSwing, MastSwing), DeltaSeconds, 1.2f);
		const float Luff = FMath::GetMappedRangeValueClamped(FVector2D(100.f, 150.f), FVector2D(0.f, 1.f), FMath::Abs(Angle));
		Cloth->SetRelativeRotation(FRotator(0.f, ClothYaw + FMath::Sin(Time * 9.f) * 3.f * Luff * (0.4f + Strength), 0.f));
		return;
	}
	// Boom: pushed to leeward, bellying to that side (the mesh bellies to local -Y, where a positive yaw takes the boom).
	const float Free = FRotator::NormalizeAxis(Angle - 180.f);
	float Target = FMath::Clamp(Free * 0.45f, -MastSwing, MastSwing);
	if (FMath::Abs(Free) > 165.f && Target * ClothYaw < 0.f)
	{
		Target = -Target;
	}
	ClothYaw = FMath::FInterpTo(ClothYaw, Target, DeltaSeconds, 1.6f);
	Cloth->SetRelativeRotation(FRotator(0.f, ClothYaw + FMath::Sin(Time * 1.7f) * 1.2f * Strength, 0.f));
	const float Wanted = FMath::Abs(ClothYaw) < 1.f ? Side : FMath::Sign(ClothYaw);
	Side = FMath::FInterpConstantTo(Side, Wanted, DeltaSeconds, 3.f);
	const float Width = FMath::Abs(Side) < 0.1f ? (Wanted < 0.f ? -0.1f : 0.1f) : Side;
	const bool bMirrored = Cloth->GetRelativeScale3D().Y * Width < 0.f;
	Cloth->SetRelativeScale3D(FVector(1.f, Width, 1.f));
	if (bMirrored)
	{
		Cloth->MarkRenderStateDirty();  // as in AIoABoat::UpdateBoom: the cached draw commands keep the old winding
	}
}

// ---------------------------------------------------------------------------------------------------------------------

AIoABoatAnchor::AIoABoatAnchor()
{
	PrimaryActorTick.bCanEverTick = true;
	Anchor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Anchor"));
	Rope = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Rope"));
	for (UStaticMeshComponent* Part : {Anchor.Get(), Rope.Get()})
	{
		Part->SetupAttachment(Mesh);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
	}
	Rope->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cylinder.Succeeded())
	{
		Rope->SetStaticMesh(Cylinder.Object);
	}
}

void AIoABoatAnchor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIoABoatAnchor, bDown);
}

void AIoABoatAnchor::BeginPlay()
{
	Super::BeginPlay();
	// A player who joins finds an anchor that is already down, down.
	Out = bDown ? RopeLength : 0.f;
	ShowRope();
}

void AIoABoatAnchor::OnRecipeApplied()
{
	const UIoAPlaceableData* Data = DataOf(this);
	if (!Data || !Data->BuiltMesh)
	{
		return;
	}
	Mesh->SetStaticMesh(Data->BuiltMesh);
	Anchor->SetStaticMesh(Data->MovingMesh);
	for (int32 Index = 0; Index < Mesh->GetNumMaterials(); ++Index)
	{
		if (UMaterialInterface* Material = Mesh->GetMaterial(Index); Material && Material->GetName().Contains(TEXT("Corda")))
		{
			Rope->SetMaterial(0, Material);
		}
	}
	ShowRope();
}

bool AIoABoatAnchor::IsClear() const
{
	const AIoABuiltBoat* Boat = AIoABuiltBoat::Of(this);
	if (!Boat)
	{
		return false;
	}
	// Straight down from where it hangs, as wide as the anchor: nothing of the boat may be in the way (bows and sterns too).
	const FTransform At = GetActorTransform();
	for (const AIoABuildPiece* Piece : Boat->GetPieces())
	{
		for (const float Side : {-38.f, 0.f, 38.f})
		{
			FHitResult Hit;
			const FVector From = At.TransformPosition(HangSpot + FVector(0.f, Side, 0.f));
			const FVector To = At.TransformPosition(HangSpot + FVector(0.f, Side, -350.f));
			if (Piece && Piece != this && Piece->Mesh->LineTraceComponent(Hit, From, To, FCollisionQueryParams()))
			{
				return false;
			}
		}
	}
	return true;
}

void AIoABoatAnchor::SetDown(bool bInDown, bool bInstant)
{
	if (!HasAuthority())
	{
		return;
	}
	bDown = bInDown;
	if (bInstant)
	{
		Out = bDown ? RopeLength : 0.f;
		ShowRope();
	}
	if (AIoABuiltBoat* Boat = AIoABuiltBoat::Of(this))
	{
		Boat->RefreshAnchored();
	}
	ForceNetUpdate();
}

void AIoABoatAnchor::ShowRope()
{
	Anchor->SetRelativeLocation(HangSpot - FVector(0.f, 0.f, Out));
	Rope->SetVisibility(Out > 1.f);
	// The engine's cylinder is 1 m tall and 1 m wide, pivot in the middle.
	Rope->SetRelativeLocation(HangSpot - FVector(0.f, 0.f, Out * 0.5f));
	Rope->SetRelativeScale3D(FVector(0.044f, 0.044f, FMath::Max(Out, 1.f) / 100.f));
}

void AIoABoatAnchor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Target = bDown ? RopeLength : 0.f;
	if (Out != Target && GetNetMode() != NM_DedicatedServer)
	{
		Out = FMath::FInterpConstantTo(Out, Target, DeltaSeconds, RopeSpeed);
		ShowRope();
	}
}

// ---------------------------------------------------------------------------------------------------------------------

AIoABoatLantern::AIoABoatLantern()
{
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Mesh);
	Light->SetRelativeLocation(FVector(0.f, 0.f, 188.f));
	Light->SetLightColor(FLinearColor(1.f, 0.56f, 0.22f));
	Light->SetAttenuationRadius(1400.f);
	Light->SetCastShadows(false);  // its own frame would throw bars over the deck, and a boat can carry many
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(0.f);
	Light->SetVisibility(false);
	Light->MaxDrawDistance = 12000.f;
	Light->MaxDistanceFadeRange = 2000.f;
}

void AIoABoatLantern::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() != NM_DedicatedServer)
	{
		GetWorldTimerManager().SetTimer(LightTimer, this, &AIoABoatLantern::UpdateLight, 0.1f, true);
	}
}

void AIoABoatLantern::OnRecipeApplied()
{
	Glass = nullptr;
	for (int32 Index = 0; Index < Mesh->GetNumMaterials(); ++Index)
	{
		const UMaterialInterface* Material = Mesh->GetMaterial(Index);
		if (Material && Material->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("Brilho")), GlassGlow))
		{
			Glass = Mesh->CreateDynamicMaterialInstance(Index);
			break;
		}
	}
	Lit = -1.f;
}

void AIoABoatLantern::UpdateLight()
{
	const AIoADayCycle* Day = AIoADayCycle::Get(this);
	const float Wanted = !Day || Day->GetNightAmount() >= LitFrom ? 1.f : 0.f;
	if (Lit == Wanted && Wanted == 0.f)
	{
		return;  // out, and already shown so
	}
	Lit = Lit < 0.f ? Wanted : FMath::FInterpConstantTo(Lit, Wanted, 0.1f, 0.6f);
	const float Time = GetWorld()->GetTimeSeconds() + GetUniqueID() % 100;  // each flickers on its own
	const float Flicker = 1.f + 0.07f * (0.6f * FMath::Sin(Time * 5.1f) + 0.4f * FMath::Sin(Time * 9.7f + 1.3f));
	Light->SetVisibility(Lit > 0.f);
	Light->SetIntensity(Intensity * Lit * Flicker);
	if (Glass)
	{
		Glass->SetScalarParameterValue(TEXT("Brilho"), GlassGlow * FMath::Max(0.04f, Lit * Flicker));
	}
}
