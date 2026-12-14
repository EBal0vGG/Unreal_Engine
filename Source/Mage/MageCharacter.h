#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "CombatAnimation.h"
#include "MageCharacter.generated.h"

UCLASS()
class AMageCharacter : public ACharacter
{
    GENERATED_BODY()

public:
    AMageCharacter();
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    virtual void BeginPlay() override;

    EHeroPose GetPose() const;
    void ReleaseSpell(const UAnimSequenceBase* Animation);
    void ReceiveClawHit();
    void CountHit(bool bKilled);
    bool IsAlive() const { return Health > 0; }
    bool IsRoundOver() const { return FinalTime >= 0.f; }
    static constexpr float RoundDuration = 60.f;
    int32 GetHealth() const { return Health; }
    int32 GetHits() const { return Hits; }
    int32 GetKills() const { return Kills; }
    float TimeAlive() const;
    float PulseRemaining() const;
    static constexpr float PulseCooldown = 5.f;

private:
    void Forward(float Value);
    void Right(float Value);
    void FinishRound();
    void RestartRound();
    void Fireball();
    void Pulse();
    void BeginCast(UAnimSequence* Animation, float Rate);
    void LaunchBall();

    UPROPERTY() TObjectPtr<class USoundBase> CastSound;
    UPROPERTY() TObjectPtr<class USoundBase> HurtSound;
    UPROPERTY() TObjectPtr<UAnimSequence> FireballAnimation;
    UPROPERTY() TObjectPtr<UAnimSequence> PulseAnimation;
    float PulseReadyAt = 0.f;
    float StartedAt = 0.f;
    FTimerHandle RoundTimer;
    float FinalTime = -1.f;
    int32 Health = 100;
    int32 Hits = 0;
    int32 Kills = 0;
};
