#include "IoASaveSubsystem.h"
#include "IoADayCycle.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "IoABuildPiece.h"
#include "IoABuiltBoat.h"
#include "IoAChest.h"
#include "IoADroppedItem.h"
#include "IoAHarvestManager.h"
#include "IoAInventoryComponent.h"
#include "IoAProfileSave.h"
#include "IoASaveFiles.h"
#include "IoAProfileSubsystem.h"
#include "IoARecipeData.h"
#include "IoASaveGame.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "IoARainCollector.h"
#include "IoATannery.h"
#include "IoAStorageComponent.h"
#include "IoACraftingStation.h"

bool UIoASaveSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && (World->WorldType == EWorldType::Game || World->WorldType == EWorldType::PIE);
}

FString UIoASaveSubsystem::SlotName() const
{
	const UGameInstance* Instance = GetWorld()->GetGameInstance();
	const UIoAProfileSubsystem* Profiles = Instance ? Instance->GetSubsystem<UIoAProfileSubsystem>() : nullptr;
	return Profiles && !Profiles->GetActiveWorld().IsEmpty() ? UIoAProfileSubsystem::WorldSlot(Profiles->GetActiveWorld()) : FString();
}

void UIoASaveSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.GetNetMode() == NM_Client || SlotName().IsEmpty())
	{
		return;
	}

	Loaded = Cast<UIoASaveGame>(IoASaveFiles::Load(SlotName()));
	if (Loaded)
	{
		TArray<AIoABuiltBoat*> Boats;
		for (const FTransform& Deck : Loaded->BuiltBoats)
		{
			AIoABuiltBoat* Boat = AIoABuiltBoat::Start(&InWorld, Deck);
			if (Boat && Loaded->BuiltBoatDamage.IsValidIndex(Boats.Num()))
			{
				Boat->SetHullDamage(Loaded->BuiltBoatDamage[Boats.Num()]);
			}
			Boats.Add(Boat);
		}
		// Rebuild what players built; plain pieces take their mesh from the recipe in Setup.
		for (const FIoASavedPiece& Saved : Loaded->Pieces)
		{
			UIoARecipeData* Recipe = Cast<UIoARecipeData>(Saved.Recipe.TryLoad());
			const UIoAPlaceableData* Placeable = Recipe ? Recipe->Placeable.Get() : nullptr;
			if (!Placeable)
			{
				continue;
			}
			TSubclassOf<AIoABuildPiece> Class = Placeable->PieceClass ? Placeable->PieceClass : TSubclassOf<AIoABuildPiece>(AIoABuildPiece::StaticClass());
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AIoABuildPiece* Piece = InWorld.SpawnActor<AIoABuildPiece>(Class, Saved.Transform, Params))
			{
				if (Boats.IsValidIndex(Saved.Boat) && Boats[Saved.Boat])
				{
					Boats[Saved.Boat]->Take(Piece, Saved.Transform);
				}
				Piece->Setup(Recipe);
				if (AIoABoat* Afloat = Cast<AIoABoat>(Piece))
				{
					Afloat->SetHullDamage(Saved.HullDamage);
				}
				if (AIoAChest* Chest = Cast<AIoAChest>(Piece))
				{
					TArray<FIoAItemStack> Contents;
					for (const FIoASavedStack& Stack : Saved.Items)
					{
						if (UIoAItemData* Item = Cast<UIoAItemData>(Stack.Item.TryLoad()))
						{
							Contents.Add({Item, Stack.Count, Stack.Wear});
						}
					}
					Chest->SetItems(Contents);
				}
				if (AIoARainCollector* Collector = Cast<AIoARainCollector>(Piece))
				{
					Collector->SetWater(Saved.Amount);
				}
				if (AIoABoatAnchor* Anchor = Cast<AIoABoatAnchor>(Piece); Anchor && Saved.Amount > 0)
				{
					Anchor->SetDown(true, true);
				}
				// A station's output store reuses the chest fields (older saves simply have none).
				if (AIoACraftingStation* Station = Cast<AIoACraftingStation>(Piece); Station && Station->Storage)
				{
					TArray<FIoAItemStack> Output;
					for (const FIoASavedStack& Stack : Saved.Items)
					{
						if (UIoAItemData* Item = Cast<UIoAItemData>(Stack.Item.TryLoad()))
						{
							Output.Add({Item, Stack.Count, Stack.Wear});
						}
					}
					Station->Storage->SetItems(Output);
				}
				if (AIoATannery* Tannery = Cast<AIoATannery>(Piece))
				{
					Tannery->SetTimers(Saved.Timers);
				}
			}
		}
		for (AIoABuiltBoat* Boat : Boats)
		{
			if (Boat)
			{
				Boat->RebuildLayout();
			}
		}
		for (const FIoASavedDrop& Drop : Loaded->Drops)
		{
			AIoADroppedItem::Place(&InWorld, Cast<UIoAItemData>(Drop.Stack.Item.TryLoad()), Drop.Stack.Count, Drop.Transform, Drop.Stack.Wear);
		}
	}

	InWorld.GetTimerManager().SetTimer(AutosaveTimer, this, &UIoASaveSubsystem::SaveNow, AutosaveSeconds, true);
	TearDownHandle = FWorldDelegates::OnWorldBeginTearDown.AddUObject(this, &UIoASaveSubsystem::OnTearDown);
}

void UIoASaveSubsystem::OnTearDown(UWorld* World)
{
	// Save while the players and pieces still exist.
	if (World == GetWorld() && !bSavedOnTearDown && World->GetNetMode() != NM_Client)
	{
		bSavedOnTearDown = true;
		SaveNow();
	}
}

