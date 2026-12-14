#include "Arena.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "MageCharacter.h"
#include "NavigationSystem.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "Zombie.h"

AArenaMode::AArenaMode()
{
    DefaultPawnClass = AMageCharacter::StaticClass();
    HUDClass = AArenaHUD::StaticClass();
    ZombieType = ConstructorHelpers::FClassFinder<AZombie>(TEXT("/Game/Zombie/BP_Zombie")).Class;
}

void AArenaMode::BeginPlay()
{
    Super::BeginPlay();
    for (const FVector& Point : {FVector(920,0,96), FVector(1030,230,96), FVector(-1600,760,96),
         FVector(-810,-1730,96), FVector(1860,150,96), FVector(140,1930,96),
         FVector(-2110,-460,96), FVector(2090,-920,96)})
        SpawnAt(Point);

    GetWorldTimerManager().SetTimer(SpawnTimer, this, &AArenaMode::SpawnZombie, 2.5f, false);
}

bool AArenaMode::SpawnAt(const FVector& Location)
{
    const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
    const FVector Facing = Player ? Player->GetActorLocation() - Location : -Location;
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding;
    return GetWorld()->SpawnActor<AZombie>(ZombieType, Location, FRotator(0, Facing.Rotation().Yaw, 0), Params) != nullptr;
}

void AArenaMode::SpawnZombie()
{
    const auto* Hero = Cast<AMageCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
    if (!Hero || Hero->IsRoundOver()) return;

    const float Progress = FMath::Clamp(Hero->TimeAlive() / AMageCharacter::RoundDuration, 0.f, 1.f);
    const float Interval = FMath::Lerp(2.5f, 1.f, Progress);
    GetWorldTimerManager().SetTimer(SpawnTimer, this, &AArenaMode::SpawnZombie, Interval, false);

    int32 Alive = 0;
    for (TActorIterator<AZombie> It(GetWorld()); It; ++It)
        if (!It->IsDead()) ++Alive;
    if (Alive >= 22) return;

    auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    if (!Nav) return;
    for (int32 Try = 0; Try < 12; ++Try)
    {
        const FVector Offset = FRotator(0, FMath::FRandRange(0.f, 360.f), 0).Vector() * FMath::FRandRange(1040.f, 1450.f);
        FNavLocation Spot;
        if (Nav->ProjectPointToNavigation(Hero->GetActorLocation() + Offset, Spot, FVector(75,75,150)))
        {
            FVector Location = Spot.Location;
            Location.Z = 96.f;
            if (SpawnAt(Location)) return;
        }
    }
}

void AArenaHUD::DrawHUD()
{
    Super::DrawHUD();
    const auto* Hero = Cast<AMageCharacter>(GetOwningPawn());
    if (!Hero || !Canvas) return;

    const float W = Canvas->SizeX, H = Canvas->SizeY;
    const float S = FMath::Clamp(W / 1500.f, .75f, 1.65f);
    const FLinearColor Ink(.008f,.012f,.026f,.84f), Gold(1.f,.7f,.32f), Blue(.36f,.81f,1.f);
    auto Text = [&](const FString& Str, float X, float Y, FLinearColor Color, float Size = 1.f)
    {
        DrawText(Str, Color, X, Y, GEngine->GetMediumFont(), S * Size);
    };
    const int32 Seconds = Hero->IsRoundOver() ? FMath::FloorToInt(Hero->TimeAlive())
        : FMath::Max(0, FMath::CeilToInt(AMageCharacter::RoundDuration - Hero->TimeAlive()));
    DrawRect(Ink, 20*S, 20*S, 276*S, 77*S);
    const FString Clock = Hero->IsRoundOver() ? TEXT("Время") : TEXT("Осталось");
    Text(FString::Printf(TEXT("%s  %02d:%02d"), *Clock, Seconds / 60, Seconds % 60), 34*S, 29*S, Gold, 1.18f);
    Text(FString::Printf(TEXT("Попадания  %d    Убито  %d"), Hero->GetHits(), Hero->GetKills()),
         34*S, 54*S, FLinearColor::White);
    for (int32 i = 0; i < 5; ++i)
        DrawRect(Hero->GetHealth() > i*20 ? FLinearColor(.91f,.14f,.08f) : FLinearColor(.18f,.12f,.14f),
                 (34 + i*50)*S, 80*S, 46*S, 6*S);

    if (!Hero->IsRoundOver())
    {
        const float Time = Hero->PulseRemaining();
        DrawRect(Ink, 20*S, H-68*S, 326*S, 46*S);
        Text(TEXT("ЛКМ   Шар"), 34*S, H-57*S, Gold);
        Text(Time > 0 ? FString::Printf(TEXT("ПКМ / E   %.1f с"), Time) : TEXT("ПКМ / E   Импульс"),
             162*S, H-57*S, Blue);
        DrawRect(Blue, 162*S, H-32*S, 144*S*(1.f-Time/AMageCharacter::PulseCooldown), 3*S);
        for (int32 i = 0; i < 4; ++i)
        {
            const FVector2D V = FVector2D(1,0).GetRotated(i * 90.f);
            DrawLine(W*.5f+V.X*4*S, H*.5f+V.Y*4*S, W*.5f+V.X*11*S, H*.5f+V.Y*11*S, FLinearColor::White, 2*S);
        }
    }
    else
    {
        const FString Message = Hero->IsAlive() ? TEXT("Вы выжили!") : TEXT("Маг погиб");
        float TW, TH;
        GetTextSize(Message, TW, TH, GEngine->GetMediumFont(), S*2);
        const FString Restart = TEXT("R  —  новый раунд");
        float RW, RH;
        GetTextSize(Restart, RW, RH, GEngine->GetMediumFont(), S);
        const float Width = FMath::Max(TW, RW) + 60*S;
        DrawRect(Ink, (W-Width)*.5f, H*.24f-14*S, Width, TH+RH+36*S);
        Text(Message, (W-TW)*.5f, H*.24f, Gold, 2.f);
        Text(Restart, (W-RW)*.5f, H*.24f+TH+8*S, FLinearColor::White);
    }
}
