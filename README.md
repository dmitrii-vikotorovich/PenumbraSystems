# 🎮 Penumbra Systems
### Horror Game Systems Framework — Unreal Engine 5 / C++

A collection of production-quality C++ game systems built for a first-person
psychological horror game inspired by **Silent Hill** and **Outlast**.
Developed as part of an ongoing capstone project at UC San Diego.

---

## 🧠 Systems Overview

| System | Description | Key Patterns |
|---|---|---|
| `SanityComponent` | Player psychological state machine driving hallucinations and AI perception | Component, Observer, State |
| `EnemyAIController` | FSM pursuer AI (Patrol → Alert → Chase → Search → Give Up) | FSM, Strategy, Perception |
| `StealthSystem` | Hide spots, breath-holding, noise radius, crouch management | Component, Observer |
| `CameraSystem` | Camcorder with night vision, battery drain, and spare management | Component, Resource Mgmt |
| `GameEventBus` | Decoupled global event system connecting all subsystems | Observer, Singleton |

---

## 🏗️ Architecture

```
PenumbraSystems/
└── Source/
    └── PenumbraSystems/
        ├── AI/
        │   ├── EnemyAIController.h/.cpp     ← FSM AI pursuer
        ├── Components/
        │   ├── SanityComponent.h/.cpp       ← Psychological state
        ├── Player/
        │   ├── StealthSystem.h/.cpp         ← Stealth & hiding
        ├── Camera/
        │   ├── CameraSystem.h/.cpp          ← Camcorder resource mgmt
        └── Events/
            ├── GameEventBus.h/.cpp          ← Decoupled event system
```

Systems are intentionally decoupled — they communicate via the `GameEventBus`
and UE5's `Dynamic Multicast Delegates` rather than direct references.
This keeps each system independently testable and extensible.

---

## 🔍 System Deep Dives

### SanityComponent
Tracks a 0–100 sanity float and evaluates it into four tiers:

```
Stable (100–71) → Uneasy (70–41) → Paranoid (40–16) → Breaking (15–0)
```

Each tier change broadcasts via delegate, allowing the post-process manager,
audio system, and AI to react independently:

```cpp
// Subscribe from any system — no direct dependency needed
SanityComponent->OnSanityLevelChanged.AddDynamic(
    this, &AMyActor::HandleSanityTierChange);

// Drain from any stimulus
SanityComponent->ApplySanityDrain(20.0f, /*bInstant=*/true); // jumpscare
SanityComponent->RegisterEnemyProximity(EnemyActor, 1.5f);   // passive drain
```

Hallucinations are evaluated probabilistically at the Paranoid and Breaking
tiers, with chance and intensity scaling inversely with sanity.

---

### EnemyAIController
Finite State Machine with 6 states:

```
[Idle] ──sight confirmed──> [Chase]
  │                            │
  v                         lost sight
[Patrol] ←──give up──── [Search]
              ^               │
              └──── Alert ────┘
```

**Sanity integration:** when the player's sanity is low, the enemy's sight
confirmation time shortens and its search radius expands — the less stable
the player's mind, the more real the threat becomes.

```cpp
// Sanity multiplier applied to sight accumulation
float AEnemyAIController::GetSanityPerceptionMultiplier() const
{
    switch (Sanity->GetCurrentLevel())
    {
        case ESanityLevel::Stable:   return 1.0f;
        case ESanityLevel::Paranoid: return 1.5f;
        case ESanityLevel::Breaking: return 2.0f;  // Enemy detects twice as fast
        ...
    }
}
```

---

### StealthSystem
Implements Outlast's core tension loop — **Sprint → Hide → Hold Breath → Survive**.

Noise radius varies by posture:

| Posture | Noise Radius | Notes |
|---|---|---|
| Standing | 600 units | Normal footsteps |
| Crouching | 250 units | Quieter movement |
| Hidden | 80 units | Breathing audible |
| Hold Breath | 15 units | Near-silent |

Holding breath past the oxygen limit drains sanity (panic state), creating
a risk-reward decision when an enemy is nearby.

---

### GameEventBus
Observer pattern singleton. All systems publish and subscribe without
direct references to each other:

```cpp
// Publisher (EnemyAIController) — doesn't know HUD exists
UGameEventBus::PublishEnemySpotted(this, Player, Player->GetActorLocation());

// Subscriber (HUD) — doesn't know AIController exists
UGameEventBus::Get(World)->OnEnemySpotted.AddDynamic(
    this, &UHorrorHUD::PlayStingSound);
```

---

## 🛠️ Technical Highlights

- **Smart pointers**: `TWeakObjectPtr` used for enemy proximity tracking to
  avoid dangling references when enemies are destroyed mid-gameplay.
- **Tick budgeting**: All components run at 20Hz (`TickInterval = 0.05f`)
  rather than per-frame, reducing CPU load on gameplay logic.
- **UE5 Perception System**: Sight and hearing configured via
  `UAISenseConfig_Sight/Hearing` with affiliation detection.
- **Blueprint exposure**: All key properties are `UPROPERTY(EditAnywhere)`
  and all key methods `UFUNCTION(BlueprintCallable)` for designer control.
- **Templated generics**: Event payloads use UE5's `USTRUCT` system for
  type-safe, Blueprint-accessible data passing.

---

## 🎯 Design Goals

1. **Low coupling** — systems talk via delegates and the event bus, not
   direct includes. Adding a new system requires zero changes to existing ones.
2. **Designer-friendly** — all tuning parameters exposed in the UE5 editor.
   No magic numbers buried in code.
3. **Authentic horror feel** — mechanics are grounded in what makes
   Silent Hill and Outlast stressful: psychological deterioration,
   relentless pursuit, and resource scarcity.

---

## 🚀 Getting Started

### Prerequisites
- Unreal Engine 5.3+
- Visual Studio 2022 (Windows) or Xcode 14+ (Mac)

### Setup
```bash
git clone https://github.com/yourusername/PenumbraSystems.git
cd PenumbraSystems
# Right-click PenumbraSystems.uproject → Generate Visual Studio project files
# Open PenumbraSystems.sln and build
```

### Adding to your project
Copy the desired system folders into your project's `Source/` directory
and add the class includes to your `Build.cs` dependencies.

---

## 📄 License
MIT — free to use, learn from, and build upon.

---

*Built with Unreal Engine 5 · C++17 · Developed at UC San Diego*
