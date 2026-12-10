#include "InventoryComponent.h"

UInventoryComponent::UInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

int32 UInventoryComponent::Count(EItemId Id) const
{
	const int32* N = Items.Find(Id);
	return N ? *N : 0;
}

int32 UInventoryComponent::Add(EItemId Id, int32 Num)
{
	if (Id == EItemId::None || Num <= 0) return 0;
	int32& Cur = Items.FindOrAdd(Id);
	const int32 Added = FMath::Min(Num, AdriftDB::Item(Id).MaxStack - Cur);
	if (Added <= 0) return 0;
	Cur += Added;
	OnItemAdded.Broadcast(Id, Added);
	return Added;
}

bool UInventoryComponent::Remove(EItemId Id, int32 Num)
{
	int32* Cur = Items.Find(Id);
	if (!Cur || *Cur < Num) return false;
	*Cur -= Num;
	if (*Cur == 0) Items.Remove(Id);
	return true;
}

bool UInventoryComponent::HasAll(const TArray<FItemStack>& Cost) const
{
	for (const FItemStack& C : Cost)
	{
		if (Count(C.Id) < C.Count) return false;
	}
	return true;
}

bool UInventoryComponent::ConsumeAll(const TArray<FItemStack>& Cost)
{
	if (!HasAll(Cost)) return false;
	for (const FItemStack& C : Cost) Remove(C.Id, C.Count);
	return true;
}

bool UInventoryComponent::CanCraft(const FRecipe& Recipe, bool bNearFire, bool bNearBench, bool bNearFurnace) const
{
	if (Recipe.bNeedsFurnace && !bNearFurnace) return false;
	if (Recipe.bNeedsFire && !bNearFire) return false;
	if (Recipe.bNeedsBench && !bNearBench) return false;
	const FItemDef& Out = AdriftDB::Item(Recipe.Output);
	if (Count(Recipe.Output) + Recipe.OutputCount > Out.MaxStack) return false;
	return HasAll(Recipe.Inputs);
}

bool UInventoryComponent::Craft(const FRecipe& Recipe, bool bNearFire, bool bNearBench, bool bNearFurnace)
{
	if (!CanCraft(Recipe, bNearFire, bNearBench, bNearFurnace)) return false;
	ConsumeAll(Recipe.Inputs);
	Add(Recipe.Output, Recipe.OutputCount);
	OnCrafted.Broadcast(Recipe.Output);
	return true;
}

TArray<FItemStack> UInventoryComponent::List() const
{
	TArray<FItemStack> Out;
	for (int32 i = 1; i < (int32)EItemId::Count; ++i)
	{
		const EItemId Id = (EItemId)i;
		if (const int32 N = Count(Id))
		{
			FItemStack S; S.Id = Id; S.Count = N;
			Out.Add(S);
		}
	}
	return Out;
}

void UInventoryComponent::Restore(const TArray<FItemStack>& InItems)
{
	Items.Reset();
	for (const FItemStack& S : InItems) if (S.Id != EItemId::None && S.Count > 0) Items.Add(S.Id, S.Count);
}
