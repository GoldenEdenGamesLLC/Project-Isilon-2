// Fill out your copyright notice in the Description page of Project Settings.


#include "Enemies/EnemyRangedCharacter.h"
#include "Enemies/EnemyRangedAIController.h"
#include "Enemies/EnemyRangedProjectile.h"
#include "Enemies/EnemyHealthBarWidget.h"
#include "StatusEffects/StatusEffectComponent.h"

#include "Data/EnemySpawner.h"
#include "Data/EnemyAIStats.h"
#include "Data/GameplayTags.h"
#include "Libraries/GameplayAbilitySystemLibrary.h"

#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/Engine.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"

// Sets default values
AEnemyRangedCharacter::AEnemyRangedCharacter()
{
 	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;

	bReplicates = true;
	SetReplicateMovement(true);

	HealthBarWidgetComp = CreateDefaultSubobject<UWidgetComponent>(TEXT("HealthBarWidget"));
	HealthBarWidgetComp->SetupAttachment(RootComponent);

	HealthBarWidgetComp->SetRelativeLocation(FVector(0.f, 0.f, 110.f));
	HealthBarWidgetComp->SetWidgetSpace(EWidgetSpace::Screen);
	HealthBarWidgetComp->SetDrawSize(FVector2D(150.f, 15.f));

	AIControllerClass = AEnemyRangedAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Movement = GetCharacterMovement();

	Movement->SetMovementMode(MOVE_Flying);

	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.0f, 400.0f, 0.0f);
	Movement->GravityScale = 0.0f;
	Movement->MaxFlySpeed = BaseFlySpeed;
	Movement->MaxAcceleration = 300.f;
	Movement->BrakingDecelerationFlying = 350.0f;

	Movement->bUseRVOAvoidance = true;
	Movement->AvoidanceConsiderationRadius = 200.0f; //ring radius
	Movement->AvoidanceWeight = 0.05f;

	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GetCapsuleComponent()->SetCollisionProfileName(TEXT("Pawn"));

	//plain projectile until the Blueprint child is plugged in
	ProjectileClass = AEnemyRangedProjectile::StaticClass();
}

// Called when the game starts or when spawned
void AEnemyRangedCharacter::BeginPlay()
{
	Super::BeginPlay();

	if(HasAuthority())
	{
		FillProjectilePool();
	}

	// Health bar visibility is purely cosmetic, so a dedicated server has nothing to check
	if(GetNetMode() != NM_DedicatedServer)
	{
		CheckHealthBarVisibility();
		GetWorldTimerManager().SetTimer(DistanceCheckTimerHandle, this, &AEnemyRangedCharacter::CheckHealthBarVisibility, 0.15f, true);
	}
}

void AEnemyRangedCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if(HasAuthority())
	{
		for(AEnemyRangedProjectile* Projectile : ProjectilePool)
		{
			if(IsValid(Projectile))
			{
				Projectile->Destroy();
			}
		}
		ProjectilePool.Empty();
	}

	Super::EndPlay(EndPlayReason);
}

// Called every frame
void AEnemyRangedCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}

// Called to bind functionality to input
void AEnemyRangedCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

}

void AEnemyRangedCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
}

//START ENEMY INTERFACING
AActor* AEnemyRangedCharacter::GetEnemyActor_Implementation()
{
	return this;
}

bool AEnemyRangedCharacter::IsEnemyActive_Implementation()
{
	return bPoolActive;
}

FVector AEnemyRangedCharacter::GetEnemyTargetLocation_Implementation()
{
	return GetActorLocation();
}
//END ENEMY INTERFACING

//Start Damage Taking Section
float AEnemyRangedCharacter::TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if(!HasAuthority())
	{
		return 0.0f;
	}

	if(!bPoolActive)
	{
		return 0.0f;
	}

	float ActualDamage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);

	// Health now lives in GAS; HandleHealthChanged mirrors it back and handles death
	TMap<FGameplayTag, float> DamageByType;
	DamageByType.Add(GameplayTags::Combat::DamageTypes::Physical, ActualDamage);
	UGameplayAbilitySystemLibrary::ApplyGASDamage(this, DamageCauser, EventInstigator, DamageByType);

	return ActualDamage;
}

