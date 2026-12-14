#include "MageCharacter.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Spell.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AMageCharacter::AMageCharacter()
{
    GetCapsuleComponent()->InitCapsuleSize(37.f, 92.f);
    GetCapsuleComponent()->SetGenerateOverlapEvents(true);
    bUseControllerRotationYaw = true;
    GetCharacterMovement()->MaxWalkSpeed = 415.f;
    GetCharacterMovement()->BrakingDecelerationWalking = 2300.f;

    auto* Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
    Arm->SetupAttachment(RootComponent);
    Arm->bUsePawnControlRotation = true;
    Arm->TargetArmLength = 340.f;
    Arm->TargetOffset.Z = 73.f;
    Arm->SocketOffset.Y = 68.f;
    Arm->ProbeSize = 12.f;
    auto* Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(Arm, USpringArmComponent::SocketName);
    Camera->FieldOfView = 83.f;

    auto* Body = GetMesh();
    Body->SetRelativeLocationAndRotation(FVector(0,0,-92), FRotator(0,-90,0));
    Body->SetRelativeScale3D(FVector(.122f));
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    Body->SetSkeletalMesh(ConstructorHelpers::FObjectFinder<USkeletalMesh>(TEXT("/Game/Hero/Hero")).Object);
    Body->SetAnimInstanceClass(ConstructorHelpers::FClassFinder<UAnimInstance>(TEXT("/Game/Hero/ABP_Hero")).Class);
    FireballAnimation = ConstructorHelpers::FObjectFinder<UAnimSequence>(TEXT("/Game/Hero/Hero_Anim_Hero_SpellCast")).Object;
    PulseAnimation = ConstructorHelpers::FObjectFinder<UAnimSequence>(TEXT("/Game/Hero/Hero_Anim_Hero_SpellBurst")).Object;
    CastSound = ConstructorHelpers::FObjectFinder<USoundBase>(TEXT("/Game/Audio/Cast")).Object;
    HurtSound = ConstructorHelpers::FObjectFinder<USoundBase>(TEXT("/Game/Audio/Claw")).Object;
}

void AMageCharacter::BeginPlay()
{
    Super::BeginPlay();
    StartedAt = GetWorld()->GetTimeSeconds();
    GetWorldTimerManager().SetTimer(RoundTimer, this, &AMageCharacter::FinishRound, RoundDuration);
    if (auto* PC = Cast<APlayerController>(GetController()); PC && PC->PlayerCameraManager)
    {
        PC->PlayerCameraManager->ViewPitchMin = -55.f;
        PC->PlayerCameraManager->ViewPitchMax = 32.f;
        PC->SetControlRotation(FRotator(-4, GetActorRotation().Yaw, 0));
    }
}

void AMageCharacter::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    if (auto* PC = Cast<APlayerController>(GetController()))
    {
        PC->bShowMouseCursor = false;
        PC->SetInputMode(FInputModeGameOnly().SetConsumeCaptureMouseDown(false));
    }
    Input->BindAction("Restart", IE_Pressed, this, &AMageCharacter::RestartRound);
    Input->BindAxis("Forward", this, &AMageCharacter::Forward);
    Input->BindAxis("Right", this, &AMageCharacter::Right);
    Input->BindAxis("Turn", this, &APawn::AddControllerYawInput);
    Input->BindAxis("Look", this, &APawn::AddControllerPitchInput);
    Input->BindAction("Fireball", IE_Pressed, this, &AMageCharacter::Fireball);
    Input->BindAction("Pulse", IE_Pressed, this, &AMageCharacter::Pulse);
}

void AMageCharacter::Forward(float Value) { AddMovementInput(GetActorForwardVector(), Value); }
void AMageCharacter::Right(float Value) { AddMovementInput(GetActorRightVector(), Value); }

EHeroPose AMageCharacter::GetPose() const
{
    if (!IsAlive()) return EHeroPose::Death;
    const FVector Local = GetActorTransform().InverseTransformVectorNoScale(GetVelocity());
    if (Local.SizeSquared2D() < 25.f) return EHeroPose::Idle;
    if (FMath::Abs(Local.Y) > FMath::Abs(Local.X))
        return Local.Y > 0 ? EHeroPose::Right : EHeroPose::Left;
    return Local.X > 0 ? EHeroPose::Forward : EHeroPose::Back;
}

void AMageCharacter::Fireball()
{
    BeginCast(FireballAnimation, 2.3f);
}

void AMageCharacter::Pulse()
{
    if (PulseRemaining() <= 0.f) BeginCast(PulseAnimation, 2.25f);
}

void AMageCharacter::BeginCast(UAnimSequence* Animation, float Rate)
{
    auto* Anim = GetMesh()->GetAnimInstance();
    if (IsRoundOver() || !Anim || !Animation || Anim->IsAnyMontagePlaying()) return;

    // Each cast starts its own upper-body montage. Locomotion keeps playing underneath.
    if (Anim->PlaySlotAnimationAsDynamicMontage(Animation, TEXT("DefaultSlot"), .08f, .10f, Rate))
        UGameplayStatics::PlaySound2D(this, CastSound, .48f, Animation == PulseAnimation ? .75f : 1.2f);
}

void AMageCharacter::ReleaseSpell(const UAnimSequenceBase* Animation)
{
    if (IsRoundOver()) return;
    if (Animation == FireballAnimation) LaunchBall();
    else if (Animation == PulseAnimation && PulseRemaining() <= 0.f)
    {
        PulseReadyAt = GetWorld()->GetTimeSeconds() + PulseCooldown;
        ASpell::Pulse(this);
    }
}

void AMageCharacter::LaunchBall()
{
    FVector Eye;
    FRotator Aim;
    GetController()->GetPlayerViewPoint(Eye, Aim);
    FVector Target = Eye + Aim.Vector() * 8000.f;
    FHitResult Hit;
    if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, Target, ECC_Visibility,
                                              FCollisionQueryParams(SCENE_QUERY_STAT(Aim), false, this)))
        Target = Hit.ImpactPoint;

    const FVector Hand = GetMesh()->GetSocketLocation(TEXT("RightHand"));
    ASpell::Shoot(this, Hand, (Target - Hand).GetSafeNormal());
}

void AMageCharacter::ReceiveClawHit()
{
    if (IsRoundOver()) return;
    UGameplayStatics::PlaySound2D(this, HurtSound);
    Health = FMath::Max(0, Health - 20);
    if (!IsAlive()) FinishRound();
}

void AMageCharacter::FinishRound()
{
    if (IsRoundOver()) return;
    FinalTime = IsAlive() ? RoundDuration : FMath::Min(TimeAlive(), RoundDuration);
    GetWorldTimerManager().ClearTimer(RoundTimer);
    if (auto* Anim = GetMesh()->GetAnimInstance()) Anim->Montage_Stop(0.f);
    bUseControllerRotationYaw = false;
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->DisableMovement();
    if (auto* PC = Cast<APlayerController>(GetController())) PC->SetIgnoreLookInput(true);
}

void AMageCharacter::RestartRound()
{
    if (IsRoundOver()) UGameplayStatics::OpenLevel(this, TEXT("/Game/Lvl_Arena"));
}

void AMageCharacter::CountHit(bool bKilled)
{
    if (IsRoundOver()) return;
    ++Hits;
    if (bKilled) ++Kills;
}

float AMageCharacter::TimeAlive() const
{
    return IsRoundOver() ? FinalTime : GetWorld()->GetTimeSeconds() - StartedAt;
}

float AMageCharacter::PulseRemaining() const
{
    return FMath::Max(0.f, PulseReadyAt - GetWorld()->GetTimeSeconds());
}
