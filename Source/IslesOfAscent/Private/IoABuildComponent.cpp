#include "IoABuildComponent.h"
#include "IoAStorageComponent.h"
#include "IoATannery.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "IoABuildMenuWidget.h"
#include "IoABoat.h"
#include "IoABoatData.h"
#include "IoABuildPiece.h"
#include "IoABuiltBoat.h"
#include "IoAChest.h"
#include "IoACraftingStation.h"
#include "IoADoor.h"
#include "IoADroppedItem.h"
#include "IoAInventoryComponent.h"
#include "IoAPlaceableData.h"
#include "IoARecipeData.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "WaterBodyActor.h"

namespace
{
	const FLinearColor GhostOk(0.15f, 0.9f, 0.25f, 1.f);
	const FLinearColor GhostBad(1.f, 0.15f, 0.1f, 1.f);

	const UIoAPlaceableData* PlaceableOf(const UIoARecipeData* Recipe)
	{
		return Recipe ? Recipe->Placeable.Get() : nullptr;
	}

	/** Mesh shown for a recipe: its own mesh, or the mesh of its piece Blueprint. */
	UStaticMesh* PreviewMesh(const UIoARecipeData* Recipe)
	{
		const UIoAPlaceableData* Placeable = PlaceableOf(Recipe);
		if (!Placeable)
		{
			return nullptr;
		}
		if (Placeable->PieceClass && !Placeable->Mesh)
		{
			const AIoABuildPiece* Defaults = Placeable->PieceClass->GetDefaultObject<AIoABuildPiece>();
			return Defaults && Defaults->Mesh ? Defaults->Mesh->GetStaticMesh().Get() : Placeable->Mesh.Get();
		}
		return Placeable->Mesh;
	}

	/** How far a floor may stand above the ground to stay level with its neighbours (the thatch floor's stilts are 3 m). */
	constexpr float MaxStilt = 290.f;

	/** Hull and rig of a built boat: placed by the boat's own rules. */
	bool IsBoatPart(EIoASnap Snap)
	{
		return Snap >= EIoASnap::BoatBase && Snap <= EIoASnap::BoatAnchor;
	}

	/** Surfaces things stand on. */
	bool IsFloorLike(EIoASnap Snap)
	{
		return Snap == EIoASnap::Floor || Snap == EIoASnap::Ceiling || Snap == EIoASnap::BoatBase;
	}

	float Snap90(float Yaw)
	{
		return FMath::RoundToFloat(Yaw / 90.f) * 90.f;
	}
}

UIoABuildComponent::UIoABuildComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
	MenuClass = UIoABuildMenuWidget::StaticClass();
}

void UIoABuildComponent::BeginPlay()
{
	Super::BeginPlay();
	if (APawn* Pawn = Cast<APawn>(GetOwner()))
	{
		Pawn->ReceiveControllerChangedDelegate.AddDynamic(this, &UIoABuildComponent::OnControllerChanged);
	}
	SetupLocalPlayer();
}

void UIoABuildComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	TeardownLocalPlayer();
	if (Ghost)
	{
		Ghost->DestroyComponent();
		Ghost = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void UIoABuildComponent::OnControllerChanged(APawn* Pawn, AController* OldController, AController* NewController)
{
	TeardownLocalPlayer();
	SetupLocalPlayer();
}

void UIoABuildComponent::SetupLocalPlayer()
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!PC || !PC->IsLocalController() || LocalInput)
	{
		return;
	}
	LocalInput = NewObject<UEnhancedInputComponent>(this, TEXT("IoABuildInput"));
	LocalInput->RegisterComponent();
	if (BuildMenuAction)
	{
		LocalInput->BindAction(BuildMenuAction, ETriggerEvent::Started, this, &UIoABuildComponent::OnMenuPressed);
	}
	if (RotateAction)
	{
		LocalInput->BindAction(RotateAction, ETriggerEvent::Triggered, this, &UIoABuildComponent::OnRotate);
	}
	PC->PushInputComponent(LocalInput);

	if (MenuClass)
	{
		Menu = CreateWidget<UIoABuildMenuWidget>(PC, MenuClass);
		Menu->Init(GetInventory());
		Menu->SetBuilder(this);
		Menu->AddToViewport(20);
	}
}

void UIoABuildComponent::TeardownLocalPlayer()
{
	if (LocalInput)
	{
		if (const APawn* Pawn = Cast<APawn>(GetOwner()))
		{
			if (APlayerController* PC = Cast<APlayerController>(Pawn->GetController()))
			{
				PC->PopInputComponent(LocalInput);
			}
		}
		LocalInput->DestroyComponent();
		LocalInput = nullptr;
	}
	if (Menu)
	{
		Menu->RemoveFromParent();
		Menu = nullptr;
	}
}

UIoAInventoryComponent* UIoABuildComponent::GetInventory() const
{
	return GetOwner()->FindComponentByClass<UIoAInventoryComponent>();
}

bool UIoABuildComponent::HasBuildTool() const
{
	const UIoAInventoryComponent* Inv = GetInventory();
	const UIoAItemData* Tool = Inv ? Inv->GetEquipped(EIoAEquipSlot::Hand) : nullptr;
	return Tool && Tool->bIsBuildTool;
}

bool UIoABuildComponent::CanBuild(const UIoARecipeData* Recipe) const
{
	const UIoAPlaceableData* Placeable = PlaceableOf(Recipe);
	return HasBuildTool() || (Placeable && Placeable->bBuildFromCrafting);
}

void UIoABuildComponent::OnMenuPressed()
{
	UIoAInventoryComponent* Inv = GetInventory();
	if (!Inv || !Menu)
	{
		return;
	}
	// Right click backs out one step: menu open -> close it; piece chosen -> drop it; otherwise open the menu.
	if (Menu->IsOpen())
	{
		Inv->ToggleScreen(Menu);
		return;
	}
	if (IsBuilding())
	{
		Cancel();
		return;
	}
	if (HasBuildTool() && !Inv->IsAnyScreenOpen())
	{
		Inv->ToggleScreen(Menu);
	}
}

void UIoABuildComponent::OnRotate(const FInputActionValue& Value)
{
	if (SelectedRecipe)
	{
		const float Step = PlaceableOf(SelectedRecipe)->Snap == EIoASnap::Free || PlaceableOf(SelectedRecipe)->Snap == EIoASnap::Water || PlaceableOf(SelectedRecipe)->Snap == EIoASnap::BoatBase ? 15.f : 90.f;
		Yaw = FMath::Fmod(Yaw + Step * FMath::Sign(Value.Get<float>()) + 360.f, 360.f);
	}
}