void UIoASaveSubsystem::Deinitialize()
{
	FWorldDelegates::OnWorldBeginTearDown.Remove(TearDownHandle);
	Super::Deinitialize();
}

const FIoAPlayerSave* UIoASaveSubsystem::FindPlayer(const FString& CharacterId) const
{
	return Loaded && !CharacterId.IsEmpty() ? Loaded->Players.FindByPredicate([&CharacterId](const FIoAPlayerSave& P) { return P.PlayerKey == CharacterId; }) : nullptr;
}

double UIoASaveSubsystem::GetSavedClock() const
{
	return Loaded ? Loaded->Clock : -1.0;
}

const TArray<FIoASavedHarvest>* UIoASaveSubsystem::GetHarvested() const
{
	return Loaded ? &Loaded->Harvested : nullptr;
}

void UIoASaveSubsystem::SaveNow()
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client || SlotName().IsEmpty())
	{
		return;
	}
	UIoASaveGame* Save = Cast<UIoASaveGame>(UGameplayStatics::CreateSaveGameObject(UIoASaveGame::StaticClass()));

	// Players here now, plus saved players who are not connected at the moment.
	TSet<FString> Present;
	for (TActorIterator<APawn> It(World); It; ++It)
	{
		const UIoAInventoryComponent* Inv = It->FindComponentByClass<UIoAInventoryComponent>();
		const FString Key = Inv ? Inv->GetCharacterId() : FString();
		if (Inv && !Key.IsEmpty())
		{
			FIoAPlayerSave& Player = Save->Players.AddDefaulted_GetRef();
			Player.PlayerKey = Key;
			Inv->WriteSave(Player);
			Present.Add(Key);
		}
		// The host's own character file is saved with the world (other players save theirs on their machine).
		// (Matched by id: during teardown the pawn has already lost its controller.)
		UIoAProfileSubsystem* Profiles = World->GetGameInstance()->GetSubsystem<UIoAProfileSubsystem>();
		if (Inv && Profiles && Profiles->GetActiveCharacter() && Inv->GetCharacterId() == Profiles->GetActiveCharacter()->Id)
		{
			Profiles->SaveActiveCharacter(Inv);
		}
	}
	if (Loaded)
	{
		for (const FIoAPlayerSave& Old : Loaded->Players)
		{
			if (!Present.Contains(Old.PlayerKey))
			{
				Save->Players.Add(Old);
			}
		}
	}

	TArray<const AIoABuiltBoat*> Boats;
	for (TActorIterator<AIoABuildPiece> It(World); It; ++It)
	{
		// A boat going down is lost; its cargo is already in the water.
		if (const AIoABoat* Under = AIoABoat::Under(*It); Under && Under->IsSinking())
		{
			continue;
		}
		if (It->IsPlayerBuilt())
		{
			FIoASavedPiece& Saved = Save->Pieces.Add_GetRef({FSoftObjectPath(It->GetRecipe()), It->GetActorTransform()});
			if (const AIoABuiltBoat* Boat = AIoABuiltBoat::Of(*It))
			{
				Saved.Boat = Boats.Find(Boat);
				if (Saved.Boat == INDEX_NONE)
				{
					Saved.Boat = Boats.Add(Boat);
					Save->BuiltBoats.Add(Boat->GetDeckTransform());
					Save->BuiltBoatDamage.Add(Boat->GetHullDamage());
				}
				Saved.Transform = It->GetRootComponent()->GetRelativeTransform();
			}
			if (const AIoABoat* Afloat = Cast<AIoABoat>(*It))
			{
				Saved.HullDamage = Afloat->GetHullDamage();
			}
			if (const AIoAChest* Chest = Cast<AIoAChest>(*It))
			{
				for (const FIoAItemStack& Stack : Chest->GetItems())
				{
					Saved.Items.Add({FSoftObjectPath(Stack.Item.Get()), Stack.Count, Stack.Wear});
				}
			}
			if (const AIoARainCollector* Collector = Cast<AIoARainCollector>(*It))
			{
				Saved.Amount = Collector->GetWater();
			}
			if (const AIoABoatAnchor* Anchor = Cast<AIoABoatAnchor>(*It))
			{
				Saved.Amount = Anchor->IsDown() ? 1 : 0;
			}
			if (const AIoACraftingStation* Station = Cast<AIoACraftingStation>(*It); Station && Station->Storage)
			{
				for (const FIoAItemStack& Stack : Station->Storage->GetItems())
				{
					Saved.Items.Add({FSoftObjectPath(Stack.Item.Get()), Stack.Count, Stack.Wear});
				}
			}
			if (const AIoATannery* Tannery = Cast<AIoATannery>(*It))
			{
				Saved.Timers = Tannery->GetTimers();
			}
		}
	}
	for (TActorIterator<AIoADroppedItem> It(World); It; ++It)
	{
		if (It->GetItem())
		{
			Save->Drops.Add({{FSoftObjectPath(It->GetItem()), It->GetCount(), It->GetWear()}, It->GetActorTransform()});
		}
	}
	if (const AIoADayCycle* Day = AIoADayCycle::Get(World))
	{
		Save->Clock = Day->GetClock();
	}
	if (const AIoAHarvestManager* Manager = AIoAHarvestManager::Get(World))
	{
		Manager->WriteSave(Save->Harvested);
	}

	// Leaving the world always keeps a backup of what was built in this session.
	IoASaveFiles::Save(Save, SlotName(), bSavedOnTearDown);
	Loaded = Save;
}