void AEnemyRangedCharacter::HandleHealthChanged(float OldHealth, float NewHealth)
{
	RangedEnemyCurrentHealth = NewHealth;
	// UE_LOG(LogTemp, Warning, TEXT("[SERVER] %s took %.1f damage. Health: %.1f"), *GetName(), OldHealth - NewHealth, RangedEnemyCurrentHealth);
	
	if(UEnemyHealthBarWidget* HealthWidget = Cast<UEnemyHealthBarWidget>(HealthBarWidgetComp->GetUserWidgetObject()))
	{
		if(NewHealth > 0.0f)
		{
			HealthWidget->UpdateHealthBar(RangedEnemyCurrentHealth, MaxHealth);
		}
	}

	if(bPoolActive && OldHealth > 0.0f && NewHealth <= 0.0f)
	{
		if(IsValid(OwningSpawner.Get()))
		{
			OwningSpawner.Get()->ReturnRangedEnemyToPool(this);
		}
		else
		{
			DeactivateForPool();
		}
	}
}

void AEnemyRangedCharacter::CheckHealthBarVisibility()
{
	if(!HealthBarWidgetComp)
	{
		return;
	}

	// Runs on every machine against that machine's own player (the host on a listen server),
	// so each player only sees the bars of enemies near them. Nothing here is replicated.
	const APlayerController* LocalPC = GEngine->GetFirstLocalPlayerController(GetWorld());
	const APawn* LocalPawn = LocalPC ? LocalPC->GetPawn() : nullptr;

	bool bShowBar = LocalPawn && FVector::DistSquared(LocalPawn->GetActorLocation(), GetActorLocation()) <= FMath::Square(MaxHealthBarDistance);

	// Only trace once in range. WorldStatic only, so other enemies and players don't hide the bar.
	if(bShowBar)
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(HealthBarSight), false);
		Params.AddIgnoredActor(this);
		Params.AddIgnoredActor(LocalPawn);

		bShowBar = !GetWorld()->LineTraceTestByObjectType(LocalPawn->GetPawnViewLocation(), HealthBarWidgetComp->GetComponentLocation(), FCollisionObjectQueryParams(ECC_WorldStatic), Params);
	}

	if(HealthBarWidgetComp->IsVisible() != bShowBar)
	{
		HealthBarWidgetComp->SetVisibility(bShowBar);
	}
}

void AEnemyRangedCharacter::OnRep_RangedEnemyCurrentHealth()
{
	// UE_LOG(LogTemp, Warning, TEXT("[CLIENT] RangedEnemyCurrentHealth =  %s health Updated: %.1f"), *GetName(), RangedEnemyCurrentHealth);

	// HandleHealthChanged only runs on the server, so clients refresh their bar here
	if(UEnemyHealthBarWidget* HealthWidget = Cast<UEnemyHealthBarWidget>(HealthBarWidgetComp->GetUserWidgetObject()))
	{
		HealthWidget->UpdateHealthBar(RangedEnemyCurrentHealth, MaxHealth);
	}

	//TODO:
	//1. Hit Reaction (Knockback, hit reaction)
}

void AEnemyRangedCharacter::OnRep_MaxHealth()
{
	// UE_LOG(LogTemp, Warning, TEXT("[CLIENT] MaxHealth = %s health Updated: %.1f"), *GetName(), MaxHealth);
}

void AEnemyRangedCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AEnemyRangedCharacter, RangedEnemyCurrentHealth);
	DOREPLIFETIME(AEnemyRangedCharacter, bPoolActive);
	DOREPLIFETIME(AEnemyRangedCharacter, MaxHealth);
}

//End Damage Taking Section

//Start Enemy Ranged Object Pooling
void AEnemyRangedCharacter::ApplyPoolState()
{
	SetActorHiddenInGame(!bPoolActive);
	SetActorEnableCollision(bPoolActive);
	SetActorTickEnabled(bPoolActive);

	UCharacterMovementComponent* Movement = GetCharacterMovement();

	if(bPoolActive)
	{
		Movement->StopMovementImmediately();
		Movement->SetMovementMode(MOVE_Flying);
	}
	else
	{
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}
}