void UIoABuildComponent::Select(UIoARecipeData* Recipe)
{
	SelectedRecipe = Recipe;
	bDemolish = false;
}

void UIoABuildComponent::SelectDemolish()
{
	SelectedRecipe = nullptr;
	bDemolish = true;
	HideGhost();
}

void UIoABuildComponent::Cancel()
{
	SelectedRecipe = nullptr;
	bDemolish = false;
	HideGhost();
}

bool UIoABuildComponent::HandlePrimary()
{
	if (!IsBuilding())
	{
		return false;
	}
	if (bDemolish)
	{
		if (AIoABuildPiece* Piece = PieceInView())
		{
			Server_Demolish(Piece);
		}
		return true;
	}
	FTransform Transform;
	FText Reason;
	AIoABuiltBoat* Boat = nullptr;
	if (ComputePlacement(SelectedRecipe, Yaw, Transform, Boat, Reason))
	{
		// On a boat the spot travels with it: send it on the boat's own grid.
		Server_Place(SelectedRecipe, Boat ? Transform.GetRelativeTransform(Boat->GetDeckTransform()) : Transform, Boat);
		// Pieces built from the crafting screen are one-offs: back to normal play once it is down.
		const UIoAPlaceableData* Placeable = PlaceableOf(SelectedRecipe);
		if (Placeable && Placeable->bBuildFromCrafting)
		{
			Cancel();
		}
	}
	return true;
}

bool UIoABuildComponent::TraceView(FHitResult& Hit) const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!PC || !PC->PlayerCameraManager)
	{
		return false;
	}
	const FVector Start = PC->PlayerCameraManager->GetCameraLocation();
	const FVector End = Start + PC->PlayerCameraManager->GetCameraRotation().Vector() * (Reach + 800.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(IoABuildTrace), false, GetOwner());
	if (Ghost)
	{
		Params.AddIgnoredComponent(Ghost.Get());
	}
	return GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params);
}

bool UIoABuildComponent::SurfaceBelow(const FVector& Location, float& OutZ) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(IoABuildSurface), false, GetOwner());
	if (Ghost)
	{
		Params.AddIgnoredComponent(Ghost.Get());
	}
	// Stand on floors and the ground, never on top of walls or roofs: trace again past any of those.
	for (int32 Attempt = 0; Attempt < 8; ++Attempt)
	{
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Location + FVector(0, 0, 100.f), Location - FVector(0, 0, 400.f), ECC_Visibility, Params))
		{
			return false;
		}
		const AIoABuildPiece* Piece = Cast<AIoABuildPiece>(Hit.GetActor());
		const UIoAPlaceableData* Placeable = Piece ? PlaceableOf(Piece->GetRecipe()) : nullptr;
		if (Placeable && !IsFloorLike(Placeable->Snap) && Placeable->Snap != EIoASnap::Free && Placeable->Snap != EIoASnap::BoatEnd && Placeable->Snap != EIoASnap::BoatEdge)
		{
			Params.AddIgnoredActor(Piece);
			continue;
		}
		OutZ = Hit.ImpactPoint.Z;
		return true;
	}
	return false;
}

