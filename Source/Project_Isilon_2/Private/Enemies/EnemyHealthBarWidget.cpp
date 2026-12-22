// Fill out your copyright notice in the Description page of Project Settings.


#include "Enemies/EnemyHealthBarWidget.h"
#include "Components/ProgressBar.h"

void UEnemyHealthBarWidget::UpdateHealthBar(float CurrentHealth, float MaxHealth)
{
    if(HealthProgressBar && MaxHealth > 0.f)
    {
        HealthProgressBar->SetPercent(FMath::Clamp(CurrentHealth / MaxHealth, 0.f, 1.f));
    }
}