void AEnemyRangedCharacter::ActivateFromPool(const FVector& SpawnLocation, const FRotator& SpawnRotation, const UEnemyAIStats* DifficultyStats, float RuntimeCoefficient)
{
	if(!HasAuthority())
	{
		return;
	}

	// Get health based off of damage coefficient.
	ApplyDifficulty(DifficultyStats, RuntimeCoefficient);

	SetActorLocationAndRotation(SpawnLocation, SpawnRotation, false, nullptr, ETeleportType::TeleportPhysics);

	ResetBasicCast();

	bPoolActive = true;

	ApplyPoolState();

	UCharacterMovementComponent* Movement = GetCharacterMovement();

	Movement->StopMovementImmediately();
	Movement->SetMovementMode(MOVE_Flying);

	if(AEnemyRangedAIController* EC = Cast<AEnemyRangedAIController>(GetController()))
	{
		EC->ResumeFromPooling();
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[SERVER] %s has no valid controller to resume from pooling."), *GetNameSafe(this));
	}
	
	ForceNetUpdate();
}

void AEnemyRangedCharacter::DeactivateForPool()
{
	if(!HasAuthority())
	{
		return;
	}
	
	bPoolActive = false;

	StatusEffectComponent->ClearAllStatusEffects();

	ResetBasicCast();

	GetCharacterMovement()->StopMovementImmediately();

	if(AEnemyRangedAIController* EnemyController = Cast<AEnemyRangedAIController>(GetController()))
	{
		EnemyController->PauseForPooling();
	}

	ApplyPoolState();
	ForceNetUpdate();
}

void AEnemyRangedCharacter::OnRep_PoolActive()
{
	ApplyPoolState();
}
//End Enemy Object Pooling

void AEnemyRangedCharacter::ApplyDifficulty(const UEnemyAIStats* DifficultyStats, float RuntimeCoefficient)
{
	if(!DifficultyStats)
	{
		UE_LOG(LogTemp, Error, TEXT("[DIFFICULTY ERROR]: %s received NULL DifficultyStats! RuntimeCoefficient = %.3f"), *GetName(), RuntimeCoefficient);

		MaxHealth = RangedEnemyBaseHealth;
		RangedEnemyCurrentHealth = MaxHealth;
		InitHealthAttributes(MaxHealth);
		Damage = BaseDamage;
		GetCharacterMovement()->MaxFlySpeed = BaseFlySpeed;

		return;
	}

	const float HealthScaling = FMath::Pow(RuntimeCoefficient, 1.0f);
	const float DamageScaling = FMath::Pow(RuntimeCoefficient, 0.6f);

	const float currentHealthCoefficient = DifficultyStats->GetEnemyHealthCoefficient() * HealthScaling;
	const float currentDamageCoefficient = DifficultyStats->GetEnemyDamageCoefficient() * DamageScaling;

	//speed only scales with difficulty, not runtime growth
	GetCharacterMovement()->MaxFlySpeed = BaseFlySpeed * DifficultyStats->GetEnemySpeedCoefficient();

	MaxHealth = RangedEnemyBaseHealth * currentHealthCoefficient;
	RangedEnemyCurrentHealth = MaxHealth;
	InitHealthAttributes(MaxHealth);
	Damage = BaseDamage * currentDamageCoefficient;
	
	if(UEnemyHealthBarWidget* HealthWidget = Cast<UEnemyHealthBarWidget>(HealthBarWidgetComp->GetUserWidgetObject()))
	{
		HealthWidget->UpdateHealthBar(RangedEnemyCurrentHealth, MaxHealth);
	}

	UE_LOG(LogTemp, Warning, TEXT("[RANGED ENEMY] Spawning new enemy from pool = %s."), *GetNameSafe(this));
	UE_LOG(LogTemp, Warning, TEXT("[RANGED ENEMY] Spawning Enemy health set to = %f."), MaxHealth);

	// UE_LOG(LogTemp, Warning, TEXT("[DIFFICULTY] %s | RuntimeCoefficient: %.3f | HealthScale: %.3f | DamageScale: %.3f"),*GetName(), RuntimeCoefficient, HealthScaling, DamageScaling);
	// UE_LOG(LogTemp, Warning, TEXT("[ENEMY RANGED SCALING] CurrentHealthCoefficient = %f, CurrentDamageCoefficient = %f."), currentHealthCoefficient, currentDamageCoefficient);
	// UE_LOG(LogTemp, Warning, TEXT("[ENEMY RANGED SCALING] CurrentHealth = %f, CurrentDamage = %f."), RangedEnemyCurrentHealth, Damage);
}
//RANGED ENEMY ATTACK START

