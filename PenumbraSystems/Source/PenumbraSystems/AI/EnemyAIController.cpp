#include "AI/EnemyAIController.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Perception/AISenseConfig_Hearing.h"
#include "Navigation/PathFollowingComponent.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"

// ── Constructor ───────────────────────────────────────────────────────────────

AEnemyAIController::AEnemyAIController()
{
    PrimaryActorTick.bCanEverTick = true;

    // ── Perception setup ──────────────────────────────────────────────────────
    PerceptionComponent = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("AIPerception"));
    SetPerceptionComponent(*PerceptionComponent);

    // Sight config
    UAISenseConfig_Sight* SightConfig = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("SightConfig"));
    SightConfig->SightRadius                 = 2000.0f;
    SightConfig->LoseSightRadius             = 2400.0f;
    SightConfig->PeripheralVisionAngleDegrees = 65.0f;
    SightConfig->DetectionByAffiliation.bDetectEnemies   = true;
    SightConfig->DetectionByAffiliation.bDetectNeutrals  = true;
    SightConfig->DetectionByAffiliation.bDetectFriendlies = true;
    PerceptionComponent->ConfigureSense(*SightConfig);

    // Hearing config
    UAISenseConfig_Hearing* HearingConfig = CreateDefaultSubobject<UAISenseConfig_Hearing>(TEXT("HearingConfig"));
    HearingConfig->HearingRange = 1500.0f;
    HearingConfig->DetectionByAffiliation.bDetectEnemies    = true;
    HearingConfig->DetectionByAffiliation.bDetectNeutrals   = true;
    HearingConfig->DetectionByAffiliation.bDetectFriendlies = true;
    PerceptionComponent->ConfigureSense(*HearingConfig);

    PerceptionComponent->SetDominantSense(SightConfig->GetSenseImplementation());

    // ── Initial state ─────────────────────────────────────────────────────────
    CurrentState        = EEnemyAIState::Idle;
    CurrentPatrolIndex  = 0;
    TrackedPlayer       = nullptr;
    StateTimer          = 0.0f;
    SightAccumulator    = 0.0f;
    bWaitingAtWaypoint  = false;
}

// ── Lifecycle ─────────────────────────────────────────────────────────────────

void AEnemyAIController::BeginPlay()
{
    Super::BeginPlay();

    PerceptionComponent->OnPerceptionUpdated.AddDynamic(
        this, &AEnemyAIController::OnPerceptionUpdated);

    // Begin patrolling if waypoints are configured
    if (PatrolPoints.Num() > 0)
    {
        TransitionToState(EEnemyAIState::Patrol);
    }
}

void AEnemyAIController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);
}

void AEnemyAIController::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    StateTimer += DeltaTime;

    switch (CurrentState)
    {
        case EEnemyAIState::Idle:    TickIdle(DeltaTime);    break;
        case EEnemyAIState::Patrol:  TickPatrol(DeltaTime);  break;
        case EEnemyAIState::Alert:   TickAlert(DeltaTime);   break;
        case EEnemyAIState::Chase:   TickChase(DeltaTime);   break;
        case EEnemyAIState::Search:  TickSearch(DeltaTime);  break;
        case EEnemyAIState::GiveUp:  TickGiveUp(DeltaTime);  break;
        default: break;
    }
}

// ── State machine ─────────────────────────────────────────────────────────────

void AEnemyAIController::TransitionToState(EEnemyAIState NewState)
{
    if (NewState == CurrentState) return;

    const EEnemyAIState OldState = CurrentState;
    CurrentState = NewState;
    StateTimer   = 0.0f;

    // State entry actions
    switch (NewState)
    {
        case EEnemyAIState::Patrol:
            SightAccumulator = 0.0f;
            MoveToNextPatrolPoint();
            break;

        case EEnemyAIState::Chase:
            if (TrackedPlayer)
            {
                MoveToActor(TrackedPlayer, 80.0f); // stop 80 units from player
                OnPlayerSpotted.Broadcast(TrackedPlayer);
            }
            break;

        case EEnemyAIState::Search:
            BeginSearchAtLocation(LastKnownPlayerLocation);
            break;

        case EEnemyAIState::GiveUp:
            StopMovement();
            break;

        default:
            break;
    }

    OnAIStateChanged.Broadcast(OldState, NewState);
}

// ── Per-state tick ────────────────────────────────────────────────────────────

void AEnemyAIController::TickIdle(float DeltaTime)
{
    // After a brief idle, start patrolling if waypoints exist
    if (StateTimer > 3.0f && PatrolPoints.Num() > 0)
    {
        TransitionToState(EEnemyAIState::Patrol);
    }
}

void AEnemyAIController::TickPatrol(float DeltaTime)
{
    if (bWaitingAtWaypoint) return;

    // Check if we've reached the current waypoint
    if (GetMoveStatus() == EPathFollowingStatus::Idle)
    {
        bWaitingAtWaypoint = true;

        // Wait at waypoint then advance
        FTimerHandle WaitHandle;
        GetWorld()->GetTimerManager().SetTimer(WaitHandle, [this]()
        {
            bWaitingAtWaypoint = false;
            CurrentPatrolIndex = (CurrentPatrolIndex + 1) % PatrolPoints.Num();
            MoveToNextPatrolPoint();
        }, PatrolWaitTime, false);
    }
}

void AEnemyAIController::TickAlert(float DeltaTime)
{
    // Alert times out — return to patrol if nothing confirmed
    if (StateTimer > 5.0f)
    {
        SightAccumulator = 0.0f;
        TransitionToState(EEnemyAIState::Patrol);
    }
}

