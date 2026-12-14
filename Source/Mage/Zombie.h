#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "BehaviorTree/BTTaskNode.h"
#include "CombatAnimation.h"
#include "Zombie.generated.h"

class AMageCharacter;

UENUM()
enum class EZombieAction : uint8 { Wait, Strike, Roar, Chase, Idle };

UCLASS()
class AZombie : public ACharacter
{
    GENERATED_BODY()

public:
    AZombie();
    virtual void BeginPlay() override;
    UPROPERTY(EditAnywhere, Category="Pursuit", meta=(ClampMin="0", Units="cm"))
    float DetectionRadius = 3200.f;
    UPROPERTY(EditAnywhere, Category="Pursuit", meta=(ClampMin="0", Units="cm"))
    float RoarRadius = 980.f;

    bool TryAction(EZombieAction Action, AMageCharacter* Hero);
    void OnCue(ECombatCue Cue);
    void ApplySpell(AMageCharacter* Hero, bool bPulse, bool bDirect, float Strength);
    EZombiePose GetPose() const;
    bool IsDead() const { return Health <= 0.f; }

private:
    UPROPERTY(VisibleAnywhere) TObjectPtr<class USphereComponent> Claw;
    UPROPERTY() TObjectPtr<class USoundBase> RoarSound;
    UPROPERTY(EditDefaultsOnly, Category="Pursuit") TObjectPtr<class UBehaviorTree> Behavior;

    UFUNCTION()
    void OnClawOverlap(UPrimitiveComponent* Component, AActor* Other, UPrimitiveComponent* OtherComp,
                       int32 BodyIndex, bool bSweep, const FHitResult& Hit);

    void Halt();
    void CloseClaw();
    void Face(const AActor* Target);
    bool HasClearPath(const AActor* Target) const;
    EZombiePose Pose = EZombiePose::Idle;
    float Health = 100.f;
    float StoppedUntil = 0.f;
    float NextStrike = 0.f;
    // A roar or a spell keeps the zombie in pursuit outside DetectionRadius.
    bool bProvoked = false;
    bool bRunning = false;
    bool bClawActive = false;
};

// One selector child per priority. No mutable state is shared between AI instances.
UCLASS()
class UBTTask_ZombieAction : public UBTTaskNode
{
    GENERATED_BODY()

public:
    UBTTask_ZombieAction();
    UPROPERTY(EditAnywhere, Category="Behavior")
    EZombieAction Action = EZombieAction::Idle;

    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& Owner, uint8* Memory) override;
    virtual void TickTask(UBehaviorTreeComponent& Owner, uint8* Memory, float DeltaSeconds) override;
};
