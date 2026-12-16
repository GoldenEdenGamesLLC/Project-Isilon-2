// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "WizardMeteor.generated.h"

class UStaticMeshComponent;
class UNiagaraComponent;

// everything clients need to drop a meteor themselves
USTRUCT()
struct FMeteorLaunch
{
	GENERATED_BODY()

	UPROPERTY()
	bool bActive = false;

	UPROPERTY()
	FVector_NetQuantize SkyLocation;

	UPROPERTY()
	FVector_NetQuantize ImpactLocation;

	UPROPERTY()
	float FallTime = 0.0f;

	UPROPERTY()
	FColor Color = FColor::White;

	// bumps every launch so reusing a meteor always replicates
	UPROPERTY()
	uint8 LaunchId = 0;
};

// Wizard Meteor Shower meteor, pooled by the wizard.
// Server drops it and deals the damage when it lands, clients just move their own copy from the sky to the ground.
UCLASS()
class PROJECT_ISILON_2_API AWizardMeteor : public AActor
{
	GENERATED_BODY()

public:
	AWizardMeteor();

	virtual void Tick(float DeltaTime) override;

	// Server only. Target is null for ground meteors, those are just for show
	void DropMeteor(const FVector& SkyLocation, const FVector& ImpactLocation, float FallTime, AActor* InTarget, const FGameplayTag& InDamageType, FColor Color);
	void ReturnToPool();

	bool IsInUse() const { return Launch.bActive; }

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Meteor")
	TObjectPtr<USceneComponent> SceneRoot;

	// visual only, plug the meteor mesh in on the Blueprint child
	UPROPERTY(VisibleAnywhere, Category = "Meteor")
	TObjectPtr<UStaticMeshComponent> MeteorMesh;

	// trail / fire effect, plug the Niagara system in on the Blueprint child. Turned on while falling, off when parked
	UPROPERTY(VisibleAnywhere, Category = "Meteor")
	TObjectPtr<UNiagaraComponent> MeteorVFX;

	// debug line while the meteor has no mesh / VFX of its own
	UPROPERTY(EditDefaultsOnly, Category = "Meteor")
	bool bDrawDebugMeteor = true;

	UPROPERTY(ReplicatedUsing = OnRep_Launch)
	FMeteorLaunch Launch;

	// server only
	TWeakObjectPtr<AActor> Target;
	FGameplayTag DamageType;
	FTimerHandle LandTimerHandle;

	// each machine times its own fall from when it saw the launch
	float LaunchStartTime = 0.0f;

	UFUNCTION()
	void OnRep_Launch();

	void Land();
};
