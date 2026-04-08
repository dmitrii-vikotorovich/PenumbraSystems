#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SanityComponent.generated.h"

// ── Enumerations ──────────────────────────────────────────────────────────────

/**
 * Discrete sanity thresholds that drive visual/audio/AI effects.
 * Inspired by Silent Hill's psychological deterioration model.
 *
 *  Stable   (100–71)  : Normal gameplay. Mild ambient effects.
 *  Uneasy   (70–41)   : Increased heartbeat, minor visual distortions.
 *  Paranoid (40–16)   : Hallucinations begin. AI becomes more aggressive.
 *  Breaking (15–0)    : Full psychological break. Reality distortion maxed.
 */
UENUM(BlueprintType)
enum class ESanityLevel : uint8
{
    Stable      UMETA(DisplayName = "Stable"),
    Uneasy      UMETA(DisplayName = "Uneasy"),
    Paranoid    UMETA(DisplayName = "Paranoid"),
    Breaking    UMETA(DisplayName = "Breaking")
};

// ── Delegate declarations ─────────────────────────────────────────────────────

/** Fired whenever the sanity tier changes (e.g. Stable -> Uneasy). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnSanityLevelChanged,
    ESanityLevel, OldLevel,
    ESanityLevel, NewLevel
);

/** Fired every tick with the raw sanity value (0–100) for UI binding. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnSanityValueChanged,
    float, NewValue
);

/** Fired when a hallucination event should be triggered. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnHallucinationTriggered,
    int32, HallucinationIntensity
);

// ── Component ─────────────────────────────────────────────────────────────────

/**
 * USanityComponent
 *
 * Manages the player's psychological state in a horror context.
 * Sanity drains passively over time and spikes on fear stimuli (enemy
 * proximity, darkness, disturbing events). Recovery requires safe
 * zones or consumables.
 *
 * Other systems (AI, post-process, audio) subscribe to delegates rather
 * than polling this component, keeping coupling low.
 *
 * Usage:
 *   // In your PlayerCharacter.h
 *   UPROPERTY(VisibleAnywhere) USanityComponent* SanityComponent;
 *
 *   // Bind to events in BeginPlay
 *   SanityComponent->OnSanityLevelChanged.AddDynamic(this, &APlayerCharacter::HandleSanityLevelChange);
 */
UCLASS(ClassGroup=(Horror), meta=(BlueprintSpawnableComponent))
class PENUMBRASYSTEMS_API USanityComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    USanityComponent();

    // ── Lifecycle ─────────────────────────────────────────────────────────────
    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
                               FActorComponentTickFunction* ThisTickFunction) override;

    // ── Delegates ─────────────────────────────────────────────────────────────

    /** Broadcasts when crossing a sanity tier boundary. */
    UPROPERTY(BlueprintAssignable, Category="Sanity|Events")
    FOnSanityLevelChanged OnSanityLevelChanged;

    /** Broadcasts every frame with the current sanity float. */
    UPROPERTY(BlueprintAssignable, Category="Sanity|Events")
    FOnSanityValueChanged OnSanityValueChanged;

    /** Broadcasts when the system decides to spawn a hallucination. */
    UPROPERTY(BlueprintAssignable, Category="Sanity|Events")
    FOnHallucinationTriggered OnHallucinationTriggered;

    // ── Public API ────────────────────────────────────────────────────────────

    /**
     * Apply a negative sanity stimulus (enemy seen, disturbing event, etc.)
     * @param Amount   Raw drain amount (positive = drain, negative = restore).
     * @param bInstant If true, bypasses interpolation for sudden shock effects.
     */
    UFUNCTION(BlueprintCallable, Category="Sanity")
    void ApplySanityDrain(float Amount, bool bInstant = false);

    /**
     * Restore sanity — call when player enters a safe zone or uses medication.
     * @param Amount Amount to restore (clamped to MaxSanity).
     */
    UFUNCTION(BlueprintCallable, Category="Sanity")
    void RestoreSanity(float Amount);

    /** Register a nearby enemy — increases passive drain rate while valid. */
    UFUNCTION(BlueprintCallable, Category="Sanity")
    void RegisterEnemyProximity(AActor* Enemy, float ThreatMultiplier = 1.0f);

    /** Call when an enemy leaves perception range. */
    UFUNCTION(BlueprintCallable, Category="Sanity")
    void UnregisterEnemyProximity(AActor* Enemy);

    // ── Accessors ─────────────────────────────────────────────────────────────
    UFUNCTION(BlueprintPure, Category="Sanity")
    float GetCurrentSanity() const { return CurrentSanity; }

    UFUNCTION(BlueprintPure, Category="Sanity")
    float GetSanityPercent() const { return CurrentSanity / MaxSanity; }

    UFUNCTION(BlueprintPure, Category="Sanity")
    ESanityLevel GetCurrentLevel() const { return CurrentLevel; }

    UFUNCTION(BlueprintPure, Category="Sanity")
    bool IsHallucinating() const { return CurrentLevel >= ESanityLevel::Paranoid; }

protected:
    // ── Tunable properties (editable in Blueprint/editor) ─────────────────────

    /** Starting and maximum sanity value. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sanity|Config",
              meta=(ClampMin="1.0", ClampMax="100.0"))
    float MaxSanity = 100.0f;

    /** Passive drain per second during normal gameplay (darkness, isolation). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sanity|Config",
              meta=(ClampMin="0.0"))
    float PassiveDrainRate = 0.5f;

    /** Multiplier applied to drain when in complete darkness. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sanity|Config")
    float DarknessDrainMultiplier = 2.0f;

    /** Seconds between hallucination eligibility checks at Paranoid tier. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sanity|Config")
    float HallucinationCheckInterval = 8.0f;

    /** Chance (0–1) per interval to spawn a hallucination at Paranoid tier. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Sanity|Config",
              meta=(ClampMin="0.0", ClampMax="1.0"))
    float HallucinationChance = 0.35f;

private:
    // ── Runtime state ─────────────────────────────────────────────────────────
    float CurrentSanity;
    ESanityLevel CurrentLevel;

    /** Map of nearby enemies to their threat multipliers. */
    TMap<TWeakObjectPtr<AActor>, float> NearbyEnemies;

    float TimeSinceLastHallucinationCheck;
    bool  bInDarkness;

    // ── Internal helpers ──────────────────────────────────────────────────────
    void  TickPassiveDrain(float DeltaTime);
    void  TickHallucinationCheck(float DeltaTime);
    void  EvaluateSanityLevel();
    float ComputeEnemyProximityDrain() const;

    /** Convert a raw 0–100 sanity value to the appropriate ESanityLevel tier. */
    static ESanityLevel SanityToLevel(float Sanity);
};
