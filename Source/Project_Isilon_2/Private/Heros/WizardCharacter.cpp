// Fill out your copyright notice in the Description page of Project Settings.


#include "Heros/WizardCharacter.h"

#include "GameFramework/SpringArmComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Camera/CameraComponent.h"
#include "Game/InteractableActor.h"
#include "Heros/WizardChaosBolt.h"
#include "Heros/WizardMeteor.h"
#include "Data/GameplayTags.h"
#include "Data/CollisionChannels.h"
#include "Libraries/GameplayAbilitySystemLibrary.h"
#include "Interfaces/EnemyInterface.h"
#include "Enemies/EnemyAIController.h"
#include "AbilitySystem/TagAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"

#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Components/InputComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Character.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedInputComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/OverlapResult.h"
#include "Net/UnrealNetwork.h"
#include "InputActionValue.h"
#include "AIController.h"
#include "Engine/World.h"
#include "TimerManager.h"

#include "Blueprint/UserWidget.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "NiagaraComponent.h"
#include "Sound/SoundBase.h"
#include "DrawDebugHelpers.h"
#include "Math/ColorList.h"

// Sets default values
AWizardCharacter::AWizardCharacter()
{
 	bReplicates = true;
	SetReplicateMovement(true);

	ElementalBasicAttackDamageTypes.AddTag(GameplayTags::Combat::DamageTypes::Lightning);
	ElementalBasicAttackDamageTypes.AddTag(GameplayTags::Combat::DamageTypes::Fire);
	ElementalBasicAttackDamageTypes.AddTag(GameplayTags::Combat::DamageTypes::Frost);
	ElementalBasicAttackDamageTypes.AddTag(GameplayTags::Combat::DamageTypes::Celestial);

	MeteorDamageTypes.AddTag(GameplayTags::Combat::DamageTypes::Lightning);
	MeteorDamageTypes.AddTag(GameplayTags::Combat::DamageTypes::Fire);
	MeteorDamageTypes.AddTag(GameplayTags::Combat::DamageTypes::Frost);
	MeteorDamageTypes.AddTag(GameplayTags::Combat::DamageTypes::Celestial);

	//plain bolt for every element until Blueprint children are plugged in
	LightningChaosBoltClass = AWizardChaosBolt::StaticClass();
	FireChaosBoltClass = AWizardChaosBolt::StaticClass();
	FrostChaosBoltClass = AWizardChaosBolt::StaticClass();
	CelestialChaosBoltClass = AWizardChaosBolt::StaticClass();

	//plain meteor until a Blueprint child is plugged in
	MeteorClass = AWizardMeteor::StaticClass();

	//spring arm
	cameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	cameraBoom->SetupAttachment(RootComponent);
	cameraBoom->TargetArmLength = 400.0f;
	cameraBoom->bUsePawnControlRotation = true;
	
	//follow camera
	followCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	followCamera->SetupAttachment(cameraBoom, USpringArmComponent::SocketName);
	followCamera->bUsePawnControlRotation = false;
	
	//Interaction
	InteractionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionSphere"));
	InteractionSphere->SetupAttachment(RootComponent);
	InteractionSphere->SetSphereRadius(200.0f);
	InteractionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionSphere->SetCollisionResponseToAllChannels(ECollisionResponse::ECR_Ignore);
	InteractionSphere->SetCollisionResponseToChannel(ECC_WorldDynamic, ECollisionResponse::ECR_Overlap);

 	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = true; //rotate with the mouse
	bUseControllerRotationRoll = false;

	//char movement
	UCharacterMovementComponent* charMoveComp = GetCharacterMovement();
	charMoveComp->bOrientRotationToMovement = true;
	charMoveComp->RotationRate = FRotator(0.0f, 750.0f, 0.0f);
	charMoveComp->MaxWalkSpeed = 500.f; //faster gameplay??
	charMoveComp->MinAnalogWalkSpeed = 20.f;
	charMoveComp->MaxAcceleration = 4000.0f;
	charMoveComp->BrakingDecelerationWalking = 4000.0f;
	charMoveComp->BrakingFrictionFactor = 2.0f;

	//Jump
	charMoveComp->JumpZVelocity = 500.0f;
	charMoveComp->GravityScale = 1.50f;
	JumpMaxCount = 2;

	//Rotation
	charMoveComp->RotationRate = FRotator(0.0f, 500.0f, 0.0f);
}

// Called when the game starts or when spawned
void AWizardCharacter::BeginPlay()
{
	Super::BeginPlay();
	
	InteractionSphere->OnComponentBeginOverlap.AddDynamic(this, &AWizardCharacter::OnInteractionSphereBeginOverlap);
	InteractionSphere->OnComponentEndOverlap.AddDynamic(this, &AWizardCharacter::OnInteractionSphereEndOverlap);

	//Blueprint can change WalkSpeed, start at that instead of the constructor's value
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;

	if(HasAuthority())
	{
		FillChaosBoltPool();
		FillMeteorPool();
	}
}

void AWizardCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	//don't leave enemies frozen/slowed forever if the wizard goes away
	if(HasAuthority())
	{
		ClearConeExplosionEffects();

		for(AWizardChaosBolt* ChaosBolt : ChaosBoltPool)
		{
			if(IsValid(ChaosBolt))
			{
				ChaosBolt->Destroy();
			}
		}
		ChaosBoltPool.Empty();

		for(AWizardMeteor* Meteor : MeteorPool)
		{
			if(IsValid(Meteor))
			{
				Meteor->Destroy();
			}
		}
		MeteorPool.Empty();
	}

	Super::EndPlay(EndPlayReason);
}

// Called every frame
void AWizardCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	FVector Velocity = GetVelocity();
	const float HorizontalSpeed = FVector(Velocity.X, Velocity.Y, 0.0f).Size();

	if(HorizontalSpeed > 5.0f)
	{
		bUseControllerRotationYaw = true;
	}
	else
	{
		bUseControllerRotationYaw = false;
	}
}

// Called to bind functionality to input
void AWizardCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (UEnhancedInputComponent* EnhancedInputComponent = CastChecked<UEnhancedInputComponent>(PlayerInputComponent))
	{
		EnhancedInputComponent->BindAction(IA_Move, ETriggerEvent::Triggered, this, &AWizardCharacter::Move);
		EnhancedInputComponent->BindAction(IA_Move, ETriggerEvent::Completed, this, &AWizardCharacter::MoveCompleted);

		EnhancedInputComponent->BindAction(IA_Sprint, ETriggerEvent::Started, this, &AWizardCharacter::StartSprint);
		EnhancedInputComponent->BindAction(IA_Look, ETriggerEvent::Triggered, this, &AWizardCharacter::Look);
		EnhancedInputComponent->BindAction(IA_Jump, ETriggerEvent::Started, this, &AWizardCharacter::JumpPressed);
		EnhancedInputComponent->BindAction(IA_Jump, ETriggerEvent::Completed, this, &AWizardCharacter::StopJumping);
		EnhancedInputComponent->BindAction(IA_Interact, ETriggerEvent::Started, this, &AWizardCharacter::InteractWithObject);
		
		//Ability Implementation
		EnhancedInputComponent->BindAction(IA_Dash, ETriggerEvent::Started, this, &AWizardCharacter::DashPressed);
		EnhancedInputComponent->BindAction(IA_BasicAttack, ETriggerEvent::Triggered, this, &AWizardCharacter::BasicAttackPressed);
		EnhancedInputComponent->BindAction(IA_ControlledChaos, ETriggerEvent::Started, this, &AWizardCharacter::ControlledChaosBlastPressed);
		EnhancedInputComponent->BindAction(IA_Ultimate, ETriggerEvent::Started, this, &AWizardCharacter::MeteorShowerPressed);
	}
}