bool UIoABuildComponent::ComputePlacement(const UIoARecipeData* Recipe, float InYaw, FTransform& Out, AIoABuiltBoat*& OutBoat, FText& Reason) const
{
	OutBoat = nullptr;
	const UIoAPlaceableData* Placeable = PlaceableOf(Recipe);
	FHitResult Hit;
	const bool bHit = Placeable && TraceView(Hit);
	if (Placeable && IsBoatPart(Placeable->Snap))
	{
		return ComputeBoatPlacement(Recipe, InYaw, Hit, bHit, Out, OutBoat, Reason);
	}
	if (!Placeable || (!bHit && Placeable->Snap != EIoASnap::Water))
	{
		Reason = FText::FromString(TEXT("Mire no chão"));
		return false;
	}

	// Aboard a built boat everything below happens on the boat's own grid, whatever its heading and tilt.
	const AIoABuiltBoat* Boat = AIoABuiltBoat::Of(Hit.GetActor());
	OutBoat = const_cast<AIoABuiltBoat*>(Boat);
	const FTransform Frame = Boat ? Boat->GetDeckTransform() : FTransform::Identity;
	Hit.ImpactPoint = Frame.InverseTransformPosition(Hit.ImpactPoint);
	Hit.ImpactNormal = Frame.InverseTransformVectorNoScale(Hit.ImpactNormal);
	/** A piece's data if it belongs to the same boat (or to the land). */
	auto DataOf = [Boat](const AIoABuildPiece* Piece) { return AIoABuiltBoat::Of(Piece) == Boat ? PlaceableOf(Piece->GetRecipe()) : nullptr; };
	auto PlaceOf = [&Frame](const AIoABuildPiece* Piece) { return Frame.InverseTransformPosition(Piece->GetActorLocation()); };
	auto YawOf = [&Frame](const AIoABuildPiece* Piece) { return Frame.InverseTransformRotation(Piece->GetActorQuat()).Rotator().Yaw; };
	auto TopOf = [Boat, &PlaceOf](const AIoABuildPiece* Piece)
	{
		const UStaticMesh* Look = Piece->Mesh ? Piece->Mesh->GetStaticMesh().Get() : nullptr;
		return Boat && Look ? PlaceOf(Piece).Z + Look->GetBoundingBox().Max.Z : Piece->GetComponentsBoundingBox().Max.Z;
	};

	const float G = GridSize;
	const EIoASnap Snap = Placeable->Snap;
	const bool bEdge = Snap == EIoASnap::Wall || Snap == EIoASnap::Stairs || Snap == EIoASnap::Gable || Snap == EIoASnap::Door;
	FVector Location = Hit.ImpactPoint;
	float PieceYaw = InYaw;
	bool bLevelledWithNeighbour = false;
	FVector Scale = FVector::OneVector;
	const bool bAttached = Snap == EIoASnap::SlopeEnd || Snap == EIoASnap::SlopeRidge || Snap == EIoASnap::Ladder || Snap == EIoASnap::Overlay;
	auto Refuse = [&](const TCHAR* Why)
	{
		Out = FTransform(FRotator(0.f, PieceYaw + Placeable->YawOffset, 0.f), Location) * Frame;
		Reason = FText::FromString(Why);
		return false;
	};

	if (Boat && Snap == EIoASnap::Floor)
	{
		return Refuse(TEXT("No barco, use a Base de Barco"));
	}
	if (Snap == EIoASnap::Water)
	{
		// Where the view crosses the sea surface, if no land is in the way and the water there is deep enough.
		if (Boat || !SeaInView(Hit, Location))
		{
			return Refuse(TEXT("Mire na água"));
		}
		if (SeaDepth(Location) < Placeable->Height)
		{
			return Refuse(TEXT("Água rasa demais"));
		}
	}
	else if (bAttached)
	{
		// Fixed to the piece under the cursor, in that piece's own frame (a sloped tile's low edge faces local +Y).
		if (Snap == EIoASnap::Overlay)
		{
			// Same place and turn as the piece under the cursor.
			const AIoABuildPiece* Under = Cast<AIoABuildPiece>(Hit.GetActor());
			const UIoAPlaceableData* UnderData = Under ? PlaceableOf(Under->GetRecipe()) : nullptr;
			if (!UnderData || (Placeable->OverlayOn ? UnderData != Placeable->OverlayOn : UnderData->Snap != EIoASnap::BoatMast))
			{
				return Refuse(Placeable->Kit != EIoABuildKit::Boat ? TEXT("Mire na escada certa") : Placeable->OverlayOn ? TEXT("Mire numa Proa Pequena") : TEXT("Mire num mastro"));
			}
			PieceYaw = YawOf(Under) - UnderData->YawOffset;
			Location = PlaceOf(Under);
		}
		else if (Snap == EIoASnap::Ladder)
		{
			// Under the trapdoor: stand on the floor below and reach up to the opening.
			const AIoATrapdoor* Hatch = Cast<AIoATrapdoor>(Hit.GetActor());
			if (!Hatch)
			{
				return Refuse(TEXT("Mire num alçapão"));
			}
			PieceYaw = YawOf(Hatch);
			const FVector HatchAt = PlaceOf(Hatch);
			FCollisionQueryParams Params(SCENE_QUERY_STAT(IoABuildLadder), false, GetOwner());
			Params.AddIgnoredActor(Hatch);
			FHitResult Below;
			if (!GetWorld()->LineTraceSingleByChannel(Below, Frame.TransformPosition(HatchAt - FVector(0.f, 0.f, 30.f)), Frame.TransformPosition(HatchAt - FVector(0.f, 0.f, 1200.f)), ECC_Visibility, Params))
			{
				Location = HatchAt;
				return Refuse(TEXT("Sem chão embaixo do alçapão"));
			}
			Location = FVector(HatchAt.X, HatchAt.Y, Frame.InverseTransformPosition(Below.ImpactPoint).Z);
			Scale.Z = FMath::Max(0.3f, (HatchAt.Z - Location.Z) / FMath::Max(1.f, Placeable->Height));
		}
		else
		{
			const AIoABuildPiece* Tile = Cast<AIoABuildPiece>(Hit.GetActor());
			const UIoAPlaceableData* TileData = Tile ? PlaceableOf(Tile->GetRecipe()) : nullptr;
			if (!TileData || TileData->Snap != EIoASnap::Slope)
			{
				return Refuse(TEXT("Mire numa telha diagonal"));
			}
			PieceYaw = YawOf(Tile) - TileData->YawOffset;
			const FRotator Facing(0.f, PieceYaw, 0.f);
			const FVector TileAt = PlaceOf(Tile);
			if (Snap == EIoASnap::SlopeEnd)
			{
				const FVector Side = Facing.RotateVector(FVector::ForwardVector);
				Location = TileAt + Side * (G / 2.f) * (FVector::DotProduct(Hit.ImpactPoint - TileAt, Side) >= 0.f ? 1.f : -1.f);
			}
			else
			{
				Location = TileAt - Facing.RotateVector(FVector::RightVector) * (G / 2.f);
				Location.Z += TileData->Height;
			}
		}
	}
	else if (Snap == EIoASnap::Post)
	{
		// Nearest grid corner.
		Location.X = FMath::RoundToFloat(Location.X / G) * G;
		Location.Y = FMath::RoundToFloat(Location.Y / G) * G;
		PieceYaw = Snap90(InYaw);
	}
	else if (Snap == EIoASnap::Floor || Snap == EIoASnap::Roof || Snap == EIoASnap::Ceiling || Snap == EIoASnap::Slope)
	{
		Location.X = (FMath::FloorToFloat(Location.X / G) + 0.5f) * G;
		Location.Y = (FMath::FloorToFloat(Location.Y / G) + 0.5f) * G;
		PieceYaw = Snap90(InYaw);
		// A roof two cells wide sits on the line between two cells, on the side the cursor is on.
		if (Snap == EIoASnap::Roof && Placeable->Span % 2 == 0)
		{
			const FVector Across = FRotator(0.f, PieceYaw, 0.f).RotateVector(FVector::RightVector);
			Location += Across * (G / 2.f) * (FVector::DotProduct(Hit.ImpactPoint - Location, Across) >= 0.f ? 1.f : -1.f);
		}
	}
	else if (bEdge)
	{
		// Nearest edge of the grid cell under the cursor.
		const float CellX = FMath::FloorToFloat(Location.X / G);
		const float CellY = FMath::FloorToFloat(Location.Y / G);
		const float FX = Location.X / G - CellX;
		const float FY = Location.Y / G - CellY;
		const float Distances[4] = {FX, 1.f - FX, FY, 1.f - FY};
		int32 Edge = 0;
		for (int32 i = 1; i < 4; ++i)
		{
			Edge = Distances[i] < Distances[Edge] ? i : Edge;
		}
		if (Edge < 2)  // left/right edges run along Y
		{
			Location.X = (CellX + (Edge == 0 ? 0.f : 1.f)) * G;
			Location.Y = (CellY + 0.5f) * G;
			PieceYaw = 90.f + (FMath::Abs(FMath::FindDeltaAngleDegrees(InYaw, 270.f)) < 90.f ? 180.f : 0.f);
		}
		else
		{
			Location.X = (CellX + 0.5f) * G;
			Location.Y = (CellY + (Edge == 2 ? 0.f : 1.f)) * G;
			PieceYaw = FMath::Abs(FMath::FindDeltaAngleDegrees(InYaw, 180.f)) < 90.f ? 180.f : 0.f;
		}
		// A gable two cells wide sits on the corner between two edges, on the side the cursor is on.
		if (Snap == EIoASnap::Gable && Placeable->Span % 2 == 0)
		{
			const FVector Along = FRotator(0.f, PieceYaw, 0.f).RotateVector(FVector::ForwardVector);
			Location += Along * (G / 2.f) * (FVector::DotProduct(Hit.ImpactPoint - Location, Along) >= 0.f ? 1.f : -1.f);
		}
	}

	// Walls and pillars under a roof, gable or upper floor: the highest top among those around it
	// (for an upper floor, the top nearest the cursor, so a ceiling goes on the storey being aimed at).
	const float Around = FMath::Max(1, Placeable->Span) * G * 0.5f + G * 0.05f;
	auto WallTop = [&]()
	{
		float Top = -TNumericLimits<float>::Max();
		for (TActorIterator<AIoABuildPiece> It(GetWorld()); It; ++It)
		{
			const UIoAPlaceableData* Other = DataOf(*It);
			const float Reach2D = Other && Other->Snap == EIoASnap::Post ? Around + G * 0.25f : Around;
			if (Other && (Other->Snap == EIoASnap::Wall || Other->Snap == EIoASnap::Post) && FVector::Dist2D(PlaceOf(*It), Location) <= Reach2D)
			{
				const float ThisTop = PlaceOf(*It).Z + Other->Height;
				const bool bBetter = Snap == EIoASnap::Ceiling
					? FMath::Abs(ThisTop - Hit.ImpactPoint.Z) < FMath::Abs(Top - Hit.ImpactPoint.Z)
					: ThisTop > Top;
				Top = bBetter ? ThisTop : Top;
			}
		}
		return Top;
	};

	// Building stairs from the top down. Aiming at the lower half of a sloped piece hangs the next one below it; aiming at a
	// floor near an open edge, with the steps turned to run down over that edge, hangs the first one there.
	// Moves Location (its Z too) and PieceYaw when it applies.
	auto HangFromAbove = [&]()
	{
		const AIoABuildPiece* Under = Cast<AIoABuildPiece>(Hit.GetActor());
		const UIoAPlaceableData* UnderData = Under ? DataOf(Under) : nullptr;
		// Corner stairs leave their cell on the way up, so their top isn't over the cell they start in.
		if (!UnderData || !Placeable->Mesh || Placeable->Mesh->GetBoundingBox().GetSize().GetMax() > G * 1.2f)
		{
			return false;
		}
		const bool bSlope = UnderData->Snap == EIoASnap::Slope;
		if (!bSlope && !IsFloorLike(UnderData->Snap))
		{
			return false;
		}
		const float DownYaw = bSlope ? float(YawOf(Under) - UnderData->YawOffset) : PieceYaw;
		const FVector Down = FRotator(0.f, DownYaw, 0.f).RotateVector(FVector::RightVector);
		const FVector From = PlaceOf(Under);
		const float Along = FVector::DotProduct(Hit.ImpactPoint - From, Down);
		if (Along < (bSlope ? 0.f : G * 0.17f) || Along > G * 0.6f)
		{
			return false;
		}
		const float Level = bSlope ? From.Z : TopOf(Under);
		const FVector Edge = From + Down * (G / 2.f);
		const FVector Next = From + Down * G;
		for (TActorIterator<AIoABuildPiece> It(GetWorld()); It; ++It)
		{
			const UIoAPlaceableData* Other = DataOf(*It);
			if (!Other || *It == Under)
			{
				continue;
			}
			const FVector There = PlaceOf(*It);
			// Something already carries this edge or closes it, or the floor goes on.
			const bool bCarries = bSlope && Other->Snap == EIoASnap::Wall && FMath::Abs(There.Z + Other->Height - Level) < 30.f;
			const bool bCloses = !bSlope && ((Other->Snap == EIoASnap::Wall && FMath::Abs(There.Z - Level) < 30.f)
				|| ((Other->Snap == EIoASnap::BoatEdge || Other->Snap == EIoASnap::BoatEnd) && !Other->bBoatEntrance));
			if ((bCarries || bCloses) && FVector::Dist2D(There, Edge) < G * 0.2f)
			{
				return false;
			}
			if (IsFloorLike(Other->Snap) && FVector::Dist2D(There, Next) < G * 0.2f && FMath::Abs(TopOf(*It) - Level) < 30.f)
			{
				return false;
			}
		}
		// The steps must not end up inside the ground (none within reach, as over deep water, is fine).
		float Ground;
		FVector Below(Next.X, Next.Y, Level);
		if (SurfaceBelow(Frame.TransformPosition(Below), Ground))
		{
			const FVector Over = Frame.TransformPosition(Below);
			if (Frame.InverseTransformPosition(FVector(Over.X, Over.Y, Ground)).Z > Level - Placeable->Height + 40.f)
			{
				return false;
			}
		}
		Location = FVector(Next.X, Next.Y, Level - Placeable->Height);
		PieceYaw = DownYaw;
		return true;
	};

	if (bAttached || Snap == EIoASnap::Water)
	{
		// Already placed above (on its tile, or on the sea).
	}
	else if (Snap == EIoASnap::Roof || Snap == EIoASnap::Gable)
	{
		const float Top = WallTop();
		if (Top == -TNumericLimits<float>::Max())
		{
			return Refuse(Snap == EIoASnap::Roof ? TEXT("O teto precisa de paredes embaixo") : TEXT("A empena vai em cima de uma parede"));
		}
		Location.Z = Top;
	}
	else if (Snap == EIoASnap::Ceiling)
	{
		float Top = WallTop();
		if (Top == -TNumericLimits<float>::Max())
		{
			// No walls or pillars here: carry on level from an upper floor beside it.
			for (TActorIterator<AIoABuildPiece> It(GetWorld()); It; ++It)
			{
				const UIoAPlaceableData* Other = DataOf(*It);
				if (Other && Other->Snap == EIoASnap::Ceiling && FVector::Dist2D(PlaceOf(*It), Location) <= G * 1.05f
					&& (Top == -TNumericLimits<float>::Max() || FMath::Abs(PlaceOf(*It).Z - Hit.ImpactPoint.Z) < FMath::Abs(Top - Hit.ImpactPoint.Z)))
				{
					Top = PlaceOf(*It).Z;
				}
			}
		}
		if (Top == -TNumericLimits<float>::Max())
		{
			return Refuse(TEXT("O piso de cima precisa de paredes ou pilares embaixo"));
		}
		Location.Z = Top;
	}
	else if (Snap == EIoASnap::Slope)
	{
		// One step up from a slope just downhill (same direction), else on the wall under the low edge.
		const FRotator Facing(0.f, PieceYaw, 0.f);
		const FVector Downhill = Facing.RotateVector(FVector::RightVector);
		float Top = -TNumericLimits<float>::Max();
		const bool bFromAbove = HangFromAbove();
		for (TActorIterator<AIoABuildPiece> It(GetWorld()); It && !bFromAbove; ++It)
		{
			const UIoAPlaceableData* Other = DataOf(*It);
			const FVector There = PlaceOf(*It);
			if (Other && Other->Snap == EIoASnap::Slope && FVector::Dist2D(There, Location + Downhill * G) <= G * 0.2f
				&& FMath::Abs(FMath::FindDeltaAngleDegrees(YawOf(*It) - Other->YawOffset, PieceYaw)) < 10.f)
			{
				Top = FMath::Max(Top, There.Z + Other->Height);
			}
			else if (Other && (Other->Snap == EIoASnap::Wall || Other->Snap == EIoASnap::Post) && FVector::Dist2D(There, Location + Downhill * (G / 2.f)) <= G * 0.55f)
			{
				Top = FMath::Max(Top, There.Z + Other->Height);
			}
		}
		if (bFromAbove)
		{
			Top = Location.Z;
		}
		if (Top == -TNumericLimits<float>::Max())
		{
			// Ramps and stairs start on the floor of their own cell (the floor nearest the cursor).
			for (TActorIterator<AIoABuildPiece> It(GetWorld()); It; ++It)
			{
				const UIoAPlaceableData* Other = DataOf(*It);
				if (Other && IsFloorLike(Other->Snap) && FVector::Dist2D(PlaceOf(*It), Location) < G * 0.2f)
				{
					const float FloorTop = TopOf(*It);
					if (Top == -TNumericLimits<float>::Max() || FMath::Abs(FloorTop - Hit.ImpactPoint.Z) < FMath::Abs(Top - Hit.ImpactPoint.Z))
					{
						Top = FloorTop;
					}
				}
			}
		}
		if (Top == -TNumericLimits<float>::Max())
		{
			// Entrance stairs: on open ground beside a floor, the high edge meets that floor's top and the steps run
			// down to the ground. The chosen turn is tried first, then the other three, so they face the floor.
			for (int32 Turn = 0; Turn < 4 && Top == -TNumericLimits<float>::Max(); ++Turn)
			{
				const float TryYaw = PieceYaw + 90.f * Turn;
				const FVector Uphill = -FRotator(0.f, TryYaw, 0.f).RotateVector(FVector::RightVector);
				for (TActorIterator<AIoABuildPiece> It(GetWorld()); It; ++It)
				{
					const UIoAPlaceableData* Other = DataOf(*It);
					if (Other && IsFloorLike(Other->Snap)
						&& FVector::Dist2D(PlaceOf(*It), Location + Uphill * G) < G * 0.2f)
					{
						Top = TopOf(*It) - Placeable->Height;
						PieceYaw = TryYaw;
						break;
					}
				}
			}
			if (Top != -TNumericLimits<float>::Max() && Top < Hit.ImpactPoint.Z - 40.f)
			{
				return Refuse(TEXT("Piso baixo demais para esta peça: use os Degraus de Madeira na borda"));
			}
		}
		if (Top == -TNumericLimits<float>::Max())
		{
			return Refuse(TEXT("Precisa de uma parede, um piso ou outra peça inclinada embaixo"));
		}
		Location.Z = Top;
	}
	else
	{
		float Z;
		if (!SurfaceBelow(Frame.TransformPosition(Location), Z))
		{
			return Refuse(TEXT("Sem chão aqui"));
		}
		if (Boat)
		{
			const FVector Over = Frame.TransformPosition(Location);
			Z = Frame.InverseTransformPosition(FVector(Over.X, Over.Y, Z)).Z;
		}
		// Floors stand Height above the ground (stilts), so grass stays under the boards.
		Location.Z = Z + (Snap == EIoASnap::Floor && !Cast<AIoABuildPiece>(Hit.GetActor()) ? Placeable->Height : 0.f);
		if (Snap == EIoASnap::Floor)
		{
			// Next to another floor, line up with it so a house has one level floor: the stilts (3 m) reach down to lower ground.
			for (TActorIterator<AIoABuildPiece> It(GetWorld()); It; ++It)
			{
				const UIoAPlaceableData* Other = DataOf(*It);
				const FVector There = PlaceOf(*It);
				if (Other && Other->Snap == EIoASnap::Floor && FVector::Dist2D(There, Location) <= G * 1.05f && There.Z - Z > -20.f && There.Z - Z < MaxStilt)
				{
					Location.Z = There.Z;
					bLevelledWithNeighbour = true;
					break;
				}
			}
		}
		if (bEdge || Snap == EIoASnap::Post)
		{
			// An edge or corner piece stands on the top of the floor beside it (a trace down the edge can slip past the floor);
			// with a storey above, the floor nearest the cursor.
			const AIoABuildPiece* Floor = nullptr;
			const float FloorReach = Snap == EIoASnap::Post ? G * 0.75f : G * 0.55f;
			for (TActorIterator<AIoABuildPiece> It(GetWorld()); It; ++It)
			{
				const UIoAPlaceableData* Other = DataOf(*It);
				if (Other && IsFloorLike(Other->Snap) && FVector::Dist2D(PlaceOf(*It), Location) <= FloorReach
					&& (!Floor || FMath::Abs(TopOf(*It) - Hit.ImpactPoint.Z) < FMath::Abs(TopOf(Floor) - Hit.ImpactPoint.Z)))
				{
					Floor = *It;
				}
			}
			if (Floor && (Snap == EIoASnap::Stairs || Snap == EIoASnap::Post || TopOf(Floor) > Location.Z))
			{
				Location.Z = TopOf(Floor);
			}
			if (Snap == EIoASnap::Wall)
			{
				// A wall where a wall already stands goes on top of it (half walls under stacked roof tiles, upper storeys).
				for (bool bRaised = true; bRaised;)
				{
					bRaised = false;
					for (TActorIterator<AIoABuildPiece> It(GetWorld()); It; ++It)
					{
						const UIoAPlaceableData* Other = DataOf(*It);
						const FVector There = PlaceOf(*It);
						if (Other && Other->Snap == EIoASnap::Wall && FVector::Dist2D(There, Location) < 20.f && FMath::Abs(There.Z - Location.Z) < 30.f)
						{
							Location.Z = There.Z + Other->Height;
							bRaised = true;
							break;
						}
					}
				}
			}
			if (Snap == EIoASnap::Stairs)
			{
				if (!Floor)
				{
					return Refuse(TEXT("A escada vai na borda de um piso"));
				}
				// Turn the steps (local -Y) away from the floor.
				const FVector Away = (Location - PlaceOf(Floor)).GetSafeNormal2D();
				PieceYaw = FMath::RadiansToDegrees(FMath::Atan2(Away.X, -Away.Y));
			}
		}
	}
	Location += FRotator(0.f, PieceYaw, 0.f).RotateVector(Placeable->LocalOffset);
	PieceYaw += Placeable->YawOffset;
	Out = FTransform(FRotator(0.f, PieceYaw, 0.f), Location, Scale) * Frame;

	if ((Placeable->Snap == EIoASnap::Free || Placeable->Snap == EIoASnap::Floor) && Hit.ImpactNormal.Z < 0.7f && !Cast<AIoABuildPiece>(Hit.GetActor()) && !bLevelledWithNeighbour)
	{
		Reason = FText::FromString(TEXT("Terreno inclinado demais"));
		return false;
	}
	return CheckPlacement(Recipe, Out, Reason);
}

