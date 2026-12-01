#include "IoAHarvestManager.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "IoAInventoryComponent.h"
#include "IoAResourceNode.h"
#include "IoASaveGame.h"
#include "IoASaveSubsystem.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

namespace
{
	/** Scale used to hide an instance without removing it, so instance indices stay stable. */
	constexpr float HiddenScale = 0.0001f;

	/** How far from the trunk or rock centre you can stand and still reach it, beyond the interact range. */
	float ReachPadding(const UInstancedStaticMeshComponent* Component, int32 Index, const FIoAHarvestRule& Rule)
	{
		FTransform Instance;
		Component->GetInstanceTransform(Index, Instance, true);
		const FBoxSphereBounds Bounds = Rule.Mesh->GetBounds();
		const float Horizontal = FMath::Max(Bounds.BoxExtent.X, Bounds.BoxExtent.Y) * Instance.GetScale3D().X;
		// Trees: only the trunk counts, not the canopy.
		return Rule.DepletedLook == EIoADepletedLook::Fall ? 40.f : Horizontal * 0.8f;
	}
}

UIoAItemData* FIoAHarvestTarget::Yield() const
{
	return Node.IsValid() ? Node->Yield.Get() : (Rule ? Rule->Yield.Get() : nullptr);
}

UIoAItemData* FIoAHarvestTarget::RequiredTool() const
{
	return Node.IsValid() ? Node->RequiredTool.Get() : (Rule ? Rule->RequiredTool.Get() : nullptr);
}

FText FIoAHarvestTarget::ActionName() const
{
	return Node.IsValid() ? Node->ActionName : (Rule ? Rule->ActionName : FText::GetEmpty());
}

AIoAHarvestManager::AIoAHarvestManager()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(2.f);
}

AIoAHarvestManager* AIoAHarvestManager::Get(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AIoAHarvestManager> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

void AIoAHarvestManager::BeginPlay()
{
	Super::BeginPlay();
	GatherComponents();
	if (HasAuthority())
	{
		const UIoASaveSubsystem* Saves = GetWorld()->GetSubsystem<UIoASaveSubsystem>();
		if (const TArray<FIoASavedHarvest>* Saved = Saves ? Saves->GetHarvested() : nullptr)
		{
			ReadSave(*Saved);
		}
	}
}

void AIoAHarvestManager::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIoAHarvestManager, Harvested);
}

void AIoAHarvestManager::GatherComponents()
{
	Watched.Reset();
	if (!Rules)
	{
		return;
	}
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(KeepTag))
		{
			continue;
		}
		TArray<UInstancedStaticMeshComponent*> Components;
		It->GetComponents(Components);
		for (UInstancedStaticMeshComponent* Component : Components)
		{
			if (const FIoAHarvestRule* Rule = Rules->FindRule(Component->GetStaticMesh()))
			{
				Component->SetNetAddressable();
				Watched.Add({Component, Rule});
			}
		}
	}
}

const FIoAHarvestRule* AIoAHarvestManager::RuleFor(const UInstancedStaticMeshComponent* Component) const
{
	const FWatched* Found = Watched.FindByPredicate([Component](const FWatched& W) { return W.Component.Get() == Component; });
	return Found ? Found->Rule : nullptr;
}

bool AIoAHarvestManager::FindInstance(const FVector& Location, float Radius, bool bNeedsTool, FIoAHarvestTarget& Out) const
{
	float BestGap = TNumericLimits<float>::Max();
	for (const FWatched& W : Watched)
	{
		UInstancedStaticMeshComponent* Component = W.Component.Get();
		if (!Component || (W.Rule->RequiredTool != nullptr) != bNeedsTool)
		{
			continue;
		}
		// Generous query on the instance bounds, then measure to the trunk / rock centre.
		for (int32 Index : Component->GetInstancesOverlappingSphere(Location, Radius + 300.f, true))
		{
			if (Hidden.Contains(FInstanceKey(Component, Index)))
			{
				continue;
			}
			FTransform Instance;
			Component->GetInstanceTransform(Index, Instance, true);
			const float Gap = FVector::Dist2D(Instance.GetLocation(), Location) - ReachPadding(Component, Index, *W.Rule);
			if (Gap <= Radius && Gap < BestGap)
			{
				BestGap = Gap;
				Out = FIoAHarvestTarget();
				Out.Component = Component;
				Out.Index = Index;
				Out.Rule = W.Rule;
				Out.Location = Instance.GetLocation();
			}
		}
	}
	return BestGap < TNumericLimits<float>::Max();
}

bool AIoAHarvestManager::HitInstance(UInstancedStaticMeshComponent* Component, int32 Index, UIoAInventoryComponent* Inventory, const FVector& From)
{
	const FIoAHarvestRule* Rule = RuleFor(Component);
	const FInstanceKey Key(Component, Index);
	if (!HasAuthority() || !Rule || !Inventory || Hidden.Contains(Key))
	{
		return false;
	}

	bool bGave = Rule->YieldPerHit > 0 && Inventory->AddItem(Rule->Yield, Rule->YieldPerHit) > 0;
	for (const FIoAItemStack& Extra : Rule->ExtraYields)
	{
		bGave |= Inventory->AddItem(Extra.Item, Extra.Count) > 0;
	}

	int32& Hits = HitsTaken.FindOrAdd(Key);
	if (++Hits < Rule->Hits)
	{
		return bGave;
	}
	HitsTaken.Remove(Key);
	for (const FIoAItemStack& Bonus : Rule->FinishBonus)
	{
		bGave |= Inventory->AddItem(Bonus.Item, Bonus.Count) > 0;
	}

	FTransform Instance;
	Component->GetInstanceTransform(Index, Instance, true);
	FIoAHarvestedInstance& Entry = Harvested.AddDefaulted_GetRef();
	Entry.Component = Component;
	Entry.Index = Index;
	Entry.FallDirection = (Instance.GetLocation() - From).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	ApplyHarvested(true);

	ScheduleRespawn(Component, Index, Rule->RespawnSeconds);
	return true;
}