void AWizardCharacter::PawnClientRestart()
{
	Super::PawnClientRestart();

	APlayerController* playerController = Cast<APlayerController>(Controller);
	if (!playerController)
	{
		UE_LOG(LogTemp, Warning, TEXT("ERROR: PawnClientRestart PlayerController == null."));
		return;
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("Success: PawnClientRestart PlayerController is good."));
	}

	if (UEnhancedInputLocalPlayerSubsystem* subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(playerController->GetLocalPlayer()))
	{
		subsystem->AddMappingContext(DefaultMappingContext, 0);
		UE_LOG(LogTemp, Warning, TEXT("PawnClientRestart Enhanced Input Subsystem is good."));
	}

	if(!CrosshairWidgetClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("[CROSSHAIR] CrosshairWidgetClass == null."));
		return;
	}

	if(CrosshairWidget)
	{
		UE_LOG(LogTemp, Warning, TEXT("[CROSSHAIR] CrosshairWidget already exists."));
		return;
	}

	CrosshairWidget = CreateWidget<UUserWidget>(playerController, CrosshairWidgetClass);

	if(!CrosshairWidget)
	{
		UE_LOG(LogTemp, Warning, TEXT("[CROSSHAIR] CrosshairWidget failed."));
		return;
	}

	const bool bAdded = CrosshairWidget->AddToPlayerScreen();
}

void AWizardCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AWizardCharacter, CurrentHealth);
	DOREPLIFETIME_CONDITION(AWizardCharacter, bDashHidden, COND_SkipOwner);
}

void AWizardCharacter::Move(const FInputActionValue& val)
{
	if(!Controller)
	{
		return;
	}

	const FVector2D movementVec = val.Get<FVector2D>();

	const FRotator ControlRot = GetController()->GetControlRotation();
	const FRotator YawRotation(0.0f, ControlRot.Yaw, 0.0f);

	const FVector ForwardVec = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	const FVector RightVec = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

	AddMovementInput(ForwardVec, movementVec.Y);
	AddMovementInput(RightVec, movementVec.X);

	bMovingForward = movementVec.Y > 0.0f;

	//let go of W but still holding A/S/D
	if(bIsSprinting && !bMovingForward)
	{
		StopSprint();
	}
}

void AWizardCharacter::MoveCompleted(const FInputActionValue& val)
{
	//no movement keys held at all
	bMovingForward = false;
	StopSprint();
}

void AWizardCharacter::StartSprint()
{
	//Ctrl does nothing unless W is already held
	if(!bMovingForward || bIsSprinting)
	{
		return;
	}

	SetSprinting(true);
}

void AWizardCharacter::StopSprint()
{
	if(!bIsSprinting)
	{
		return;
	}

	SetSprinting(false);
}

void AWizardCharacter::SetSprinting(bool bNewSprinting)
{
	bIsSprinting = bNewSprinting;

	if(UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->MaxWalkSpeed = bIsSprinting ? SprintSpeed : WalkSpeed;
	}

	//server moves us too, it has to use the same speed or it keeps snapping us back
	if(!HasAuthority())
	{
		ServerSetSprinting(bNewSprinting);
	}
}

void AWizardCharacter::ServerSetSprinting_Implementation(bool bNewSprinting)
{
	SetSprinting(bNewSprinting);
}

void AWizardCharacter::Look(const FInputActionValue& val)
{
	const FVector2D value = val.Get<FVector2D>();

	AddControllerYawInput(value.X);
	AddControllerPitchInput(value.Y);
}

//BEGIN JUMP
void AWizardCharacter::JumpPressed()
{
	if (CanJump() && JumpTotals < JumpMaxCount)
	{
		JumpTotals++;
		Jump();
	}
}

bool AWizardCharacter::CanJumpInternal_Implementation() const
{
	return bCanJumpCooldown && Super::CanJumpInternal_Implementation();
}

void AWizardCharacter::OnJumped_Implementation()
{
	Super::OnJumped_Implementation();

	if(JumpTotals <= 1)
	{
		return;
	}

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if(!Movement)
	{
		return;
	}

	//Change directions when jumping
	FVector InputDirection = GetLastMovementInputVector();
	InputDirection.Z = 0.0f;

	if(InputDirection.IsNearlyZero())
	{
		//keep momentum since no directional input
		return;
	}

	InputDirection.Normalize();

	FVector HorizontalVelocity = Movement->Velocity;
	HorizontalVelocity.Z = 0.0f;

	const float CurrentHorizontalSpeed = HorizontalVelocity.Size();
	// const float CurrentHorizontalSpeed = Movement->MaxWalkSpeed;

	const FVector NewHorizontalVelocity = InputDirection * CurrentHorizontalSpeed;

	Movement->Velocity.X = NewHorizontalVelocity.X;
	Movement->Velocity.Y = NewHorizontalVelocity.Y;
}

void AWizardCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);

	GetWorldTimerManager().SetTimer(JumpCooldownTimerHandle, this, &AWizardCharacter::ResetJumpCooldown, JumpCooldownTime, false);
}

void AWizardCharacter::ResetJumpCooldown()
{
	JumpTotals = 0;
	bCanJumpCooldown = true;
}

//END JUMP

//START DASH
void AWizardCharacter::DashPressed()
{
	if(!bCanDash || bIsDashing || !followCamera)
	{
		return;
	}

	//aim anywhere the camera looks, up and down included
	const FVector DashDirection = followCamera->GetForwardVector().GetSafeNormal();

	bCanDash = false;
	GetWorldTimerManager().SetTimer(DashCooldownTimerHandle, this, &AWizardCharacter::ResetDashCooldown, DashCooldownTime, false);

	//dash right away on our own screen, the server runs the same dash
	StartDash(DashDirection);

	if(!HasAuthority())
	{
		ServerDash(DashDirection);
	}
}

void AWizardCharacter::ServerDash_Implementation(FVector_NetQuantizeNormal DashDirection)
{
	//small grace so client/server timer drift doesn't eat a dash
	const float Now = GetWorld()->GetTimeSeconds();
	if(bIsDashing || Now - LastServerDashTime < DashCooldownTime - 0.25f)
	{
		return;
	}

	StartDash(FVector(DashDirection).GetSafeNormal());
}

void AWizardCharacter::StartDash(const FVector& DashDirection)
{
	bIsDashing = true;

	const FVector StartLocation = GetActorLocation();

	if(HasAuthority())
	{
		LastServerDashTime = GetWorld()->GetTimeSeconds();
		bDashInvincible = true;
		bDashHidden = true;
		MulticastDashFX(StartLocation, true);
	}
	else
	{
		PlayDashFX(StartLocation, true);
	}

	SetDashHidden(true);
	EnterGhostMode();

	SetActorRotation(FRotator(0.0f, DashDirection.Rotation().Yaw, 0.0f));

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->SetMovementMode(MOVE_Flying);
	Movement->Velocity = DashDirection * DashStrength;

	GetWorldTimerManager().SetTimer(DashDurationTimerHandle, this, &AWizardCharacter::StopDash, DashDuration, false);
}

void AWizardCharacter::StopDash()
{
	GetWorldTimerManager().ClearTimer(DashDurationTimerHandle);

	ExitGhostMode();
	SetDashHidden(false);

	//falling lands right away if we're already on the floor
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->SetMovementMode(MOVE_Falling);
	Movement->Velocity = FVector::ZeroVector;

	bIsDashing = false;

	const FVector EndLocation = GetActorLocation();

	if(HasAuthority())
	{
		bDashInvincible = false;
		bDashHidden = false;
		MulticastDashFX(EndLocation, false);
	}
	else
	{
		PlayDashFX(EndLocation, false);
	}
}

void AWizardCharacter::ResetDashCooldown()
{
	bCanDash = true;
}

//pass through enemies, players and projectiles
void AWizardCharacter::EnterGhostMode()
{
	if(UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		PreviousPawnCollisionResponse = Capsule->GetCollisionResponseToChannel(ECC_Pawn);
		PreviousProjectileCollisionResponse = Capsule->GetCollisionResponseToChannel(ECC_Projectile);

		Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		Capsule->SetCollisionResponseToChannel(ECC_Projectile, ECR_Ignore);
	}
}

void AWizardCharacter::ExitGhostMode()
{
	if(UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionResponseToChannel(ECC_Pawn, PreviousPawnCollisionResponse);
		Capsule->SetCollisionResponseToChannel(ECC_Projectile, PreviousProjectileCollisionResponse);
	}
}

