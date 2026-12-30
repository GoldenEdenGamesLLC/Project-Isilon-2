// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "StatusEffects/StatusEffect.h"
#include "StunStatusEffect.generated.h"

/**
 * Stun - no moving and no attacking. Reapplying refreshes the duration.
 */
UCLASS(Blueprintable)
class PROJECT_ISILON_2_API UStunStatusEffect : public UStatusEffect
{
	GENERATED_BODY()

public:
	// no stacking, any amount just refreshes the duration
	virtual void AddStack(int32 AmountOfStacksToAdd) override;
	virtual bool BlocksActions() const override { return true; }

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Stun")
	float Duration = 1.5f;
};
