#include "IoAProfileSubsystem.h"

#include "GameMapsSettings.h"
#include "IoABodyData.h"
#include "IoAInventoryComponent.h"
#include "IoAProfileSave.h"
#include "IoASaveGame.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Engine/Engine.h"

namespace
{
	const TCHAR* IndexSlot = TEXT("IoA_Profiles");
	const TCHAR* FirstWorldName = TEXT("Ilha inicial");
}

void UIoAProfileSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (GEngine)
	{
		GEngine->OnNetworkFailure().AddUObject(this, &UIoAProfileSubsystem::HandleNetworkFailure);
		GEngine->OnTravelFailure().AddUObject(this, &UIoAProfileSubsystem::HandleTravelFailure);
	}
	Index = Cast<UIoAProfileIndex>(UGameplayStatics::LoadGameFromSlot(IndexSlot, 0));
	if (!Index)
	{
		Index = Cast<UIoAProfileIndex>(UGameplayStatics::CreateSaveGameObject(UIoAProfileIndex::StaticClass()));
		MigrateOldSave();
	}
	for (const FString& Id : Index->Characters)
	{
		if (UIoACharacterSave* Character = Cast<UIoACharacterSave>(UGameplayStatics::LoadGameFromSlot(CharacterSlot(Id), 0)))
		{
			Characters.Add(Character);
		}
	}
}

void UIoAProfileSubsystem::MigrateOldSave()
{
	// Before characters and worlds were separate, each map had one save holding both: it becomes the first world,
	// and the host's progress in it becomes a character. The old file is left untouched.
	const FString OldSlot = TEXT("IoA_") + FPackageName::GetShortName(FPackageName::ObjectPathToPackageName(UGameMapsSettings::GetGameDefaultMap()));
	UIoASaveGame* Old = Cast<UIoASaveGame>(UGameplayStatics::LoadGameFromSlot(OldSlot, 0));
	if (!Old)
	{
		return;
	}
	const FString World = CreateWorld(FirstWorldName);
	if (FIoAPlayerSave* Host = Old->Players.FindByPredicate([](const FIoAPlayerSave& P) { return P.PlayerKey == TEXT("Host"); }))
	{
		const UIoABodyData* Body = Cast<UIoABodyData>(Host->Body.TryLoad());
		UIoACharacterSave* Character = CreateCharacter(Body && !Body->DisplayName.IsEmpty() ? Body->DisplayName.ToString() : TEXT("Sobrevivente"), nullptr);
		Character->Data = *Host;
		Character->Data.PlayerKey = Character->Id;
		Character->LastWorld = World;
		UGameplayStatics::SaveGameToSlot(Character, CharacterSlot(Character->Id), 0);
		Host->PlayerKey = Character->Id;
		Index->LastCharacter = Character->Id;
	}
	UGameplayStatics::SaveGameToSlot(Old, WorldSlot(World), 0);
	Index->LastWorld = World;
	SaveIndex();
}

const TArray<FString>& UIoAProfileSubsystem::GetWorlds() const
{
	return Index->Worlds;
}

UIoACharacterSave* UIoAProfileSubsystem::FindCharacter(const FString& Id) const
{
	const TObjectPtr<UIoACharacterSave>* Found = Characters.FindByPredicate([&Id](const UIoACharacterSave* C) { return C->Id == Id; });
	return Found ? Found->Get() : nullptr;
}

UIoACharacterSave* UIoAProfileSubsystem::GetLastCharacter() const
{
	UIoACharacterSave* Last = FindCharacter(Index->LastCharacter);
	return Last ? Last : (Characters.IsEmpty() ? nullptr : Characters[0].Get());
}

FString UIoAProfileSubsystem::GetLastWorld() const
{
	return Index->Worlds.Contains(Index->LastWorld) ? Index->LastWorld : (Index->Worlds.IsEmpty() ? FString() : Index->Worlds[0]);
}

UIoACharacterSave* UIoAProfileSubsystem::CreateCharacter(const FString& Name, UIoABodyData* Body)
{
	UIoACharacterSave* Character = Cast<UIoACharacterSave>(UGameplayStatics::CreateSaveGameObject(UIoACharacterSave::StaticClass()));
	Character->Id = FGuid::NewGuid().ToString(EGuidFormats::Digits);
	Character->Name = Name.TrimStartAndEnd().IsEmpty() ? TEXT("Sobrevivente") : Name.TrimStartAndEnd();
	Character->Data.PlayerKey = Character->Id;
	Character->Data.Body = FSoftObjectPath(Body);
	Character->LastPlayed = FDateTime::Now();
	UGameplayStatics::SaveGameToSlot(Character, CharacterSlot(Character->Id), 0);
	Characters.Add(Character);
	Index->Characters.Add(Character->Id);
	SaveIndex();
	return Character;
}

