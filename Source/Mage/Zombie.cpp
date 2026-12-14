#include "Zombie.h"
#include "AIController.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BrainComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "MageCharacter.h"
#include "Navigation/PathFollowingComponent.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AZombie::AZombie()
{
    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
    AIControllerClass = AAIController::StaticClass();
    bUseControllerRotationYaw = false;
    GetCapsuleComponent()->InitCapsuleSize(35.f, 93.f);
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
    auto* Move = GetCharacterMovement();
    Move->bOrientRotationToMovement = true;
    Move->RotationRate.Yaw = 520.f;
    Move->bUseRVOAvoidance = true;
    Move->AvoidanceConsiderationRadius = 210.f;
    Move->MaxWalkSpeed = 155.f;

    auto* Body = GetMesh();
    Body->SetRelativeLocationAndRotation(FVector(0,0,-93), FRotator(0,-90,0));
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    Body->SetSkeletalMesh(ConstructorHelpers::FObjectFinder<USkeletalMesh>(TEXT("/Game/Zombie/Zombie")).Object);
    Body->SetAnimInstanceClass(ConstructorHelpers::FClassFinder<UAnimInstance>(TEXT("/Game/Zombie/ABP_Zombie")).Class);

    Claw = CreateDefaultSubobject<USphereComponent>(TEXT("Claw"));
    Claw->SetupAttachment(Body, TEXT("RightHand"));
    Claw->InitSphereRadius(27.f);
    Claw->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Claw->SetCollisionResponseToAllChannels(ECR_Ignore);
    Claw->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    Claw->SetGenerateOverlapEvents(true);
    Claw->SetCanEverAffectNavigation(false);
    RoarSound = ConstructorHelpers::FObjectFinder<USoundBase>(TEXT("/Game/Audio/Roar")).Object;
    Behavior = ConstructorHelpers::FObjectFinder<UBehaviorTree>(TEXT("/Game/AI/BT_Zombie")).Object;
}

void AZombie::BeginPlay()
{
    Super::BeginPlay();
    Claw->OnComponentBeginOverlap.AddDynamic(this, &AZombie::OnClawOverlap);
    StoppedUntil = GetWorld()->GetTimeSeconds() + .6f;
    if (auto* AI = Cast<AAIController>(GetController()))
        AI->RunBehaviorTree(Behavior);
}

void AZombie::Halt()
{
    if (auto* AI = Cast<AAIController>(GetController())) AI->StopMovement();
    GetCharacterMovement()->StopMovementImmediately();
}

void AZombie::Face(const AActor* Target)
{
    SetActorRotation(FRotator(0, (Target->GetActorLocation() - GetActorLocation()).Rotation().Yaw, 0));
}

bool AZombie::HasClearPath(const AActor* Target) const
{
    return !GetWorld()->LineTraceTestByObjectType(GetActorLocation(), Target->GetActorLocation(),
        FCollisionObjectQueryParams(ECC_WorldStatic));
}

EZombiePose AZombie::GetPose() const
{
    if ((Pose == EZombiePose::Run || Pose == EZombiePose::Walk) && GetVelocity().SizeSquared2D() < 10.f)
        return EZombiePose::Idle;
    return Pose;
}

bool AZombie::TryAction(EZombieAction Action, AMageCharacter* Hero)
{
    const float Now = GetWorld()->GetTimeSeconds();
    if (IsDead()) return true;
    if (!Hero || Hero->IsRoundOver())
    {
        if (Pose != EZombiePose::Idle)
        {
            CloseClaw();
            Halt();
            Pose = EZombiePose::Idle;
        }
        return true;
    }
    // The selector may advance to the next task a frame after checking Wait.
    // A spell can land between those tasks.
    if (Now < StoppedUntil) return true;

    const float Distance = GetDistanceTo(Hero);
    const bool bInPursuit = bProvoked || Pose == EZombiePose::Walk || Distance <= DetectionRadius;
    switch (Action)
    {
    case EZombieAction::Wait:
        return Pose == EZombiePose::Strike || Pose == EZombiePose::Roar;
    case EZombieAction::Strike:
        if (!bInPursuit || Distance > 120.f || !HasClearPath(Hero)) return false;
        Halt();
        Face(Hero);
        Pose = Now >= NextStrike ? EZombiePose::Strike : EZombiePose::Idle;
        return true;
    case EZombieAction::Roar:
        if (!bInPursuit || bProvoked || Distance > RoarRadius || !HasClearPath(Hero)) return false;
        Halt();
        Face(Hero);
        bProvoked = true;
        Pose = EZombiePose::Roar;
        return true;
    case EZombieAction::Chase:
        if (!bInPursuit) return false;
        GetCharacterMovement()->MaxWalkSpeed = bRunning ? 525.f : 155.f;
        Pose = bRunning ? EZombiePose::Run : EZombiePose::Walk;
        if (auto* AI = Cast<AAIController>(GetController()); AI && AI->GetMoveStatus() == EPathFollowingStatus::Idle)
            AI->MoveToActor(Hero, 10.f);
        return true;
    case EZombieAction::Idle:
        if (Pose != EZombiePose::Idle) Halt();
        Pose = EZombiePose::Idle;
        return true;
    }
    return false;
}

