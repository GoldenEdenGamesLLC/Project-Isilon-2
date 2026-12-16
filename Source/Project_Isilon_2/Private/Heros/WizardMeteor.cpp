// Fill out your copyright notice in the Description page of Project Settings.


#include "Heros/WizardMeteor.h"

#include "Heros/WizardCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "NiagaraComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "DrawDebugHelpers.h"

AWizardMeteor::AWizardMeteor()
{
	bReplicates = true;
	//pooled meteors sit parked somewhere, keep them on every client
	bAlwaysRelevant = true;

	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	RootComponent = SceneRoot;

	MeteorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeteorMesh"));
	MeteorMesh->SetupAttachment(SceneRoot);
	MeteorMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MeteorMesh->SetCanEverAffectNavigation(false);

	MeteorVFX = CreateDefaultSubobject<UNiagaraComponent>(TEXT("MeteorVFX"));
	MeteorVFX->SetupAttachment(SceneRoot);
	MeteorVFX->SetAutoActivate(false);

	SetActorHiddenInGame(true);
}

void AWizardMeteor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AWizardMeteor, Launch);
}

void AWizardMeteor::DropMeteor(const FVector& SkyLocation, const FVector& ImpactLocation, float FallTime, AActor* InTarget, const FGameplayTag& InDamageType, FColor Color)
{
	Target = InTarget;
	DamageType = InDamageType;

	Launch.bActive = true;
	Launch.SkyLocation = SkyLocation;
	Launch.ImpactLocation = ImpactLocation;
	Launch.FallTime = FallTime;
	Launch.Color = Color;
	Launch.LaunchId++;

	OnRep_Launch();

	//server decides when it lands, clients are just showing it fall
	GetWorldTimerManager().SetTimer(LandTimerHandle, this, &AWizardMeteor::Land, FallTime, false);
}

void AWizardMeteor::Land()
{
	if(AWizardCharacter* Wizard = Cast<AWizardCharacter>(GetOwner()))
	{
		Wizard->MeteorImpact(Launch.ImpactLocation, Target, DamageType);
	}

	ReturnToPool();
}

void AWizardMeteor::ReturnToPool()
{
	GetWorldTimerManager().ClearTimer(LandTimerHandle);
	Target.Reset();

	Launch.bActive = false;
	OnRep_Launch();
}

void AWizardMeteor::OnRep_Launch()
{
	if(!Launch.bActive)
	{
		MeteorVFX->Deactivate();
		SetActorTickEnabled(false);
		SetActorHiddenInGame(true);
		return;
	}

	LaunchStartTime = GetWorld()->GetTimeSeconds();

	const FVector FallDirection = (Launch.ImpactLocation - Launch.SkyLocation).GetSafeNormal();
	SetActorLocationAndRotation(Launch.SkyLocation, FallDirection.Rotation(), false, nullptr, ETeleportType::ResetPhysics);
	SetActorHiddenInGame(false);
	SetActorTickEnabled(true);

	//restart so a reused meteor doesn't carry the last trail with it
	MeteorVFX->Activate(true);

	if(AWizardCharacter* Wizard = Cast<AWizardCharacter>(GetOwner()))
	{
		Wizard->NotifyMeteorFalling(Launch.SkyLocation, Launch.ImpactLocation, Launch.FallTime);
	}
}

void AWizardMeteor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const float Alpha = Launch.FallTime > 0.0f
		? FMath::Clamp((GetWorld()->GetTimeSeconds() - LaunchStartTime) / Launch.FallTime, 0.0f, 1.0f)
		: 1.0f;

	SetActorLocation(FMath::Lerp(FVector(Launch.SkyLocation), FVector(Launch.ImpactLocation), Alpha));

	if(bDrawDebugMeteor)
	{
		DrawDebugSphere(GetWorld(), GetActorLocation(), 40.0f, 8, Launch.Color, false, -1.0f);
	}
}
