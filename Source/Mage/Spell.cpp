#include "Spell.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "MageCharacter.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "Zombie.h"

namespace
{
    constexpr float BlastRadius = 345.f;
    constexpr float PulseRadius = 565.f;
    constexpr float BurstTime = .44f;
    const FLinearColor Fire(12.f, 2.4f, .22f);
    const FLinearColor Ice(.42f, 5.f, 12.f);
}

ASpell::ASpell()
{
    PrimaryActorTick.bCanEverTick = true;
    Sphere = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
    RootComponent = Sphere;
    Sphere->InitSphereRadius(17.f);
    Sphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Sphere->SetCollisionObjectType(ECC_WorldDynamic);
    Sphere->SetCollisionResponseToAllChannels(ECR_Ignore);
    Sphere->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
    Sphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
    Sphere->SetGenerateOverlapEvents(false);
    Sphere->SetCanEverAffectNavigation(false);

    Orb = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Orb"));
    Orb->SetupAttachment(Sphere);
    Orb->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Orb->SetCastShadow(false);
    Orb->SetStaticMesh(ConstructorHelpers::FObjectFinder<UStaticMesh>(TEXT("/Engine/BasicShapes/Sphere")).Object);
    Glow = ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Materials/M_Glow")).Object;
    Wave = ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Materials/M_Wave")).Object;
    ImpactSound = ConstructorHelpers::FObjectFinder<USoundBase>(TEXT("/Game/Audio/Impact")).Object;
    PulseSound = ConstructorHelpers::FObjectFinder<USoundBase>(TEXT("/Game/Audio/Pulse")).Object;

    Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
    Light->SetupAttachment(Sphere);
    Light->SetCastShadows(false);
    Light->SetIntensityUnits(ELightUnits::Candelas);
    Light->SetAttenuationRadius(480.f);
    Light->SetIntensity(52.f);
}

void ASpell::SetColor(FLinearColor Color)
{
    Orb->CreateDynamicMaterialInstance(0, Radius > 0 ? Wave : Glow)->SetVectorParameterValue("Color", Color);
    Light->SetLightColor(Color / 12.f);
}

void ASpell::MakeSparks()
{
    auto* Material = UMaterialInstanceDynamic::Create(Glow, this);
    Material->SetVectorParameterValue("Color", bPulse ? Ice : Fire);
    for (int32 i = 0; i < 16; ++i)
    {
        auto* Spark = NewObject<UStaticMeshComponent>(this);
        Spark->SetupAttachment(Sphere);
        Spark->SetStaticMesh(Orb->GetStaticMesh());
        Spark->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Spark->SetCastShadow(false);
        Spark->SetMaterial(0, Material);
        Spark->SetRelativeScale3D(FVector(.04f));
        Spark->RegisterComponent();
        Sparks.Add(Spark);
    }
}

void ASpell::Shoot(AMageCharacter* Hero, FVector Origin, FVector Direction)
{
    FActorSpawnParameters Params;
    Params.Owner = Hero;
    // Sweep from the chest to the palm so a close target or wall cannot be skipped.
    const FVector Start = Hero->GetActorLocation() + FVector(0,0,42);
    auto* Ball = Hero->GetWorld()->SpawnActor<ASpell>(Start, FRotator::ZeroRotator, Params);
    Ball->Velocity = Direction * 2250.f;
    Ball->Sphere->IgnoreActorWhenMoving(Hero, true);
    Hero->MoveIgnoreActorAdd(Ball);
    Ball->Sphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Ball->Orb->SetRelativeScale3D(FVector(.34f));
    Ball->SetColor(Fire);
    Ball->MakeSparks();
    Ball->SetLifeSpan(3.5f);
    FHitResult Hit;
    Ball->SetActorLocation(Origin, true, &Hit);
    if (Hit.bBlockingHit) Ball->Explode(Cast<AZombie>(Hit.GetActor()));
}

void ASpell::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (auto* Hero = Cast<AMageCharacter>(GetOwner())) Hero->MoveIgnoreActorRemove(this);
    Super::EndPlay(EndPlayReason);
}

void ASpell::Pulse(AMageCharacter* Hero)
{
    FActorSpawnParameters Params;
    Params.Owner = Hero;
    auto* Shock = Hero->GetWorld()->SpawnActor<ASpell>(Hero->GetActorLocation(), FRotator::ZeroRotator, Params);
    Shock->bPulse = true;
    Shock->MakeSparks();
    Shock->Explode(nullptr);
}