bool UIoABuildComponent::CheckPlacement(const UIoARecipeData* Recipe, const FTransform& Transform, FText& Reason) const
{
	if (FVector::Dist2D(Transform.GetLocation(), GetOwner()->GetActorLocation()) > Reach)
	{
		Reason = FText::FromString(TEXT("Longe demais"));
		return false;
	}
	if (IsOccupied(Recipe, Transform))
	{
		Reason = FText::FromString(TEXT("Espaço ocupado"));
		return false;
	}
	if (const UIoAInventoryComponent* Inv = GetInventory())
	{
		for (const FIoAItemStack& Cost : Recipe->Ingredients)
		{
			if (Inv->CountItem(Cost.Item) < Cost.Count)
			{
				Reason = FText::FromString(TEXT("Faltam materiais"));
				return false;
			}
		}
	}
	Reason = FText::GetEmpty();
	return true;
}

bool UIoABuildComponent::SeaInView(const FHitResult& Hit, FVector& OutAt) const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	float Sea = 0.f;
	if (!PC || !PC->PlayerCameraManager || !AIoABoat::WaterSurfaceAt(GetWorld(), Hit.bBlockingHit ? FVector(Hit.ImpactPoint) : GetOwner()->GetActorLocation(), false, Sea))
	{
		return false;
	}
	const FVector Start = PC->PlayerCameraManager->GetCameraLocation();
	const FVector Dir = PC->PlayerCameraManager->GetCameraRotation().Vector();
	const float Along = Dir.Z < -0.01f ? (Sea - Start.Z) / Dir.Z : -1.f;
	OutAt = Start + Dir * Along;
	return Along > 0.f && !(Hit.bBlockingHit && Hit.ImpactPoint.Z > Sea + 5.f && Hit.Distance < Along);
}

