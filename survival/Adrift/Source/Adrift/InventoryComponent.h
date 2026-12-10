// 인벤토리 + 제작
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AdriftTypes.h"
#include "InventoryComponent.generated.h"

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnItemAdded, EItemId /*Id*/, int32 /*Count*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnItemCrafted, EItemId /*Id*/);

UCLASS(ClassGroup = (Adrift), meta = (BlueprintSpawnableComponent))
class ADRIFT_API UInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UInventoryComponent();

	int32 Count(EItemId Id) const;
	/** 최대 적재량을 넘으면 넣을 수 있는 만큼만 넣고 실제 넣은 수를 돌려준다 */
	int32 Add(EItemId Id, int32 Num);
	bool Remove(EItemId Id, int32 Num);
	bool HasAll(const TArray<FItemStack>& Cost) const;
	bool ConsumeAll(const TArray<FItemStack>& Cost);

	bool CanCraft(const FRecipe& Recipe, bool bNearFire, bool bNearBench = false, bool bNearFurnace = false) const;
	bool Craft(const FRecipe& Recipe, bool bNearFire, bool bNearBench = false, bool bNearFurnace = false);

	/** 표시용: 보유 중인 아이템 목록 (정해진 순서) */
	TArray<FItemStack> List() const;
	/** 불러오기: 내용을 통째로 바꾼다 (획득 알림 없음) */
	void Restore(const TArray<FItemStack>& InItems);

	FOnItemAdded OnItemAdded;
	FOnItemCrafted OnCrafted;

private:
	TMap<EItemId, int32> Items;
};
