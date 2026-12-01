#include "IoASaveSubsystem.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "IoABuildPiece.h"
#include "IoAHarvestManager.h"
#include "IoAInventoryComponent.h"
#include "IoARecipeData.h"
#include "IoASaveGame.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

bool UIoASaveSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && (World->WorldType == EWorldType::Game || World->WorldType == EWorldType::PIE);
}

FString UIoASaveSubsystem::SlotName() const
{
	return FString::Printf(TEXT("IoA_%s"), *UGameplayStatics::GetCurrentLevelName(GetWorld(), true));
}

FString UIoASaveSubsystem::PlayerKey(const APawn* Pawn)
{
	const APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!PC)
	{
		return FString();
	}
	if (PC->IsLocalController())
	{
		return TEXT("Host");
	}
	const APlayerState* State = PC->PlayerState;
	if (State && State->GetUniqueId().IsValid())
	{
		return State->GetUniqueId().ToString();
	}
	return State ? State->GetPlayerName() : FString();
}

void UIoASaveSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.GetNetMode() == NM_Client)
	{
		return;
	}

	Loaded = Cast<UIoASaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName(), 0));
	if (Loaded)
	{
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
				Piece->Setup(Recipe);
			}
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

const FIoAPlayerSave* UIoASaveSubsystem::FindPlayer(const APawn* Pawn) const
{
	const FString Key = PlayerKey(Pawn);
	return Loaded && !Key.IsEmpty() ? Loaded->Players.FindByPredicate([&Key](const FIoAPlayerSave& P) { return P.PlayerKey == Key; }) : nullptr;
}

const TArray<FIoASavedHarvest>* UIoASaveSubsystem::GetHarvested() const
{
	return Loaded ? &Loaded->Harvested : nullptr;
}

void UIoASaveSubsystem::SaveNow()
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}
	UIoASaveGame* Save = Cast<UIoASaveGame>(UGameplayStatics::CreateSaveGameObject(UIoASaveGame::StaticClass()));

	// Players here now, plus saved players who are not connected at the moment.
	TSet<FString> Present;
	for (TActorIterator<APawn> It(World); It; ++It)
	{
		const UIoAInventoryComponent* Inv = It->FindComponentByClass<UIoAInventoryComponent>();
		const FString Key = PlayerKey(*It);
		if (Inv && !Key.IsEmpty())
		{
			FIoAPlayerSave& Player = Save->Players.AddDefaulted_GetRef();
			Player.PlayerKey = Key;
			Inv->WriteSave(Player);
			Present.Add(Key);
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

	for (TActorIterator<AIoABuildPiece> It(World); It; ++It)
	{
		if (It->IsPlayerBuilt())
		{
			Save->Pieces.Add({FSoftObjectPath(It->GetRecipe()), It->GetActorTransform()});
		}
	}
	if (const AIoAHarvestManager* Manager = AIoAHarvestManager::Get(World))
	{
		Manager->WriteSave(Save->Harvested);
	}

	UGameplayStatics::SaveGameToSlot(Save, SlotName(), 0);
	Loaded = Save;
}
