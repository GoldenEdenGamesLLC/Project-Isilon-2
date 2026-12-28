// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/SphereComponent.h"
#include "Game/InteractionParams.h"
#include "InteractionComponent.generated.h"

class AInteractableActor;
class UUserWidget;

/**
 * Interaction range + interact logic for heroes.
 * Attach it to the hero's root, it tracks the nearest AInteractableActor that overlaps it
 * and handles sending the interact to the server.
 * The hero only has to bind its interact input to TryInteract.
 */
UCLASS(ClassGroup=(Interaction), meta=(BlueprintSpawnableComponent))
class PROJECT_ISILON_2_API UInteractionComponent : public USphereComponent
{
	GENERATED_BODY()

public:
	UInteractionComponent();

	// Locally controlled. Interacts with whatever is in range, goes through the server if we're a client
	void TryInteract();

	AInteractableActor* GetNearbyInteractable() const { return NearbyInteractable; }

protected:
	virtual void BeginPlay() override;

	// Server rejects interacts from farther than this (a bit bigger than the sphere to allow for lag)
	UPROPERTY(EditDefaultsOnly, Category = "Interaction", meta=(ClampMin=0.0f))
	float MaxInteractDistance = 250.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Interaction")
	TObjectPtr<USphereComponent> InteractionComponent;

	UPROPERTY()
	TObjectPtr<AInteractableActor> NearbyInteractable = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UUserWidget> InteractionWidgetClass;

	UPROPERTY()
	TObjectPtr<UUserWidget> InteractionWidgetInstance;

	UFUNCTION()
	void OnInteractionSphereBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult);

	virtual void HandleInteractionOverlap(const FSphereInteractionParams& Params);

	UFUNCTION()
	void OnInteractionSphereEndOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex);

	UFUNCTION(Server, Reliable)
	void ServerInteract(AInteractableActor* Interactable);
};
