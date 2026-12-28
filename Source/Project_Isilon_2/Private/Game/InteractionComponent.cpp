// Fill out your copyright notice in the Description page of Project Settings.


#include "Game/InteractionComponent.h"

#include "Game/InteractableActor.h"
#include "GameFramework/Character.h"
#include "Blueprint/UserWidget.h"

UInteractionComponent::UInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	//ServerInteract is an RPC, the component has to replicate for it to reach the server
	SetIsReplicatedByDefault(true);

	InteractionComponent = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionSphere"));
	InteractionComponent->SetSphereRadius(200.0f);
	InteractionComponent->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionComponent->SetCollisionResponseToAllChannels(ECollisionResponse::ECR_Ignore);
	InteractionComponent->SetCollisionResponseToChannel(ECC_WorldDynamic, ECollisionResponse::ECR_Overlap);
}

void UInteractionComponent::BeginPlay()
{
	Super::BeginPlay();

	OnComponentBeginOverlap.AddDynamic(this, &UInteractionComponent::OnInteractionSphereBeginOverlap);
	OnComponentEndOverlap.AddDynamic(this, &UInteractionComponent::OnInteractionSphereEndOverlap);
}

void UInteractionComponent::TryInteract()
{
	if(!NearbyInteractable)
	{
		return;
	}

	if(GetOwner()->HasAuthority())
	{
		ServerInteract_Implementation(NearbyInteractable);
	}
	else
	{
		ServerInteract(NearbyInteractable);
	}
}

void UInteractionComponent::OnInteractionSphereBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if(!OtherActor || OtherActor == GetOwner())
	{
		return;
	}

	AInteractableActor* Interactable = Cast<AInteractableActor>(OtherActor);

	if(Interactable)
	{
		NearbyInteractable = Interactable;

		UE_LOG(LogTemp, Warning, TEXT("Inside range to press [E] to Interact with %s."), *Interactable->GetName());

		FSphereInteractionParams Params;

		Params.OverlappedComponent = OverlappedComponent;
		Params.OtherActor = OtherActor;
		Params.OtherComp = OtherComp;
		Params.OtherBodyIndex = OtherBodyIndex;
		Params.bFromSweep = bFromSweep;
		Params.SweepResult = SweepResult;

		HandleInteractionOverlap(Params);
		//ShowInteractionPrompt();
	}
}

void UInteractionComponent::OnInteractionSphereEndOverlap(UPrimitiveComponent *OverlappedComponent, AActor *OtherActor, UPrimitiveComponent *OtherComp, int32 OtherBodyIndex)
{
	if(OtherActor == NearbyInteractable)
	{
		NearbyInteractable = nullptr;

		UE_LOG(LogTemp, Warning, TEXT("Left interaction range."));

		//HideInteractionPrompt();
	}
}

void UInteractionComponent::HandleInteractionOverlap(const FSphereInteractionParams& Params)
{

}

void UInteractionComponent::ServerInteract_Implementation(AInteractableActor* Interactable)
{
	ACharacter* InteractingCharacter = Cast<ACharacter>(GetOwner());

	if(!Interactable || !InteractingCharacter)
	{
		return;
	}

	const float Distance = FVector::Dist(InteractingCharacter->GetActorLocation(), Interactable->GetActorLocation());

	if(Distance > MaxInteractDistance)
	{
		return;
	}

	Interactable->Interact(InteractingCharacter);
}
