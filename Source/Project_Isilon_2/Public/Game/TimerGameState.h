// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "TimerGameState.generated.h"

/**
 * 
 */
UCLASS()
class PROJECT_ISILON_2_API ATimerGameState : public AGameStateBase
{
	GENERATED_BODY()
	
public:
	UFUNCTION(BlueprintPure, Category = "Timer")
	int32 GetElapsedSeconds() const;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(Replicated)
	double MatchStartTime = -1.0; //-1 means not started yet
};
