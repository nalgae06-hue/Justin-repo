// 바닥에 놓인 줍는 물건 (돌멩이, 나뭇가지, 코코넛, 부싯돌, 잔해 속 물건)
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AdriftInteractable.h"
#include "AdriftTypes.h"
#include "PickupItem.generated.h"

class UStaticMeshComponent;

UCLASS()
class ADRIFT_API APickupItem : public AActor, public IAdriftInteractable
{
	GENERATED_BODY()

public:
	APickupItem();

	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(EditAnywhere, Category = "Pickup") EItemId Item = EItemId::Stone;
	UPROPERTY(EditAnywhere, Category = "Pickup") int32 Amount = 1;
	/** 비어 있지 않으면 줍는 대신 이 문구로 상호작용 (예: "여행 가방 뒤지기") */
	UPROPERTY(EditAnywhere, Category = "Pickup") FText CustomPrompt;
	/** 주웠을 때 독백 */
	UPROPERTY(EditAnywhere, Category = "Pickup") FString Thought;
	/** 즉시 소비 (줍지 않고 바로 먹고 마심) */
	UPROPERTY(EditAnywhere, Category = "Pickup") float InstantFood = 0.f;
	UPROPERTY(EditAnywhere, Category = "Pickup") float InstantWater = 0.f;
	/** 시나리오 진행용 태그 */
	UPROPERTY(EditAnywhere, Category = "Pickup") FName StoryTag;
	/** 줍지 않고 계속 쓸 수 있음 (샘물 등) */
	UPROPERTY(EditAnywhere, Category = "Pickup") bool bReusable = false;

	/** 기본 모양으로 설정 */
	void SetupAs(EItemId InItem, int32 InAmount, FRandomStream& Rng);

	/** 처음 생긴 자리 (저장 파일에서 주운 물건을 가리는 데 사용) */
	FVector Home = FVector::ZeroVector;
	virtual void BeginPlay() override;

	virtual FText GetInteractPrompt(const AAdriftCharacter* By) const override;
	virtual void Interact(AAdriftCharacter* By) override;
};
