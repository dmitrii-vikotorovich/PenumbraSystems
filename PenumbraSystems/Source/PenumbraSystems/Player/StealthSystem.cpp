#include "Player/StealthSystem.h"
#include "Components/SanityComponent.h"
#include "AI/EnemyAIController.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"

// ── Constructor ───────────────────────────────────────────────────────────────

UStealthSystem::UStealthSystem()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickInterval = 0.05f;

    CurrentPosture   = EStealthPosture::Standing;
    CurrentHideSpot  = nullptr;
    CurrentBreath    = MaxBreath;
}

void UStealthSystem::BeginPlay()
{
    Super::BeginPlay();
    CurrentBreath = MaxBreath;
}

void UStealthSystem::TickComponent(float DeltaTime, ELevelTick TickType,
                                   FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    TickBreath(DeltaTime);
}

// ── Public API ────────────────────────────────────────────────────────────────

void UStealthSystem::ToggleCrouch()
{
    if (CurrentPosture == EStealthPosture::Hidden) return; // Can't toggle while hidden

    const EStealthPosture Target = (CurrentPosture == EStealthPosture::Crouching)
        ? EStealthPosture::Standing
        : EStealthPosture::Crouching;

    SetPosture(Target);

    // Drive the character movement component
    ACharacter* OwnerChar = Cast<ACharacter>(GetOwner());
    if (IsValid(OwnerChar))
    {
        if (Target == EStealthPosture::Crouching)
            OwnerChar->Crouch();
        else
            OwnerChar->UnCrouch();
    }
}

bool UStealthSystem::TryEnterHideSpot(AActor* HideSpotActor)
{
    if (!IsValid(HideSpotActor)) return false;
    if (CurrentHideSpot != nullptr) return false; // Already hidden

    CurrentHideSpot = HideSpotActor;
    SetPosture(EStealthPosture::Hidden);

    // Disable character movement while hidden
    ACharacter* OwnerChar = Cast<ACharacter>(GetOwner());
    if (IsValid(OwnerChar))
    {
        OwnerChar->GetCharacterMovement()->DisableMovement();

        // Snap player to hide spot location
        OwnerChar->SetActorLocation(
            HideSpotActor->GetActorLocation(),
            false, nullptr, ETeleportType::TeleportPhysics
        );
    }

    OnHideSpotChanged.Broadcast(true);
    return true;
}

void UStealthSystem::ExitHideSpot()
{
    if (!CurrentHideSpot) return;

    // Can't exit while holding breath — must release first
    if (IsHoldingBreath())
    {
        ReleaseBreath();
    }

    CurrentHideSpot = nullptr;
    SetPosture(EStealthPosture::Crouching); // Exit into crouch for smooth transition

    ACharacter* OwnerChar = Cast<ACharacter>(GetOwner());
    if (IsValid(OwnerChar))
    {
        OwnerChar->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    }

    OnHideSpotChanged.Broadcast(false);
}

void UStealthSystem::BeginHoldBreath()
{
    // Can only hold breath while inside a hide spot
    if (CurrentPosture != EStealthPosture::Hidden) return;
    if (CurrentBreath <= 0.0f) return;

    SetPosture(EStealthPosture::HoldBreath);
}

void UStealthSystem::ReleaseBreath()
{
    if (CurrentPosture != EStealthPosture::HoldBreath) return;

    SetPosture(EStealthPosture::Hidden);
}

void UStealthSystem::MakeFootstepNoise(float SurfaceMultiplier)
{
    const float Radius = GetNoiseRadius() * SurfaceMultiplier;
    if (Radius <= 0.0f) return;

    const FVector NoiseLocation = GetOwner()
        ? GetOwner()->GetActorLocation()
        : FVector::ZeroVector;

    NotifyNearbyAI(Radius, NoiseLocation);

    // Report noise to UE's perception system
    UAISense_Hearing::ReportNoiseEvent(
        GetWorld(),
        NoiseLocation,
        FMath::Clamp(Radius / StandingNoiseRadius, 0.0f, 1.0f),
        GetOwner(),
        0.0f,
        FName("Footstep")
    );
}

// ── Accessors ─────────────────────────────────────────────────────────────────

float UStealthSystem::GetNoiseRadius() const
{
    switch (CurrentPosture)
    {
        case EStealthPosture::Standing:    return StandingNoiseRadius;
        case EStealthPosture::Crouching:   return CrouchingNoiseRadius;
        case EStealthPosture::Hidden:      return HiddenNoiseRadius;
        case EStealthPosture::HoldBreath:  return HoldBreathNoiseRadius;
        default:                           return StandingNoiseRadius;
    }
}

// ── Private helpers ───────────────────────────────────────────────────────────

void UStealthSystem::TickBreath(float DeltaTime)
{
    if (CurrentPosture == EStealthPosture::HoldBreath)
    {
        // Drain breath while holding
        CurrentBreath = FMath::Max(CurrentBreath - DeltaTime, 0.0f);

        // Panic state: drain sanity when breath is almost gone
        if (CurrentBreath < MaxBreath * 0.1f)
        {
            if (USanityComponent* Sanity =
                    GetOwner()->FindComponentByClass<USanityComponent>())
            {
                Sanity->ApplySanityDrain(PanicSanityDrain * DeltaTime);
            }
        }

        // Force release if out of breath
        if (FMath::IsNearlyZero(CurrentBreath))
        {
            ReleaseBreath();
        }
    }
    else
    {
        // Recover breath passively
        const float RecoveryPerSec = MaxBreath / BreathRecoveryRate;
        CurrentBreath = FMath::Min(CurrentBreath + RecoveryPerSec * DeltaTime, MaxBreath);
    }

    OnBreathChanged.Broadcast(GetBreathPercent());
}

void UStealthSystem::SetPosture(EStealthPosture NewPosture)
{
    if (NewPosture == CurrentPosture) return;

    const EStealthPosture Old = CurrentPosture;
    CurrentPosture = NewPosture;
    OnPostureChanged.Broadcast(Old, NewPosture);
}

void UStealthSystem::NotifyNearbyAI(float NoiseRadius, FVector Location)
{
    // Iterate all AI controllers in the world and notify those in range
    for (TActorIterator<AEnemyAIController> It(GetWorld()); It; ++It)
    {
        AEnemyAIController* AI = *It;
        if (!IsValid(AI)) continue;

        APawn* AIPawn = AI->GetPawn();
        if (!IsValid(AIPawn)) continue;

        const float Distance = FVector::Dist(AIPawn->GetActorLocation(), Location);
        if (Distance <= NoiseRadius)
        {
            const float Loudness = 1.0f - (Distance / NoiseRadius); // 1.0 at source, 0 at edge
            AI->HearSound(Location, Loudness);
        }
    }
}
