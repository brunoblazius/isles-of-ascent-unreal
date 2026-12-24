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
#include "IoABuildPiece.h"
#include "IoAChest.h"
#include "IoACraftingStation.h"
#include "IoADoor.h"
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
		const float Step = PlaceableOf(SelectedRecipe)->Snap == EIoASnap::Free || PlaceableOf(SelectedRecipe)->Snap == EIoASnap::Water ? 15.f : 90.f;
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
	if (ComputePlacement(SelectedRecipe, Yaw, Transform, Reason))
	{
		Server_Place(SelectedRecipe, Transform);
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
		if (Placeable && Placeable->Snap != EIoASnap::Floor && Placeable->Snap != EIoASnap::Free && Placeable->Snap != EIoASnap::Ceiling)
		{
			Params.AddIgnoredActor(Piece);
			continue;
		}
		OutZ = Hit.ImpactPoint.Z;
		return true;
	}
	return false;
}

bool UIoABuildComponent::ComputePlacement(const UIoARecipeData* Recipe, float InYaw, FTransform& Out, FText& Reason) const
{
	const UIoAPlaceableData* Placeable = PlaceableOf(Recipe);
	FHitResult Hit;
	if (!Placeable || (!TraceView(Hit) && Placeable->Snap != EIoASnap::Water))
	{
		Reason = FText::FromString(TEXT("Mire no chão"));
		return false;
	}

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
		Out = FTransform(FRotator(0.f, PieceYaw + Placeable->YawOffset, 0.f), Location);
		Reason = FText::FromString(Why);
		return false;
	};

	if (Snap == EIoASnap::Water)
	{
		// Where the view crosses the sea surface, if no land is in the way and the water there is deep enough.
		const APawn* Pawn = Cast<APawn>(GetOwner());
		const APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
		float Sea = 0.f;
		if (!PC || !PC->PlayerCameraManager || !AIoABoat::WaterSurfaceAt(GetWorld(), Hit.ImpactPoint, false, Sea))
		{
			return Refuse(TEXT("Mire na água"));
		}
		const FVector Start = PC->PlayerCameraManager->GetCameraLocation();
		const FVector Dir = PC->PlayerCameraManager->GetCameraRotation().Vector();
		const float Along = Dir.Z < -0.01f ? (Sea - Start.Z) / Dir.Z : -1.f;
		if (Along <= 0.f || (Hit.bBlockingHit && Hit.ImpactPoint.Z > Sea + 5.f && Hit.Distance < Along))
		{
			return Refuse(TEXT("Mire na água"));
		}
		Location = Start + Dir * Along;
		FHitResult Bed;
		FCollisionQueryParams BedParams(SCENE_QUERY_STAT(IoABuildSeaBed), false, GetOwner());
		for (int32 Attempt = 0; Attempt < 6; ++Attempt)
		{
			if (!GetWorld()->LineTraceSingleByChannel(Bed, Location + FVector(0.f, 0.f, 100.f), Location - FVector(0.f, 0.f, 3000.f), ECC_Visibility, BedParams))
			{
				break;
			}
			if (Bed.GetActor() && (Bed.GetActor()->IsA<AWaterBody>() || Bed.GetActor()->IsA<APawn>()))
			{
				BedParams.AddIgnoredActor(Bed.GetActor());
				Bed = FHitResult();
				continue;
			}
			break;
		}
		if (Bed.bBlockingHit && Sea - Bed.ImpactPoint.Z < Placeable->Height)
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
			if (!UnderData || UnderData != Placeable->OverlayOn)
			{
				return Refuse(TEXT("Mire na escada certa"));
			}
			PieceYaw = Under->GetActorRotation().Yaw - UnderData->YawOffset;
			Location = Under->GetActorLocation();
		}
		else if (Snap == EIoASnap::Ladder)
		{
			// Under the trapdoor: stand on the floor below and reach up to the opening.
			const AIoATrapdoor* Hatch = Cast<AIoATrapdoor>(Hit.GetActor());
			if (!Hatch)
			{
				return Refuse(TEXT("Mire num alçapão"));
			}
			PieceYaw = Hatch->GetActorRotation().Yaw;
			const FVector HatchAt = Hatch->GetActorLocation();
			FCollisionQueryParams Params(SCENE_QUERY_STAT(IoABuildLadder), false, GetOwner());
			Params.AddIgnoredActor(Hatch);
			FHitResult Below;
			if (!GetWorld()->LineTraceSingleByChannel(Below, HatchAt - FVector(0.f, 0.f, 30.f), HatchAt - FVector(0.f, 0.f, 1200.f), ECC_Visibility, Params))
			{
				Location = HatchAt;
				return Refuse(TEXT("Sem chão embaixo do alçapão"));
			}
			Location = FVector(HatchAt.X, HatchAt.Y, Below.ImpactPoint.Z);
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
			PieceYaw = Tile->GetActorRotation().Yaw - TileData->YawOffset;
			const FRotator Frame(0.f, PieceYaw, 0.f);
			const FVector TileAt = Tile->GetActorLocation();
			if (Snap == EIoASnap::SlopeEnd)
			{
				const FVector Side = Frame.RotateVector(FVector::ForwardVector);
				Location = TileAt + Side * (G / 2.f) * (FVector::DotProduct(Hit.ImpactPoint - TileAt, Side) >= 0.f ? 1.f : -1.f);
			}
			else
			{
				Location = TileAt - Frame.RotateVector(FVector::RightVector) * (G / 2.f);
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
			const UIoAPlaceableData* Other = PlaceableOf(It->GetRecipe());
			const float Reach2D = Other && Other->Snap == EIoASnap::Post ? Around + G * 0.25f : Around;
			if (Other && (Other->Snap == EIoASnap::Wall || Other->Snap == EIoASnap::Post) && FVector::Dist2D(It->GetActorLocation(), Location) <= Reach2D)
			{
				const float ThisTop = It->GetActorLocation().Z + Other->Height;
				const bool bBetter = Snap == EIoASnap::Ceiling
					? FMath::Abs(ThisTop - Hit.ImpactPoint.Z) < FMath::Abs(Top - Hit.ImpactPoint.Z)
					: ThisTop > Top;
				Top = bBetter ? ThisTop : Top;
			}
		}
		return Top;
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
				const UIoAPlaceableData* Other = PlaceableOf(It->GetRecipe());
				if (Other && Other->Snap == EIoASnap::Ceiling && FVector::Dist2D(It->GetActorLocation(), Location) <= G * 1.05f
					&& (Top == -TNumericLimits<float>::Max() || FMath::Abs(It->GetActorLocation().Z - Hit.ImpactPoint.Z) < FMath::Abs(Top - Hit.ImpactPoint.Z)))
				{
					Top = It->GetActorLocation().Z;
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
		for (TActorIterator<AIoABuildPiece> It(GetWorld()); It; ++It)
		{
			const UIoAPlaceableData* Other = PlaceableOf(It->GetRecipe());
			const FVector There = It->GetActorLocation();
			if (Other && Other->Snap == EIoASnap::Slope && FVector::Dist2D(There, Location + Downhill * G) <= G * 0.2f
				&& FMath::Abs(FMath::FindDeltaAngleDegrees(It->GetActorRotation().Yaw - Other->YawOffset, PieceYaw)) < 10.f)
			{
				Top = FMath::Max(Top, There.Z + Other->Height);
			}
			else if (Other && (Other->Snap == EIoASnap::Wall || Other->Snap == EIoASnap::Post) && FVector::Dist2D(There, Location + Downhill * (G / 2.f)) <= G * 0.55f)
			{
				Top = FMath::Max(Top, There.Z + Other->Height);
			}
		}
		if (Top == -TNumericLimits<float>::Max())
		{
			// Ramps and stairs start on the floor of their own cell (the floor nearest the cursor).
			for (TActorIterator<AIoABuildPiece> It(GetWorld()); It; ++It)
			{
				const UIoAPlaceableData* Other = PlaceableOf(It->GetRecipe());
				if (Other && (Other->Snap == EIoASnap::Floor || Other->Snap == EIoASnap::Ceiling) && FVector::Dist2D(It->GetActorLocation(), Location) < G * 0.2f)
				{
					const float FloorTop = It->GetComponentsBoundingBox().Max.Z;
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
					const UIoAPlaceableData* Other = PlaceableOf(It->GetRecipe());
					if (Other && (Other->Snap == EIoASnap::Floor || Other->Snap == EIoASnap::Ceiling)
						&& FVector::Dist2D(It->GetActorLocation(), Location + Uphill * G) < G * 0.2f)
					{
						Top = It->GetComponentsBoundingBox().Max.Z - Placeable->Height;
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
		if (!SurfaceBelow(Location, Z))
		{
			return Refuse(TEXT("Sem chão aqui"));
		}
		// Floors stand Height above the ground (stilts), so grass stays under the boards.
		Location.Z = Z + (Snap == EIoASnap::Floor && !Cast<AIoABuildPiece>(Hit.GetActor()) ? Placeable->Height : 0.f);
		if (Snap == EIoASnap::Floor)
		{
			// Next to another floor, line up with it so a house has one level floor: the stilts (3 m) reach down to lower ground.
			for (TActorIterator<AIoABuildPiece> It(GetWorld()); It; ++It)
			{
				const UIoAPlaceableData* Other = PlaceableOf(It->GetRecipe());
				const FVector There = It->GetActorLocation();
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
			auto TopOf = [](const AIoABuildPiece* Piece) { return Piece->GetComponentsBoundingBox().Max.Z; };
			for (TActorIterator<AIoABuildPiece> It(GetWorld()); It; ++It)
			{
				const UIoAPlaceableData* Other = PlaceableOf(It->GetRecipe());
				if (Other && (Other->Snap == EIoASnap::Floor || Other->Snap == EIoASnap::Ceiling) && FVector::Dist2D(It->GetActorLocation(), Location) <= FloorReach
					&& (!Floor || FMath::Abs(TopOf(*It) - Hit.ImpactPoint.Z) < FMath::Abs(TopOf(Floor) - Hit.ImpactPoint.Z)))
				{
					Floor = *It;
				}
			}
			if (Floor && (Snap == EIoASnap::Stairs || Snap == EIoASnap::Post || Floor->GetComponentsBoundingBox().Max.Z > Location.Z))
			{
				Location.Z = Floor->GetComponentsBoundingBox().Max.Z;
			}
			if (Snap == EIoASnap::Wall)
			{
				// A wall where a wall already stands goes on top of it (half walls under stacked roof tiles, upper storeys).
				for (bool bRaised = true; bRaised;)
				{
					bRaised = false;
					for (TActorIterator<AIoABuildPiece> It(GetWorld()); It; ++It)
					{
						const UIoAPlaceableData* Other = PlaceableOf(It->GetRecipe());
						const FVector There = It->GetActorLocation();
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
				const FVector Away = (Location - Floor->GetActorLocation()).GetSafeNormal2D();
				PieceYaw = FMath::RadiansToDegrees(FMath::Atan2(Away.X, -Away.Y));
			}
		}
	}
	Location += FRotator(0.f, PieceYaw, 0.f).RotateVector(Placeable->LocalOffset);
	PieceYaw += Placeable->YawOffset;
	Out = FTransform(FRotator(0.f, PieceYaw, 0.f), Location, Scale);

	if (FVector::Dist2D(Location, GetOwner()->GetActorLocation()) > Reach)
	{
		Reason = FText::FromString(TEXT("Longe demais"));
		return false;
	}
	if ((Placeable->Snap == EIoASnap::Free || Placeable->Snap == EIoASnap::Floor) && Hit.ImpactNormal.Z < 0.7f && !Cast<AIoABuildPiece>(Hit.GetActor()) && !bLevelledWithNeighbour)
	{
		Reason = FText::FromString(TEXT("Terreno inclinado demais"));
		return false;
	}
	if (IsOccupied(Recipe, Out))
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

bool UIoABuildComponent::IsOccupied(const UIoARecipeData* Recipe, const FTransform& Transform) const
{
	const UIoAPlaceableData* Placeable = PlaceableOf(Recipe);
	const float Radius = Placeable->Snap == EIoASnap::Water ? 300.f : Placeable->Snap == EIoASnap::Free ? 80.f : 20.f;
	for (TActorIterator<AIoABuildPiece> It(GetWorld()); It; ++It)
	{
		const UIoAPlaceableData* Other = PlaceableOf(It->GetRecipe());
		const bool bSameKind = Other ? Other->Snap == Placeable->Snap : Placeable->Snap == EIoASnap::Free;
		if (bSameKind && FVector::Dist(It->GetActorLocation(), Transform.GetLocation()) < Radius)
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
	bValid = ComputePlacement(SelectedRecipe, Yaw, Transform, BlockReason);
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

void UIoABuildComponent::Server_Place_Implementation(UIoARecipeData* Recipe, FTransform Transform)
{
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

	TSubclassOf<AIoABuildPiece> Class = Placeable->PieceClass ? Placeable->PieceClass : TSubclassOf<AIoABuildPiece>(AIoABuildPiece::StaticClass());
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AIoABuildPiece* Piece = GetWorld()->SpawnActor<AIoABuildPiece>(Class, Transform, Params);
	if (!Piece)
	{
		return;
	}
	Piece->Setup(Recipe);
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
		const bool bHidesFit = !Tannery || !Tannery->RawHide || Hides == 0 || Inv->GetSpaceFor(Tannery->RawHide) >= Hides;
		if (!Station->Storage->IsEmpty() || !bHidesFit)
		{
			Inv->SendNotice(FText::FromString(TEXT("A mochila não tem espaço para o que está na bancada")));
			return;
		}
		if (Tannery && Hides > 0 && Tannery->RawHide)
		{
			Inv->AddItem(Tannery->RawHide, Tannery->TakeHidesBack());
		}
	}
	const float Refund = PlaceableOf(Recipe) ? PlaceableOf(Recipe)->RefundFraction : 0.5f;
	for (const FIoAItemStack& Cost : Recipe->Ingredients)
	{
		Inv->AddItem(Cost.Item, FMath::FloorToInt(Cost.Count * Refund));
	}
	Piece->Destroy();
	Inv->PlayToolSwing();
	Inv->WearEquipped(EIoAEquipSlot::Hand, 1.f);
}