void AIoAHarvestManager::Respawn(UInstancedStaticMeshComponent* Component, int32 Index)
{
	RespawnAt.Remove(FInstanceKey(Component, Index));
	Harvested.RemoveAll([Component, Index](const FIoAHarvestedInstance& E) { return E.Component == Component && E.Index == Index; });
	ApplyHarvested(false);
}

void AIoAHarvestManager::OnRep_Harvested()
{
	// The first state a client receives is history: hide those instances without felling them again.
	ApplyHarvested(bReceivedFirstState);
	bReceivedFirstState = true;
}

void AIoAHarvestManager::ApplyHarvested(bool bAnimate)
{
	TSet<FInstanceKey> Current;
	for (const FIoAHarvestedInstance& Entry : Harvested)
	{
		UInstancedStaticMeshComponent* Component = Entry.Component;
		if (!Component)
		{
			continue;
		}
		const FInstanceKey Key(Component, Entry.Index);
		Current.Add(Key);
		if (Hidden.Contains(Key))
		{
			continue;
		}

		FTransform Original;
		Component->GetInstanceTransform(Entry.Index, Original, true);
		Hidden.Add(Key, Original);

		const FIoAHarvestRule* Rule = RuleFor(Component);
		if (bAnimate && Rule && Rule->DepletedLook == EIoADepletedLook::Fall && GetNetMode() != NM_DedicatedServer)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AIoAFallingTree* Tree = GetWorld()->SpawnActor<AIoAFallingTree>(Original.GetLocation(), Original.Rotator(), Params))
			{
				Tree->Start(Component->GetStaticMesh(), Original, Entry.FallDirection);
			}
		}

		FTransform Gone = Original;
		Gone.SetScale3D(FVector(HiddenScale));
		Component->UpdateInstanceTransform(Entry.Index, Gone, true, true, true);
	}

	for (auto It = Hidden.CreateIterator(); It; ++It)
	{
		if (!Current.Contains(It.Key()))
		{
			if (UInstancedStaticMeshComponent* Component = const_cast<UInstancedStaticMeshComponent*>(It.Key().Key))
			{
				Component->UpdateInstanceTransform(It.Key().Value, It.Value(), true, true, true);
			}
			It.RemoveCurrent();
		}
	}
}

AIoAFallingTree::AIoAFallingTree()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RootComponent = Mesh;
	SetReplicates(false);
}

void AIoAFallingTree::Start(UStaticMesh* InMesh, const FTransform& Transform, const FVector& Direction)
{
	Mesh->SetStaticMesh(InMesh);
	Base = Transform;
	Axis = FVector::CrossProduct(FVector::UpVector, Direction).GetSafeNormal();
	SetActorTransform(Base);
}

void AIoAFallingTree::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;

	// Accelerating fall around the base until it lies on the ground, then rest and sink away.
	constexpr float FallSeconds = 1.4f;
	constexpr float RestSeconds = 2.0f;
	constexpr float SinkSeconds = 1.5f;
	const float Fall = FMath::Clamp(Age / FallSeconds, 0.f, 1.f);
	const float Angle = FMath::DegreesToRadians(85.f) * Fall * Fall;
	const float Sink = FMath::Clamp((Age - FallSeconds - RestSeconds) / SinkSeconds, 0.f, 1.f);

	FTransform Now = Base;
	Now.SetRotation(FQuat(Axis, Angle) * Base.GetRotation());
	Now.AddToTranslation(FVector(0.f, 0.f, -400.f * Sink));
	SetActorTransform(Now);

	if (Sink >= 1.f)
	{
		Destroy();
	}
}

void AIoAHarvestManager::ScheduleRespawn(UInstancedStaticMeshComponent* Component, int32 Index, float Seconds)
{
	RespawnAt.Add(FInstanceKey(Component, Index), GetWorld()->GetTimeSeconds() + Seconds);
	FTimerHandle Timer;
	GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateUObject(this, &AIoAHarvestManager::Respawn, Component, Index),
		FMath::Max(Seconds, 0.1f), false);
}

void AIoAHarvestManager::WriteSave(TArray<FIoASavedHarvest>& Out) const
{
	const double Now = GetWorld()->GetTimeSeconds();
	for (const FIoAHarvestedInstance& Entry : Harvested)
	{
		const UInstancedStaticMeshComponent* Component = Entry.Component;
		const double* When = RespawnAt.Find(FInstanceKey(Component, Entry.Index));
		if (Component && Component->GetOwner() && When)
		{
			Out.Add({Component->GetOwner()->GetName(), Component->GetName(), Entry.Index, static_cast<float>(*When - Now)});
		}
	}
}

void AIoAHarvestManager::ReadSave(const TArray<FIoASavedHarvest>& Saved)
{
	for (const FIoASavedHarvest& Item : Saved)
	{
		const FWatched* Found = Watched.FindByPredicate([&Item](const FWatched& W)
		{
			const UInstancedStaticMeshComponent* C = W.Component.Get();
			return C && C->GetName() == Item.ComponentName && C->GetOwner() && C->GetOwner()->GetName() == Item.ActorName;
		});
		if (!Found)
		{
			continue;
		}
		FIoAHarvestedInstance& Entry = Harvested.AddDefaulted_GetRef();
		Entry.Component = Found->Component.Get();
		Entry.Index = Item.Index;
		ScheduleRespawn(Entry.Component, Item.Index, Item.SecondsLeft);
	}
	ApplyHarvested(false);
}
