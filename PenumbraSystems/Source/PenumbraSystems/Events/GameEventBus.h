#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "GameEventBus.generated.h"

// ── Event Payload structs ─────────────────────────────────────────────────────

/** Base payload — all events inherit from this. */
USTRUCT(BlueprintType)
struct FGameEventPayload
{
    GENERATED_BODY()

    /** World time when this event was raised. */
    UPROPERTY(BlueprintReadOnly)
    float Timestamp = 0.0f;

    /** The actor that triggered the event (may be null). */
    UPROPERTY(BlueprintReadOnly)
    AActor* Instigator = nullptr;
};

USTRUCT(BlueprintType)
struct FEnemySpottedPayload : public FGameEventPayload
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) APawn*   SpottedPawn    = nullptr;
    UPROPERTY(BlueprintReadOnly) FVector  LocationSeen   = FVector::ZeroVector;
};

USTRUCT(BlueprintType)
struct FSanityEventPayload : public FGameEventPayload
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) float OldSanity = 100.0f;
    UPROPERTY(BlueprintReadOnly) float NewSanity = 100.0f;
};

USTRUCT(BlueprintType)
struct FHallucinationPayload : public FGameEventPayload
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) int32 Intensity = 1;
};

// ── Delegate types ────────────────────────────────────────────────────────────

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGameEvent_EnemySpotted,
    const FEnemySpottedPayload&, Payload);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGameEvent_SanityChanged,
    const FSanityEventPayload&, Payload);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGameEvent_Hallucination,
    const FHallucinationPayload&, Payload);

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FGameEvent_PlayerDied);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FGameEvent_PlayerEscaped);

// ── Event Bus ─────────────────────────────────────────────────────────────────

/**
 * UGameEventBus
 *
 * Global singleton event bus implementing the Observer pattern.
 * Systems publish events here; other systems subscribe without
 * knowing about each other — keeping coupling minimal.
 *
 * Usage:
 *
 *   // Subscribe (e.g. in a UI widget's BeginPlay):
 *   UGameEventBus::Get(World)->OnEnemySpotted.AddDynamic(
 *       this, &UHorrorHUD::HandleEnemySpotted);
 *
 *   // Publish (e.g. in EnemyAIController):
 *   FEnemySpottedPayload Payload;
 *   Payload.SpottedPawn  = Player;
 *   Payload.LocationSeen = Player->GetActorLocation();
 *   Payload.Timestamp    = GetWorld()->GetTimeSeconds();
 *   UGameEventBus::Get(World)->OnEnemySpotted.Broadcast(Payload);
 *
 * This pattern lets SanityComponent, AudioManager, PostProcessManager,
 * and HUD all react to the same events without direct references.
 */
UCLASS(BlueprintType)
class PENUMBRASYSTEMS_API UGameEventBus : public UObject
{
    GENERATED_BODY()

public:
    // ── Singleton access ──────────────────────────────────────────────────────

    /**
     * Retrieve (or create) the game-wide event bus.
     * Stored on the GameInstance to survive level transitions.
     */
    UFUNCTION(BlueprintPure, Category="EventBus",
              meta=(WorldContext="WorldContextObject"))
    static UGameEventBus* Get(const UObject* WorldContextObject);

    // ── Events ────────────────────────────────────────────────────────────────

    /** An enemy has confirmed sight of the player. */
    UPROPERTY(BlueprintAssignable, Category="EventBus|Combat")
    FGameEvent_EnemySpotted OnEnemySpotted;

    /** Player sanity value changed (use for post-process / audio reactions). */
    UPROPERTY(BlueprintAssignable, Category="EventBus|Sanity")
    FGameEvent_SanityChanged OnSanityChanged;

    /** A hallucination event should be spawned. */
    UPROPERTY(BlueprintAssignable, Category="EventBus|Sanity")
    FGameEvent_Hallucination OnHallucinationTriggered;

    /** Player was caught / killed. */
    UPROPERTY(BlueprintAssignable, Category="EventBus|Game")
    FGameEvent_PlayerDied OnPlayerDied;

    /** Player reached an escape trigger. */
    UPROPERTY(BlueprintAssignable, Category="EventBus|Game")
    FGameEvent_PlayerEscaped OnPlayerEscaped;

    // ── Convenience publishers ─────────────────────────────────────────────

    UFUNCTION(BlueprintCallable, Category="EventBus",
              meta=(WorldContext="WorldContextObject"))
    static void PublishEnemySpotted(const UObject* WorldContextObject,
                                    APawn* SpottedPawn,
                                    FVector LocationSeen,
                                    AActor* Instigator = nullptr);

    UFUNCTION(BlueprintCallable, Category="EventBus",
              meta=(WorldContext="WorldContextObject"))
    static void PublishSanityChanged(const UObject* WorldContextObject,
                                     float OldSanity, float NewSanity,
                                     AActor* Instigator = nullptr);

    UFUNCTION(BlueprintCallable, Category="EventBus",
              meta=(WorldContext="WorldContextObject"))
    static void PublishHallucination(const UObject* WorldContextObject,
                                     int32 Intensity,
                                     AActor* Instigator = nullptr);
};
