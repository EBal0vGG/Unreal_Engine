#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "Arena.generated.h"

UCLASS()
class AArenaMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AArenaMode();
    virtual void BeginPlay() override;

private:
    UPROPERTY() TSubclassOf<class AZombie> ZombieType;
    void SpawnZombie();
    bool SpawnAt(const FVector& Location);
    FTimerHandle SpawnTimer;
};

UCLASS()
class AArenaHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;
};
