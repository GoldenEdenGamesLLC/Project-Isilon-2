// Fill out your copyright notice in the Description page of Project Settings.


#include "Game/InteractableActor.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystem/TagAttributeSet.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Data/PickupSpawner.h"
#include "GameFramework/Character.h"
#include "GameplayEffect.h"

// Sets default values
AInteractableActor::AInteractableActor()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;

	bReplicates = true;

	InteractionCollision = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionCollision"));

	SetRootComponent(InteractionCollision);
	InteractionCollision->SetSphereRadius(50.0f);
	InteractionCollision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionCollision->SetCollisionObjectType(ECC_WorldDynamic);
	InteractionCollision->SetCollisionResponseToAllChannels(ECR_Ignore);
	//hero InteractionComponent overlaps WorldDynamic, both sides need to overlap for the event to fire
	InteractionCollision->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
	InteractionCollision->SetGenerateOverlapEvents(true);

	PickupMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PickupMesh"));
	PickupMesh->SetupAttachment(InteractionCollision);
	PickupMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

// Called when the game starts or when spawned
void AInteractableActor::BeginPlay()
{
	Super::BeginPlay();

}

// Called every frame
void AInteractableActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

}

void AInteractableActor::Interact_Implementation(ACharacter* InteractingPlayer)
{
	if(!HasAuthority() || !IsValid(InteractingPlayer))
	{
		return;
	}

	UE_LOG(LogTemp, Warning, TEXT("%s interacted with %s"), *GetNameSafe(InteractingPlayer), *GetName());

	if(!PickupEffect)
	{
		return;
	}

	if(!ApplyPickupEffect(InteractingPlayer))
	{
		return;
	}

	if(bConsumeOnInteract)
	{
		if(APickupSpawner* Spawner = OwningSpawner.Get())
		{
			Spawner->NotifyPickupConsumed(this);
		}

		Destroy();
	}
}

//defined here (not inline in the header) since APickupSpawner is only forward declared there
void AInteractableActor::SetOwningSpawner(APickupSpawner* Spawner)
{
	OwningSpawner = Spawner;
}

bool AInteractableActor::ApplyPickupEffect(ACharacter* InteractingPlayer)
{
	//heroes keep their ASC on the PlayerState, the globals lookup goes through IAbilitySystemInterface
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(InteractingPlayer);

	if(!ASC)
	{
		UE_LOG(LogTemp, Warning, TEXT("[PICKUP] %s has no AbilitySystemComponent."), *GetNameSafe(InteractingPlayer));
		return false;
	}

	FGameplayEffectContextHandle Context = ASC->MakeEffectContext();
	Context.AddSourceObject(this);

	const FGameplayEffectSpecHandle SpecHandle = ASC->MakeOutgoingSpec(PickupEffect, PickupEffectLevel, Context);

	if(!SpecHandle.IsValid())
	{
		return false;
	}

	const float BonusAttackSpeedBefore = ASC->GetNumericAttribute(UTagAttributeSet::GetBonusAttackSpeedAttribute());

	ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());

	//each pickup is its own active effect (stacking None), so the count should go up by one every pickup
	FGameplayEffectQuery Query;
	Query.EffectDefinition = PickupEffect;

	UE_LOG(LogTemp, Warning, TEXT("[PICKUP] Applied %s to %s | BonusAttackSpeed %.2f -> %.2f | Active copies = %d"),
		*GetNameSafe(PickupEffect), *GetNameSafe(InteractingPlayer),
		BonusAttackSpeedBefore, ASC->GetNumericAttribute(UTagAttributeSet::GetBonusAttackSpeedAttribute()),
		ASC->GetActiveEffects(Query).Num());

	return true;
}
