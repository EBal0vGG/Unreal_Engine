#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "CombatAnimation.generated.h"

// Order matches the input pins of Blend Poses by Int in each AnimGraph.
enum class EHeroPose : uint8 { Idle, Forward, Back, Left, Right, Death };
enum class EZombiePose : uint8 { Idle, Walk, Run, Roar, Strike, Death };

UCLASS()
class UCombatAnimation : public UAnimInstance
{
    GENERATED_BODY()

public:
    UPROPERTY(BlueprintReadOnly, Category="Animation")
    int32 PoseIndex = 0;

    virtual void NativeUpdateAnimation(float DeltaSeconds) override;
};

UENUM()
enum class ECombatCue : uint8 { Release, OpenClaw, CloseClaw, Roar, Recover };

UCLASS()
class UCombatNotify : public UAnimNotify
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, Category="Combat")
    ECombatCue Cue = ECombatCue::Release;

    virtual FString GetNotifyName_Implementation() const override;
    virtual void Notify(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Animation,
                        const FAnimNotifyEventReference& EventReference) override;
};
