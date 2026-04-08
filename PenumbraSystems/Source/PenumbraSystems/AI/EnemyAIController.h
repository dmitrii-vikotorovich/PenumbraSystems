#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "Perception/AIPerceptionComponent.h"
#include "Components/SanityComponent.h"
#include "EnemyAIController.generated.h"

// ── Enumerations ──────────────────────────────────────────────────────────────

/**
 * The enemy's active behavioral state.
 *
 * Transition diagram:
 *
 *   [Idle] ──sight/sound──> [Alert] ──confirmed──> [Chase]
 *      ^                        |                      |
 *      |                   timeout                  lost sight
 *      |                        v                      v
 *   [Patrol] <──cleared──  [Search] <────────────── [Search]
 *                               |
 *                           give up (timeout)
 *                               |
 *                           [Patrol]
 */
UENUM(BlueprintType)
enum class EEnemyAIState : uint8
{
    Idle        UMETA(DisplayName = "Idle"),
    Patrol      UMETA(DisplayName = "Patrol"),
    Alert       UMETA(DisplayName = "Alert"),       // Heard something — investigating
    Chase       UMETA(DisplayName = "Chase"),       // Actively pursuing player
    Search      UMETA(DisplayName = "Search"),      // Lost player — sweeping last known pos
    GiveUp      UMETA(DisplayName = "GiveUp")       // Returning to patrol after failed search
};

// ── Delegates ─────────────────────────────────────────────────────────────────

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnAIStateChanged,
    EEnemyAIState, OldState,
    EEnemyAIState, NewState
);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
    FOnPlayerSpotted,
    APawn*, SpottedPawn
);

// ── Controller ────────────────────────────────────────────────────────────────

/**
 * AEnemyAIController
 *
 * Finite State Machine controller for horror game enemies.
 * Designed to replicate the relentless, hunt-search-patrol loop
 * seen in Outlast (Walrider, Chris Walker) and Silent Hill enemies.
 *
 * Key design decisions:
 *  - State logic is isolated per-state in private helpers for readability.
 *  - Perception is handled via UE5's AIPerception system (sight + hearing).
 *  - Sanity awareness: when the player's sanity is low, the AI becomes
 *    more perceptive (shorter detection time, wider search radius).
 *  - Blueprint-assignable patrol points for level designer control.
 */
UCLASS()
class PENUMBRASYSTEMS_API AEnemyAIController : public AAIController
{
    GENERATED_BODY()

public:
    AEnemyAIController();

    // ── Lifecycle ─────────────────────────────────────────────────────────────
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaTime) override;
    virtual void OnPossess(APawn* InPawn) override;

    // ── Delegates ─────────────────────────────────────────────────────────────
    UPROPERTY(BlueprintAssignable, Category="AI|Events")
    FOnAIStateChanged OnAIStateChanged;

    UPROPERTY(BlueprintAssignable, Category="AI|Events")
    FOnPlayerSpotted OnPlayerSpotted;

    // ── Public API ────────────────────────────────────────────────────────────

    /** Force an immediate state transition (useful for scripted sequences). */
    UFUNCTION(BlueprintCallable, Category="AI")
    void ForceStateTransition(EEnemyAIState NewState);

    /** Notify this AI of a sound event at a world location. */
    UFUNCTION(BlueprintCallable, Category="AI")
    void HearSound(FVector SoundLocation, float Loudness);

    UFUNCTION(BlueprintPure, Category="AI")
    EEnemyAIState GetCurrentState() const { return CurrentState; }

    UFUNCTION(BlueprintPure, Category="AI")
    bool IsHostile() const;

protected:
    // ── Patrol configuration ──────────────────────────────────────────────────

    /** Ordered patrol waypoints assigned by the level designer. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="AI|Patrol")
    TArray<AActor*> PatrolPoints;

    /** How long (seconds) the enemy waits at each patrol waypoint. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="AI|Patrol")
    float PatrolWaitTime = 2.5f;

    // ── Detection configuration ───────────────────────────────────────────────

    /** Seconds of continuous sight before transitioning Idle/Alert → Chase. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="AI|Detection")
    float SightConfirmationTime = 1.2f;

    /** Search sweep radius around the player's last known position. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="AI|Detection")
    float SearchRadius = 800.0f;

    /** Seconds spent searching before giving up. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="AI|Detection")
    float SearchTimeout = 20.0f;

    /** Minimum loudness (0–1) required to trigger an Alert from hearing. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="AI|Detection")
    float HearingThreshold = 0.3f;

private:
    // ── Runtime state ─────────────────────────────────────────────────────────
    EEnemyAIState CurrentState;
    int32         CurrentPatrolIndex;

    APawn*  TrackedPlayer;
    FVector LastKnownPlayerLocation;

    float   StateTimer;           // How long we've been in the current state
    float   SightAccumulator;     // Accumulated sight time toward confirmation
    bool    bWaitingAtWaypoint;

    // ── Perception component ──────────────────────────────────────────────────
    UPROPERTY(VisibleAnywhere, Category="AI|Perception")
    UAIPerceptionComponent* PerceptionComponent;

    // ── State machine ─────────────────────────────────────────────────────────
    void TransitionToState(EEnemyAIState NewState);

    void TickIdle(float DeltaTime);
    void TickPatrol(float DeltaTime);
    void TickAlert(float DeltaTime);
    void TickChase(float DeltaTime);
    void TickSearch(float DeltaTime);
    void TickGiveUp(float DeltaTime);

    // ── Perception callbacks ──────────────────────────────────────────────────
    UFUNCTION()
    void OnPerceptionUpdated(const TArray<AActor*>& UpdatedActors);

    void HandleSightStimulus(AActor* SensedActor, bool bCurrentlySensed);

    // ── Navigation helpers ────────────────────────────────────────────────────
    void MoveToNextPatrolPoint();
    void BeginSearchAtLocation(FVector Location);
    AActor* GetCurrentPatrolTarget() const;

    // ── Sanity integration ────────────────────────────────────────────────────

    /**
     * Returns a perception multiplier based on the player's sanity.
     * At Breaking sanity the enemy is more perceptive:
     *   Stable   → 1.0x (normal)
     *   Uneasy   → 1.2x
     *   Paranoid → 1.5x
     *   Breaking → 2.0x
     */
    float GetSanityPerceptionMultiplier() const;

    USanityComponent* GetPlayerSanityComponent() const;
};