//Start Attack
void AEnemyRangedCharacter::PerformCast(AActor* Target)
{
	if(!HasAuthority())
	{
		return;
	}

	if(!IsValid(Target))
	{
		return;
	}

	const float DistanceSquared = FVector::DistSquared2D(GetActorLocation(), Target->GetActorLocation());

	if(DistanceSquared > FMath::Square(GetCastExitDistance()))
	{
		return;
	}

	const FVector CastOrigin = GetActorLocation() + FVector(0.0f, 0.0f, 50.0f);
	const FVector AimPoint = Target->GetActorLocation() + FVector(0.0f, 0.0f, 50.0f);
	const FVector AttackDirection = (AimPoint - CastOrigin).GetSafeNormal();

	AEnemyRangedProjectile* Projectile = GetPooledProjectile();
	if(!Projectile)
	{
		UE_LOG(LogTemp, Warning, TEXT("[RANGED ENEMY ATTACK] %s has no projectile class."), *GetName());
		return;
	}

	//fires where the target is now, a moving player can dodge it
	const FVector Start = CastOrigin + (AttackDirection * ProjectileStartDistance);
	Projectile->LaunchProjectile(Start, AttackDirection, ProjectileMaxRange);
}

void AEnemyRangedCharacter::ProjectileHit(AActor* HitActor)
{
	if(!HasAuthority() || !IsValid(HitActor))
	{
		return;
	}

	//UE_LOG(LogTemp, Warning, TEXT("[RANGED ENEMY ATTACK] %s hit %s for %.1f damage."), *GetName(), *HitActor->GetName(), Damage);
	UGameplayStatics::ApplyDamage(HitActor, Damage, GetController(), this, UDamageType::StaticClass());
}

void AEnemyRangedCharacter::FillProjectilePool()
{
	if(!ProjectileClass)
	{
		return;
	}

	for(int32 Index = 0; Index < ProjectilePoolSize; Index++)
	{
		SpawnPooledProjectile();
	}
}

AEnemyRangedProjectile* AEnemyRangedCharacter::GetPooledProjectile()
{
	for(AEnemyRangedProjectile* Projectile : ProjectilePool)
	{
		if(IsValid(Projectile) && !Projectile->IsInUse())
		{
			return Projectile;
		}
	}

	//all of them are flying, grow the pool
	return SpawnPooledProjectile();
}

