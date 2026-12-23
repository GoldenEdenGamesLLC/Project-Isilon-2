// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InteractableActor.generated.h"

class ACharacter;
class USphereComponent;
class UStaticMeshComponent;
class UGameplayEffect;
class APickupSpawner;

UCLASS()
class PROJECT_ISILON_2_API AInteractableActor : public AActor
{
	GENERATED_BODY()

public:
	// Sets default values for this actor's properties
	AInteractableActor();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interaction")
	TObjectPtr<USphereComponent> InteractionCollision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interaction")
	TObjectPtr<UStaticMeshComponent> PickupMesh;

	// ===========================================
	// GAMEPLAY EFFECT PICKUP
	// ===========================================

	// Applied to whoever interacts. Leave empty for interactables that aren't pickups.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction|Pickup")
	TSubclassOf<UGameplayEffect> PickupEffect;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction|Pickup", meta=(ClampMin=1.0f))
	float PickupEffectLevel = 1.0f;

	// Destroy after a successful pickup (and tell the spawner so it can respawn one)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction|Pickup")
	bool bConsumeOnInteract = true;

	bool ApplyPickupEffect(ACharacter* InteractingPlayer);

	TWeakObjectPtr<APickupSpawner> OwningSpawner;

public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
	void Interact(ACharacter* InteractingPlayer);

	virtual void Interact_Implementation(ACharacter* InteractingPlayer);

	void SetOwningSpawner(APickupSpawner* Spawner) { OwningSpawner = Spawner; }
};
