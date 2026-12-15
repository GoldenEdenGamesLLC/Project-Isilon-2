// Fill out your copyright notice in the Description page of Project Settings.


#include "Heros/WizardChaosBolt.h"

#include "Heros/WizardCharacter.h"
#include "Data/CollisionChannels.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "DrawDebugHelpers.h"

AWizardChaosBolt::AWizardChaosBolt()
{
	bReplicates = true;
	//pooled bolts sit parked somewhere, keep them on every client
	bAlwaysRelevant = true;

	PrimaryActorTick.bCanEverTick = true;

	CollisionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionSphere"));
	CollisionSphere->InitSphereRadius(10.0f);
	//ignores ECC_Projectile, so it flies straight through other projectiles
	CollisionSphere->SetCollisionObjectType(ECC_Projectile);
	CollisionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);

	CollisionSphere->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	CollisionSphere->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	CollisionSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	CollisionSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CollisionSphere->SetCanEverAffectNavigation(false);
	CollisionSphere->CanCharacterStepUpOn = ECB_No;
	RootComponent = CollisionSphere;

	ChaosBoltMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ChaosBoltMesh"));
	ChaosBoltMesh->SetupAttachment(CollisionSphere);
	ChaosBoltMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ChaosBoltMesh->SetCanEverAffectNavigation(false);

	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	ProjectileMovement->InitialSpeed = 3000.0f;
	ProjectileMovement->MaxSpeed = 3000.0f;
	ProjectileMovement->ProjectileGravityScale = 0.0f;
	ProjectileMovement->bRotationFollowsVelocity = true;
	ProjectileMovement->bAutoActivate = false;

	SetActorHiddenInGame(true);
}

void AWizardChaosBolt::BeginPlay()
{
	Super::BeginPlay();

	CollisionSphere->OnComponentHit.AddDynamic(this, &AWizardChaosBolt::OnBoltHit);

	//don't blow up on the wizard that owns the pool
	if(AActor* Wizard = GetOwner())
	{
		CollisionSphere->IgnoreActorWhenMoving(Wizard, true);

		//stops the wizard from getting pushed back
		if(UPrimitiveComponent* WizardRoot = Cast<UPrimitiveComponent>(Wizard->GetRootComponent()))
		{
			WizardRoot->IgnoreActorWhenMoving(this, true);
		}
	}
}

void AWizardChaosBolt::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AWizardChaosBolt, Launch);
}

void AWizardChaosBolt::LaunchBolt(const FVector& Start, const FVector& Direction, const FGameplayTag& InDamageType, FColor Color, float MaxRange)
{
	DamageType = InDamageType;

	Launch.bActive = true;
	Launch.Start = Start;
	Launch.Direction = Direction;
	Launch.Color = Color;
	Launch.LaunchId++;

	OnRep_Launch();

	GetWorldTimerManager().SetTimer(LifeTimerHandle, this, &AWizardChaosBolt::ReturnToPool, MaxRange / ProjectileMovement->InitialSpeed, false);
}

void AWizardChaosBolt::ReturnToPool()
{
	GetWorldTimerManager().ClearTimer(LifeTimerHandle);

	Launch.bActive = false;
	OnRep_Launch();
}

void AWizardChaosBolt::OnRep_Launch()
{
	if(!Launch.bActive)
	{
		ProjectileMovement->StopMovementImmediately();
		ProjectileMovement->Deactivate();
		CollisionSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		SetActorHiddenInGame(true);
		return;
	}

	SetActorLocationAndRotation(Launch.Start, Launch.Direction.Rotation(), false, nullptr, ETeleportType::ResetPhysics);
	ChaosBoltMesh->SetRelativeRotation(FRotator::ZeroRotator);
	CollisionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	SetActorHiddenInGame(false);

	//a hit stops the movement and clears the updated component, so hook it back up every launch
	ProjectileMovement->SetUpdatedComponent(CollisionSphere);
	ProjectileMovement->Velocity = Launch.Direction * ProjectileMovement->InitialSpeed;
	ProjectileMovement->Activate(true);
}

void AWizardChaosBolt::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if(bDrawDebugBolt && !IsHidden())
	{
		DrawDebugSphere(GetWorld(), GetActorLocation(), CollisionSphere->GetScaledSphereRadius(), 8, Launch.Color, false, -1.0f);
	}
}

void AWizardChaosBolt::OnBoltHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	if(!HasAuthority())
	{
		SetActorHiddenInGame(true);
		return;
	}

	if(!Launch.bActive)
	{
		return;
	}

	if(AWizardCharacter* Wizard = Cast<AWizardCharacter>(GetOwner()))
	{
		Wizard->ChaosBoltExploded(Hit.ImpactPoint, OtherActor, DamageType);
	}

	ReturnToPool();
}
