// Fill out your copyright notice in the Description page of Project Settings.


#include "Heros/BarbarianChainsOfRageAxe.h"

#include "Heros/BarbarianCharacter.h"
#include "Interfaces/EnemyInterface.h"
#include "Data/CollisionChannels.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "DrawDebugHelpers.h"

// Sets default values
ABarbarianChainsOfRageAxe::ABarbarianChainsOfRageAxe()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	bReplicates = true;
	//the axe sits parked somewhere between throws, keep it on every client
	bAlwaysRelevant = true;

	PrimaryActorTick.bCanEverTick = true;

	CollisionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionSphere"));
	CollisionSphere->InitSphereRadius(20.0f);
	//ignores ECC_Projectile, so it flies straight through other projectiles
	CollisionSphere->SetCollisionObjectType(ECC_Projectile);
	CollisionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);

	CollisionSphere->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	
	//only land stops the axe, it flies through enemies
	CollisionSphere->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	//enemies get cut on the way through without stopping the axe
	CollisionSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	CollisionSphere->SetGenerateOverlapEvents(true);
	CollisionSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CollisionSphere->SetCanEverAffectNavigation(false);
	CollisionSphere->CanCharacterStepUpOn = ECB_No;
	RootComponent = CollisionSphere;

	AxeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AxeMesh"));
	AxeMesh->SetupAttachment(CollisionSphere);
	AxeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AxeMesh->SetCanEverAffectNavigation(false);

	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	ProjectileMovement->InitialSpeed = 3000.0f;
	ProjectileMovement->MaxSpeed = 3000.0f;
	ProjectileMovement->ProjectileGravityScale = 1.75f;
	ProjectileMovement->bRotationFollowsVelocity = true;
	ProjectileMovement->bAutoActivate = false;

	SetActorHiddenInGame(true);

}

// Called when the game starts or when spawned
void ABarbarianChainsOfRageAxe::BeginPlay()
{
	Super::BeginPlay();

	CollisionSphere->OnComponentHit.AddDynamic(this, &ABarbarianChainsOfRageAxe::OnAxeHit);
	CollisionSphere->OnComponentBeginOverlap.AddDynamic(this, &ABarbarianChainsOfRageAxe::OnAxeOverlap);
}

void ABarbarianChainsOfRageAxe::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ABarbarianChainsOfRageAxe, Launch);
}

void ABarbarianChainsOfRageAxe::ThrowAxe(const FVector& Start, const FVector& Direction)
{
	if(!HasAuthority())
	{
		return;
	}

	//never hit the Barbarian throwing it
	CollisionSphere->IgnoreActorWhenMoving(GetOwner(), true);

	//fresh throw, every enemy can be hit again
	DamagedEnemies.Reset();

	Launch.bActive = true;
	Launch.bLanded = false;
	Launch.Start = Start;
	Launch.Direction = Direction.GetSafeNormal();
	Launch.LandedLocation = Start;
	Launch.LaunchId++;

	OnRep_Launch();

	//keeps flying until it hits land, this only catches throws off the edge of the map
	GetWorldTimerManager().SetTimer(FlightTimerHandle, this, &ABarbarianChainsOfRageAxe::FlightExpired, MaxFlightTime, false);
}

void ABarbarianChainsOfRageAxe::ReturnToBarbarian()
{
	if(!HasAuthority())
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(FlightTimerHandle);

	Launch.bActive = false;
	Launch.bLanded = false;
	OnRep_Launch();
}

void ABarbarianChainsOfRageAxe::OnRep_Launch()
{
	if(!Launch.bActive)
	{
		ProjectileMovement->StopMovementImmediately();
		ProjectileMovement->Deactivate();
		CollisionSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		SetActorHiddenInGame(true);
		return;
	}

	if(Launch.bLanded)
	{
		//stuck in the ground, sit still at the server's spot
		ProjectileMovement->StopMovementImmediately();
		ProjectileMovement->Deactivate();
		CollisionSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		SetActorLocation(Launch.LandedLocation, false, nullptr, ETeleportType::ResetPhysics);
		SetActorHiddenInGame(false);
		return;
	}

	SetActorLocationAndRotation(Launch.Start, Launch.Direction.Rotation(), false, nullptr, ETeleportType::ResetPhysics);
	AxeMesh->SetRelativeRotation(FRotator::ZeroRotator);
	CollisionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	SetActorHiddenInGame(false);

	//a hit stops the movement and clears the updated component, so hook it back up every throw
	ProjectileMovement->SetUpdatedComponent(CollisionSphere);
	ProjectileMovement->Velocity = Launch.Direction * ProjectileMovement->InitialSpeed;
	ProjectileMovement->Activate(true);
}

// Called every frame
void ABarbarianChainsOfRageAxe::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if(IsHidden())
	{
		return;
	}

	//tumble end over end while flying
	if(!Launch.bLanded)
	{
		AxeMesh->AddLocalRotation(FRotator(-AxeSpinRate * DeltaTime, 0.0f, 0.0f));
	}

	if(bDrawDebugAxe)
	{
		DrawDebugSphere(GetWorld(), GetActorLocation(), CollisionSphere->GetScaledSphereRadius(), 8, Launch.bLanded ? FColor::Red : FColor::White, false, -1.0f);
	}
}

void ABarbarianChainsOfRageAxe::FlightExpired()
{
	if(!Launch.bActive || Launch.bLanded)
	{
		return;
	}

	//never found land, no chains this throw
	ReturnToBarbarian();
}

void ABarbarianChainsOfRageAxe::Land(const FVector& LandedLocation)
{
	GetWorldTimerManager().ClearTimer(FlightTimerHandle);

	Launch.bLanded = true;
	Launch.LandedLocation = LandedLocation;
	OnRep_Launch();

	if(ABarbarianCharacter* Barbarian = Cast<ABarbarianCharacter>(GetOwner()))
	{
		Barbarian->ChainsOfRageAxeLanded(LandedLocation);
	}
}

void ABarbarianChainsOfRageAxe::OnAxeHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	if(!HasAuthority())
	{
		//stop here until the server says where it actually landed
		ProjectileMovement->StopMovementImmediately();
		return;
	}

	if(!Launch.bActive || Launch.bLanded)
	{
		return;
	}

	Land(Hit.ImpactPoint);
}

void ABarbarianChainsOfRageAxe::OnAxeOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if(!HasAuthority())
	{
		return;
	}

	//only while flying, a landed axe doesn't keep cutting
	if(!Launch.bActive || Launch.bLanded)
	{
		return;
	}

	if(!IsValid(OtherActor) || OtherActor == GetOwner())
	{
		return;
	}

	if(!OtherActor->Implements<UEnemyInterface>() || !IEnemyInterface::Execute_IsEnemyActive(OtherActor))
	{
		return;
	}

	AActor* EnemyActor = IEnemyInterface::Execute_GetEnemyActor(OtherActor);
	if(!IsValid(EnemyActor))
	{
		return;
	}

	//capsule and mesh can both overlap, only damage each enemy once per throw
	if(DamagedEnemies.Contains(EnemyActor))
	{
		return;
	}

	DamagedEnemies.Add(EnemyActor);

	if(ABarbarianCharacter* Barbarian = Cast<ABarbarianCharacter>(GetOwner()))
	{
		Barbarian->ChainsOfRageAxeHitEnemy(EnemyActor);
	}
}