void ASpell::Explode(AZombie* DirectHit)
{
    Sphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Radius = bPulse ? PulseRadius : BlastRadius;
    Age = 0;
    Velocity = FVector::ZeroVector;
    if (auto* Hero = Cast<AMageCharacter>(GetOwner()); Hero && !Hero->IsRoundOver())
        AffectArea(Hero, DirectHit);
    UGameplayStatics::PlaySoundAtLocation(this, bPulse ? PulseSound : ImpactSound, GetActorLocation(), .78f);
    Light->SetAttenuationRadius(Radius * 1.65f);
    Orb->SetRelativeScale3D(FVector(.5f));
    SetColor(bPulse ? Ice : Fire);
    SetLifeSpan(BurstTime);
}

void ASpell::AffectArea(AMageCharacter* Hero, AZombie* DirectHit)
{
    if (DirectHit) DirectHit->ApplySpell(Hero, false, true, 1.f);
    const FVector Center = GetActorLocation();
    TArray<FOverlapResult> Bodies;
    GetWorld()->OverlapMultiByObjectType(Bodies, Center, FQuat::Identity,
        FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Radius));
    for (const FOverlapResult& Body : Bodies)
    {
        auto* Enemy = Cast<AZombie>(Body.GetActor());
        if (!Enemy || Enemy == DirectHit || Body.GetComponent() != Enemy->GetCapsuleComponent()) continue;
        if (GetWorld()->LineTraceTestByObjectType(Center, Enemy->GetActorLocation(),
            FCollisionObjectQueryParams(ECC_WorldStatic))) continue;
        FVector Closest;
        const float Distance = Enemy->GetCapsuleComponent()->GetClosestPointOnCollision(Center, Closest);
        const float Strength = 1.f - FMath::Clamp(Distance / Radius, 0.f, 1.f);
        Enemy->ApplySpell(Hero, bPulse, false, Strength);
    }
}

void ASpell::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Age += DeltaSeconds;
    if (Radius == 0.f)
    {
        FHitResult Hit;
        AddActorWorldOffset(Velocity * DeltaSeconds, true, &Hit);
        if (Hit.bBlockingHit) Explode(Cast<AZombie>(Hit.GetActor()));
        else
        {
            const FQuat Axis = Velocity.Rotation().Quaternion();
            Orb->SetRelativeScale3D(FVector(.34f + .022f * FMath::Sin(40.f * Age)));
            for (int32 i = 0; i < Sparks.Num(); ++i)
            {
                const float T = float(i) / Sparks.Num();
                const float Angle = i * 2.4f + 22.f * Age;
                const float R = (1.f - T) * 17.f;
                const FVector Offset(-T * 112.f, R * FMath::Cos(Angle), R * FMath::Sin(Angle));
                Sparks[i]->SetRelativeLocationAndRotation(Axis.RotateVector(Offset), Axis);
                Sparks[i]->SetRelativeScale3D(FVector(.36f,.085f,.085f) * (1.f - T));
            }
            return;
        }
    }

    const float T = FMath::Clamp(Age / BurstTime, 0.f, 1.f);
    const float Reach = Radius * (1.f - FMath::Square(1.f - T));
    const float Scale = Reach / 50.f;
    Orb->SetRelativeScale3D(FVector(Scale, Scale, bPulse ? Scale * .28f : Scale));
    Orb->SetScalarParameterValueOnMaterials("Opacity", (1.f - T) * .65f);
    Light->SetIntensity(680.f * FMath::Square(1.f - T));
    for (int32 i = 0; i < Sparks.Num(); ++i)
    {
        const float Angle = 2.f * PI * i / Sparks.Num();
        const float Height = bPulse ? 0.f : .53f * FMath::Sin(4.3f * i);
        const FVector Ray = FVector(FMath::Cos(Angle), FMath::Sin(Angle), Height).GetSafeNormal();
        Sparks[i]->SetRelativeLocationAndRotation(Ray * Reach, Ray.Rotation());
        Sparks[i]->SetRelativeScale3D(FVector(.87f,.07f,.07f) * (1.f - T));
    }
}
