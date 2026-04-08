#include "Components/SanityComponent.h"
#include "Math/UnrealMathUtility.h"
#include "Engine/World.h"
#include "TimerManager.h"

// ── Constructor ───────────────────────────────────────────────────────────────

USanityComponent::USanityComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickInterval = 0.05f; // 20Hz — no need for per-frame updates

    CurrentSanity                  = MaxSanity;
    CurrentLevel                   = ESanityLevel::Stable;
    TimeSinceLastHallucinationCheck = 0.0f;
    bInDarkness                    = false;
}

// ── Lifecycle ─────────────────────────────────────────────────────────────────

void USanityComponent::BeginPlay()
{
    Super::BeginPlay();
    CurrentSanity = MaxSanity;
    CurrentLevel  = ESanityLevel::Stable;
}

void USanityComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                     FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    TickPassiveDrain(DeltaTime);
    TickHallucinationCheck(DeltaTime);

    OnSanityValueChanged.Broadcast(CurrentSanity);
}

// ── Public API ────────────────────────────────────────────────────────────────

void USanityComponent::ApplySanityDrain(float Amount, bool bInstant)
{
    if (Amount <= 0.0f) return;

    // Instant shock (e.g. jumpscare) bypasses smooth interpolation
    CurrentSanity = FMath::Clamp(CurrentSanity - Amount, 0.0f, MaxSanity);
    EvaluateSanityLevel();
}

void USanityComponent::RestoreSanity(float Amount)
{
    if (Amount <= 0.0f) return;

    CurrentSanity = FMath::Clamp(CurrentSanity + Amount, 0.0f, MaxSanity);
    EvaluateSanityLevel();
}

void USanityComponent::RegisterEnemyProximity(AActor* Enemy, float ThreatMultiplier)
{
    if (!IsValid(Enemy)) return;

    TWeakObjectPtr<AActor> WeakEnemy(Enemy);
    NearbyEnemies.Add(WeakEnemy, FMath::Max(ThreatMultiplier, 0.1f));
}

void USanityComponent::UnregisterEnemyProximity(AActor* Enemy)
{
    if (!IsValid(Enemy)) return;

    TWeakObjectPtr<AActor> WeakEnemy(Enemy);
    NearbyEnemies.Remove(WeakEnemy);
}

// ── Private: Tick helpers ─────────────────────────────────────────────────────

void USanityComponent::TickPassiveDrain(float DeltaTime)
{
    // Base passive drain — isolation and atmosphere wear down the player
    float DrainThisTick = PassiveDrainRate * DeltaTime;

    // Darkness amplifies drain significantly (Silent Hill's core loop)
    if (bInDarkness)
    {
        DrainThisTick *= DarknessDrainMultiplier;
    }

    // Enemy proximity stacks additional drain on top
    DrainThisTick += ComputeEnemyProximityDrain() * DeltaTime;

    CurrentSanity = FMath::Clamp(CurrentSanity - DrainThisTick, 0.0f, MaxSanity);
    EvaluateSanityLevel();
}

void USanityComponent::TickHallucinationCheck(float DeltaTime)
{
    // Only eligible at Paranoid or Breaking tiers
    if (CurrentLevel < ESanityLevel::Paranoid) return;

    TimeSinceLastHallucinationCheck += DeltaTime;

    if (TimeSinceLastHallucinationCheck < HallucinationCheckInterval) return;

    TimeSinceLastHallucinationCheck = 0.0f;

    // Roll against hallucination chance — higher chance the lower sanity goes
    float AdjustedChance = HallucinationChance;
    if (CurrentLevel == ESanityLevel::Breaking)
    {
        AdjustedChance = FMath::Min(HallucinationChance * 2.0f, 1.0f);
    }

    if (FMath::FRand() <= AdjustedChance)
    {
        // Intensity scales 1–10 with inverse sanity (lower sanity = wilder hallucinations)
        const int32 Intensity = FMath::RoundToInt(
            FMath::GetMappedRangeValueClamped(
                FVector2D(0.0f, 40.0f),    // sanity input range (Paranoid+)
                FVector2D(10.0f, 1.0f),    // intensity output (inverted)
                CurrentSanity
            )
        );

        OnHallucinationTriggered.Broadcast(Intensity);
    }
}

void USanityComponent::EvaluateSanityLevel()
{
    const ESanityLevel NewLevel = SanityToLevel(CurrentSanity);

    if (NewLevel != CurrentLevel)
    {
        const ESanityLevel OldLevel = CurrentLevel;
        CurrentLevel = NewLevel;
        OnSanityLevelChanged.Broadcast(OldLevel, NewLevel);
    }
}

float USanityComponent::ComputeEnemyProximityDrain() const
{
    float TotalDrain = 0.0f;

    // Clean up stale weak pointers while summing threat
    for (auto It = NearbyEnemies.CreateConstIterator(); It; ++It)
    {
        if (It.Key().IsValid())
        {
            // Base proximity drain: 2 sanity/sec per enemy, scaled by threat multiplier
            TotalDrain += 2.0f * It.Value();
        }
    }

    return TotalDrain;
}

// ── Static helpers ────────────────────────────────────────────────────────────

ESanityLevel USanityComponent::SanityToLevel(float Sanity)
{
    if (Sanity > 70.0f) return ESanityLevel::Stable;
    if (Sanity > 40.0f) return ESanityLevel::Uneasy;
    if (Sanity > 15.0f) return ESanityLevel::Paranoid;
    return ESanityLevel::Breaking;
}