void AEnemyAIController::TickChase(float DeltaTime)
{
    if (!IsValid(TrackedPlayer))
    {
        TransitionToState(EEnemyAIState::Search);
        return;
    }

    // Continuously update movement target while chasing
    MoveToActor(TrackedPlayer, 80.0f);
    LastKnownPlayerLocation = TrackedPlayer->GetActorLocation();
}

void AEnemyAIController::TickSearch(float DeltaTime)
{
    // Search timeout — give up and return to patrol
    if (StateTimer > SearchTimeout)
    {
        TransitionToState(EEnemyAIState::GiveUp);
        return;
    }

    // If we've reached the search point, sweep to a nearby random location
    if (GetMoveStatus() == EPathFollowingStatus::Idle)
    {
        const FVector RandomOffset = FMath::VRand() * FMath::FRandRange(200.0f, SearchRadius);
        const FVector SearchTarget = LastKnownPlayerLocation + RandomOffset;
        MoveToLocation(SearchTarget, 50.0f);
    }
}

void AEnemyAIController::TickGiveUp(float DeltaTime)
{
    // Brief hesitation, then resume patrol
    if (StateTimer > 3.0f)
    {
        TrackedPlayer = nullptr;
        TransitionToState(EEnemyAIState::Patrol);
    }
}

// ── Perception callbacks ──────────────────────────────────────────────────────

void AEnemyAIController::OnPerceptionUpdated(const TArray<AActor*>& UpdatedActors)
{
    for (AActor* Actor : UpdatedActors)
    {
        FActorPerceptionBlueprintInfo Info;
        PerceptionComponent->GetActorsPerception(Actor, Info);

        for (const FAIStimulus& Stimulus : Info.LastSensedStimuli)
        {
            if (Stimulus.Type == UAISense::GetSenseID<UAISense_Sight>())
            {
                HandleSightStimulus(Actor, Stimulus.WasSuccessfullySensed());
            }
        }
    }
}

void AEnemyAIController::HandleSightStimulus(AActor* SensedActor, bool bCurrentlySensed)
{
    APawn* SensedPawn = Cast<APawn>(SensedActor);
    if (!SensedPawn || !SensedPawn->IsPlayerControlled()) return;

    if (bCurrentlySensed)
    {
        // Accumulate sight time — sanity affects how quickly we confirm
        const float PerceptionMult = GetSanityPerceptionMultiplier();
        SightAccumulator += GetWorld()->GetDeltaSeconds() * PerceptionMult;

        LastKnownPlayerLocation = SensedPawn->GetActorLocation();

        if (SightAccumulator >= SightConfirmationTime)
        {
            TrackedPlayer = SensedPawn;
            TransitionToState(EEnemyAIState::Chase);
        }
        else if (CurrentState == EEnemyAIState::Patrol ||
                 CurrentState == EEnemyAIState::Idle)
        {
            TransitionToState(EEnemyAIState::Alert);
        }
    }
    else
    {
        // Lost sight
        SightAccumulator = 0.0f;

        if (CurrentState == EEnemyAIState::Chase)
        {
            TransitionToState(EEnemyAIState::Search);
        }
    }
}

// ── External stimulus ─────────────────────────────────────────────────────────

void AEnemyAIController::HearSound(FVector SoundLocation, float Loudness)
{
    if (Loudness < HearingThreshold) return;

    // Only react to sound if not already chasing
    if (CurrentState == EEnemyAIState::Chase) return;

    LastKnownPlayerLocation = SoundLocation;
    TransitionToState(EEnemyAIState::Alert);
    MoveToLocation(SoundLocation, 50.0f);
}

void AEnemyAIController::ForceStateTransition(EEnemyAIState NewState)
{
    TransitionToState(NewState);
}

// ── Navigation helpers ────────────────────────────────────────────────────────

void AEnemyAIController::MoveToNextPatrolPoint()
{
    AActor* Target = GetCurrentPatrolTarget();
    if (IsValid(Target))
    {
        MoveToActor(Target, 50.0f);
    }
}

void AEnemyAIController::BeginSearchAtLocation(FVector Location)
{
    MoveToLocation(Location, 50.0f);
}

AActor* AEnemyAIController::GetCurrentPatrolTarget() const
{
    if (PatrolPoints.Num() == 0) return nullptr;
    return PatrolPoints[CurrentPatrolIndex % PatrolPoints.Num()];
}

// ── Sanity integration ────────────────────────────────────────────────────────

float AEnemyAIController::GetSanityPerceptionMultiplier() const
{
    USanityComponent* Sanity = GetPlayerSanityComponent();
    if (!Sanity) return 1.0f;

    switch (Sanity->GetCurrentLevel())
    {
        case ESanityLevel::Stable:   return 1.0f;
        case ESanityLevel::Uneasy:   return 1.2f;
        case ESanityLevel::Paranoid: return 1.5f;
        case ESanityLevel::Breaking: return 2.0f;
        default:                     return 1.0f;
    }
}

USanityComponent* AEnemyAIController::GetPlayerSanityComponent() const
{
    APawn* Player = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
    if (!IsValid(Player)) return nullptr;

    return Player->FindComponentByClass<USanityComponent>();
}

bool AEnemyAIController::IsHostile() const
{
    return CurrentState == EEnemyAIState::Chase ||
           CurrentState == EEnemyAIState::Search;
}
