#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "StealthSystem.generated.h"

// ── Forward declarations ──────────────────────────────────────────────────────
class UPhysicsHandleComponent;
class UCapsuleComponent;

// ── Enumerations ──────────────────────────────────────────────────────────────

/**
 * The player's current stealth posture.
 * Affects noise radius, movement speed, and hide eligibility.
 */
UENUM(BlueprintType)
enum class EStealthPosture : uint8
{
    Standing    UMETA(DisplayName = "Standing"),    // Full noise, full speed
    Crouching   UMETA(DisplayName = "Crouching"),   // Reduced noise, slower
    Hidden      UMETA(DisplayName = "Hidden"),       // Inside a hide spot, near-zero noise
    HoldBreath  UMETA(DisplayName = "HoldBreath")   // Hidden + breath held (Outlast mechanic)
};

// ── Delegates ─────────────────────────────────────────────────────────────────

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnPostureChanged,
    EStealthPosture, OldPosture,
    EStealthPosture, NewPosture
);

/** Fired when breath hold oxygen changes — bind to UI stamina bar. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnBreathChanged,
    float, BreathPercent
);

/** Fired when a hide spot is entered or exited. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnHideSpotChanged,
    bool, bEnteredHideSpot
);

// ── Component ─────────────────────────────────────────────────────────────────

/**
 * UStealthSystem
 *
 * Handles the player's stealth mechanics including:
 *  - Crouching and posture management
 *  - Hide spot entry/exit (lockers, under beds, in shadows)
 *  - Breath-holding mechanic (hold to reduce detection while hidden)
 *  - Noise radius calculation (broadcast to nearby AI controllers)
 *  - Footstep noise events with surface-material awareness
 *
 * Designed to replicate Outlast's core tension loop:
 * Sprint → Hide → Hold Breath → Survive.
 */
UCLASS(ClassGroup=(Horror), meta=(BlueprintSpawnableComponent))
class PENUMBRASYSTEMS_API UStealthSystem : public UActorComponent
{
    GENERATED_BODY()

public:
    UStealthSystem();

    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
                               FActorComponentTickFunction* ThisTickFunction) override;

    // ── Delegates ─────────────────────────────────────────────────────────────
    UPROPERTY(BlueprintAssignable, Category="Stealth|Events")
    FOnPostureChanged OnPostureChanged;

    UPROPERTY(BlueprintAssignable, Category="Stealth|Events")
    FOnBreathChanged OnBreathChanged;

    UPROPERTY(BlueprintAssignable, Category="Stealth|Events")
    FOnHideSpotChanged OnHideSpotChanged;

    // ── Public API ────────────────────────────────────────────────────────────

    /** Toggle crouch — call from input binding. */
    UFUNCTION(BlueprintCallable, Category="Stealth")
    void ToggleCrouch();

    /**
     * Attempt to enter a hide spot actor.
     * @return true if successfully entered.
     */
    UFUNCTION(BlueprintCallable, Category="Stealth")
    bool TryEnterHideSpot(AActor* HideSpotActor);

    /** Exit the current hide spot. */
    UFUNCTION(BlueprintCallable, Category="Stealth")
    void ExitHideSpot();

    /** Begin holding breath (only valid while Hidden). */
    UFUNCTION(BlueprintCallable, Category="Stealth")
    void BeginHoldBreath();

    /** Release held breath. */
    UFUNCTION(BlueprintCallable, Category="Stealth")
    void ReleaseBreath();

    /**
     * Register a footstep noise at the player's current location.
     * Automatically broadcasts to nearby AI via the event bus.
     * @param SurfaceMultiplier 0=silent, 1=normal, >1=loud (gravel, metal, etc.)
     */
    UFUNCTION(BlueprintCallable, Category="Stealth")
    void MakeFootstepNoise(float SurfaceMultiplier = 1.0f);

    // ── Accessors ─────────────────────────────────────────────────────────────
    UFUNCTION(BlueprintPure, Category="Stealth")
    EStealthPosture GetPosture() const { return CurrentPosture; }

    UFUNCTION(BlueprintPure, Category="Stealth")
    float GetNoiseRadius() const;

    UFUNCTION(BlueprintPure, Category="Stealth")
    float GetBreathPercent() const { return CurrentBreath / MaxBreath; }

    UFUNCTION(BlueprintPure, Category="Stealth")
    bool IsHidden() const { return CurrentHideSpot != nullptr; }

    UFUNCTION(BlueprintPure, Category="Stealth")
    bool IsHoldingBreath() const { return CurrentPosture == EStealthPosture::HoldBreath; }

protected:
    // ── Config ────────────────────────────────────────────────────────────────

    /** Noise radius while standing and walking (UE units). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stealth|Config")
    float StandingNoiseRadius = 600.0f;

    /** Noise radius while crouching. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stealth|Config")
    float CrouchingNoiseRadius = 250.0f;

    /** Noise radius while inside a hide spot (never zero — breathing is audible). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stealth|Config")
    float HiddenNoiseRadius = 80.0f;

    /** Noise radius while holding breath inside a hide spot. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stealth|Config")
    float HoldBreathNoiseRadius = 15.0f;

    /** Maximum breath hold time in seconds. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stealth|Config",
              meta=(ClampMin="1.0"))
    float MaxBreath = 8.0f;

    /** Seconds to recover full breath after releasing. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stealth|Config")
    float BreathRecoveryRate = 3.0f;

    /** Penalty sanity drain per second from holding breath too long (below 10%). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stealth|Config")
    float PanicSanityDrain = 5.0f;

private:
    EStealthPosture CurrentPosture;
    AActor*         CurrentHideSpot;
    float           CurrentBreath;

    void TickBreath(float DeltaTime);
    void SetPosture(EStealthPosture NewPosture);
    void NotifyNearbyAI(float NoiseRadius, FVector Location);
};