void AZombie::OnCue(ECombatCue Cue)
{
    if (Pose == EZombiePose::Strike)
    {
        if (Cue == ECombatCue::OpenClaw)
        {
            bClawActive = true;
            Claw->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        }
        if (Cue == ECombatCue::CloseClaw || Cue == ECombatCue::Recover) CloseClaw();
        if (Cue == ECombatCue::Recover)
        {
            NextStrike = GetWorld()->GetTimeSeconds() + .36f;
            Pose = EZombiePose::Idle;
        }
    }
    else if (Pose == EZombiePose::Roar)
    {
        if (Cue == ECombatCue::Roar)
        {
            const float Distance = GetDistanceTo(UGameplayStatics::GetPlayerPawn(this, 0));
            UGameplayStatics::PlaySoundAtLocation(this, RoarSound, GetActorLocation(),
                FMath::Clamp(420.f / FMath::Max(1.f, Distance), .15f, .8f), FMath::FRandRange(.9f, 1.08f));
        }
        if (Cue == ECombatCue::Recover)
        {
            bRunning = true;
            Pose = EZombiePose::Idle;
        }
    }
}

void AZombie::CloseClaw()
{
    bClawActive = false;
    Claw->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AZombie::OnClawOverlap(UPrimitiveComponent*, AActor* Other, UPrimitiveComponent* OtherComp,
                            int32, bool, const FHitResult&)
{
    auto* Hero = Cast<AMageCharacter>(Other);
    if (!bClawActive || !Hero || OtherComp != Hero->GetCapsuleComponent() || !HasClearPath(Hero)) return;
    bClawActive = false;
    Hero->ReceiveClawHit();
}

void AZombie::ApplySpell(AMageCharacter* Hero, bool bPulse, bool bDirect, float Strength)
{
    if (IsDead()) return;
    CloseClaw();
    Halt();
    // Splash damage alone must never kill a zombie.
    if (bDirect) Health = 0.f;
    else if (bPulse) Health = FMath::Max(0.f, Health - 30.f);
    else Health = FMath::Max(1.f, Health - 75.f * Strength);
    Hero->CountHit(IsDead());
    if (IsDead())
    {
        Pose = EZombiePose::Death;
        GetCharacterMovement()->DisableMovement();
        GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        if (auto* AI = Cast<AAIController>(GetController()); AI && AI->GetBrainComponent())
            AI->GetBrainComponent()->StopLogic(TEXT("Dead"));
        SetLifeSpan(4.5f);
        return;
    }

    Pose = EZombiePose::Idle;
    StoppedUntil = GetWorld()->GetTimeSeconds() + (bPulse ? 2.4f : .85f);
    bRunning = !bPulse;
    bProvoked = true;
}

UBTTask_ZombieAction::UBTTask_ZombieAction()
{
    bNotifyTick = true;
    bTickIntervals = true;
}

EBTNodeResult::Type UBTTask_ZombieAction::ExecuteTask(UBehaviorTreeComponent& Owner, uint8* Memory)
{
    auto* AI = Owner.GetAIOwner();
    auto* Zombie = AI ? Cast<AZombie>(AI->GetPawn()) : nullptr;
    auto* Hero = Cast<AMageCharacter>(UGameplayStatics::GetPlayerPawn(&Owner, 0));
    if (!Zombie || !Zombie->TryAction(Action, Hero)) return EBTNodeResult::Failed;
    SetNextTickTime(Memory, .09f);
    return EBTNodeResult::InProgress;
}

void UBTTask_ZombieAction::TickTask(UBehaviorTreeComponent& Owner, uint8*, float)
{
    FinishLatentTask(Owner, EBTNodeResult::Succeeded);
}