void AWizardCharacter::OnRep_DashHidden()
{
	SetDashHidden(bDashHidden);
}

void AWizardCharacter::SetDashHidden(bool bShouldHide)
{
	if(bShouldHide)
	{
		//already hidden, don't lose the list of what to show again
		if(!DashHiddenComponents.IsEmpty())
		{
			return;
		}

		//hide the mesh, attached effects and anything attached to us
		TArray<AActor*> ActorsToHide;
		GetAttachedActors(ActorsToHide, true, true);
		ActorsToHide.Add(this);

		for(AActor* Actor : ActorsToHide)
		{
			TInlineComponentArray<UPrimitiveComponent*> Primitives(Actor);
			for(UPrimitiveComponent* Primitive : Primitives)
			{
				if(Primitive && Primitive->GetVisibleFlag())
				{
					Primitive->SetVisibility(false);
					DashHiddenComponents.Add(Primitive);
				}
			}
		}
	}
	else
	{
		for(const TWeakObjectPtr<USceneComponent>& Component : DashHiddenComponents)
		{
			if(Component.IsValid())
			{
				Component->SetVisibility(true);
			}
		}
		DashHiddenComponents.Reset();
	}
}

void AWizardCharacter::MulticastDashFX_Implementation(FVector_NetQuantize Location, bool bStart)
{
	//owning client already played its own
	if(IsLocallyControlled() && !HasAuthority())
	{
		return;
	}

	PlayDashFX(Location, bStart);
}

void AWizardCharacter::PlayDashFX(const FVector& Location, bool bStart)
{
	if(GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	if(UNiagaraSystem* VFX = bStart ? DashStartVFX : DashEndVFX)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, VFX, Location, GetActorRotation());
	}

	if(USoundBase* Sound = bStart ? DashStartSound : DashEndSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Location);
	}

	if(bStart)
	{
		OnDashStart(Location);
	}
	else
	{
		OnDashEnd(Location);
	}
}
//END DASH

// START INTERACTION
void AWizardCharacter::InteractWithObject(const FInputActionValue& val)
{
	if(!NearbyInteractable)
	{
		return;
	}

	if(HasAuthority())
	{
		ServerInteract_Implementation(NearbyInteractable);
	}
	else
	{
		ServerInteract(NearbyInteractable);
	}
}

void AWizardCharacter::OnInteractionSphereBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if(!OtherActor || OtherActor == this)
	{
		return;
	}

	AInteractableActor* Interactable = Cast<AInteractableActor>(OtherActor);

	if(Interactable)
	{
		NearbyInteractable = Interactable;

		UE_LOG(LogTemp, Warning, TEXT("Inside range to press [E] to Interact with %s."), *Interactable->GetName());

		FSphereInteractionParams Params;
		
		Params.OverlappedComponent = OverlappedComponent;
		Params.OtherActor = OtherActor;
		Params.OtherComp = OtherComp;
		Params.OtherBodyIndex = OtherBodyIndex;
		Params.bFromSweep = bFromSweep;
		Params.SweepResult = SweepResult;
		
		HandleInteractionOverlap(Params);
		//ShowInteractionPrompt();
	}
}

void AWizardCharacter::OnInteractionSphereEndOverlap(UPrimitiveComponent *OverlappedComponent, AActor *OtherActor, UPrimitiveComponent *OtherComp, int32 OtherBodyIndex)
{
	if(OtherActor == NearbyInteractable)
	{
		NearbyInteractable = nullptr;

		UE_LOG(LogTemp, Warning, TEXT("Left interaction range."));

		//HideInteractionPrompt();
	}
}

void AWizardCharacter::HandleInteractionOverlap(const FSphereInteractionParams& Params)
{
	
}

void AWizardCharacter::ServerInteract_Implementation(AInteractableActor* Interactable)
{
	if(!Interactable)
	{
		return;
	}

	const float Distance = FVector::Dist(GetActorLocation(), Interactable->GetActorLocation());

	if(Distance > 250.0f)
	{
		return;
	}

	Interactable->Interact(this);
}
//END INTERACTION

// START DEFENSE
void AWizardCharacter::OnRep_CurrentHealth()
{
	UE_LOG(LogTemp, Warning, TEXT("[CLIENT] Player Character Current Health - Wizard = %s health Updated: %.1f"), *GetName(), CurrentHealth);	
}

float AWizardCharacter::TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if(!HasAuthority())
	{
		return 0.0f;
	}

	//invincible while dashing
	if(bDashInvincible)
	{
		return 0.0f;
	}

	// The base class applies this hit to the GAS Health attribute; HandleHealthChanged mirrors it back
	float ActualDamage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);

	return ActualDamage;
}

void AWizardCharacter::HandleHealthChanged(float OldHealth, float NewHealth)
{
	CurrentHealth = NewHealth;
	//UE_LOG(LogTemp, Warning, TEXT("[SERVER] %s took %.1f damage. Health: %.1f"), *GetName(), OldHealth - NewHealth, CurrentHealth);

	if(OldHealth > 0.0f && NewHealth <= 0.0f)
	{
		//die
	}
}

void AWizardCharacter::GetDefaultHealth(float& OutHealth, float& OutMaxHealth) const
{
	OutHealth = CurrentHealth;
	OutMaxHealth = MaxHealth;
}
// END DEFENSE

// Basic Attack Start
float AWizardCharacter::GetAttackSpeed() const
{
	float BonusAttackSpeed = 0.0f;

	if(const UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		BonusAttackSpeed = ASC->GetNumericAttribute(UTagAttributeSet::GetBonusAttackSpeedAttribute());
	}

	const float AttackSpeed = BaseAttackSpeed + (BonusAttackSpeed * AttackSpeedRatio);
	return FMath::Clamp(AttackSpeed, 0.1f, MaxAttackSpeed);
}

void AWizardCharacter::BasicAttackPressed()
{
	if(!bCanBasicAttack)
	{
		return;
	}

	if(HasAuthority())
	{
		PerformBasicAttack();
		return;
	}

	// bCanBasicAttack = false;
	// GetWorldTimerManager().SetTimer(BasicAttackCooldownTimerHandle, this, &AWizardCharacter::BasicAttackCompleted, BasicAttackSpeed, false);

	ServerBasicAttack();
}

void AWizardCharacter::ServerBasicAttack_Implementation()
{
	if(!bCanBasicAttack)
	{
		return;
	}

	PerformBasicAttack();
}

void AWizardCharacter::ApplyBasicAttackHit()
{
	const FRotator AimRotation = followCamera->GetComponentRotation();
	const FVector AttackDirection = AimRotation.Vector().GetSafeNormal();

	//DAMAGE TYPING FOR SPELLS
	UE_LOG(LogTemp, Warning, TEXT("[WIZARD] bElementSelected = %s"), (bElementSelected ? TEXT("TRUE") : TEXT("FALSE")));
	const FGameplayTag DamageType = bElementSelected //used in conjuction with right click
	?
	UGameplayAbilitySystemLibrary::GetSpecificTagFromContainer(ElementalBasicAttackDamageTypes, ControlledChaosBlastElementalDamageType)
	:
	UGameplayAbilitySystemLibrary::GetRandomTagFromContainer(ElementalBasicAttackDamageTypes);

	UE_LOG(LogTemp, Warning, TEXT("[WIZARD BASIC ATTACK] Damage Type = %s."), *DamageType.ToString());

	AWizardChaosBolt* ChaosBolt = GetPooledChaosBolt(DamageType);
	if(!ChaosBolt)
	{
		UE_LOG(LogTemp, Warning, TEXT("[WIZARD BASIC ATTACK] No Chaos Bolt class for %s."), *DamageType.ToString());
		return;
	}

	const FVector Start = GetActorLocation() + (AttackDirection * BasicAttackStartDistance);
	ChaosBolt->LaunchBolt(Start, AttackDirection, DamageType, GetElementColor(DamageType), BasicAttackEndDistance);
}

