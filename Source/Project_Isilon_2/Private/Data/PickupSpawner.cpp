// Fill out your copyright notice in the Description page of Project Settings.


#include "Data/PickupSpawner.h"
#include "Game/InteractableActor.h"

#include "Components/BillboardComponent.h"
#include "Components/SceneComponent.h"
#include "NavigationSystem.h"

// Sets default values
APickupSpawner::APickupSpawner()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	#if WITH_EDITORONLY_DATA
		EditorIcon = CreateDefaultSubobject<UBillboardComponent>(TEXT("EditorIcon"));

		EditorIcon->SetupAttachment(SceneRoot);
		EditorIcon->SetHiddenInGame(true);
	#endif
}

// Called when the game starts or when spawned
void APickupSpawner::BeginPlay()
{
	Super::BeginPlay();

	if(!HasAuthority()) return;

	if(bSpawnOnBeginPlay)
	{
		SpawnPickups();
	}
}

void APickupSpawner::SpawnPickups()
{
	if(!HasAuthority())
	{
		return;
	}

	if(PickupTable.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("PickupTable is empty in PickupSpawner %s"), *GetPathName());
		return;
	}

	UNavigationSystemV1* NavigationSystem = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());

	if(!IsValid(NavigationSystem))
	{
		UE_LOG(LogTemp, Error, TEXT("[PICKUP SPAWNER] NavigationSystem is Null."));
		return;
	}

	for(int32 i = 0; i < numPickupsToSpawn; i++)
	{
		SpawnRandomPickup(NavigationSystem);
	}
}

bool APickupSpawner::SpawnRandomPickup(UNavigationSystemV1* NavigationSystem)
{
	const TSubclassOf<AInteractableActor> PickupClass = ChooseRandomPickupClass();

	if(!PickupClass)
	{
		return false;
	}

	FVector NavPoint;

	if(!FindValidSpawnLocation(NavigationSystem, NavPoint))
	{
		UE_LOG(LogTemp, Warning, TEXT("Failed to find spawn location for pickup in PickupSpawner %s"), *GetPathName());
		return false;
	}

	const FVector SpawnLocation = NavPoint + FVector::UpVector * SpawnHeightOffset;

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	AInteractableActor* Pickup = GetWorld()->SpawnActor<AInteractableActor>(PickupClass, SpawnLocation, FRotator::ZeroRotator, SpawnParams);

	if(!IsValid(Pickup))
	{
		UE_LOG(LogTemp, Error, TEXT("[PICKUP SPAWNER] Failed to spawn %s."), *GetNameSafe(PickupClass));
		return false;
	}

	Pickup->SetOwningSpawner(this);
	ActivePickups.Add(Pickup);

	return true;
}

TSubclassOf<AInteractableActor> APickupSpawner::ChooseRandomPickupClass() const
{
	float TotalWeight = 0.0f;

	for(const FPickupSpawnEntry& Entry : PickupTable)
	{
		if(Entry.PickupClass)
		{
			TotalWeight += Entry.Weight;
		}
	}

	if(TotalWeight <= 0.0f)
	{
		return nullptr;
	}

	//weighted pick: roll in [0, total) and walk the table until the roll is used up
	float Roll = FMath::FRandRange(0.0f, TotalWeight);

	for(const FPickupSpawnEntry& Entry : PickupTable)
	{
		if(!Entry.PickupClass)
		{
			continue;
		}

		Roll -= Entry.Weight;

		if(Roll <= 0.0f)
		{
			return Entry.PickupClass;
		}
	}

	return nullptr;
}

void APickupSpawner::NotifyPickupConsumed(AInteractableActor* Pickup)
{
	if(!HasAuthority())
	{
		return;
	}

	ActivePickups.Remove(Pickup);

	if(RespawnDelay <= 0.0f)
	{
		return;
	}

	FTimerHandle RespawnTimerHandle;
	GetWorldTimerManager().SetTimer(RespawnTimerHandle, this, &APickupSpawner::RespawnPickup, RespawnDelay, false);
}

void APickupSpawner::RespawnPickup()
{
	if(!HasAuthority())
	{
		return;
	}

	UNavigationSystemV1* NavigationSystem = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());

	if(!IsValid(NavigationSystem))
	{
		UE_LOG(LogTemp, Error, TEXT("[PICKUP SPAWNER] NavigationSystem for respawn is Null."));
		return;
	}

	SpawnRandomPickup(NavigationSystem);
}

bool APickupSpawner::FindValidSpawnLocation(UNavigationSystemV1* NavigationSystem, FVector& OutSpawnLocation) const
{
	if(!NavigationSystem)
	{
		return false;
	}

	const FVector SpawnerLocation = GetActorLocation();
	constexpr int32 MaxAttempts = 10;
	constexpr float MaxVerticalDifference = 800.0f;

	for(int32 i = 0; i < MaxAttempts; ++i)
	{
		FNavLocation NavLocation;

		if(!NavigationSystem->GetRandomReachablePointInRadius(SpawnerLocation, SpawnRadius, NavLocation))
		{
			continue;
		}

		if(FMath::Abs(NavLocation.Location.Z - SpawnerLocation.Z) > MaxVerticalDifference)
		{
			continue;
		}

		OutSpawnLocation = NavLocation.Location;

		return true;
	}

	return false;
}
