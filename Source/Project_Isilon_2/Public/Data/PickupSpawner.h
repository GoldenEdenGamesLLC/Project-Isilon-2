// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PickupSpawner.generated.h"

class AInteractableActor;
class USceneComponent;
class UBillboardComponent;
class UNavigationSystemV1;

USTRUCT(BlueprintType)
struct FPickupSpawnEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSubclassOf<AInteractableActor> PickupClass;

	// Relative chance compared to the other entries (2 = twice as likely as 1)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin=0.0f))
	float Weight = 1.0f;
};

UCLASS()
class PROJECT_ISILON_2_API APickupSpawner : public AActor
{
	GENERATED_BODY()

public:
	// Sets default values for this actor's properties
	APickupSpawner();

	UFUNCTION(BlueprintCallable, Category = "Pickup Spawning")
	void SpawnPickups();

	void NotifyPickupConsumed(AInteractableActor* Pickup);

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USceneComponent> SceneRoot;

	#if WITH_EDITORONLY_DATA
		UPROPERTY(VisibleAnywhere, Category = "Components")
		TObjectPtr<UBillboardComponent> EditorIcon;
	#endif

	UPROPERTY(EditAnywhere, Category = "Pickup Spawning")
	TArray<FPickupSpawnEntry> PickupTable;

	UPROPERTY(EditAnywhere, Category = "Pickup Spawning", meta=(ClampMin=1))
	int32 numPickupsToSpawn = 5;

	UPROPERTY(EditAnywhere, Category = "Pickup Spawning", meta=(ClampMin=0.0f))
	float SpawnRadius = 2000.0f;

	UPROPERTY(EditAnywhere, Category = "Pickup Spawning", meta=(ClampMin=0.0f))
	float SpawnHeightOffset = 50.0f;

	UPROPERTY(EditAnywhere, Category = "Pickup Spawning")
	bool bSpawnOnBeginPlay = true;

	// Spawn a new random pickup this many seconds after one is picked up. 0 = never respawn.
	UPROPERTY(EditAnywhere, Category = "Pickup Spawning", meta=(ClampMin=0.0f))
	float RespawnDelay = 15.0f;

	UPROPERTY()
	TArray<TObjectPtr<AInteractableActor>> ActivePickups;

	bool SpawnRandomPickup(UNavigationSystemV1* NavigationSystem);
	void RespawnPickup();

	TSubclassOf<AInteractableActor> ChooseRandomPickupClass() const;
	bool FindValidSpawnLocation(UNavigationSystemV1* NavigationSystem, FVector& OutSpawnLocation) const;
};
