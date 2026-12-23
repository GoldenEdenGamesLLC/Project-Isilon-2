// Fill out your copyright notice in the Description page of Project Settings.


#include "Heros/BarbarianCharacter.h"

#include "GameFramework/SpringArmComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Camera/CameraComponent.h"
#include "Game/InteractableActor.h"
#include "Heros/BarbarianChainsOfRageAxe.h"
#include "Data/GameplayTags.h"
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
#include "Sound/SoundBase.h"
#include "DrawDebugHelpers.h"
#include "Math/ColorList.h"

//ignores players and focuses on enemies when dashing
#define ECC_Enemy ECC_GameTraceChannel1

// Sets default values
ABarbarianCharacter::ABarbarianCharacter()
{
	bReplicates = true;
	SetReplicateMovement(true);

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
	charMoveComp->MaxWalkSpeed = 500.f;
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

	//plain axe until the Blueprint child is plugged in
	ChainsOfRageAxeClass = ABarbarianChainsOfRageAxe::StaticClass();
}

void ABarbarianCharacter::BeginPlay()
{
	Super::BeginPlay();

	InteractionSphere->OnComponentBeginOverlap.AddDynamic(this, &ABarbarianCharacter::OnInteractionSphereBeginOverlap);
	InteractionSphere->OnComponentEndOverlap.AddDynamic(this, &ABarbarianCharacter::OnInteractionSphereEndOverlap);

	if(HasAuthority())
	{
		SpawnChainsOfRageAxe();
	}
}

void ABarbarianCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if(HasAuthority() && IsValid(ChainsOfRageAxe))
	{
		ChainsOfRageAxe->Destroy();
		ChainsOfRageAxe = nullptr;
	}

	Super::EndPlay(EndPlayReason);
}

void ABarbarianCharacter::PawnClientRestart()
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

void ABarbarianCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	//If char has velocity, char follows mouse, else you can look around standing ~still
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

	if(bIsDashing)
	{
		HandleDashDamage();
	}
}

// Called to bind functionality to input
void ABarbarianCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (UEnhancedInputComponent* EnhancedInputComponent = CastChecked<UEnhancedInputComponent>(PlayerInputComponent))
	{
		EnhancedInputComponent->BindAction(IA_Move, ETriggerEvent::Triggered, this, &ABarbarianCharacter::Move);
		EnhancedInputComponent->BindAction(IA_Move, ETriggerEvent::Completed, this, &ABarbarianCharacter::MoveCompleted);

		EnhancedInputComponent->BindAction(IA_Sprint, ETriggerEvent::Started, this, &ABarbarianCharacter::StartSprint);
		EnhancedInputComponent->BindAction(IA_Look, ETriggerEvent::Triggered, this, &ABarbarianCharacter::Look);
		EnhancedInputComponent->BindAction(IA_Jump, ETriggerEvent::Started, this, &ABarbarianCharacter::JumpPressed);
		EnhancedInputComponent->BindAction(IA_Jump, ETriggerEvent::Completed, this, &ABarbarianCharacter::StopJumping);
		EnhancedInputComponent->BindAction(IA_Interact, ETriggerEvent::Started, this, &ABarbarianCharacter::InteractWithObject);
		
		//Ability Implementation
		EnhancedInputComponent->BindAction(IA_Dash, ETriggerEvent::Started, this, &ABarbarianCharacter::DashPressed);
		EnhancedInputComponent->BindAction(IA_BasicAttack, ETriggerEvent::Triggered, this, &ABarbarianCharacter::BasicAttackPressed);
		EnhancedInputComponent->BindAction(IA_Massacre, ETriggerEvent::Started, this, &ABarbarianCharacter::MassacrePressed);
		EnhancedInputComponent->BindAction(IA_Ultimate, ETriggerEvent::Started, this, &ABarbarianCharacter::ChainsOfRagePressed);
	}
}

void ABarbarianCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ABarbarianCharacter, CurrentHealth);
}

void ABarbarianCharacter::Move(const FInputActionValue& val)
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

void ABarbarianCharacter::MoveCompleted(const FInputActionValue& val)
{
	//no movement keys held at all
	bMovingForward = false;
	StopSprint();
}

void ABarbarianCharacter::StartSprint()
{
	//Ctrl does nothing unless W is already held
	if(!bMovingForward || bIsSprinting)
	{
		return;
	}

	SetSprinting(true);
}

void ABarbarianCharacter::StopSprint()
{
	if(!bIsSprinting)
	{
		return;
	}

	SetSprinting(false);
}

void ABarbarianCharacter::SetSprinting(bool bNewSprinting)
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

void ABarbarianCharacter::ServerSetSprinting_Implementation(bool bNewSprinting)
{
	SetSprinting(bNewSprinting);
}

void ABarbarianCharacter::Look(const FInputActionValue& val)
{
	const FVector2D value = val.Get<FVector2D>();

	AddControllerYawInput(value.X);
	AddControllerPitchInput(value.Y);
}

//BEGIN JUMP
void ABarbarianCharacter::JumpPressed()
{
	if (CanJump() && JumpTotals < JumpMaxCount)
	{
		JumpTotals++;
		Jump();
	}
}

bool ABarbarianCharacter::CanJumpInternal_Implementation() const
{
	return bCanJumpCooldown && Super::CanJumpInternal_Implementation();
}

void ABarbarianCharacter::OnJumped_Implementation()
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

void ABarbarianCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);

	GetWorldTimerManager().SetTimer(JumpCooldownTimerHandle, this, &ABarbarianCharacter::ResetJumpCooldown, JumpCooldownTime, false);
}

void ABarbarianCharacter::ResetJumpCooldown()
{
	JumpTotals = 0;
	bCanJumpCooldown = true;
}
//END JUMP

//START DASH
void ABarbarianCharacter::DashPressed()
{
	if(!bCanDash || !followCamera)
	{
		return;
	}

	FVector DashDirection = followCamera->GetForwardVector();
	DashDirection.Normalize();
	bCanDash = false;
	bIsDashing = true;

	EnterGhostMode();
	if(!HasAuthority())
	{
		ServerEnterGhostMode();
	}

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	
	bDashStartedOnGround = Movement->IsMovingOnGround();
	//UE_LOG(LogTemp, Warning, TEXT("bDashStartedOnGrounnd = %s"), (bDashStartedOnGround ? TEXT("True") : TEXT("False")));
	Movement->SetMovementMode(MOVE_Flying);
	if(!bDashStartedOnGround)
	{
		Movement->GravityScale = 1.5f;
	}
	Movement->Velocity = DashDirection * DashStrength;

	// GetWorldTimerManager().SetTimer(DashDurationTimerHandle, this, &ABarbarianCharacter::HandleDashDamage, DashDuration, false);
	GetWorldTimerManager().SetTimer(DashDurationTimerHandle, this, &ABarbarianCharacter::StopDash, DashDuration, false);
	GetWorldTimerManager().SetTimer(DashCooldownTimerHandle, this, &ABarbarianCharacter::ResetDashCooldown, DashCooldownTime, false);
}

void ABarbarianCharacter::ResetDashCooldown()
{
	bCanDash = true;
}

void ABarbarianCharacter::StopDash()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	
	ExitGhostMode();
	if(!HasAuthority())
	{
		ServerExitGhostMode();
	}

	if(Movement->IsMovingOnGround())
	{
		Movement->SetMovementMode(MOVE_Walking);
	}
	else
	{
		Movement->SetMovementMode(MOVE_Falling);
	}
	
	Movement->Velocity = FVector::ZeroVector;
	bDashStartedOnGround = false;
	UE_LOG(LogTemp, Warning, TEXT("JumpTotals = %d"), JumpTotals)
	
	bIsDashing = false;
	damagedActorsByDash.Reset();
}

void ABarbarianCharacter::HandleDashDamage()
{
	if(!HasAuthority())
	{
		return;
	}

	const FRotator AimRotation = followCamera->GetComponentRotation();
	const FVector DashDirection = AimRotation.Vector().GetSafeNormal();
	const FRotator CharacterRotation(0.0f, AimRotation.Yaw, 0.0f);

	SetActorRotation(CharacterRotation);

	FVector Start = GetActorLocation();
	FVector DashStart = Start + (DashDirection * DashDamageStartRadius);
	FVector End = Start + (DashDirection * DashDamageEndRadius);

	TArray<FHitResult> HitResults;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);

	FCollisionShape DashCapsuleSweep = FCollisionShape::MakeCapsule(DashDamageStartRadius, DashCapsuleHalfHeight);

	bool bHit = GetWorld()->SweepMultiByChannel(HitResults, DashStart, End, FQuat::Identity, ECC_Pawn, DashCapsuleSweep, QueryParams);

	if(bHit)
	{
		for(auto& hit : HitResults)
		{
			AActor* HitActor = hit.GetActor();
			if(HitActor && !damagedActorsByDash.Contains(HitActor))
			{
				UE_LOG(LogTemp, Warning, TEXT("[SERVER] Dash Damage: %s"), *HitActor->GetName());
				damagedActorsByDash.Add(HitActor);

				float DamageAmount = 0.0f;
				float SpellPower = 0.0f;
				float AttackPower = 0.0f;
				if(const UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
				{
					SpellPower = FMath::Max(ASC->GetNumericAttribute(UTagAttributeSet::GetSpellPowerAttribute()), 0.0f);
					AttackPower = FMath::Max(ASC->GetNumericAttribute(UTagAttributeSet::GetAttackPowerAttribute()), 0.0f);
				}

				DamageAmount = DashDamage + (AttackPower * DamageCoefficient);
				DealDamage(HitActor, DamageAmount, GameplayTags::Combat::DamageTypes::Physical);
			}
		}
	}

	MulticastDashHandlerFX(DashStart, End, bHit);
}

//pass through enemies
void ABarbarianCharacter::ServerEnterGhostMode_Implementation()
{
	EnterGhostMode();
}

void ABarbarianCharacter::EnterGhostMode()
{
	if(UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		PreviousPawnCollisionResponse = Capsule->GetCollisionResponseToChannel(ECC_Pawn);
		Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);

		const ECollisionResponse response = Capsule->GetCollisionResponseToChannel(ECC_Pawn);
		//UE_LOG(LogTemp, Warning, TEXT("[%s] ENTER GHOST | %s | Pawn=%d"), HasAuthority() ? TEXT("SERVER") : TEXT("CLIENT"), *GetName(), (int32)Capsule->GetCollisionResponseToChannel(ECC_Pawn));
	}
}

void ABarbarianCharacter::ServerExitGhostMode_Implementation()
{
	ExitGhostMode();
}

