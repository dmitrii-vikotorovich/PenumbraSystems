#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CameraSystem.generated.h"

// ── Enumerations ──────────────────────────────────────────────────────────────

UENUM(BlueprintType)
enum class ECameraMode : uint8
{
    Off             UMETA(DisplayName = "Off"),
    Normal          UMETA(DisplayName = "Normal"),
    NightVision     UMETA(DisplayName = "NightVision")    // Drains battery fast
};

// ── Delegates ─────────────────────────────────────────────────────────────────

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBatteryChanged,   float, BatteryPercent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCameraModeChanged, ECameraMode, NewMode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBatteryPickedUp,  int32, BatteriesRemaining);

// ── Component ─────────────────────────────────────────────────────────────────

/**
 * UCameraSystem
 *
 * Simulates Outlast's iconic camcorder mechanic:
 *  - Normal mode: passive battery drain, good visibility in lit areas.
 *  - Night Vision mode: heavy battery drain, see in darkness.
 *  - Battery management: pickup system, low-battery UI warnings.
 *  - Evidence capture: screenshot/tag world events (extensible).
 *
 * Hooks into SanityComponent: darkness + low battery = accelerated sanity drain.
 */
UCLASS(ClassGroup=(Horror), meta=(BlueprintSpawnableComponent))
class PENUMBRASYSTEMS_API UCameraSystem : public UActorComponent
{
    GENERATED_BODY()

public:
    UCameraSystem();

    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
                               FActorComponentTickFunction* ThisTickFunction) override;

    // ── Delegates ─────────────────────────────────────────────────────────────
    UPROPERTY(BlueprintAssignable, Category="Camera|Events")
    FOnBatteryChanged OnBatteryChanged;

    UPROPERTY(BlueprintAssignable, Category="Camera|Events")
    FOnCameraModeChanged OnCameraModeChanged;

    UPROPERTY(BlueprintAssignable, Category="Camera|Events")
    FOnBatteryPickedUp OnBatteryPickedUp;

    // ── Public API ────────────────────────────────────────────────────────────

    /** Toggle camera on/off. */
    UFUNCTION(BlueprintCallable, Category="Camera")
    void ToggleCamera();

    /** Toggle night vision (requires camera to be on and battery > 0). */
    UFUNCTION(BlueprintCallable, Category="Camera")
    void ToggleNightVision();

    /**
     * Pick up a battery from the world.
     * @param BatteryCount Number of batteries in this pickup.
     */
    UFUNCTION(BlueprintCallable, Category="Camera")
    void PickUpBattery(int32 BatteryCount = 1);

    // ── Accessors ─────────────────────────────────────────────────────────────
    UFUNCTION(BlueprintPure, Category="Camera")
    float GetBatteryPercent() const { return CurrentBattery / MaxBattery; }

    UFUNCTION(BlueprintPure, Category="Camera")
    int32 GetSpareBatteries() const { return SpareBatteries; }

    UFUNCTION(BlueprintPure, Category="Camera")
    ECameraMode GetCameraMode() const { return CurrentMode; }

    UFUNCTION(BlueprintPure, Category="Camera")
    bool IsNightVisionActive() const { return CurrentMode == ECameraMode::NightVision; }

    UFUNCTION(BlueprintPure, Category="Camera")
    bool IsCameraOn() const { return CurrentMode != ECameraMode::Off; }

protected:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Camera|Config")
    float MaxBattery = 100.0f;

    /** Battery drain per second in Normal mode. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Camera|Config")
    float NormalDrainRate = 1.5f;

    /** Battery drain per second in Night Vision mode. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Camera|Config")
    float NightVisionDrainRate = 6.0f;

    /** Max spare batteries the player can carry. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Camera|Config")
    int32 MaxSpareBatteries = 6;

    /** Battery % threshold below which low-battery warnings trigger. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Camera|Config",
              meta=(ClampMin="0.0", ClampMax="1.0"))
    float LowBatteryWarningThreshold = 0.15f;

private:
    ECameraMode CurrentMode;
    float       CurrentBattery;
    int32       SpareBatteries;
    bool        bLowBatteryWarningActive;

    void TickBatteryDrain(float DeltaTime);
    void TrySwapBattery();
    void SetCameraMode(ECameraMode NewMode);
};