float UIoABuildComponent::SeaDepth(const FVector& Location) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(IoABuildSeaBed), false, GetOwner());
	for (int32 Attempt = 0; Attempt < 12; ++Attempt)
	{
		FHitResult Bed;
		if (!GetWorld()->LineTraceSingleByChannel(Bed, Location + FVector(0.f, 0.f, 100.f), Location - FVector(0.f, 0.f, 3000.f), ECC_Visibility, Params))
		{
			break;
		}
		const AActor* Other = Bed.GetActor();
		if (Other && (Other->IsA<AWaterBody>() || Other->IsA<APawn>() || AIoABoat::Under(Other)))
		{
			Params.AddIgnoredActor(Other);
			continue;
		}
		return Location.Z - Bed.ImpactPoint.Z;
	}
	return 3000.f;
}

bool UIoABuildComponent::ComputeBoatPlacement(const UIoARecipeData* Recipe, float InYaw, const FHitResult& Hit, bool bHit, FTransform& Out, AIoABuiltBoat*& OutBoat, FText& Reason) const
{
	const UIoAPlaceableData* Placeable = PlaceableOf(Recipe);
	const bool bBase = Placeable->Snap == EIoASnap::BoatBase;
	auto Refuse = [&](const TCHAR* Why)
	{
		Reason = FText::FromString(Why);
		return false;
	};
	// Aim at the boat itself, or at the water beside it.
	FVector Aim = bHit ? FVector(Hit.ImpactPoint) : GetOwner()->GetActorLocation();
	AIoABuiltBoat* Boat = bHit ? AIoABuiltBoat::Of(Hit.GetActor()) : nullptr;
	const bool bAboard = Boat != nullptr;
	const float Draft = Placeable->Boat ? Placeable->Boat->Draft : 95.f;
	if (!Boat)
	{
		const bool bSea = SeaInView(Hit, Aim);
		Out = FTransform(FRotator(0.f, InYaw + Placeable->YawOffset, 0.f), Aim - FVector(0.f, 0.f, bBase && bSea ? Draft : 0.f));
		if (!bSea)
		{
			return Refuse(bBase ? TEXT("Mire na água") : TEXT("Mire no barco"));
		}
		float Nearest = AIoABuiltBoat::Grid * 1.2f;
		for (TActorIterator<AIoABuiltBoat> It(GetWorld()); It; ++It)
		{
			if (It->IsUsable() && It->DistanceTo(Aim) < Nearest)
			{
				Boat = *It;
				Nearest = It->DistanceTo(Aim);
			}
		}
	}
	if (!Boat)
	{
		if (!bBase)
		{
			return Refuse(TEXT("Mire no barco"));
		}
		for (TActorIterator<AIoABoat> It(GetWorld()); It; ++It)
		{
			if (It->IsUsable() && It->DistanceTo(Aim) < AIoABuiltBoat::Grid)
			{
				return Refuse(TEXT("Perto demais de outro barco"));
			}
		}
		if (SeaDepth(Aim) < Placeable->Height)
		{
			return Refuse(TEXT("Água rasa demais"));
		}
		return CheckPlacement(Recipe, Out, Reason);
	}
	OutBoat = Boat;
	const FTransform Deck = Boat->GetDeckTransform();
	if (Placeable->Snap == EIoASnap::BoatHelm && (!bAboard || Hit.ImpactNormal.Z < 0.7f))
	{
		Out = FTransform(FRotator(0.f, InYaw + Placeable->YawOffset, 0.f), Aim);
		return Refuse(TEXT("Mire no convés"));
	}
	FTransform Relative;
	const bool bSpot = Boat->FindSpot(Placeable, Deck.InverseTransformPosition(Aim), InYaw, Relative, Reason);
	Out = Relative * Deck;
	if (!bSpot)
	{
		return false;
	}
	if (bBase && SeaDepth(Out.GetLocation() + FVector(0.f, 0.f, Draft)) < Placeable->Height)
	{
		return Refuse(TEXT("Água rasa demais"));
	}
	return CheckPlacement(Recipe, Out, Reason);
}