void ABarbarianCharacter::ExitGhostMode()
{
	if(UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionResponseToChannel(ECC_Pawn, PreviousPawnCollisionResponse);
	}
}

void ABarbarianCharacter::MulticastDashHandlerFX_Implementation(FVector Start, FVector End, bool bHit)
{
	DrawDebugCapsule(GetWorld(), Start, DashCapsuleHalfHeight, DashDamageStartRadius, FQuat::Identity, FColor::Yellow, false, 1.0f);

	DrawDebugCapsule(GetWorld(), End, DashCapsuleHalfHeight, DashDamageEndRadius, FQuat::Identity, bHit ? FColor::Red : FColor::Green, false, 1.0f);
}
//END DASH

//BEGIN BASIC ATTACK
float ABarbarianCharacter::GetAttackSpeed() const
{
	float BonusAttackSpeed = 0.0f;

	if(const UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		BonusAttackSpeed = ASC->GetNumericAttribute(UTagAttributeSet::GetBonusAttackSpeedAttribute());
	}

	const float AttackSpeed = BaseAttackSpeed + (BonusAttackSpeed * AttackSpeedRatio);
	return FMath::Clamp(AttackSpeed, 0.1f, MaxAttackSpeed);
}

void ABarbarianCharacter::BasicAttackPressed()
{
	if(!bCanBasicAttack)
	{
		return;
	}

	const FRotator AimRotation = followCamera->GetComponentRotation();
	SetActorRotation(FRotator(0.0f, AimRotation.Yaw, 0.0f));

	if(HasAuthority())
	{
		PerformBasicAttack(AimRotation);
		return;
	}

	bCanBasicAttack = false;
	GetWorldTimerManager().SetTimer(BasicAttackCooldownTimerHandle, this, &ABarbarianCharacter::BasicAttackCompleted, OneSecond / GetAttackSpeed(), false);

	ServerBasicAttack(AimRotation);
}

void ABarbarianCharacter::ServerBasicAttack_Implementation(FRotator AimRotation)
{
	if(!bCanBasicAttack)
	{
		return;
	}

	PerformBasicAttack(AimRotation);
}

void ABarbarianCharacter::PerformBasicAttack(FRotator AimRotation)
{
	if(!HasAuthority() || !bCanBasicAttack)
	{
		return;
	}

	bCanBasicAttack = false;
	SetActorRotation(FRotator(0.0f, AimRotation.Yaw, 0.0f));

	const float AttackTime = OneSecond / GetAttackSpeed();
	const float WindupTime = AttackTime * WindupPercent;

	GetWorldTimerManager().SetTimer(BasicAttackWindupTimerHandle, this, &ABarbarianCharacter::ApplyBasicAttackHit, WindupTime, false);
	GetWorldTimerManager().SetTimer(BasicAttackCooldownTimerHandle, this, &ABarbarianCharacter::BasicAttackCompleted, AttackTime, false);

	//when attack montage is added, play it here, and with PlayRate scaled so the hit frame lines up with windup time
}

void ABarbarianCharacter::ApplyBasicAttackHit()
{
	//aim is read when the windup ends, not when the button was pressed, so the swing follows the camera
	//on the server this is the controller's rotation, which the camera boom follows
	const FRotator AimRotation = GetBaseAimRotation();
	SetActorRotation(FRotator(0.0f, AimRotation.Yaw, 0.0f));

	const FVector AttackDirection = AimRotation.Vector().GetSafeNormal();
	const FVector Start = GetActorLocation();
	const FVector AttackStart = Start + (AttackDirection * BasicAttackStartDistance);
	const FVector End = Start + (AttackDirection * BasicAttackEndDistance);

	TArray<FHitResult> HitResults;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);

	FCollisionShape AttackSweep = FCollisionShape::MakeCapsule(BasicAttackRadius, BasicAttackHalfHeight);

	const bool bHit = GetWorld()->SweepMultiByChannel(HitResults, AttackStart, End, FQuat::Identity, ECC_Pawn, AttackSweep, QueryParams);

	float AttackPower = 0.0f;
	float SpellPower = 0.0f;

	if(const UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		AttackPower = FMath::Max(ASC->GetNumericAttribute(UTagAttributeSet::GetAttackPowerAttribute()), 0.0f);
		SpellPower = FMath::Max(ASC->GetNumericAttribute(UTagAttributeSet::GetSpellPowerAttribute()), 0.0f);
	}

	const float DamageAmount = BasicAttackDamage + (AttackPower * DamageCoefficient);
	TSet<AActor*> damagedActors;
	for(auto& Hit : HitResults)
	{
		//deal damage
		AActor* HitActor = Hit.GetActor();
		if(!HitActor || damagedActors.Contains(HitActor))
		{
			continue;
		}
		damagedActors.Add(HitActor);
		
		DealDamage(HitActor, DamageAmount, GameplayTags::Combat::DamageTypes::Physical);
	}

	MulticastBasicAttackFX(AttackStart, End, bHit);
}

//For stuns or other cancellations in the future
void ABarbarianCharacter::CancelBasicAttackWindup()
{
	if(GetWorldTimerManager().IsTimerActive(BasicAttackWindupTimerHandle))
	{
		GetWorldTimerManager().ClearTimer(BasicAttackWindupTimerHandle);
		GetWorldTimerManager().ClearTimer(BasicAttackCooldownTimerHandle);
		bCanBasicAttack = true;
	}
}

