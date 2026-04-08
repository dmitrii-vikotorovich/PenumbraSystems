#include "Events/GameEventBus.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

// ── Singleton access ──────────────────────────────────────────────────────────

UGameEventBus* UGameEventBus::Get(const UObject* WorldContextObject)
{
    UGameInstance* GI = UGameplayStatics::GetGameInstance(WorldContextObject);
    if (!IsValid(GI)) return nullptr;

    // Look for an existing bus stored as a subsystem-style property
    // In a full implementation this would use a GameInstanceSubsystem.
    // For clarity we use a named property on GameInstance via reflection.
    static const FName BusPropertyName(TEXT("EventBus"));

    UGameEventBus* ExistingBus = Cast<UGameEventBus>(
        StaticFindObjectFast(UGameEventBus::StaticClass(), GI, BusPropertyName));

    if (IsValid(ExistingBus)) return ExistingBus;

    // Create and register a new bus
    UGameEventBus* NewBus = NewObject<UGameEventBus>(GI, BusPropertyName);
    return NewBus;
}

// ── Convenience publishers ────────────────────────────────────────────────────

void UGameEventBus::PublishEnemySpotted(const UObject* WorldContextObject,
                                        APawn* SpottedPawn,
                                        FVector LocationSeen,
                                        AActor* Instigator)
{
    UGameEventBus* Bus = Get(WorldContextObject);
    if (!Bus) return;

    FEnemySpottedPayload Payload;
    Payload.Timestamp    = UGameplayStatics::GetTimeSeconds(WorldContextObject);
    Payload.Instigator   = Instigator;
    Payload.SpottedPawn  = SpottedPawn;
    Payload.LocationSeen = LocationSeen;

    Bus->OnEnemySpotted.Broadcast(Payload);
}

void UGameEventBus::PublishSanityChanged(const UObject* WorldContextObject,
                                         float OldSanity, float NewSanity,
                                         AActor* Instigator)
{
    UGameEventBus* Bus = Get(WorldContextObject);
    if (!Bus) return;

    FSanityEventPayload Payload;
    Payload.Timestamp  = UGameplayStatics::GetTimeSeconds(WorldContextObject);
    Payload.Instigator = Instigator;
    Payload.OldSanity  = OldSanity;
    Payload.NewSanity  = NewSanity;

    Bus->OnSanityChanged.Broadcast(Payload);
}

void UGameEventBus::PublishHallucination(const UObject* WorldContextObject,
                                         int32 Intensity,
                                         AActor* Instigator)
{
    UGameEventBus* Bus = Get(WorldContextObject);
    if (!Bus) return;

    FHallucinationPayload Payload;
    Payload.Timestamp  = UGameplayStatics::GetTimeSeconds(WorldContextObject);
    Payload.Instigator = Instigator;
    Payload.Intensity  = Intensity;

    Bus->OnHallucinationTriggered.Broadcast(Payload);
}
