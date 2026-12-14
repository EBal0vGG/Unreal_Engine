#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Spell.generated.h"

class AMageCharacter;
class AZombie;

UCLASS()
class ASpell : public AActor
{
    GENERATED_BODY()

public:
    ASpell();
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    static void Shoot(AMageCharacter* Hero, FVector Origin, FVector Direction);
    static void Pulse(AMageCharacter* Hero);

private:
    UPROPERTY() TObjectPtr<class USphereComponent> Sphere;
    UPROPERTY() TObjectPtr<class UStaticMeshComponent> Orb;
    UPROPERTY() TObjectPtr<class UPointLightComponent> Light;
    UPROPERTY() TObjectPtr<UMaterialInterface> Glow;
    UPROPERTY() TObjectPtr<UMaterialInterface> Wave;
    UPROPERTY() TObjectPtr<class USoundBase> ImpactSound;
    UPROPERTY() TObjectPtr<class USoundBase> PulseSound;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Sparks;

    void Explode(AZombie* DirectHit);
    void AffectArea(AMageCharacter* Hero, AZombie* DirectHit);
    void MakeSparks();
    void SetColor(FLinearColor Color);
    FVector Velocity = FVector::ZeroVector;
    float Age = 0.f;
    float Radius = 0.f;
    bool bPulse = false;
};