//For stuns or other cancellations in the future
void AWizardCharacter::CancelBasicAttackWindup()
{
	if(GetWorldTimerManager().IsTimerActive(BasicAttackWindupTimerHandle))
	{
		GetWorldTimerManager().ClearTimer(BasicAttackWindupTimerHandle);
		GetWorldTimerManager().ClearTimer(BasicAttackCooldownTimerHandle);
		bCanBasicAttack = true;
	}
}

void AWizardCharacter::PerformBasicAttack()
{
	if(!HasAuthority() || !bCanBasicAttack)
	{
		return;
	}

	bCanBasicAttack = false;

	const float AttackTime = OneSecond / GetAttackSpeed();
	const float WindupTime = AttackTime * WindupPercent;

	GetWorldTimerManager().SetTimer(BasicAttackWindupTimerHandle, this, &AWizardCharacter::ApplyBasicAttackHit, WindupTime, false);
	GetWorldTimerManager().SetTimer(BasicAttackCooldownTimerHandle, this, &AWizardCharacter::BasicAttackCompleted, AttackTime, false);
}

void AWizardCharacter::FillChaosBoltPool()
{
	//one set of bolts per class, elements sharing a class share bolts
	TSet<UClass*> BoltClasses;
	for(const FGameplayTag& DamageType : ElementalBasicAttackDamageTypes)
	{
		if(UClass* BoltClass = GetChaosBoltClass(DamageType))
		{
			BoltClasses.Add(BoltClass);
		}
	}

	for(UClass* BoltClass : BoltClasses)
	{
		for(int32 Index = 0; Index < ChaosBoltPoolSize; Index++)
		{
			SpawnPooledChaosBolt(BoltClass);
		}
	}
}

TSubclassOf<AWizardChaosBolt> AWizardCharacter::GetChaosBoltClass(const FGameplayTag& DamageType) const
{
	if(DamageType == GameplayTags::Combat::DamageTypes::Lightning)
	{
		return LightningChaosBoltClass;
	}
	if(DamageType == GameplayTags::Combat::DamageTypes::Fire)
	{
		return FireChaosBoltClass;
	}
	if(DamageType == GameplayTags::Combat::DamageTypes::Frost)
	{
		return FrostChaosBoltClass;
	}
	if(DamageType == GameplayTags::Combat::DamageTypes::Celestial)
	{
		return CelestialChaosBoltClass;
	}

	return nullptr;
}

AWizardChaosBolt* AWizardCharacter::GetPooledChaosBolt(const FGameplayTag& DamageType)
{
	const TSubclassOf<AWizardChaosBolt> BoltClass = GetChaosBoltClass(DamageType);
	if(!BoltClass)
	{
		return nullptr;
	}

	for(AWizardChaosBolt* ChaosBolt : ChaosBoltPool)
	{
		if(IsValid(ChaosBolt) && !ChaosBolt->IsInUse() && ChaosBolt->GetClass() == BoltClass)
		{
			return ChaosBolt;
		}
	}

	//all of them are flying, grow the pool
	return SpawnPooledChaosBolt(BoltClass);
}

AWizardChaosBolt* AWizardCharacter::SpawnPooledChaosBolt(TSubclassOf<AWizardChaosBolt> BoltClass)
{
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.Instigator = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AWizardChaosBolt* ChaosBolt = GetWorld()->SpawnActor<AWizardChaosBolt>(BoltClass, GetActorLocation(), FRotator::ZeroRotator, SpawnParams);
	if(ChaosBolt)
	{
		ChaosBoltPool.Add(ChaosBolt);
	}

	return ChaosBolt;
}

void AWizardCharacter::ChaosBoltExploded(const FVector& ImpactPoint, AActor* DirectHitActor, const FGameplayTag& DamageType)
{
	if(!HasAuthority())
	{
		return;
	}

	TSet<AActor*> HitEnemies;
	GetEnemiesInRadius(ImpactPoint, ChaosBoltExplosionRadius, HitEnemies);

	//whatever the bolt hit directly always takes the blast
	if(IsValid(DirectHitActor) && DirectHitActor->Implements<UEnemyInterface>() && IEnemyInterface::Execute_IsEnemyActive(DirectHitActor))
	{
		AActor* EnemyActor = IEnemyInterface::Execute_GetEnemyActor(DirectHitActor);
		if(IsValid(EnemyActor))
		{
			HitEnemies.Add(EnemyActor);
		}
	}

	for(AActor* EnemyActor : HitEnemies)
	{
		UE_LOG(LogTemp, Warning, TEXT("[SERVER] Basic Attack Hit: %s"), *EnemyActor->GetName());

		//this hero's stats, added flat on top of the base amount
		float DamageAmount = 0.0f;
		float SpellPower = 0.0f;
		float AttackPower = 0.0f;
		if(const UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
		{
			SpellPower = FMath::Max(ASC->GetNumericAttribute(UTagAttributeSet::GetSpellPowerAttribute()), 0.0f);
			AttackPower = FMath::Max(ASC->GetNumericAttribute(UTagAttributeSet::GetAttackPowerAttribute()), 0.0f);
		}

		//do this in base wizard
		if(DamageType == GameplayTags::Combat::DamageTypes::Celestial)
		{
			DamageAmount = (BasicAttackDamage * CelestialDamageMultiplicationStrength) + (SpellPower * DamageCoefficient);
			DealDamage(EnemyActor, DamageAmount, DamageType);
		}
		else
		{
			DamageAmount = BasicAttackDamage + (SpellPower * DamageCoefficient);
			DealDamage(EnemyActor, DamageAmount, DamageType);
		}

		//elemental stacks, once per enemy per bolt (damage might have killed it)
		if(IEnemyInterface::Execute_IsEnemyActive(EnemyActor))
		{
			ApplyElementalStacks(EnemyActor, DamageType);
		}
	}

	MulticastChaosBoltExplosionFX(ImpactPoint, GetElementColor(DamageType));
}

void AWizardCharacter::MulticastChaosBoltExplosionFX_Implementation(FVector Origin, FColor ElementColor)
{
	DrawDebugSphere(GetWorld(), Origin, ChaosBoltExplosionRadius, 16, ElementColor, false, 1.0f);
}

//resets basic attack cd
void AWizardCharacter::BasicAttackCompleted()
{
	bCanBasicAttack = true;
}

// Basic Attack End

// Start Controlled Chaos Attack

void AWizardCharacter::ControlledChaosBlastPressed()
{
	if(!followCamera)
	{
		return;
	}

	//aim anywhere the camera looks, up and down included
	const FVector AimDirection = followCamera->GetForwardVector().GetSafeNormal();

	if(HasAuthority())
	{
		ServerPerformControlledChaosBlast_Implementation(AimDirection);
	}
	else
	{
		ServerPerformControlledChaosBlast(AimDirection);
	}
}

void AWizardCharacter::ServerPerformControlledChaosBlast_Implementation(FVector_NetQuantizeNormal AimDirection)
{
	if(!bCanControlChaosBlast)
	{
		return;
	}
	
	//picking element
	if(!bElementSelected && bCurrentlySelecting)
	{
		ControlledChaosBlastElementalDamageType = CurrentElement;
		// UE_LOG(LogTemp, Warning, TEXT("[WIZARD] Currently selecting :%d."), ControlledChaosBlastElementalDamageType);
		
		//element has been chosen
		bCanControlChaosBlast = false;
		bElementSelected = true;
		bCurrentlySelecting = false;
		
		//explosion
		UE_LOG(LogTemp, Warning, TEXT("[WIZARD] Firing off explosion."));
		ConeExplosion(AimDirection);
	}

	//wheel
	if(!bElementSelected && !bCurrentlySelecting)
	{
		UE_LOG(LogTemp, Warning, TEXT("[WIZARD] Curently wheeling."));
		bCurrentlySelecting = true;
		SelectingElement();
	}
}

void AWizardCharacter::ConeExplosion(const FVector& AimDirection)
{
	if(!HasAuthority())
	{
		return;
	}

	GetWorldTimerManager().SetTimer(ResetControlledChaosCooldown, this, &AWizardCharacter::ResetControlledChaosBlastCompleted, ControlledChaosBlastCooldown, false);

	//same index lookup as basic attack (index is 1 based)
	const FGameplayTag DamageType = UGameplayAbilitySystemLibrary::GetSpecificTagFromContainer(ElementalBasicAttackDamageTypes, ControlledChaosBlastElementalDamageType);

	//cone points wherever the camera aimed, the wizard only turns to face it
	const FVector ConeDirection = AimDirection.GetSafeNormal();
	const FVector Origin = GetActorLocation();

	SetActorRotation(FRotator(0.0f, ConeDirection.Rotation().Yaw, 0.0f));

	//grab everything that could be inside the cone, then filter by inner circle / cone angle
	TSet<AActor*> NearbyEnemies;
	GetEnemiesInRadius(Origin, ControlledChaosBlastEndDistance, NearbyEnemies);

	for(AActor* EnemyActor : NearbyEnemies)
	{
		if(!IsInConeExplosion(Origin, ConeDirection, EnemyActor->GetActorLocation()))
		{
			continue;
		}

		UE_LOG(LogTemp, Warning, TEXT("[WIZARD CONE EXPLOSION] Hit %s"), *EnemyActor->GetName());

		float DamageAmount = 0.0f;
		float SpellPower = 0.0f;
		float AttackPower = 0.0f;
		if(const UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
		{
			SpellPower = FMath::Max(ASC->GetNumericAttribute(UTagAttributeSet::GetSpellPowerAttribute()), 0.0f);
			AttackPower = FMath::Max(ASC->GetNumericAttribute(UTagAttributeSet::GetAttackPowerAttribute()), 0.0f);
		}

		DamageAmount = ConeExplosionDamage + (SpellPower * DamageCoefficient);
		DealDamage(EnemyActor, DamageAmount, DamageType);
		ApplyConeExplosionEffect(EnemyActor, DamageType);
	}

	MulticastConeExplosionFX(Origin, ConeDirection, GetElementColor(DamageType));
}

// active enemies overlapping a sphere, shared by basic attack and cone explosion
void AWizardCharacter::GetEnemiesInRadius(const FVector& Origin, float Radius, TSet<AActor*>& OutEnemies) const
{
	TArray<FOverlapResult> OverlapResults;

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);

	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);

	const FCollisionShape ExplosionSphere = FCollisionShape::MakeSphere(Radius);
	GetWorld()->OverlapMultiByObjectType(OverlapResults, Origin, FQuat::Identity, ObjectParams, ExplosionSphere, QueryParams);

	for(const FOverlapResult& OverlapHits : OverlapResults)
	{
		AActor* HitActor = OverlapHits.GetActor();

		if(!IsValid(HitActor))
		{
			continue;
		}

		if(!HitActor->Implements<UEnemyInterface>())
		{
			continue;
		}

		if(!IEnemyInterface::Execute_IsEnemyActive(HitActor))
		{
			continue;
		}

		//enemies can have multiple components overlapping, the set keeps one each
		AActor* EnemyActor = IEnemyInterface::Execute_GetEnemyActor(HitActor);
		if(IsValid(EnemyActor))
		{
			OutEnemies.Add(EnemyActor);
		}
	}
}

