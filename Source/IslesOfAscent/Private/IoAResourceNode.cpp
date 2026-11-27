#include "IoAResourceNode.h"

#include "Components/StaticMeshComponent.h"
#include "IoAInventoryComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

AIoAResourceNode::AIoAResourceNode()
{
	bReplicates = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
}

void AIoAResourceNode::BeginPlay()
{
	Super::BeginPlay();
	HarvestsLeft = HarvestsPerSpawn;
}

void AIoAResourceNode::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIoAResourceNode, bDepleted);
}

bool AIoAResourceNode::Harvest(UIoAInventoryComponent* Inventory)
{
	if (!HasAuthority() || bDepleted || !Inventory || !Yield)
	{
		return false;
	}
	if (Inventory->AddItem(Yield, YieldPerHarvest) == 0)
	{
		return false;
	}
	for (const FIoAItemStack& Extra : ExtraYields)
	{
		Inventory->AddItem(Extra.Item, Extra.Count);
	}

	if (--HarvestsLeft <= 0)
	{
		bDepleted = true;
		OnRep_Depleted();
		GetWorldTimerManager().SetTimer(RespawnTimer, this, &AIoAResourceNode::Respawn, FMath::Max(RespawnSeconds, 0.1f));
	}
	return true;
}

void AIoAResourceNode::Respawn()
{
	HarvestsLeft = HarvestsPerSpawn;
	bDepleted = false;
	OnRep_Depleted();
}

void AIoAResourceNode::OnRep_Depleted()
{
	Mesh->SetVisibility(!bDepleted);
	Mesh->SetCollisionEnabled(bDepleted ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
}