void ABarbarianCharacter::MulticastBasicAttackFX_Implementation(FVector AttackStart, FVector End, bool bHit)
{
	DrawDebugCapsule(GetWorld(), AttackStart, BasicAttackHalfHeight, BasicAttackRadius, FQuat::Identity, FColor::Yellow, false, 1.0f);

	DrawDebugCapsule(GetWorld(), End, BasicAttackHalfHeight, BasicAttackRadius, FQuat::Identity, bHit ? FColor::Red : FColor::Green, false, 1.0f);
}

//resets basic attack cd
void ABarbarianCharacter::BasicAttackCompleted()
{
	bCanBasicAttack = true;
}
//END BASIC ATTACK

// START INTERACTION
void ABarbarianCharacter::InteractWithObject(const FInputActionValue& val)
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

void ABarbarianCharacter::OnInteractionSphereBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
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

void ABarbarianCharacter::OnInteractionSphereEndOverlap(UPrimitiveComponent *OverlappedComponent, AActor *OtherActor, UPrimitiveComponent *OtherComp, int32 OtherBodyIndex)
{
	if(OtherActor == NearbyInteractable)
	{
		NearbyInteractable = nullptr;

		UE_LOG(LogTemp, Warning, TEXT("Left interaction range."));

		//HideInteractionPrompt();
	}
}

void ABarbarianCharacter::HandleInteractionOverlap(const FSphereInteractionParams& Params)
{
	
}

void ABarbarianCharacter::ServerInteract_Implementation(AInteractableActor* Interactable)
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

// START DEFENSE
void ABarbarianCharacter::OnRep_CurrentHealth()
{
	UE_LOG(LogTemp, Warning, TEXT("[CLIENT] Player Character Current Health - Barbarian = %s health Updated: %.1f"), *GetName(), CurrentHealth);	
}

float ABarbarianCharacter::TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if(!HasAuthority())
	{
		return 0.0f;
	}

	// The base class applies this hit to the GAS Health attribute; HandleHealthChanged mirrors it back
	float ActualDamage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);

	return ActualDamage;
}

void ABarbarianCharacter::HandleHealthChanged(float OldHealth, float NewHealth)
{
	CurrentHealth = NewHealth;
	// UE_LOG(LogTemp, Warning, TEXT("[SERVER] %s took %.1f damage. Health: %.1f"), *GetName(), OldHealth - NewHealth, CurrentHealth);

	if(OldHealth > 0.0f && NewHealth <= 0.0f)
	{
		//die
	}
}

void ABarbarianCharacter::GetDefaultHealth(float& OutHealth, float& OutMaxHealth) const
{
	OutHealth = CurrentHealth;
	OutMaxHealth = MaxHealth;
}
// END DEFENSE

// BEGIN Massacre
void ABarbarianCharacter::MassacrePressed()
{
	if(!bCanMassacre)
	{
		return;
	}

	UE_LOG(LogTemp, Warning, TEXT("[MASSACRE DEBUG] Massacre Pressed - MassacreAttackCount = %d"), MassacreAttackCount);

	if(HasAuthority())
	{
		PerformMassacre();
		return;
	}

	GetWorldTimerManager().SetTimer(MassacreCooldownTimerHandle, this, &ABarbarianCharacter::ResetMassacreCooldown, MassacreCooldown, false);

	ServerMassacre();
}

void ABarbarianCharacter::ServerMassacre_Implementation()
{
	if(!bCanMassacre)
	{
		return;
	}

	PerformMassacre();
}

