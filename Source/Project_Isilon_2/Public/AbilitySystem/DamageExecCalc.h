// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffectExecutionCalculation.h"
#include "DamageExecCalc.generated.h"

/**
 * Damage pipeline for an instant "GE_Damage" effect.
 *
 * The effect carries one SetByCaller magnitude per damage type, keyed by the
 * damage type tag itself (Combat.DamageType.Physical, .Elemental, .Elemental.Fire, ...).
 * A single hit can mix types, e.g. Physical 40 + Fire 15. All types are summed into one total.
 *
 * Enemy targets take the full total, no mitigation.
 * Hero targets reduce the total by DamageNegation / (DamageNegation + DamageNegationConstant).
 * Hero AttackPower / SpellPower are already added to Base in AHeroCharacterBase::DealDamage.
 * Then a single crit roll on the total (hero attackers only), and the result goes to IncomingDamage.
 * MultiHit is not handled here, AHeroCharacterBase::DealDamage applies the extra hit as a second effect.
 */
UCLASS()
class PROJECT_ISILON_2_API UDamageExecCalc : public UGameplayEffectExecutionCalculation
{
	GENERATED_BODY()

public:
	UDamageExecCalc();

	virtual void Execute_Implementation(const FGameplayEffectCustomExecutionParameters& ExecutionParams, FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const override;

protected:
	// Higher = DamageNegation is less effective. At DamageNegation == DamageNegationConstant, damage is halved.
	// Only applied when the target is a hero
	UPROPERTY(EditDefaultsOnly, Category = "Damage")
	float DamageNegationConstant = 100.0f;
};
