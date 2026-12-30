// Fill out your copyright notice in the Description page of Project Settings.


#include "Heros/HeroCharacterBase.h"

#include "AbilitySystem/HeroAbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystem/TagAttributeSet.h"
#include "Data/GameplayTags.h"
#include "Data/HeroData.h"
#include "Game/HeroPlayerState.h"
#include "Libraries/GameplayAbilitySystemLibrary.h"
#include "StatusEffects/StatusEffect.h"
#include "StatusEffects/StatusEffectComponent.h"

AHeroCharacterBase::AHeroCharacterBase()
{
	
}

UAbilitySystemComponent* AHeroCharacterBase::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent.Get();
}

void AHeroCharacterBase::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	InitAbilityActorInfo();

	UHeroAbilitySystemComponent* ASC = AbilitySystemComponent.Get();
	if(!ASC)
	{
		return;
	}

	ASC->ApplyHeroData(HeroData);

	// No init effect yet: start from the hero's own C++ health values
	if(!HeroData || !HeroData->InitAttributesEffect)
	{
		float StartHealth = 100.0f;
		float StartMaxHealth = 100.0f;
		GetDefaultHealth(StartHealth, StartMaxHealth);

		// MaxHealth first so Health isn't clamped to the old max
		ASC->SetNumericAttributeBase(UTagAttributeSet::GetMaxHealthAttribute(), StartMaxHealth);
		ASC->SetNumericAttributeBase(UTagAttributeSet::GetHealthAttribute(), FMath::Min(StartHealth, StartMaxHealth));
	}

	UE_LOG(LogTemp, Warning, TEXT("[GAS INIT] %s HeroData=%s AttackPower=%.1f SpellPower=%.1f Health=%.1f ASC=%s"),
	*GetName(), *GetNameSafe(HeroData),
	ASC->GetNumericAttribute(UTagAttributeSet::GetAttackPowerAttribute()),
	ASC->GetNumericAttribute(UTagAttributeSet::GetSpellPowerAttribute()),
	ASC->GetNumericAttribute(UTagAttributeSet::GetHealthAttribute()),
	*GetNameSafe(ASC->GetOwner()));
}

void AHeroCharacterBase::UnPossessed()
{
	UnbindHealthChanged();

	Super::UnPossessed();
}

void AHeroCharacterBase::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();

	InitAbilityActorInfo();
}

void AHeroCharacterBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindHealthChanged();

	Super::EndPlay(EndPlayReason);
}

void AHeroCharacterBase::InitAbilityActorInfo()
{
	AHeroPlayerState* HeroPlayerState = GetPlayerState<AHeroPlayerState>();
	if(!HeroPlayerState)
	{
		UE_LOG(LogTemp, Warning, TEXT("[GAS] %s has no AHeroPlayerState. Set PlayerStateClass on the game mode."), *GetName());
		return;
	}

	UHeroAbilitySystemComponent* ASC = HeroPlayerState->GetHeroAbilitySystemComponent();
	ASC->InitAbilityActorInfo(HeroPlayerState, this);

	UnbindHealthChanged();

	AbilitySystemComponent = ASC;
	AttributeSet = HeroPlayerState->GetAttributeSet();

	if(HasAuthority())
	{
		HealthChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(UTagAttributeSet::GetHealthAttribute()).AddUObject(this, &AHeroCharacterBase::OnHealthAttributeChanged);
	}
}

void AHeroCharacterBase::UnbindHealthChanged()
{
	if(UHeroAbilitySystemComponent* ASC = AbilitySystemComponent.Get())
	{
		if(HealthChangedHandle.IsValid())
		{
			ASC->GetGameplayAttributeValueChangeDelegate(UTagAttributeSet::GetHealthAttribute()).Remove(HealthChangedHandle);
		}
	}

	HealthChangedHandle.Reset();
}

void AHeroCharacterBase::OnHealthAttributeChanged(const FOnAttributeChangeData& Data)
{
	HandleHealthChanged(Data.OldValue, Data.NewValue);
}

float AHeroCharacterBase::TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const float ActualDamage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);

	if(HasAuthority() && ActualDamage > 0.0f)
	{
		TMap<FGameplayTag, float> DamageByType;
		DamageByType.Add(GameplayTags::Combat::DamageTypes::Physical, ActualDamage);
		UGameplayAbilitySystemLibrary::ApplyGASDamage(this, DamageCauser, EventInstigator, DamageByType);
	}

	return ActualDamage;
}

bool AHeroCharacterBase::ApplyStatusEffect(AActor* Target, TSubclassOf<UStatusEffect> EffectClass, int32 AmountOfStacksToAdd)
{
	if(!HasAuthority() || !EffectClass)
	{
		return false;
	}

	UStatusEffectComponent* StatusEffects = UStatusEffectComponent::FindOn(Target);
	return StatusEffects && StatusEffects->ApplyStatusEffect(EffectClass, this, AmountOfStacksToAdd);
}

void AHeroCharacterBase::GetDefaultHealth(float& OutHealth, float& OutMaxHealth) const
{
	OutHealth = 100.0f;
	OutMaxHealth = 100.0f;
}

bool AHeroCharacterBase::DealDamage(AActor* Target, float Amount, const FGameplayTag& DamageType, bool bIsBasicAttack)
{
	if(!HasAuthority() || Amount <= 0.0f || !DamageType.IsValid())
	{
		return false;
	}
	
	TMap<FGameplayTag, float> DamageByType;
	if(DamageType == GameplayTags::Combat::DamageTypes::Physical)
	{
		DamageByType.Add(DamageType, Amount);
		UE_LOG(LogTemp, Warning, TEXT("[DEAL DAMAGE] DamageDone = %f"), Amount);
	}
	else if(DamageType == GameplayTags::Combat::DamageTypes::Elemental)
	{
		DamageByType.Add(DamageType, Amount);
		UE_LOG(LogTemp, Warning, TEXT("[DEAL DAMAGE] DamageDone = %f"), Amount);
	}
	else
	{
		DamageByType.Add(DamageType, Amount);
	}

	// UE_LOG(LogTemp, Warning, TEXT("[DEAL DAMAGE] %s: base %.1f + power = %.1f"), *DamageType.ToString(), Amount, DamageByType[DamageType]);

	if(!UGameplayAbilitySystemLibrary::ApplyGASDamage(Target, this, GetController(), DamageByType))
	{
		return false;
	}

	// MultiHit: basic attacks get a chance to hit again for 100% of the damage
	// it can crit
	const UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	const float MultiHitChance = ASC ? FMath::Clamp(ASC->GetNumericAttribute(UTagAttributeSet::GetMultiHitAttribute()), 0.0f, 1.0f) : 0.0f;
	if(bIsBasicAttack && MultiHitChance > 0.0f && FMath::FRand() < MultiHitChance)
	{
		// Skip the extra hit if the first one killed the target
		const UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target);
		if(TargetASC && TargetASC->GetNumericAttribute(UTagAttributeSet::GetHealthAttribute()) > 0.0f)
		{
			UGameplayAbilitySystemLibrary::ApplyGASDamage(Target, this, GetController(), DamageByType);
		}
	}

	return true;
}