void ABarbarianCharacter::PerformMassacre()
{
	if(!HasAuthority())
	{
		return;
	}

	if(bCanMassacre)
	{
		bCanMassacre = false;
	}

	if(MaxMassacreAttackCount > MassacreAttackCount)
	{
		UE_LOG(LogTemp, Warning, TEXT("[MASSACRE DEBUG] Attack #%d"), MassacreAttackCount);
		MassacreAttackCount++;
		
		const FRotator AimRotation = followCamera->GetComponentRotation();
		const FVector AttackDirection = AimRotation.Vector().GetSafeNormal();

		FVector StartingLocation = GetActorLocation();
		FVector MassacreStart = StartingLocation + (AttackDirection * MassacreStartDistance);
		FVector MassacreEnd = StartingLocation + (AttackDirection * MassacreEndDistance);

		TArray<FHitResult> HitResults;
		FCollisionQueryParams QueryParams;
		QueryParams.AddIgnoredActor(this);

		//upgrade makes capsule
		FCollisionShape MassacreSweep = FCollisionShape::MakeCapsule(MassacreRadius, MassacreHalfHeight);

		bool bHit = GetWorld()->SweepMultiByChannel(HitResults, MassacreStart, MassacreEnd, FQuat::Identity, ECC_Pawn, MassacreSweep, QueryParams);

		TSet<AActor*> damagedActors;
		if(bHit)
		{
			for(auto& Hit : HitResults)
			{
				//deal damage
				AActor* HitActor = Hit.GetActor();
				if(HitActor)
				{
					UE_LOG(LogTemp, Warning, TEXT("[MASSACRE SERVER] Massacre Attack Hit: %s"), *HitActor->GetName());
					damagedActors.Add(HitActor);
					
					float DamageAmount = 0.0f;
					float SpellPower = 0.0f;
					float AttackPower = 0.0f;
					if(const UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
					{
						SpellPower = FMath::Max(ASC->GetNumericAttribute(UTagAttributeSet::GetSpellPowerAttribute()), 0.0f);
						AttackPower = FMath::Max(ASC->GetNumericAttribute(UTagAttributeSet::GetAttackPowerAttribute()), 0.0f);
					}

					DamageAmount = MassacreAttackDamage + (AttackPower * DamageCoefficient);
					DealDamage(HitActor, DamageAmount, GameplayTags::Combat::DamageTypes::Physical);
				}
			}
		}
		
		MulticastMassacreFX(MassacreStart, MassacreEnd, bHit);

		if(MaxMassacreAttackCount > MassacreAttackCount)
		{
			if(!GetWorldTimerManager().IsTimerActive(MassacreAttackTimerHandle))
			{
				//must use lambda to pass 
				//GetWorldTimerManager().SetTimer(MassacreAttackTimerHandle, [this, AimRotation]() { this->PerformMassacre(AimRotation); }, MassacreAttackSpeed, false);
				GetWorldTimerManager().SetTimer(MassacreAttackTimerHandle, this, &ABarbarianCharacter::PerformMassacre, MassacreAttackSpeed, true);
			}
		}
	}

	//Reset once attacks >= 5
	if(MaxMassacreAttackCount <= MassacreAttackCount)
	{
		if(!GetWorldTimerManager().IsTimerActive(MassacreCooldownTimerHandle))
		{
			GetWorldTimerManager().SetTimer(MassacreCooldownTimerHandle, this, &ABarbarianCharacter::ResetMassacreCooldown, MassacreCooldown, false);
		}
	}
}

void ABarbarianCharacter::ResetMassacreCooldown()
{
	bCanMassacre = true;
	MassacreAttackCount = 0;

	GetWorldTimerManager().ClearTimer(MassacreCooldownTimerHandle);
	GetWorldTimerManager().ClearTimer(MassacreAttackTimerHandle);
}

void ABarbarianCharacter::MulticastMassacreFX_Implementation(FVector Start, FVector End, bool bHit)
{
	DrawDebugCapsule(GetWorld(), Start, MassacreHalfHeight, MassacreRadius, FQuat::Identity, FColor::Yellow, false, 1.0f);

	DrawDebugCapsule(GetWorld(), End, MassacreHalfHeight, MassacreRadius, FQuat::Identity, bHit ? FColor::Red : FColor::Green, false, 1.0f);
}
// END Massacre

// BEGIN ULTIMATE - CHAINS OF RAGE
void ABarbarianCharacter::ChainsOfRagePressed()
{
	if(!followCamera)
	{
		return;
	}

	const FVector AimStart = followCamera->GetComponentLocation();
	const FVector AimDirection = followCamera->GetForwardVector().GetSafeNormal();

	if(HasAuthority())
	{
		ServerChainsOfRagePressed_Implementation(AimStart, AimDirection);
	}
	else
	{
		ServerChainsOfRagePressed(AimStart, AimDirection);
	}
}

void ABarbarianCharacter::ServerChainsOfRagePressed_Implementation(FVector AimStart, FVector AimDirection)
{
	//UE_LOG(LogTemp, Error, TEXT("[CHAINS OF RAGE DEBUG] bChainsOfRageReactivation=%s | bChainsOfRageActive=%s |"), (bChainsOfRageReactivationActive ? TEXT("true") : TEXT("false")), (bChainsOfRageActive ? TEXT("true") : TEXT("false")));

	if(bChainsOfRageReactivationActive && bChainsOfRageActive)
	{
		EndChainsOfRage();
		return;
	}

	if(bChainsOfRageReactivationActive)
	{
		return;
	}

	if(bChainsOfRageActive)
	{
		ChainsOfRageReactivation();
		return;
	}

	if(!bCanUltimate)
	{
		return;
	}

	ServerChainsOfRage_Implementation(AimStart, AimDirection);
}

void ABarbarianCharacter::ServerChainsOfRage_Implementation(FVector AimStart, FVector AimDirection)
{
	if(!bCanUltimate)
	{
		return;
	}

	bCanUltimate = false;

	AimDirection = AimDirection.GetSafeNormal();

	const FVector TraceEnd = AimStart + (AimDirection * ChainsOfRageThrowDistance);

	FHitResult HitResult;

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);

	const bool bHit = GetWorld()->LineTraceSingleByChannel(HitResult, AimStart, TraceEnd, ECC_Visibility, QueryParams);

	FVector AimPoint = TraceEnd;

	if(bHit)
	{
		AimPoint = HitResult.ImpactPoint;
	}

	GetWorldTimerManager().SetTimer(UltimateCooldownTimerHandle, this, &ABarbarianCharacter::ResetChainsOfRageCooldown, ChainsOfRageCooldownTime, false);

	if(!IsValid(ChainsOfRageAxe))
	{
		SpawnChainsOfRageAxe();
	}

	if(!ChainsOfRageAxe)
	{
		UE_LOG(LogTemp, Warning, TEXT("[CHAINS OF RAGE] No axe to throw, chaining at the aim point."));
		ChainsOfRageAxeLanded(AimPoint);
		return;
	}

	//throw from the Barbarian toward whatever the crosshair is on, the axe tells us where it lands
	const FVector ThrowStart = GetActorLocation() + GetActorRotation().RotateVector(ChainsOfRageThrowOffset);
	const FVector ThrowDirection = (AimPoint - ThrowStart).GetSafeNormal();

	ChainsOfRageAxe->ThrowAxe(ThrowStart, ThrowDirection);
}