bool UIoABuildComponent::IsOccupied(const UIoARecipeData* Recipe, const FTransform& Transform) const
{
	const UIoAPlaceableData* Placeable = PlaceableOf(Recipe);
	// Boats keep half the longer hull between them.
	const auto BoatRoom = [](const UIoAPlaceableData* Data) { return Data && Data->Boat ? FMath::Max(300.f, float(Data->Boat->HalfSize.X * Data->Boat->HullScale * 0.8f)) : 300.f; };
	const float Radius = Placeable->Snap == EIoASnap::Water ? BoatRoom(Placeable) : Placeable->Snap == EIoASnap::Free ? 80.f : Placeable->Snap == EIoASnap::BoatAnchor ? 100.f : 20.f;
	for (TActorIterator<AIoABuildPiece> It(GetWorld()); It; ++It)
	{
		const UIoAPlaceableData* Other = PlaceableOf(It->GetRecipe());
		const bool bSameKind = Other ? Other->Snap == Placeable->Snap : Placeable->Snap == EIoASnap::Free;
		if (bSameKind && FVector::Dist(It->GetActorLocation(), Transform.GetLocation()) < (Placeable->Snap == EIoASnap::Water ? FMath::Max(Radius, BoatRoom(Other)) : Radius))
		{
			return true;
		}
	}
	return false;
}

