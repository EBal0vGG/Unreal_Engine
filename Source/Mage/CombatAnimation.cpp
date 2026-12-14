#include "CombatAnimation.h"
#include "Components/SkeletalMeshComponent.h"
#include "MageCharacter.h"
#include "Zombie.h"

void UCombatAnimation::NativeUpdateAnimation(float DeltaSeconds)
{
    Super::NativeUpdateAnimation(DeltaSeconds);
    if (const auto* Hero = Cast<AMageCharacter>(TryGetPawnOwner()))
        PoseIndex = static_cast<int32>(Hero->GetPose());
    else if (const auto* Zombie = Cast<AZombie>(TryGetPawnOwner()))
        PoseIndex = static_cast<int32>(Zombie->GetPose());
}

FString UCombatNotify::GetNotifyName_Implementation() const
{
    return StaticEnum<ECombatCue>()->GetNameStringByValue(static_cast<int64>(Cue));
}

void UCombatNotify::Notify(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Animation, const FAnimNotifyEventReference&)
{
    if (auto* Hero = Cast<AMageCharacter>(Mesh->GetOwner()))
    {
        if (Cue == ECombatCue::Release) Hero->ReleaseSpell(Animation);
    }
    else if (auto* Zombie = Cast<AZombie>(Mesh->GetOwner()))
        Zombie->OnCue(Cue);
}
