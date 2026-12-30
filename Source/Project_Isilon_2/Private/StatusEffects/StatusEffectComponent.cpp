// Fill out your copyright notice in the Description page of Project Settings.


#include "StatusEffects/StatusEffectComponent.h"

#include "StatusEffects/StatusEffect.h"
#include "Enemies/EnemyAIController.h"
#include "GameFramework/Character.h"

UStatusEffectComponent::UStatusEffectComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

UStatusEffectComponent* UStatusEffectComponent::FindOn(const AActor* Actor)
{
	return IsValid(Actor) ? Actor->FindComponentByClass<UStatusEffectComponent>() : nullptr;
}

UStatusEffect* UStatusEffectComponent::ApplyStatusEffect(TSubclassOf<UStatusEffect> EffectClass, AActor* Instigator, int32 AmountOfStacksToAdd)
{
	if(!EffectClass || AmountOfStacksToAdd <= 0 || !GetOwner() || !GetOwner()->HasAuthority())
	{
		return nullptr;
	}

	UStatusEffect* Effect = nullptr;
	for(UStatusEffect* ActiveEffect : ActiveEffects)
	{
		if(ActiveEffect && ActiveEffect->GetClass() == EffectClass)
		{
			Effect = ActiveEffect;
			break;
		}
	}

	if(!Effect)
	{
		Effect = NewObject<UStatusEffect>(this, EffectClass);
		ActiveEffects.Add(Effect);
	}

	Effect->Initialize(this, Instigator);
	Effect->AddStack(AmountOfStacksToAdd);

	RefreshMovement();
	return Effect;
}

void UStatusEffectComponent::RemoveStatusEffect(TSubclassOf<UStatusEffect> EffectClass)
{
	for(int32 Index = ActiveEffects.Num() - 1; Index >= 0; Index--)
	{
		UStatusEffect* Effect = ActiveEffects[Index];
		if(Effect && Effect->GetClass() == EffectClass)
		{
			//out of the list first so RefreshMovement no longer counts it
			ActiveEffects.RemoveAt(Index);
			Effect->OnRemoved();
		}
	}

	RefreshMovement();
}

bool UStatusEffectComponent::HasStatusEffect(TSubclassOf<UStatusEffect> EffectClass) const
{
	for(const UStatusEffect* Effect : ActiveEffects)
	{
		if(Effect && Effect->IsA(EffectClass))
		{
			return true;
		}
	}

	return false;
}

void UStatusEffectComponent::ClearAllStatusEffects()
{
	TArray<TObjectPtr<UStatusEffect>> EffectsToRemove = MoveTemp(ActiveEffects);
	ActiveEffects.Reset();

	for(UStatusEffect* Effect : EffectsToRemove)
	{
		if(Effect)
		{
			Effect->OnRemoved();
		}
	}

	RefreshMovement();
}

void UStatusEffectComponent::RefreshMovement()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
	if(!Movement)
	{
		return;
	}

	float SpeedMultiplier = 1.0f;
	bool bShouldBlockActions = false;
	for(const UStatusEffect* Effect : ActiveEffects)
	{
		if(Effect)
		{
			SpeedMultiplier *= FMath::Clamp(Effect->GetMoveSpeedMultiplier(), 0.0f, 1.0f);
			bShouldBlockActions |= Effect->BlocksActions();
		}
	}

	// Slow / root
	if(SpeedMultiplier < 1.0f)
	{
		if(!bHasSavedSpeed)
		{
			bHasSavedSpeed = true;
			SavedMaxWalkSpeed = Movement->MaxWalkSpeed;
			SavedMaxFlySpeed = Movement->MaxFlySpeed;
		}

		Movement->MaxWalkSpeed = SavedMaxWalkSpeed * SpeedMultiplier;
		Movement->MaxFlySpeed = SavedMaxFlySpeed * SpeedMultiplier;

		//root = can't move but can still attack if in range (stun stops both)
		if(SpeedMultiplier <= 0.0f)
		{
			Movement->StopMovementImmediately();
		}
	}
	else if(bHasSavedSpeed)
	{
		bHasSavedSpeed = false;
		Movement->MaxWalkSpeed = SavedMaxWalkSpeed;
		Movement->MaxFlySpeed = SavedMaxFlySpeed;
	}

	// Stun
	if(bShouldBlockActions && !bActionsBlocked)
	{
		bActionsBlocked = true;
		SavedMovementMode = Movement->MovementMode;

		if(AEnemyAIController* AIController = Cast<AEnemyAIController>(Character->GetController()))
		{
			AIController->SetCrowdControlActive(true);
		}

		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}
	else if(!bShouldBlockActions && bActionsBlocked)
	{
		bActionsBlocked = false;
		Movement->SetMovementMode(SavedMovementMode == MOVE_None ? MOVE_Walking : SavedMovementMode.GetValue());

		if(AEnemyAIController* AIController = Cast<AEnemyAIController>(Character->GetController()))
		{
			AIController->SetCrowdControlActive(false);
		}
	}
}

void UStatusEffectComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearAllStatusEffects();

	Super::EndPlay(EndPlayReason);
}
