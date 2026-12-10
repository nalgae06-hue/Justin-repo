// [E] 로 상호작용할 수 있는 대상
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "AdriftInteractable.generated.h"

class AAdriftCharacter;

UINTERFACE(MinimalAPI)
class UAdriftInteractable : public UInterface
{
	GENERATED_BODY()
};

class ADRIFT_API IAdriftInteractable
{
	GENERATED_BODY()

public:
	virtual FText GetInteractPrompt(const AAdriftCharacter* By) const { return FText::GetEmpty(); }
	virtual bool CanInteract(const AAdriftCharacter* By) const { return true; }
	virtual void Interact(AAdriftCharacter* By) {}
};
