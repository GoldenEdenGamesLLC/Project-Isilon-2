// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "GameplayTagContainer.h"
#include "StatusEffect.generated.h"

class UStatusEffectComponent;
class ACharacter;

/**
 * Base for every status effect (Burn, Chill, Shock, Root, Stun, ...).
 * One instance lives per effect class per enemy, owned by that enemy's UStatusEffectComponent.
 * Any hero can apply any effect, so augments only need a TSubclassOf<UStatusEffect>.
 * Make Blueprint children to tune values per augment. Server only.
 */
UCLASS(Abstract, Blueprintable)
class PROJECT_ISILON_2_API UStatusEffect : public UObject
{
	GENERATED_BODY()

public:
	void Initialize(UStatusEffectComponent* InOwnerComponent, AActor* InInstigator);

	// Called on every application, including the first
	virtual void AddStack(int32 AmountOfStacksToAdd) {}

	// Called once when the effect ends, clear timers here
	virtual void OnRemoved();

	// Multiplies the enemy's move speed while active (1 = no change, 0 = can't move)
	virtual float GetMoveSpeedMultiplier() const { return 1.0f; }

	// True = no moving and no attacking while active
	virtual bool BlocksActions() const { return false; }

	int32 GetStacks() const { return Stacks; }

	virtual UWorld* GetWorld() const override;

protected:
	AActor* GetTarget() const;
	ACharacter* GetTargetCharacter() const;
	UStatusEffectComponent* GetOwnerComponent() const { return OwnerComponent.Get(); }

	// Enemy died / went back to the pool
	bool IsTargetActive() const;

	// Ends this effect on the enemy
	void RemoveSelf();

	// Flat bonus from whoever applied the effect: SpellPower * SpellPowerScaling + AttackPower * AttackPowerScaling
	float GetInstigatorSpellPowerBonus(float SpellPowerScaling) const;
	float GetInstigatorAttackPowerBonus(float AttackPowerScaling) const;

	// Damage through GAS with the applier as the source, so hero crits apply
	void DealStatusDamage(float Amount, const FGameplayTag& DamageType) const;

	FTimerManager* GetTimerManager() const;

	int32 Stacks = 0;
	FTimerHandle TimerHandle;

private:
	TWeakObjectPtr<UStatusEffectComponent> OwnerComponent;
	TWeakObjectPtr<AActor> InstigatorActor;
};