FColor AWizardCharacter::GetElementColor(const FGameplayTag& DamageType)
{
	if(DamageType == GameplayTags::Combat::DamageTypes::Lightning)
	{
		return FColor(39, 224, 245);
	}
	if(DamageType == GameplayTags::Combat::DamageTypes::Fire)
	{
		return FColor(245, 87, 39);
	}
	if(DamageType == GameplayTags::Combat::DamageTypes::Frost)
	{
		return FColor(61, 169, 253);
	}
	if(DamageType == GameplayTags::Combat::DamageTypes::Celestial)
	{
		return FColor(140, 71, 67);
	}
	return FColor::White;
}

bool AWizardCharacter::IsInConeExplosion(const FVector& Origin, const FVector& ConeDirection, const FVector& EnemyLocation) const
{
	//full 3D so the cone can point up, down or anywhere in between
	const FVector ToEnemy = EnemyLocation - Origin;

	const float DistanceSquared = ToEnemy.SizeSquared();

	//inner sphere where the cone starts
	if(DistanceSquared <= FMath::Square(ConeExplosionInnerRadius))
	{
		return true;
	}

	if(DistanceSquared > FMath::Square(ControlledChaosBlastEndDistance))
	{
		return false;
	}

	//cone: angle between aim and enemy must be within half the cone width
	const float HalfAngleCos = FMath::Cos(FMath::DegreesToRadians(ConeExplosionAngle * 0.5f));
	const float Dot = FVector::DotProduct(ConeDirection.GetSafeNormal(), ToEnemy.GetSafeNormal());

	return Dot >= HalfAngleCos;
}

void AWizardCharacter::ApplyConeExplosionEffect(AActor* EnemyActor, const FGameplayTag& DamageType)
{
	if(DamageType == GameplayTags::Combat::DamageTypes::Celestial)
	{
		ConeExplosionCelestialDamage(EnemyActor);
		return;
	}

	ApplyElementalStacks(EnemyActor, DamageType);
}

// shared by basic attack and cone explosion
void AWizardCharacter::ApplyElementalStacks(AActor* EnemyActor, const FGameplayTag& DamageType)
{
	if(DamageType == GameplayTags::Combat::DamageTypes::Frost)
	{
		ApplyChill(Cast<ACharacter>(EnemyActor));
	}
	else if(DamageType == GameplayTags::Combat::DamageTypes::Lightning)
	{
		ApplyShock(Cast<ACharacter>(EnemyActor));
	}
	else if(DamageType == GameplayTags::Combat::DamageTypes::Fire)
	{
		ApplyBurn(EnemyActor);
	}
}