void ABarbarianCharacter::SpawnChainsOfRageAxe()
{
	if(!ChainsOfRageAxeClass)
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.Instigator = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ChainsOfRageAxe = GetWorld()->SpawnActor<ABarbarianChainsOfRageAxe>(ChainsOfRageAxeClass, GetActorLocation(), FRotator::ZeroRotator, SpawnParams);
}

void ABarbarianCharacter::ChainsOfRageAxeLanded(const FVector& ImpactPoint)
{
	if(!HasAuthority())
	{
		return;
	}

	PostImpactChainsOfRage(ImpactPoint);
}

void ABarbarianCharacter::ChainsOfRageAxeHitEnemy(AActor* EnemyActor)
{
	if(!HasAuthority() || !IsValid(EnemyActor))
	{
		return;
	}

	float AttackPower = 0.0f;
	if(const UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		AttackPower = FMath::Max(ASC->GetNumericAttribute(UTagAttributeSet::GetAttackPowerAttribute()), 0.0f);
	}

	UE_LOG(LogTemp, Warning, TEXT("[CHAINS OF RAGE] Axe hit %s"), *EnemyActor->GetName());

	const float DamageAmount = ChainsOfRageAxeDamage + (AttackPower * DamageCoefficient);
	DealDamage(EnemyActor, DamageAmount, GameplayTags::Combat::DamageTypes::Physical);
}

void ABarbarianCharacter::PostImpactChainsOfRage(const FVector& ImpactPoint)
{
	if(!HasAuthority())
	{
		return;
	}

	bChainsOfRageActive = true;

	ChainsOfRageCenter = ImpactPoint;
	ChainsOfRageTargets.Empty();

	TArray<FOverlapResult> OverlapResults;

	FCollisionShape AxeImpactSphere = FCollisionShape::MakeSphere(ChainsOfRageMaxTetherDistance);

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);

	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);

	const bool bFoundEnemies = GetWorld()->OverlapMultiByObjectType(OverlapResults, ImpactPoint, FQuat::Identity, ObjectParams, AxeImpactSphere, QueryParams);
	 
	DrawDebugSphere(GetWorld(), ImpactPoint, ChainsOfRageMaxTetherDistance, 32, FColor::Red, false, ChainsOfRageDuration);
	//here

	TSet<AActor*> AxeImpactedEnemies;

	if(bFoundEnemies)
	{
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

			AActor* EnemyActor = IEnemyInterface::Execute_GetEnemyActor(HitActor);
			if(!IsValid(EnemyActor))
			{
				continue;
			}

			ChainsOfRageTargets.AddUnique(EnemyActor);

			UE_LOG(LogTemp, Warning, TEXT("[CHAINS OF RAGE] Captured %s"), *EnemyActor->GetName());
			UE_LOG(LogTemp, Warning, TEXT("[CHAINS OF RAGE] ChainsOfRage total targets = %d."), ChainsOfRageTargets.Num());
					
			//adds enemies to a list and does damage once per enemy
			if(AxeImpactedEnemies.Contains(EnemyActor))
			{
				continue;
			}
			AxeImpactedEnemies.Add(EnemyActor);
		
			float DamageAmount = 0.0f;
			float SpellPower = 0.0f;
			float AttackPower = 0.0f;
			if(const UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
			{
				SpellPower = FMath::Max(ASC->GetNumericAttribute(UTagAttributeSet::GetSpellPowerAttribute()), 0.0f);
				AttackPower = FMath::Max(ASC->GetNumericAttribute(UTagAttributeSet::GetAttackPowerAttribute()), 0.0f);
			}

			DamageAmount = ChainsOfRageAxeLandingDamage + (AttackPower * DamageCoefficient);
			DealDamage(EnemyActor, DamageAmount, GameplayTags::Combat::DamageTypes::Physical);
		}
	}

	//end here

	GetWorldTimerManager().SetTimer(ChainsOfRageTetherHandle, this, &ABarbarianCharacter::UpdateChainsOfRageTethers, 0.02f, true);
	GetWorldTimerManager().SetTimer(ChainsOfRageDurationHandle, this, &ABarbarianCharacter::EndChainsOfRage, ChainsOfRageDuration, false);
}

