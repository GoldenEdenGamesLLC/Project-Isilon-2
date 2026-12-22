// Fill out your copyright notice in the Description page of Project Settings.


#include "Game/TimerGameState.h"
#include "Net/UnrealNetwork.h"

void ATimerGameState::BeginPlay()
{
    Super::BeginPlay();

    //only the host starts the clock, clients get MatchStartTime replicated and measure against the synced server time
    if(HasAuthority())
    {
        MatchStartTime = GetServerWorldTimeSeconds();
    }
}

int32 ATimerGameState::GetElapsedSeconds() const
{
    if(MatchStartTime < 0.0)
    {
        return 0;
    }

    const double ElapsedTime = GetServerWorldTimeSeconds() - MatchStartTime;
    return FMath::Max(0, FMath::FloorToInt32(ElapsedTime));
}

void ATimerGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ATimerGameState, MatchStartTime);
}