AEnemyRangedProjectile* AEnemyRangedCharacter::SpawnPooledProjectile()
{
	if(!ProjectileClass)
	{
		return nullptr;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.Instigator = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AEnemyRangedProjectile* Projectile = GetWorld()->SpawnActor<AEnemyRangedProjectile>(ProjectileClass, GetActorLocation(), FRotator::ZeroRotator, SpawnParams);
	if(Projectile)
	{
		ProjectilePool.Add(Projectile);
	}

	return Projectile;
}

void AEnemyRangedCharacter::DrawCastTelegraph()
{
	if(!bTelegraphActive)
	{
		return;
	}

	AActor* Target = TelegraphTarget.Get();

	if(!IsValid(Target))
	{
		GetWorldTimerManager().ClearTimer(TelegraphTimerHandle);

		bTelegraphActive = false;
		TelegraphTarget.Reset();
		return;
	}

	const FVector Start = GetActorLocation() + FVector(0.0f, 0.0f, 50.0f);
	const FVector End = Target->GetActorLocation() + FVector(0.0f, 0.0f, 50.0f);

	const float Elapsed = GetWorld()->GetTimeSeconds() - TelegraphStartTime;

	const float Alpha = FMath::Clamp(Elapsed / CastingTime, 0.0f, 1.0f);

	const float LineThickness = FMath::Lerp(2.0f, 10.0f, Alpha);
	const float SphereRadius = FMath::Lerp(10.0f, 30.0f, Alpha);

	DrawDebugLine(GetWorld(), Start, End, FColor::Yellow, false, TelegraphUpdateInterval * 1.5f, 0, LineThickness);

	DrawDebugSphere(GetWorld(), End, SphereRadius, 16, FColor::Yellow, false, TelegraphUpdateInterval * 1.5f);
}

void AEnemyRangedCharacter::MulticastStartCastTelegraphVFX_Implementation(AActor* Target)
{
	if(!IsValid(Target))
	{
		return;
	}

	TelegraphTarget = Target;
	bTelegraphActive = true;

	TelegraphStartTime = GetWorld()->GetTimeSeconds();

	GetWorldTimerManager().ClearTimer(TelegraphTimerHandle);
	GetWorldTimerManager().SetTimer(TelegraphTimerHandle, this, &AEnemyRangedCharacter::DrawCastTelegraph, TelegraphUpdateInterval, true);
}

void AEnemyRangedCharacter::MulticastStopCastTelegraphVFX_Implementation()
{
	bTelegraphActive = false;

	GetWorldTimerManager().ClearTimer(TelegraphTimerHandle);

	TelegraphTarget.Reset();
}

void AEnemyRangedCharacter::ResetCastCooldown()
{
	bCanCast = true;
}

void AEnemyRangedCharacter::TryCast(AActor* Target)
{
	if(!HasAuthority())
	{
		return;
	}

	if(!bPoolActive)
	{
		return;
	}

	if(!bCanCast)
	{
		return;
	}

	if(!IsValid(Target))
	{
		return;
	}

	const float DistanceSquared = FVector::DistSquared2D(GetActorLocation(), Target->GetActorLocation());

	if(DistanceSquared > FMath::Square(GetCastExitDistance()))
	{
		return;
	}

	BeginCast(Target);
}

void AEnemyRangedCharacter::BeginCast(AActor* Target)
{
	if(!HasAuthority() || !IsValid(Target))
	{
		return;
	}

	
	bCanCast = false;
	bIsCasting = true;
	
	CastingTarget = Target;
	
	MulticastStartCastTelegraphVFX(Target);

	GetWorldTimerManager().SetTimer(RangedCastingTimerHandle, this, &AEnemyRangedCharacter::CompleteCast, CastingTime, false);
}

void AEnemyRangedCharacter::CompleteCast()
{
	if(!HasAuthority())
	{
		return;
	}

	bIsCasting = false;

	AActor* Target = CastingTarget.Get();

	if(!IsValid(Target))
	{
		CancelCast();
		return;
	}

	const float DistanceSquared = FVector::DistSquared2D(GetActorLocation(), Target->GetActorLocation());

	if(DistanceSquared > FMath::Square(GetCastExitDistance()))
	{
		CancelCast();
		return;
	}

	MulticastStopCastTelegraphVFX();

	PerformCast(Target);
	CastingTarget.Reset();

	GetWorldTimerManager().SetTimer(RangedCastCooldownTimerHandle, this, &AEnemyRangedCharacter::ResetCastCooldown, CastingCooldown, false);
}

void AEnemyRangedCharacter::CancelCast()
{
	if(!HasAuthority())
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(RangedCastingTimerHandle);

	MulticastStopCastTelegraphVFX();
	CastingTarget.Reset();

	bIsCasting = false;
	bCanCast = true;
}

void AEnemyRangedCharacter::ResetBasicCast()
{
	GetWorldTimerManager().ClearTimer(RangedCastCooldownTimerHandle);
	GetWorldTimerManager().ClearTimer(RangedCastingTimerHandle);
	GetWorldTimerManager().ClearTimer(TelegraphTimerHandle);

	if(HasAuthority())
	{
		MulticastStopCastTelegraphVFX();
	}

	CastingTarget.Reset();
	TelegraphTarget.Reset();

	bIsCasting = false;
	bCanCast = true;
	bTelegraphActive = false;
}
//End Enemy Ranged Attack