AIoABuildPiece* UIoABuildComponent::PieceInView() const
{
	FHitResult Hit;
	AIoABuildPiece* Piece = TraceView(Hit) ? Cast<AIoABuildPiece>(Hit.GetActor()) : nullptr;
	return Piece && Piece->IsPlayerBuilt() && FVector::Dist2D(Piece->GetActorLocation(), GetOwner()->GetActorLocation()) <= Reach ? Piece : nullptr;
}

FText UIoABuildComponent::GetDemolishTarget() const
{
	const AIoABuildPiece* Piece = PieceInView();
	const UIoARecipeData* Recipe = Piece ? Piece->GetRecipe() : nullptr;
	return Recipe && Recipe->Result ? Recipe->Result->DisplayName : FText::GetEmpty();
}

AIoADoor* UIoABuildComponent::DoorInView() const
{
	FHitResult Hit;
	AIoADoor* Door = TraceView(Hit) ? Cast<AIoADoor>(Hit.GetActor()) : nullptr;
	return Door && FVector::Dist(Hit.ImpactPoint, GetOwner()->GetActorLocation()) <= DoorRange ? Door : nullptr;
}

bool UIoABuildComponent::ToggleDoorInView()
{
	AIoADoor* Door = DoorInView();
	if (!Door)
	{
		return false;
	}
	Server_ToggleDoor(Door);
	return true;
}

void UIoABuildComponent::Server_ToggleDoor_Implementation(AIoADoor* Door)
{
	if (Door && FVector::Dist(Door->GetActorLocation(), GetOwner()->GetActorLocation()) <= DoorRange + 150.f)
	{
		Door->Toggle();
	}
}

void UIoABuildComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!LocalInput)
	{
		return;  // only the local player previews
	}
	if ((bDemolish && !HasBuildTool()) || (SelectedRecipe && !CanBuild(SelectedRecipe)))
	{
		Cancel();  // put the hammer away -> stop building
	}
	UpdateGhost();
}

void UIoABuildComponent::UpdateGhost()
{
	UStaticMesh* Mesh = PreviewMesh(SelectedRecipe);
	if (!Mesh || bDemolish)
	{
		HideGhost();
		return;
	}
	if (!Ghost)
	{
		Ghost = NewObject<UStaticMeshComponent>(GetOwner(), TEXT("BuildGhost"));
		Ghost->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Ghost->SetCastShadow(false);
		Ghost->SetAbsolute(true, true, true);
		Ghost->RegisterComponent();
		if (GhostMaterial)
		{
			GhostMID = UMaterialInstanceDynamic::Create(GhostMaterial, this);
		}
	}
	if (Ghost->GetStaticMesh() != Mesh)
	{
		Ghost->SetStaticMesh(Mesh);
		for (int32 Index = 0; GhostMID && Index < Ghost->GetNumMaterials(); ++Index)
		{
			Ghost->SetMaterial(Index, GhostMID);
		}
	}

	FTransform Transform;
	AIoABuiltBoat* OnBoat = nullptr;
	bValid = ComputePlacement(SelectedRecipe, Yaw, Transform, OnBoat, BlockReason);
	Ghost->SetWorldTransform(Transform);
	Ghost->SetVisibility(true);
	if (GhostMID)
	{
		GhostMID->SetVectorParameterValue(TEXT("Color"), bValid ? GhostOk : GhostBad);
	}
}

void UIoABuildComponent::HideGhost()
{
	bValid = false;
	if (Ghost)
	{
		Ghost->SetVisibility(false);
	}
}

