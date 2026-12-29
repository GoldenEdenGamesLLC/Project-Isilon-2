// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "StatusEffects/StatusEffect.h"
#include "RootStatusEffect.generated.h"

/**
 * Root / freeze - can't move but can still attack if in range (stun stops both).
 * Reapplying refreshes the duration.
 */
UCLASS(Blueprintable)
class PROJECT_ISILON_2_API URootStatusEffect : public UStatusEffect
{
	GENERATED_BODY()

public:
	// no stacking, any amount just refreshes the duration
	virtual void AddStack(int32 AmountOfStacksToAdd) override;
	virtual float GetMoveSpeedMultiplier() const override { return 0.0f; }

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Root")
	float Duration = 2.0f;
};
