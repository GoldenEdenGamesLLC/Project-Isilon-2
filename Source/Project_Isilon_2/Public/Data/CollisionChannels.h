// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Engine/EngineTypes.h"

// Object channel for every projectile (Chaos Bolt, Chains of Rage axe, enemy projectile).
// Defined in DefaultEngine.ini as "Projectile", default response Block so terrain and pawns still stop them.
// Projectiles ignore this channel themselves, so they never collide with each other.
#define ECC_Projectile ECC_GameTraceChannel2