void UIoABuildComponent::Server_Place_Implementation(UIoARecipeData* Recipe, FTransform Transform, AIoABuiltBoat* Boat)
{
	const FTransform Relative = Transform;
	if (Boat)
	{
		Transform = Relative * Boat->GetDeckTransform();
	}
	UIoAInventoryComponent* Inv = GetInventory();
	const UIoAPlaceableData* Placeable = PlaceableOf(Recipe);
	if (!Inv || !Placeable || !CanBuild(Recipe) || !Inv->IsRecipeUnlocked(Recipe)
		|| FVector::Dist2D(Transform.GetLocation(), GetOwner()->GetActorLocation()) > Reach + 100.f || IsOccupied(Recipe, Transform))
	{
		return;
	}
	for (const FIoAItemStack& Cost : Recipe->Ingredients)
	{
		if (Inv->CountItem(Cost.Item) < Cost.Count)
		{
			return;
		}
	}
	if (IsBoatPart(Placeable->Snap))
	{
		// The same rules again here: two players may have picked the same edge.
		FTransform Spot;
		FText Why;
		if (Boat ? !Boat->FindSpot(Placeable, Relative.GetLocation(), Relative.Rotator().Yaw - Placeable->YawOffset, Spot, Why) || FVector::Dist(Spot.GetLocation(), Relative.GetLocation()) > 60.f
			: Placeable->Snap != EIoASnap::BoatBase)
		{
			return;
		}
		if (!Boat)
		{
			// The first square: the grid's corner is half a square away from its middle.
			const FTransform InCell(FVector(AIoABuiltBoat::Grid * 0.5f, AIoABuiltBoat::Grid * 0.5f, 0.f));
			Boat = AIoABuiltBoat::Start(GetWorld(), InCell.Inverse() * Transform);
			if (!Boat)
			{
				return;
			}
		}
	}

	TSubclassOf<AIoABuildPiece> Class = Placeable->PieceClass ? Placeable->PieceClass : TSubclassOf<AIoABuildPiece>(AIoABuildPiece::StaticClass());
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AIoABuildPiece* Piece = GetWorld()->SpawnActor<AIoABuildPiece>(Class, Transform, Params);
	if (!Piece)
	{
		return;
	}
	if (Boat)
	{
		Boat->Take(Piece, Transform.GetRelativeTransform(Boat->GetDeckTransform()));
	}
	Piece->Setup(Recipe);
	if (Boat)
	{
		Boat->RebuildLayout();
	}
	for (const FIoAItemStack& Cost : Recipe->Ingredients)
	{
		Inv->RemoveItem(Cost.Item, Cost.Count);
	}
	if (const AIoACraftingStation* Station = Cast<AIoACraftingStation>(Piece); Station && Station->UnlocksTier > 0)
	{
		Inv->UnlockTier(Station->UnlocksTier);
	}
	Inv->AddKnowledge(Inv->PointsPerCraft);
	Inv->PlayToolSwing();
	if (HasBuildTool())
	{
		Inv->WearEquipped(EIoAEquipSlot::Hand, 1.f);
	}
}

void UIoABuildComponent::Server_Demolish_Implementation(AIoABuildPiece* Piece)
{
	UIoAInventoryComponent* Inv = GetInventory();
	const UIoARecipeData* Recipe = Piece ? Piece->GetRecipe() : nullptr;
	if (!Inv || !Recipe || !HasBuildTool() || FVector::Dist2D(Piece->GetActorLocation(), GetOwner()->GetActorLocation()) > Reach + 100.f)
	{
		return;
	}
	AIoABuiltBoat* Boat = AIoABuiltBoat::Of(Piece);
	if (FText Why; Boat && !Boat->CanRemove(Piece, Why))
	{
		Inv->SendNotice(Why);
		return;
	}
	// Taking a broken boat down and putting it back would mend it for nothing.
	const AIoABoat* Hull = Cast<AIoABoat>(Piece);
	if (!Hull && Boat && PlaceableOf(Recipe) && PlaceableOf(Recipe)->Snap == EIoASnap::BoatBase)
	{
		Hull = Boat;
	}
	if (Hull && (Hull->IsSinking() || Hull->GetHullDamage() > 0.f))
	{
		Inv->SendNotice(FText::FromString(TEXT("Conserte o casco antes de desmontar")));
		return;
	}
	// A chest is emptied into the bag first; one whose contents do not fit stays up.
	if (AIoAChest* Chest = Cast<AIoAChest>(Piece); Chest && Chest->GetItems().Num() > 0)
	{
		for (int32 Index = Chest->GetItems().Num() - 1; Index >= 0; --Index)
		{
			const FIoAItemStack Stack = Chest->GetItems()[Index];
			Chest->RemoveItem(Stack.Item, Inv->AddItem(Stack.Item, Stack.Count, Stack.Wear), Index);
		}
		if (Chest->GetItems().Num() > 0)
		{
			Inv->SendNotice(FText::FromString(TEXT("A mochila não tem espaço para o que está no baú")));
			return;
		}
	}
	// A station's output (and a tannery's curing hides) go to the bag the same way; if not all fits, it stays up.
	if (AIoACraftingStation* Station = Cast<AIoACraftingStation>(Piece); Station && Station->Storage)
	{
		for (const FIoAItemStack& Stack : TArray<FIoAItemStack>(Station->Storage->GetItems()))
		{
			Station->Storage->RemoveItem(Stack.Item, Inv->AddItem(Stack.Item, Stack.Count));
		}
		AIoATannery* Tannery = Cast<AIoATannery>(Station);
		const int32 Hides = Tannery ? Tannery->GetCuring() : 0;
		// What is still curing comes back too (with its fuel), or nothing does.
		bool bHidesFit = true;
		if (Hides > 0 && Tannery->RawHide && Station->Storage->IsEmpty())
		{
			const int32 Raw = Hides * Tannery->RawPerBatch;
			const int32 FuelCount = Tannery->Fuel ? Hides * Tannery->FuelPerBatch : 0;
			const int32 GotRaw = Inv->AddItem(Tannery->RawHide, Raw);
			const int32 GotFuel = FuelCount > 0 ? Inv->AddItem(Tannery->Fuel, FuelCount) : 0;
			bHidesFit = GotRaw == Raw && GotFuel == FuelCount;
			if (bHidesFit)
			{
				Tannery->TakeHidesBack();
			}
			else
			{
				Inv->RemoveItem(Tannery->RawHide, GotRaw);
				if (GotFuel > 0)
				{
					Inv->RemoveItem(Tannery->Fuel, GotFuel);
				}
			}
		}
		if (!Station->Storage->IsEmpty() || !bHidesFit)
		{
			Inv->SendNotice(FText::FromString(TEXT("A mochila não tem espaço para o que está na bancada")));
			return;
		}
	}
	const float Refund = PlaceableOf(Recipe) ? PlaceableOf(Recipe)->RefundFraction : 0.5f;
	for (const FIoAItemStack& Cost : Recipe->Ingredients)
	{
		// What does not fit in the bag lands on the ground instead of being lost.
		const int32 Back = FMath::FloorToInt(Cost.Count * Refund);
		if (const int32 Left = Back - Inv->AddItem(Cost.Item, Back); Left > 0)
		{
			AIoADroppedItem::Throw(GetOwner(), Cost.Item, Left);
		}
	}
	Piece->Destroy();
	if (Boat)
	{
		Boat->RebuildLayout();
	}
	Inv->PlayToolSwing();
	Inv->WearEquipped(EIoAEquipSlot::Hand, 1.f);
}
