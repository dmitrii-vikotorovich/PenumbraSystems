#include "Camera/CameraSystem.h"
#include "Components/SanityComponent.h"

UCameraSystem::UCameraSystem()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickInterval = 0.05f;

    CurrentMode              = ECameraMode::Off;
    CurrentBattery           = MaxBattery;
    SpareBatteries           = 2;
    bLowBatteryWarningActive = false;
}

void UCameraSystem::BeginPlay()
{
    Super::BeginPlay();
    CurrentBattery = MaxBattery;
}

void UCameraSystem::TickComponent(float DeltaTime, ELevelTick TickType,
                                  FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (CurrentMode != ECameraMode::Off)
    {
        TickBatteryDrain(DeltaTime);
    }
}

// ── Public API ────────────────────────────────────────────────────────────────

void UCameraSystem::ToggleCamera()
{
    if (CurrentMode == ECameraMode::Off)
    {
        // Only power on if we have battery
        if (CurrentBattery > 0.0f || SpareBatteries > 0)
        {
            if (CurrentBattery <= 0.0f) TrySwapBattery();
            SetCameraMode(ECameraMode::Normal);
        }
    }
    else
    {
        // Power off — also exits night vision
        SetCameraMode(ECameraMode::Off);
    }
}

void UCameraSystem::ToggleNightVision()
{
    if (CurrentMode == ECameraMode::Off) return;
    if (CurrentBattery <= 0.0f) return;

    const ECameraMode Target = (CurrentMode == ECameraMode::NightVision)
        ? ECameraMode::Normal
        : ECameraMode::NightVision;

    SetCameraMode(Target);
}

void UCameraSystem::PickUpBattery(int32 BatteryCount)
{
    const int32 Previous = SpareBatteries;
    SpareBatteries = FMath::Min(SpareBatteries + BatteryCount, MaxSpareBatteries);

    // If camera was dead, auto-swap to get it running
    if (CurrentBattery <= 0.0f && SpareBatteries > 0)
    {
        TrySwapBattery();
    }

    OnBatteryPickedUp.Broadcast(SpareBatteries);
}

// ── Private helpers ───────────────────────────────────────────────────────────

void UCameraSystem::TickBatteryDrain(float DeltaTime)
{
    const float DrainRate = (CurrentMode == ECameraMode::NightVision)
        ? NightVisionDrainRate
        : NormalDrainRate;

    CurrentBattery = FMath::Max(CurrentBattery - DrainRate * DeltaTime, 0.0f);

    // Low battery warning
    const bool bIsLow = GetBatteryPercent() <= LowBatteryWarningThreshold;
    if (bIsLow && !bLowBatteryWarningActive)
    {
        bLowBatteryWarningActive = true;
        // Warning delegate would fire here — hooked by UI system
    }
    else if (!bIsLow)
    {
        bLowBatteryWarningActive = false;
    }

    // Dead battery — try swapping, otherwise shut off
    if (FMath::IsNearlyZero(CurrentBattery))
    {
        if (!TrySwapBattery()) // returns false if no spares
        {
            SetCameraMode(ECameraMode::Off);

            // Camera dying in darkness drains sanity (Outlast tension)
            if (USanityComponent* Sanity =
                    GetOwner()->FindComponentByClass<USanityComponent>())
            {
                Sanity->ApplySanityDrain(15.0f, /*bInstant=*/true);
            }
        }
    }

    OnBatteryChanged.Broadcast(GetBatteryPercent());
}

bool UCameraSystem::TrySwapBattery()
{
    if (SpareBatteries <= 0) return false;

    --SpareBatteries;
    CurrentBattery           = MaxBattery;
    bLowBatteryWarningActive = false;
    return true;
}

void UCameraSystem::SetCameraMode(ECameraMode NewMode)
{
    if (NewMode == CurrentMode) return;
    CurrentMode = NewMode;
    OnCameraModeChanged.Broadcast(NewMode);
}