void ABarbarianCharacter::UpdateChainsOfRageTethers()
{
	if(!HasAuthority())
	{
		return;
	}

	for(int32 i = ChainsOfRageTargets.Num() - 1; i >= 0; --i)
	{
		AActor* Enemy = ChainsOfRageTargets[i];

		if(!IsValid(Enemy))
		{
			ChainsOfRageTargets.RemoveAtSwap(i);
			continue;
		}

		if(Enemy->Implements<UEnemyInterface>() && !IEnemyInterface::Execute_IsEnemyActive(Enemy))
		{
			ChainsOfRageTargets.RemoveAtSwap(i);
			continue;
		}

		const FVector EnemyLocation = Enemy->GetActorLocation();
		FVector ToEnemy = EnemyLocation - ChainsOfRageCenter;

		ToEnemy.Z = 0.0f;

		const float DistanceFromCenter = ToEnemy.Size();
		const float TetherBoundary = ChainsOfRageTetherGraceDistance + ChainsOfRageMaxTetherDistance;

		if(DistanceFromCenter <= TetherBoundary)
		{
			continue;
		}

		const FVector DirectionFromCenter = ToEnemy.GetSafeNormal();
		const FVector DirectionToCenter = -DirectionFromCenter;

		if(ACharacter* EnemyCharacter = Cast<ACharacter>(Enemy))
		{
			if(UCharacterMovementComponent* Movement = EnemyCharacter->GetCharacterMovement())
			{
				const float Overshoot = DistanceFromCenter - ChainsOfRageMaxTetherDistance;
				const float PullStrength = FMath::Clamp(Overshoot * ChainsOfRageTetherPullStrength, 300.0f, 1200.0f);

				FVector CurrentVelocity = Movement->Velocity;
				FVector DesiredVelocity = DirectionToCenter * PullStrength;

				DesiredVelocity.Z = CurrentVelocity.Z;
				Movement->Velocity = FMath::VInterpTo(CurrentVelocity, DesiredVelocity, 0.05f, 8.0f);
			}
		}
	}

	DrawDebugSphere(GetWorld(), ChainsOfRageCenter, ChainsOfRageReactivationRadius, 16, FColor::Orange, false, 2.0f);
}

void ABarbarianCharacter::ChainsOfRageReactivation()
{
	if(!HasAuthority())
	{
		return;
	}

	if(!bChainsOfRageActive)
	{
		return;
	}

	if(bChainsOfRageReactivationActive)
	{
		return;
	}

	bChainsOfRageReactivationActive = true;
	ChainsOfRageLeapStart = GetActorLocation();
	ChainsOfRageLeapTarget = ChainsOfRageCenter;

	//Change Jump Totals to not change the Velocity or the movement within the leap
	JumpTotals = 2;

	EnterGhostMode();

	ChainsOfRageLeapStartTime = GetWorld()->GetTimeSeconds();

	if(UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->Velocity = FVector::ZeroVector;
		Movement->SetMovementMode(MOVE_Flying);
	}

	GetWorldTimerManager().SetTimer(ChainsOfRageLeapTimerHandle, this, &ABarbarianCharacter::UpdateChainsOfRageLeap, ChainsOfRageLeapUpdateRate, true);
}

//Chains Leap
void ABarbarianCharacter::UpdateChainsOfRageLeap()
{
	if(!HasAuthority())
	{
		return;
	}

	const float CurrentTime = GetWorld()->GetTimeSeconds();
	const float ElapsedTime = CurrentTime - ChainsOfRageLeapStartTime;

	const float Alpha = FMath::Clamp(ElapsedTime / FMath::Max(ChainsOfRageLeapDuration, KINDA_SMALL_NUMBER), 0.0f, 1.0f);
	
	FVector NewLocation = FMath::Lerp(ChainsOfRageLeapStart, ChainsOfRageLeapTarget, Alpha);
	
	const float ArcOffset = 4.0f * ChainsOfRageLeapArcHeight * Alpha * (1.0f - Alpha);
	NewLocation.Z += ArcOffset;

	FHitResult HitResult;

	SetActorLocation(NewLocation, true, &HitResult, ETeleportType::None);

	//end of CoR launch
	if(Alpha >= 1.0f)
	{
		GetWorldTimerManager().ClearTimer(ChainsOfRageLeapTimerHandle);
		if(UCharacterMovementComponent* Movement = GetCharacterMovement())
		{
			Movement->SetMovementMode(MOVE_Walking);
			Movement->StopMovementImmediately();
		}

		ExitGhostMode();
			
		//Reset jump totals
		JumpTotals = 0;

		ChainsOfRageSlam();
	}
}

void ABarbarianCharacter::ChainsOfRageSlam()
{
	if(!HasAuthority())
	{
		return;
	}

	const FVector SlamCenter = GetActorLocation();

	TArray<FOverlapResult> OverlapResults;

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);

	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);

	const FCollisionShape SlamSphere = FCollisionShape::MakeSphere(ChainsOfRageSlamAffectedArea);
	const bool bFoundEnemies = GetWorld()->OverlapMultiByObjectType(OverlapResults, SlamCenter, FQuat::Identity, ObjectParams, SlamSphere, QueryParams);

	if(!bFoundEnemies)
	{
		EndChainsOfRage();
		return;
	}

	//the overlap returns one result per component (capsule, mesh, ...), so an enemy can show up more than once
	TSet<AActor*> SlammedEnemies;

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

		AActor* EnemyActor = IEnemyInterface::Execute_GetEnemyActor(HitActor);
		if(!IsValid(EnemyActor))
		{
			continue;
		}

		//adds enemies to a list and does damage once per enemy
		if(SlammedEnemies.Contains(EnemyActor))
		{
			continue;
		}
		SlammedEnemies.Add(EnemyActor);

		float DamageAmount = 0.0f;
		float SpellPower = 0.0f;
		float AttackPower = 0.0f;
		if(const UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
		{
			SpellPower = FMath::Max(ASC->GetNumericAttribute(UTagAttributeSet::GetSpellPowerAttribute()), 0.0f);
			AttackPower = FMath::Max(ASC->GetNumericAttribute(UTagAttributeSet::GetAttackPowerAttribute()), 0.0f);
		}

		DamageAmount = ChainsOfRageReactivationBaseDamage + (AttackPower * DamageCoefficient);
		DealDamage(EnemyActor, DamageAmount, GameplayTags::Combat::DamageTypes::Physical);

		//launch
		if(ACharacter* EnemyCharacter = Cast<ACharacter>(EnemyActor))
		{
			StartChainsOfRageKnockback(EnemyCharacter, SlamCenter);
		}
	}

	EndChainsOfRage();
}