FString UIoAProfileSubsystem::CreateWorld(const FString& Name)
{
	const FString Base = Name.TrimStartAndEnd().IsEmpty() ? TEXT("Novo mundo") : Name.TrimStartAndEnd();
	FString World = Base;
	for (int32 N = 2; Index->Worlds.Contains(World); ++N)
	{
		World = FString::Printf(TEXT("%s %d"), *Base, N);
	}
	Index->Worlds.Add(World);
	SaveIndex();
	return World;
}

void UIoAProfileSubsystem::Play(UIoACharacterSave* Character, const FString& World)
{
	if (!Character || World.IsEmpty())
	{
		return;
	}
	ActiveCharacter = Character;
	ActiveWorld = World;
	bInGame = true;
	Character->LastWorld = World;
	Character->LastPlayed = FDateTime::Now();
	UGameplayStatics::SaveGameToSlot(Character, CharacterSlot(Character->Id), 0);
	Index->LastCharacter = Character->Id;
	Index->LastWorld = World;
	SaveIndex();
	// Reload the island so the world is built from its save; listening lets friends join.
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this, true)), true, TEXT("listen"));
}

void UIoAProfileSubsystem::SetActiveCharacter(UIoACharacterSave* Character)
{
	ActiveCharacter = Character;
	if (Character)
	{
		Index->LastCharacter = Character->Id;
		SaveIndex();
	}
}

FString UIoAProfileSubsystem::WorldSlot(const FString& World)
{
	FString Safe;
	for (const TCHAR C : World)
	{
		Safe.AppendChar(FChar::IsAlnum(C) ? C : TEXT('_'));
	}
	return TEXT("IoA_World_") + Safe;
}

FString UIoAProfileSubsystem::CharacterSlot(const FString& Id)
{
	return TEXT("IoA_Char_") + Id;
}

void UIoAProfileSubsystem::SaveActiveCharacter(const UIoAInventoryComponent* Inventory)
{
	if (!ActiveCharacter || !Inventory || !bInGame)
	{
		return;
	}
	FIoAPlayerSave Data;
	Inventory->WriteSave(Data);
	Data.PlayerKey = ActiveCharacter->Id;
	ActiveCharacter->Data = MoveTemp(Data);
	ActiveCharacter->LastPlayed = FDateTime::Now();
	UGameplayStatics::SaveGameToSlot(ActiveCharacter, CharacterSlot(ActiveCharacter->Id), 0);
}

int32 UIoAProfileSubsystem::Stage(const UIoACharacterSave* Character)
{
	int32 Best = 1;
	if (Character)
	{
		for (const int32 Tier : Character->Data.UnlockedTiers)
		{
			Best = FMath::Max(Best, Tier);
		}
	}
	return Best;
}

void UIoAProfileSubsystem::SaveIndex()
{
	UGameplayStatics::SaveGameToSlot(Index, IndexSlot, 0);
}

void UIoAProfileSubsystem::Join(UIoACharacterSave* Character, const FString& Address)
{
	const FString Host = Address.TrimStartAndEnd();
	if (!Character || Host.IsEmpty())
	{
		return;
	}
	ActiveCharacter = Character;
	ActiveWorld.Reset();
	bInGame = true;
	Index->LastCharacter = Character->Id;
	Index->LastAddress = Host;
	SaveIndex();
	// The host decides the world; this machine only brings its character (sent once the pawn is ours).
	UGameplayStatics::OpenLevel(this, FName(*Host), true);
}

void UIoAProfileSubsystem::ReturnToMenu()
{
	LeaveGame(FString());
	UGameplayStatics::OpenLevel(this, FName(*FPackageName::ObjectPathToPackageName(UGameMapsSettings::GetGameDefaultMap())), true);
}

void UIoAProfileSubsystem::LeaveGame(const FString& Reason)
{
	bInGame = false;
	ActiveWorld.Reset();
	if (!Reason.IsEmpty())
	{
		LastError = Reason;
	}
}

void UIoAProfileSubsystem::HandleNetworkFailure(UWorld* World, UNetDriver* Driver, ENetworkFailure::Type Type, const FString& Message)
{
	// The engine falls back to the default map, which shows the menu once we are no longer "in game".
	if (bInGame && ActiveWorld.IsEmpty())
	{
		LeaveGame(TEXT("A conexão com o jogo do anfitrião foi perdida."));
	}
}

void UIoAProfileSubsystem::HandleTravelFailure(UWorld* World, ETravelFailure::Type Type, const FString& Message)
{
	if (bInGame && ActiveWorld.IsEmpty())
	{
		LeaveGame(TEXT("Não foi possível entrar no jogo nesse endereço."));
	}
}

FString UIoAProfileSubsystem::TakeLastError()
{
	FString Error = MoveTemp(LastError);
	LastError.Reset();
	return Error;
}

FString UIoAProfileSubsystem::GetLastAddress() const
{
	return Index->LastAddress.IsEmpty() ? TEXT("127.0.0.1") : Index->LastAddress;
}