// Lightning - stacks, on max stacks deal damage and stun
void AWizardCharacter::ApplyShock(ACharacter* EnemyCharacter)
{
	if(!IsValid(EnemyCharacter))
	{
		return;
	}

	//no building stacks while already stunned
	if(StunnedEnemies.Contains(EnemyCharacter))
	{
		return;
	}

	FWizardShockData& ShockData = ShockedEnemies.FindOrAdd(EnemyCharacter);
	ShockData.Stacks++;

	UE_LOG(LogTemp, Warning, TEXT("[WIZARD LIGHTNING] %s stacks = %d"), *EnemyCharacter->GetName(), ShockData.Stacks);

	if(ShockData.Stacks >= MaxLightningStacks)
	{
		GetWorldTimerManager().ClearTimer(ShockData.StackTimerHandle);
		ShockedEnemies.Remove(EnemyCharacter);

		float DamageAmount = 0.0f;
		float SpellPower = 0.0f;
		float AttackPower = 0.0f;
		if(const UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
		{
			SpellPower = FMath::Max(ASC->GetNumericAttribute(UTagAttributeSet::GetSpellPowerAttribute()), 0.0f);
			AttackPower = FMath::Max(ASC->GetNumericAttribute(UTagAttributeSet::GetAttackPowerAttribute()), 0.0f);
		}

		DamageAmount = LightningOverloadDamage + (SpellPower * DamageCoefficient);
		DealDamage(EnemyCharacter, DamageAmount, GameplayTags::Combat::DamageTypes::Lightning);

		//overload damage might have killed it
		if(IEnemyInterface::Execute_IsEnemyActive(EnemyCharacter))
		{
			StunEnemy(EnemyCharacter);
		}
		return;
	}

	//refresh stack duration
	const FTimerDelegate ExpireDelegate = FTimerDelegate::CreateUObject(this, &AWizardCharacter::ExpireShockStacks, TWeakObjectPtr<ACharacter>(EnemyCharacter));
	GetWorldTimerManager().SetTimer(ShockData.StackTimerHandle, ExpireDelegate, LightningStackDuration, false);
}

void AWizardCharacter::ExpireShockStacks(TWeakObjectPtr<ACharacter> EnemyCharacter)
{
	ShockedEnemies.Remove(EnemyCharacter);
}

void AWizardCharacter::StunEnemy(ACharacter* EnemyCharacter)
{
	FTimerHandle& StunHandle = StunnedEnemies.FindOrAdd(EnemyCharacter);

	if(AEnemyAIController* AIController = Cast<AEnemyAIController>(EnemyCharacter->GetController()))
	{
		AIController->SetCrowdControlActive(true);
	}

	if(UCharacterMovementComponent* Movement = EnemyCharacter->GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->DisableMovement();
	}

	const FTimerDelegate EndStunDelegate = FTimerDelegate::CreateUObject(this, &AWizardCharacter::EndStun, TWeakObjectPtr<ACharacter>(EnemyCharacter));
	GetWorldTimerManager().SetTimer(StunHandle, EndStunDelegate, StunDuration, false);
}

void AWizardCharacter::EndStun(TWeakObjectPtr<ACharacter> EnemyCharacter)
{
	StunnedEnemies.Remove(EnemyCharacter);

	if(!EnemyCharacter.IsValid())
	{
		return;
	}

	if(UCharacterMovementComponent* Movement = EnemyCharacter->GetCharacterMovement())
	{
		Movement->SetMovementMode(MOVE_Walking);
	}

	if(AEnemyAIController* AIController = Cast<AEnemyAIController>(EnemyCharacter->GetController()))
	{
		AIController->SetCrowdControlActive(false);
	}
}

// Frost - each stack slows more, on max stacks root
void AWizardCharacter::ApplyChill(ACharacter* EnemyCharacter)
{
	if(!IsValid(EnemyCharacter))
	{
		return;
	}

	//already rooted, its walk speed is 0 so don't start stacking off of that
	if(RootedEnemies.Contains(EnemyCharacter))
	{
		return;
	}

	UCharacterMovementComponent* Movement = EnemyCharacter->GetCharacterMovement();
	if(!Movement)
	{
		return;
	}

	//store the original speed on the first stack only
	FWizardChillData* ChillData = ChilledEnemies.Find(EnemyCharacter);
	if(!ChillData)
	{
		ChillData = &ChilledEnemies.Add(EnemyCharacter);
		ChillData->OriginalMaxWalkSpeed = Movement->MaxWalkSpeed;
	}

	ChillData->Stacks++;

	UE_LOG(LogTemp, Warning, TEXT("[WIZARD FROST] %s stacks = %d"), *EnemyCharacter->GetName(), ChillData->Stacks);

	if(ChillData->Stacks >= MaxFrostStacks)
	{
		const float OriginalSpeed = ChillData->OriginalMaxWalkSpeed;

		GetWorldTimerManager().ClearTimer(ChillData->StackTimerHandle);
		ChilledEnemies.Remove(EnemyCharacter);

		RootEnemy(EnemyCharacter, OriginalSpeed);
		return;
	}

	const float SlowPercent = FMath::Min(ChillData->Stacks * FrostSlowPerStack, FrostMaxSlow);
	Movement->MaxWalkSpeed = ChillData->OriginalMaxWalkSpeed * (1.0f - SlowPercent);

	//refresh stack duration
	const FTimerDelegate ExpireDelegate = FTimerDelegate::CreateUObject(this, &AWizardCharacter::ExpireChillStacks, TWeakObjectPtr<ACharacter>(EnemyCharacter));
	GetWorldTimerManager().SetTimer(ChillData->StackTimerHandle, ExpireDelegate, FrostStackDuration, false);
}

void AWizardCharacter::ExpireChillStacks(TWeakObjectPtr<ACharacter> EnemyCharacter)
{
	FWizardChillData ChillData;
	if(!ChilledEnemies.RemoveAndCopyValue(EnemyCharacter, ChillData))
	{
		return;
	}

	if(!EnemyCharacter.IsValid())
	{
		return;
	}

	if(UCharacterMovementComponent* Movement = EnemyCharacter->GetCharacterMovement())
	{
		Movement->MaxWalkSpeed = ChillData.OriginalMaxWalkSpeed;
	}
}

void AWizardCharacter::RootEnemy(ACharacter* EnemyCharacter, float OriginalMaxWalkSpeed)
{
	UE_LOG(LogTemp, Warning, TEXT("[WIZARD FROST] Rooted %s"), *EnemyCharacter->GetName());

	//root = can't move but can still attack if in range (stun stops both)
	if(UCharacterMovementComponent* Movement = EnemyCharacter->GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->MaxWalkSpeed = 0.0f;
	}

	FWizardRootData& RootData = RootedEnemies.FindOrAdd(EnemyCharacter);
	RootData.OriginalMaxWalkSpeed = OriginalMaxWalkSpeed;

	const FTimerDelegate EndRootDelegate = FTimerDelegate::CreateUObject(this, &AWizardCharacter::EndRoot, TWeakObjectPtr<ACharacter>(EnemyCharacter));
	GetWorldTimerManager().SetTimer(RootData.TimerHandle, EndRootDelegate, RootDuration, false);
}

void AWizardCharacter::EndRoot(TWeakObjectPtr<ACharacter> EnemyCharacter)
{
	FWizardRootData RootData;
	if(!RootedEnemies.RemoveAndCopyValue(EnemyCharacter, RootData))
	{
		return;
	}

	if(!EnemyCharacter.IsValid())
	{
		return;
	}

	if(UCharacterMovementComponent* Movement = EnemyCharacter->GetCharacterMovement())
	{
		Movement->MaxWalkSpeed = RootData.OriginalMaxWalkSpeed;
	}
}

// Fire - stacking burn
void AWizardCharacter::ApplyBurn(AActor* EnemyActor)
{
	if(!IsValid(EnemyActor))
	{
		return;
	}

	//every application adds a stack and refreshes the duration
	FWizardBurnData& BurnData = BurningEnemies.FindOrAdd(EnemyActor);
	BurnData.Stacks = FMath::Min(BurnData.Stacks + 1, MaxBurnStacks);
	BurnData.TicksRemaining = BurnTickCount;

	UE_LOG(LogTemp, Warning, TEXT("[WIZARD FIRE] %s stacks = %d"), *EnemyActor->GetName(), BurnData.Stacks);

	if(!GetWorldTimerManager().IsTimerActive(BurnData.TimerHandle))
	{
		const FTimerDelegate BurnDelegate = FTimerDelegate::CreateUObject(this, &AWizardCharacter::TickBurn, TWeakObjectPtr<AActor>(EnemyActor));
		GetWorldTimerManager().SetTimer(BurnData.TimerHandle, BurnDelegate, BurnTickInterval, true);
	}
}

void AWizardCharacter::TickBurn(TWeakObjectPtr<AActor> EnemyActor)
{
	FWizardBurnData* BurnData = BurningEnemies.Find(EnemyActor);
	if(!BurnData)
	{
		return;
	}

	//enemy died / went back to the pool
	const bool bEnemyActive = EnemyActor.IsValid()
		&& EnemyActor->Implements<UEnemyInterface>()
		&& IEnemyInterface::Execute_IsEnemyActive(EnemyActor.Get());

	//burn ran out, stacks are lost
	if(!bEnemyActive || BurnData->TicksRemaining <= 0)
	{
		GetWorldTimerManager().ClearTimer(BurnData->TimerHandle);
		BurningEnemies.Remove(EnemyActor);
		return;
	}

	float DamageAmount = 0.0f;
	float SpellPower = 0.0f;
	float AttackPower = 0.0f;
	if(const UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		SpellPower = FMath::Max(ASC->GetNumericAttribute(UTagAttributeSet::GetSpellPowerAttribute()), 0.0f);
		AttackPower = FMath::Max(ASC->GetNumericAttribute(UTagAttributeSet::GetAttackPowerAttribute()), 0.0f);
	}

	BurnData->TicksRemaining--;

	DamageAmount = BurnDamagePerStack * BurnData->Stacks + ((SpellPower * BurnSpellDamagePercentage) * DamageCoefficient);
	DealDamage(EnemyActor.Get(), DamageAmount, GameplayTags::Combat::DamageTypes::Fire);
}

// Celestial - Deal Multiplied Damage
void AWizardCharacter::ConeExplosionCelestialDamage(AActor* EnemyActor)
{
	UAbilitySystemComponent* EnemyASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(EnemyActor);
	if(!EnemyASC)
	{
		return;
	}

	const float Health = EnemyASC->GetNumericAttribute(UTagAttributeSet::GetHealthAttribute());
	const float EnemyMaxHealth = EnemyASC->GetNumericAttribute(UTagAttributeSet::GetMaxHealthAttribute());

	//already dead from the explosion damage
	if(Health <= 0.0f || EnemyMaxHealth <= 0.0f)
	{
		return;
	}

	//deals damage once again
	float DamageAmount = 0.0f;
	float SpellPower = 0.0f;
	float AttackPower = 0.0f;
	if(const UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		SpellPower = FMath::Max(ASC->GetNumericAttribute(UTagAttributeSet::GetSpellPowerAttribute()), 0.0f);
		AttackPower = FMath::Max(ASC->GetNumericAttribute(UTagAttributeSet::GetAttackPowerAttribute()), 0.0f);
	}

	DamageAmount = ConeExplosionDamage + (SpellPower * DamageCoefficient);
	DealDamage(EnemyActor, DamageAmount,GameplayTags::Combat::DamageTypes::Celestial);
}

void AWizardCharacter::ClearConeExplosionEffects()
{
	TArray<TWeakObjectPtr<ACharacter>> StunnedKeys;
	StunnedEnemies.GetKeys(StunnedKeys);
	for(const TWeakObjectPtr<ACharacter>& Enemy : StunnedKeys)
	{
		GetWorldTimerManager().ClearTimer(StunnedEnemies[Enemy]);
		EndStun(Enemy);
	}

	TArray<TWeakObjectPtr<ACharacter>> RootedKeys;
	RootedEnemies.GetKeys(RootedKeys);
	for(const TWeakObjectPtr<ACharacter>& Enemy : RootedKeys)
	{
		GetWorldTimerManager().ClearTimer(RootedEnemies[Enemy].TimerHandle);
		EndRoot(Enemy);
	}

	TArray<TWeakObjectPtr<ACharacter>> ChilledKeys;
	ChilledEnemies.GetKeys(ChilledKeys);
	for(const TWeakObjectPtr<ACharacter>& Enemy : ChilledKeys)
	{
		GetWorldTimerManager().ClearTimer(ChilledEnemies[Enemy].StackTimerHandle);
		ExpireChillStacks(Enemy);
	}

	for(TPair<TWeakObjectPtr<ACharacter>, FWizardShockData>& Shock : ShockedEnemies)
	{
		GetWorldTimerManager().ClearTimer(Shock.Value.StackTimerHandle);
	}
	ShockedEnemies.Empty();

	for(TPair<TWeakObjectPtr<AActor>, FWizardBurnData>& Burn : BurningEnemies)
	{
		GetWorldTimerManager().ClearTimer(Burn.Value.TimerHandle);
	}
	BurningEnemies.Empty();
}

void AWizardCharacter::MulticastConeExplosionFX_Implementation(FVector Origin, FVector ConeDirection, FColor ElementColor)
{
	DrawDebugSphere(GetWorld(), Origin, ConeExplosionInnerRadius, 16, FColor::Yellow, false, 1.0f, 0, 1.0f);

	//same half angle the hit check uses, so what you see is what gets hit
	const float HalfAngleRadians = FMath::DegreesToRadians(ConeExplosionAngle * 0.5f);
	DrawDebugCone(GetWorld(), Origin, ConeDirection, ControlledChaosBlastEndDistance, HalfAngleRadians, HalfAngleRadians, 16, ElementColor, false, 1.0f);
}

void AWizardCharacter::SelectingElement()
{
	if(bCurrentlySelecting)
	{
		if(CurrentElement > 3)
		{
			CurrentElement = 0;
		}
	
		UE_LOG(LogTemp, Warning, TEXT("[WIZARD] ELEMENT = %d."), CurrentElement);

		GetWorldTimerManager().SetTimer(ControlledChaosChooseElementTimerHandle, this, &AWizardCharacter::SelectingElement, ControlledChaosBlastNextElementTime, true);
		CurrentElement++;
	}
}

void AWizardCharacter::ResetControlledChaosBlastCompleted()
{
	bCanControlChaosBlast = true;
	
	bCurrentlySelecting = false;
	bElementSelected = false;

	GetWorldTimerManager().ClearTimer(ResetControlledChaosCooldown);
	GetWorldTimerManager().ClearTimer(ControlledChaosChooseElementTimerHandle);
}

// End Controlled Chaos Attack

// BEGIN ULTIMATE - METEOR SHOWER
void AWizardCharacter::MeteorShowerPressed()
{
	UE_LOG(LogTemp, Warning, TEXT("[METEOR SHOWER] Meteor Shower Started."));
	if(!bCanMeteorShower)
	{
		return;
	}

	if(HasAuthority())
	{
		ServerMeteorShower_Implementation();
	}
	else
	{
		ServerMeteorShower();
	}
}

void AWizardCharacter::ServerMeteorShower_Implementation()
{
	if(!bCanMeteorShower || bMeteorShowerActive)
	{
		return;
	}

	bCanMeteorShower = false;
	bMeteorShowerActive = true;
	MeteorTargetQueue.Reset();
	MeteorShowerFallYaw = FMath::FRandRange(0.0f, 360.0f);

	GetWorldTimerManager().SetTimer(MeteorShowerCooldownTimerHandle, this, &AWizardCharacter::ResetMeteorShowerCooldown, MeteorShowerCooldown, false);
	GetWorldTimerManager().SetTimer(MeteorShowerDurationTimerHandle, this, &AWizardCharacter::EndMeteorShower, MeteorShowerDuration, false);

	//first meteor right away, then one every interval
	GetWorldTimerManager().SetTimer(MeteorShowerSpawnTimerHandle, this, &AWizardCharacter::SpawnMeteor, MeteorSpawnInterval, true, 0.0f);

	MulticastMeteorShowerStateFX(true);
}

void AWizardCharacter::SpawnMeteor()
{
	if(!HasAuthority() || !bMeteorShowerActive)
	{
		return;
	}

	if(AActor* Enemy = PickNextMeteorTarget())
	{
		//nudge it a little so the meteors don't all land dead center
		const FVector2D Scatter = FMath::RandPointInCircle(MeteorTargetScatter);
		DropMeteor(Enemy->GetActorLocation() + FVector(Scatter.X, Scatter.Y, 0.0f), Enemy);
		return;
	}

	//nobody around, keep the show going on a random spot of ground in the circle
	FVector GroundLocation;
	if(PickMeteorGroundSpot(GroundLocation))
	{
		DropMeteor(GroundLocation, nullptr);
	}
}

AActor* AWizardCharacter::PickNextMeteorTarget()
{
	//the circle follows the wizard, so look around wherever we are right now
	TSet<AActor*> NearbyEnemies;
	GetEnemiesInRadius(GetActorLocation(), MeteorShowerRadius, NearbyEnemies);

	if(NearbyEnemies.Num() == 0)
	{
		return nullptr;
	}

	//everyone got a turn, start a new round in a random order
	if(MeteorTargetQueue.Num() == 0)
	{
		for(AActor* Enemy : NearbyEnemies)
		{
			MeteorTargetQueue.Add(Enemy);
		}

		for(int32 Index = MeteorTargetQueue.Num() - 1; Index > 0; Index--)
		{
			MeteorTargetQueue.Swap(Index, FMath::RandRange(0, Index));
		}
	}

	//skip anyone who died or walked out of the circle since the round started
	while(MeteorTargetQueue.Num() > 0)
	{
		AActor* Enemy = MeteorTargetQueue.Pop().Get();
		if(Enemy && NearbyEnemies.Contains(Enemy))
		{
			return Enemy;
		}
	}

	//whole round went stale, everyone left is new to the circle so start over with them
	return PickNextMeteorTarget();
}

void AWizardCharacter::DropMeteor(const FVector& ImpactLocation, AActor* Target)
{
	//random element per meteor
	const FGameplayTag DamageType = UGameplayAbilitySystemLibrary::GetRandomTagFromContainer(MeteorDamageTypes);

	AWizardMeteor* Meteor = MeteorFallTime > 0.0f ? GetPooledMeteor() : nullptr;
	if(!Meteor)
	{
		//no fall time (or nothing to show it with), land right away
		MeteorImpact(ImpactLocation, Target, DamageType);
		return;
	}

	//start up and off to the side so it comes in at an angle, all from roughly the same side so it reads as one shower
	//height * tan(angle) so around 30 - 50 degrees
	const float Yaw = MeteorShowerFallYaw + FMath::FRandRange(-MeteorFallYawVariance, MeteorFallYawVariance);
	const FVector SideDirection = FRotator(0.0f, Yaw, 0.0f).Vector();
	const float SideDistance = MeteorSpawnHeight * FMath::Tan(FMath::DegreesToRadians(MeteorFallAngle));
	const FVector SkyLocation = ImpactLocation + FVector::UpVector * MeteorSpawnHeight + SideDirection * SideDistance;
	Meteor->DropMeteor(SkyLocation, ImpactLocation, MeteorFallTime, Target, DamageType, GetElementColor(DamageType));
}

void AWizardCharacter::FillMeteorPool()
{
	for(int32 Index = 0; Index < MeteorPoolSize; Index++)
	{
		SpawnPooledMeteor();
	}
}

AWizardMeteor* AWizardCharacter::GetPooledMeteor()
{
	for(AWizardMeteor* Meteor : MeteorPool)
	{
		if(IsValid(Meteor) && !Meteor->IsInUse())
		{
			return Meteor;
		}
	}

	//pool ran dry, grow it instead of skipping a meteor
	return SpawnPooledMeteor();
}

AWizardMeteor* AWizardCharacter::SpawnPooledMeteor()
{
	if(!MeteorClass)
	{
		return nullptr;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.Instigator = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AWizardMeteor* Meteor = GetWorld()->SpawnActor<AWizardMeteor>(MeteorClass, GetActorLocation(), FRotator::ZeroRotator, SpawnParams);
	if(Meteor)
	{
		MeteorPool.Add(Meteor);
	}

	return Meteor;
}

bool AWizardCharacter::PickMeteorGroundSpot(FVector& OutImpactLocation) const
{
	const FVector Center = GetActorLocation();
	const FVector2D Offset = FMath::RandPointInCircle(MeteorShowerRadius);
	const FVector Column = Center + FVector(Offset.X, Offset.Y, 0.0f);

	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(WizardMeteorGround), false, this);

	FHitResult GroundHit;
	const FVector TraceStart = Column + FVector::UpVector * MeteorSpawnHeight;
	const FVector TraceEnd = Column - FVector::UpVector * MeteorSpawnHeight;
	if(!GetWorld()->LineTraceSingleByObjectType(GroundHit, TraceStart, TraceEnd, ObjectParams, Params))
	{
		return false;
	}

	OutImpactLocation = GroundHit.ImpactPoint;
	return true;
}

void AWizardCharacter::MeteorImpact(FVector ImpactLocation, TWeakObjectPtr<AActor> Target, FGameplayTag DamageType)
{
	if(!HasAuthority())
	{
		return;
	}

	//everyone caught in the blast, the set keeps it to one hit per enemy
	TSet<AActor*> HitEnemies;
	GetEnemiesInRadius(ImpactLocation, MeteorImpactRadius, HitEnemies);

	//the meteor is locked onto its enemy, so it always hits them even if they moved out of the blast while it was falling
	if(AActor* TargetActor = Target.Get())
	{
		if(TargetActor->Implements<UEnemyInterface>() && IEnemyInterface::Execute_IsEnemyActive(TargetActor))
		{
			HitEnemies.Add(TargetActor);
		}
	}

	float SpellPower = 0.0f;
	if(const UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		SpellPower = FMath::Max(ASC->GetNumericAttribute(UTagAttributeSet::GetSpellPowerAttribute()), 0.0f);
	}

	const float DamageAmount = MeteorDamage + ((SpellPower * MeteorDamageModifier) * DamageCoefficient);
	// const float DamageAmount = 1.0f;

	for(AActor* EnemyActor : HitEnemies)
	{
		DealDamage(EnemyActor, DamageAmount, DamageType);

		UE_LOG(LogTemp, Warning, TEXT("[WIZARD METEOR SHOWER] %s meteor hit %s"), *DamageType.ToString(), *EnemyActor->GetName());

		if(DamageType == GameplayTags::Combat::DamageTypes::Celestial)
		{
			//no stacks for Celestial, it hits a second time like Celestial Cone Explosion
			if(MeteorElementStacks > 0)
			{
				DealDamage(EnemyActor, DamageAmount, DamageType);
			}
		}
		else
		{
			for(int32 i = 0; i < MeteorElementStacks; i++)
			{
				ApplyElementalStacks(EnemyActor, DamageType);
			}
		}
	}

	MulticastMeteorImpactFX(ImpactLocation, GetElementColor(DamageType));
}

void AWizardCharacter::EndMeteorShower()
{
	if(!HasAuthority())
	{
		return;
	}

	UE_LOG(LogTemp, Warning, TEXT("[METEOR SHOWER] Meteor Shower Has Ended."));

	//meteors already in the air still land, no new ones start
	GetWorldTimerManager().ClearTimer(MeteorShowerSpawnTimerHandle);
	GetWorldTimerManager().ClearTimer(MeteorShowerDurationTimerHandle);

	bMeteorShowerActive = false;

	MulticastMeteorShowerStateFX(false);
}

void AWizardCharacter::ResetMeteorShowerCooldown()
{
	bCanMeteorShower = true;
}

void AWizardCharacter::MulticastMeteorShowerStateFX_Implementation(bool bStarted)
{
	if(bStarted)
	{
		OnMeteorShowerStarted(MeteorShowerDuration, MeteorShowerRadius);
	}
	else
	{
		OnMeteorShowerEnded();
	}
}

void AWizardCharacter::NotifyMeteorFalling(const FVector& SkyLocation, const FVector& ImpactLocation, float FallTime)
{
	//debug until the meteor has a mesh / VFX of its own
	DrawDebugCircle(GetWorld(), GetActorLocation(), MeteorShowerRadius, 48, FColor::Orange, false, MeteorSpawnInterval, 0, 3.0f, FVector(1.0f, 0.0f, 0.0f), FVector(0.0f, 1.0f, 0.0f), false);
	DrawDebugLine(GetWorld(), SkyLocation, ImpactLocation, FColor::Orange, false, FallTime, 0, 6.0f);

	OnMeteorFalling(SkyLocation, ImpactLocation, FallTime);
}

void AWizardCharacter::MulticastMeteorImpactFX_Implementation(FVector_NetQuantize ImpactLocation, FColor ElementColor)
{
	DrawDebugSphere(GetWorld(), ImpactLocation, MeteorImpactRadius, 16, ElementColor, false, 0.5f);

	if(GetNetMode() != NM_DedicatedServer)
	{
		if(MeteorImpactVFX)
		{
			UNiagaraComponent* ImpactVFX = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, MeteorImpactVFX, ImpactLocation);

			//auto destroy only kicks in once the system finishes, a looping one never does, so stop it ourselves
			if(ImpactVFX)
			{
				FTimerHandle VFXTimerHandle;
				const FTimerDelegate StopVFXDelegate = FTimerDelegate::CreateWeakLambda(ImpactVFX, [ImpactVFX]()
				{
					//lets the particles already out fade, then auto destroy cleans up the component
					ImpactVFX->Deactivate();
				});
				GetWorldTimerManager().SetTimer(VFXTimerHandle, StopVFXDelegate, MeteorImpactVFXLifetime, false);
			}
		}

		if(MeteorImpactSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, MeteorImpactSound, ImpactLocation);
		}
	}

	OnMeteorImpact(ImpactLocation);
}
// END ULTIMATE - METEOR SHOWER