void ABarbarianCharacter::StartChainsOfRageKnockback(ACharacter* EnemyCharacter, const FVector& SlamCenter)
{
	if(!HasAuthority() || !IsValid(EnemyCharacter))
	{
		return;
	}

	FVector KnockbackDirection = EnemyCharacter->GetActorLocation() - SlamCenter;
	//UE_LOG(LogTemp, Error, TEXT("[CHAINS OF RAGE DEBUG] KnockbackDirection = %s"), *KnockbackDirection.ToString());
	KnockbackDirection.Z = 0.0f;

	if(KnockbackDirection.IsNearlyZero())
	{
		KnockbackDirection = GetActorForwardVector();
	}
	else
	{
		KnockbackDirection.Normalize();
	}

	if(AAIController* AIController = Cast<AAIController>(EnemyCharacter->GetController()))
	{
		AIController->StopMovement();
	}

	if(AEnemyAIController* AIController = Cast<AEnemyAIController>(EnemyCharacter->GetController()))
	{
		AIController->SetCrowdControlActive(true);
	}

	if(UCharacterMovementComponent* Movement = EnemyCharacter->GetCharacterMovement())
	{
		Movement->StopMovementImmediately();
		Movement->Velocity = FVector::ZeroVector;
		Movement->SetMovementMode(MOVE_Flying);
	}

	FChainsOfRageKnockbackData Data;

	Data.Character = EnemyCharacter;
	Data.StartLocation = EnemyCharacter->GetActorLocation();

	Data.TargetLocation = Data.StartLocation + (KnockbackDirection * ChainsOfRageKnockbackDistance);
	Data.StartTime = GetWorld()->GetTimeSeconds();
	Data.Duration = ChainsOfRageKnockbackDuration;
	Data.ArcHeight = ChainsOfRageKnockbackArcHeight;

	ChainsOfRageKnockbackEnemies.Add(Data);

	if(!GetWorldTimerManager().IsTimerActive(ChainsOfRageKnockbackTimerHandle))
	{
		GetWorldTimerManager().SetTimer(ChainsOfRageKnockbackTimerHandle, this, &ABarbarianCharacter::UpdateChainsOfRageKnockback, ChainsOfRageKnockbackUpdateRate, true);
	}
}

void ABarbarianCharacter::UpdateChainsOfRageKnockback()
{
	if(!HasAuthority())
	{
		return;
	}

	const float CurrentTime = GetWorld()->GetTimeSeconds();

	for(int32 i = ChainsOfRageKnockbackEnemies.Num() - 1; i >= 0; --i)
	{
		FChainsOfRageKnockbackData& Data = ChainsOfRageKnockbackEnemies[i];

		if(!IsValid(Data.Character))
		{
			ChainsOfRageKnockbackEnemies.RemoveAtSwap(i);
			continue;
		}

		const float ElapsedTime = CurrentTime - Data.StartTime;

		//Arc for slam knockback for Chains of Rage
		//Position = Lerp(Start, End, Alpha)
		//Position.Z += 4 * ArcHeight * Alpha * (1 - Alpha)
		const float Alpha = FMath::Clamp(ElapsedTime / FMath::Max(Data.Duration, KINDA_SMALL_NUMBER), 0.0f, 1.0f);
		FVector NewLocation = FMath::Lerp(Data.StartLocation, Data.TargetLocation, Alpha);

		const float ArcOffset = 4.0f * Data.ArcHeight * Alpha * (1.0f - Alpha);
		NewLocation.Z += ArcOffset;

		FHitResult HitResult;

		Data.Character->SetActorLocation(NewLocation, true, &HitResult, ETeleportType::None);

		//landed
		if(Alpha >= 1.0f)
		{
			if(UCharacterMovementComponent* Movement = Data.Character->GetCharacterMovement())
			{
				Movement->StopMovementImmediately();
				Movement->SetMovementMode(MOVE_Falling);
			}

			if(AEnemyAIController* EnemyController = Cast<AEnemyAIController>(Data.Character->GetController()))
			{
				EnemyController->SetCrowdControlActive(false);
			}
			ChainsOfRageKnockbackEnemies.RemoveAtSwap(i);
		}
	}

	if(ChainsOfRageKnockbackEnemies.IsEmpty())
	{
		GetWorldTimerManager().ClearTimer(ChainsOfRageKnockbackTimerHandle);
	}
}

void ABarbarianCharacter::EndChainsOfRage()
{
	if(!HasAuthority())
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(ChainsOfRageTetherHandle);
	GetWorldTimerManager().ClearTimer(ChainsOfRageDurationHandle);
	
	bChainsOfRageActive = false;
	bChainsOfRageReactivationActive = false;

	ChainsOfRageTargets.Empty();

	//chains are gone, the axe goes back to the Barbarian
	if(IsValid(ChainsOfRageAxe))
	{
		ChainsOfRageAxe->ReturnToBarbarian();
	}
	UE_LOG(LogTemp, Warning, TEXT("[CHAINS OF RAGE] Tether's released."))
}

void ABarbarianCharacter::ResetChainsOfRageCooldown()
{
	bCanUltimate = true;
}
// END ULTIMATE - CHAINS OF RAGE