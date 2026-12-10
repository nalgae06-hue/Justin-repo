#include "AdriftTypes.h"

namespace
{
	FItemDef MakeItem(const TCHAR* Name, const TCHAR* Short, int32 Stack, bool bTool = false, bool bCons = false,
		float Food = 0.f, float Water = 0.f, float Heal = 0.f)
	{
		FItemDef D;
		D.Name = FText::FromString(Name);
		D.Short = Short;
		D.MaxStack = Stack;
		D.bTool = bTool;
		D.bConsumable = bCons;
		D.Food = Food;
		D.Water = Water;
		D.Heal = Heal;
		return D;
	}

	FItemStack S(EItemId Id, int32 N) { FItemStack St; St.Id = Id; St.Count = N; return St; }

	FItemDef Tool(const TCHAR* Name, const TCHAR* Short, EToolKind Kind, int32 Tier, float Gather, float Damage, float Cooldown, float Reach = 250.f)
	{
		FItemDef D = MakeItem(Name, Short, 1, true);
		D.Kind = Kind; D.Tier = Tier; D.Gather = Gather; D.Damage = Damage; D.Cooldown = Cooldown; D.Reach = Reach;
		return D;
	}
}

const FItemDef& AdriftDB::Item(EItemId Id)
{
	static TArray<FItemDef> Items = []()
	{
		TArray<FItemDef> A;
		A.SetNum(static_cast<int32>(EItemId::Count));
		A[(int32)EItemId::None]      = MakeItem(TEXT("맨손"), TEXT("손"), 1);
		A[(int32)EItemId::Wood]      = MakeItem(TEXT("목재"), TEXT("목재"), 100);
		A[(int32)EItemId::Stone]     = MakeItem(TEXT("돌"), TEXT("돌"), 100);
		A[(int32)EItemId::Fiber]     = MakeItem(TEXT("섬유"), TEXT("섬유"), 100);
		A[(int32)EItemId::PalmLeaf]  = MakeItem(TEXT("야자잎"), TEXT("잎"), 50);
		A[(int32)EItemId::Coconut]   = MakeItem(TEXT("코코넛"), TEXT("코코"), 20, false, true, 14.f, 10.f);
		A[(int32)EItemId::Flint]     = MakeItem(TEXT("부싯돌"), TEXT("부싯"), 20);
		A[(int32)EItemId::StoneAxe]  = Tool(TEXT("돌도끼"), TEXT("돌도끼"), EToolKind::Axe, 1, 25.f, 14.f, 0.75f);
		A[(int32)EItemId::StonePick] = Tool(TEXT("돌곡괭이"), TEXT("돌곡괭"), EToolKind::Pick, 1, 30.f, 12.f, 0.8f);
		A[(int32)EItemId::Spear]     = Tool(TEXT("나무창"), TEXT("나무창"), EToolKind::Melee, 0, 0.f, 22.f, 0.55f, 300.f);
		A[(int32)EItemId::Torch]     = Tool(TEXT("횃불"), TEXT("횃불"), EToolKind::Light, 0, 0.f, 9.f, 0.7f);
		A[(int32)EItemId::Torch].MaxStack = 5;
		A[(int32)EItemId::Bandage]   = MakeItem(TEXT("붕대"), TEXT("붕대"), 10, false, true, 0.f, 0.f, 25.f);
		A[(int32)EItemId::Waterskin] = MakeItem(TEXT("코코넛 물통(끓인 물)"), TEXT("물"), 5, false, true, 0.f, 35.f);
		A[(int32)EItemId::Rope]      = MakeItem(TEXT("밧줄"), TEXT("밧줄"), 50);
		A[(int32)EItemId::Plank]     = MakeItem(TEXT("판자"), TEXT("판자"), 100);
		A[(int32)EItemId::CopperOre] = MakeItem(TEXT("구리 광석"), TEXT("구리석"), 50);
		A[(int32)EItemId::IronOre]   = MakeItem(TEXT("철광석"), TEXT("철광석"), 50);
		A[(int32)EItemId::Coal]      = MakeItem(TEXT("석탄"), TEXT("석탄"), 50);
		A[(int32)EItemId::Clay]      = MakeItem(TEXT("점토"), TEXT("점토"), 50);
		A[(int32)EItemId::CopperIngot] = MakeItem(TEXT("구리 주괴"), TEXT("구리"), 30);
		A[(int32)EItemId::IronIngot] = MakeItem(TEXT("철 주괴"), TEXT("철"), 30);
		A[(int32)EItemId::Hide]      = MakeItem(TEXT("가죽"), TEXT("가죽"), 30);
		A[(int32)EItemId::RawMeat]   = MakeItem(TEXT("날고기"), TEXT("날고기"), 20, false, true, 6.f, 0.f, -6.f);
		A[(int32)EItemId::CookedMeat] = MakeItem(TEXT("구운 고기"), TEXT("고기"), 20, false, true, 38.f, 0.f, 6.f);
		A[(int32)EItemId::Bone]      = MakeItem(TEXT("뼈"), TEXT("뼈"), 30);
		A[(int32)EItemId::Arrow]     = MakeItem(TEXT("화살"), TEXT("화살"), 40);
		A[(int32)EItemId::FlintKnife] = Tool(TEXT("부싯돌 칼"), TEXT("칼"), EToolKind::Melee, 0, 0.f, 15.f, 0.4f, 220.f);
		A[(int32)EItemId::Club]      = Tool(TEXT("곤봉"), TEXT("곤봉"), EToolKind::Melee, 0, 0.f, 26.f, 0.9f);
		A[(int32)EItemId::Bow]       = Tool(TEXT("활"), TEXT("활"), EToolKind::Bow, 0, 0.f, 48.f, 0.9f);
		A[(int32)EItemId::Shovel]    = Tool(TEXT("삽"), TEXT("삽"), EToolKind::Shovel, 1, 0.f, 12.f, 0.85f);
		A[(int32)EItemId::CopperAxe] = Tool(TEXT("구리 도끼"), TEXT("구리도끼"), EToolKind::Axe, 2, 40.f, 22.f, 0.7f);
		A[(int32)EItemId::CopperPick] = Tool(TEXT("구리 곡괭이"), TEXT("구리곡괭"), EToolKind::Pick, 2, 45.f, 18.f, 0.75f);
		A[(int32)EItemId::IronAxe]   = Tool(TEXT("철 도끼"), TEXT("철도끼"), EToolKind::Axe, 3, 60.f, 32.f, 0.65f);
		A[(int32)EItemId::IronPick]  = Tool(TEXT("철 곡괭이"), TEXT("철곡괭"), EToolKind::Pick, 3, 65.f, 26.f, 0.7f);
		A[(int32)EItemId::IronSpear] = Tool(TEXT("철창"), TEXT("철창"), EToolKind::Melee, 0, 0.f, 42.f, 0.55f, 320.f);
		A[(int32)EItemId::Machete]   = Tool(TEXT("마체테"), TEXT("마체테"), EToolKind::Melee, 0, 0.f, 36.f, 0.45f);
		A[(int32)EItemId::BoneSpear] = Tool(TEXT("뼈창"), TEXT("뼈창"), EToolKind::Melee, 0, 0.f, 30.f, 0.55f, 300.f);
		A[(int32)EItemId::HideArmor] = MakeItem(TEXT("가죽 갑옷 (받는 피해 -35%)"), TEXT("갑옷"), 1);
		A[(int32)EItemId::CopperSpear] = Tool(TEXT("구리창"), TEXT("구리창"), EToolKind::Melee, 0, 0.f, 34.f, 0.55f, 310.f);
		A[(int32)EItemId::CopperSword] = Tool(TEXT("구리검"), TEXT("구리검"), EToolKind::Melee, 0, 0.f, 30.f, 0.42f, 240.f);
		A[(int32)EItemId::IronSword] = Tool(TEXT("철검"), TEXT("철검"), EToolKind::Melee, 0, 0.f, 46.f, 0.42f, 250.f);
		A[(int32)EItemId::WarHammer] = Tool(TEXT("철 전투망치"), TEXT("망치"), EToolKind::Melee, 0, 0.f, 64.f, 1.15f, 240.f);
		A[(int32)EItemId::Crossbow]  = Tool(TEXT("석궁"), TEXT("석궁"), EToolKind::Bow, 1, 0.f, 90.f, 1.5f);
		A[(int32)EItemId::IronShovel] = Tool(TEXT("철 삽"), TEXT("철삽"), EToolKind::Shovel, 2, 0.f, 18.f, 0.6f);
		A[(int32)EItemId::BoneArmor] = MakeItem(TEXT("뼈 갑옷 (받는 피해 -20%)"), TEXT("뼈갑옷"), 1);
		A[(int32)EItemId::IronArmor] = MakeItem(TEXT("철 갑옷 (받는 피해 -55%)"), TEXT("철갑옷"), 1);
		A[(int32)EItemId::Jerky]     = MakeItem(TEXT("육포"), TEXT("육포"), 40, false, true, 24.f, -4.f, 2.f);
		A[(int32)EItemId::MeatStew]  = MakeItem(TEXT("고기 수프"), TEXT("수프"), 10, false, true, 55.f, 25.f, 12.f);
		A[(int32)EItemId::MedKit]    = MakeItem(TEXT("구급 상자"), TEXT("구급"), 5, false, true, 0.f, 0.f, 65.f);
		A[(int32)EItemId::StoneKnife] = Tool(TEXT("돌칼"), TEXT("돌칼"), EToolKind::Melee, 0, 0.f, 11.f, 0.4f, 210.f);
		A[(int32)EItemId::None].Kind = EToolKind::Melee; A[(int32)EItemId::None].Damage = 5.f; A[(int32)EItemId::None].Cooldown = 0.6f;
		return A;
	}();
	return Items[FMath::Clamp((int32)Id, 0, Items.Num() - 1)];
}

const TArray<FRecipe>& AdriftDB::Recipes()
{
	static TArray<FRecipe> R = []()
	{
		TArray<FRecipe> A;
		auto Add = [&A](EItemId Out, int32 N, std::initializer_list<FItemStack> In, bool bFire = false, bool bBench = false)
		{
			FRecipe Rc; Rc.Output = Out; Rc.OutputCount = N; Rc.Inputs = In; Rc.bNeedsFire = bFire; Rc.bNeedsBench = bBench;
			A.Add(Rc);
		};
		auto AddF = [&A](EItemId Out, int32 N, std::initializer_list<FItemStack> In)
		{
			FRecipe Rc; Rc.Output = Out; Rc.OutputCount = N; Rc.Inputs = In; Rc.bNeedsFurnace = true;
			A.Add(Rc);
		};
		// 1쪽: 맨손 제작
		Add(EItemId::Rope, 1,      { S(EItemId::Fiber, 3) });
		Add(EItemId::StoneKnife, 1, { S(EItemId::Stone, 2), S(EItemId::Fiber, 1) });
		Add(EItemId::StoneAxe, 1,  { S(EItemId::Wood, 3), S(EItemId::Stone, 2), S(EItemId::Fiber, 3) });
		Add(EItemId::StonePick, 1, { S(EItemId::Wood, 3), S(EItemId::Stone, 4), S(EItemId::Fiber, 3) });
		Add(EItemId::Spear, 1,     { S(EItemId::Wood, 4), S(EItemId::Flint, 1), S(EItemId::Fiber, 2) });
		Add(EItemId::Torch, 1,     { S(EItemId::Wood, 1), S(EItemId::Fiber, 2), S(EItemId::PalmLeaf, 1) });
		Add(EItemId::Bandage, 1,   { S(EItemId::Fiber, 4), S(EItemId::PalmLeaf, 1) });
		Add(EItemId::FlintKnife, 1, { S(EItemId::Flint, 2), S(EItemId::Wood, 1), S(EItemId::Fiber, 2) });
		Add(EItemId::Club, 1,      { S(EItemId::Wood, 5), S(EItemId::Stone, 3), S(EItemId::Rope, 1) });
		Add(EItemId::Shovel, 1,    { S(EItemId::Wood, 4), S(EItemId::Stone, 3), S(EItemId::Rope, 1) });
		// 2쪽: 불 · 작업대
		Add(EItemId::Waterskin, 1, { S(EItemId::Coconut, 1) }, true);
		Add(EItemId::CookedMeat, 1, { S(EItemId::RawMeat, 1) }, true);
		Add(EItemId::Plank, 2,     { S(EItemId::Wood, 3) }, false, true);
		Add(EItemId::Bow, 1,       { S(EItemId::Wood, 4), S(EItemId::Rope, 3) }, false, true);
		Add(EItemId::Arrow, 5,     { S(EItemId::Wood, 2), S(EItemId::Flint, 1), S(EItemId::PalmLeaf, 1) }, false, true);
		Add(EItemId::BoneSpear, 1, { S(EItemId::Wood, 3), S(EItemId::Bone, 3), S(EItemId::Rope, 1) }, false, true);
		Add(EItemId::HideArmor, 1, { S(EItemId::Hide, 5), S(EItemId::Rope, 2), S(EItemId::Bone, 2) }, false, true);
		Add(EItemId::Bandage, 3,   { S(EItemId::Hide, 1), S(EItemId::Fiber, 4) }, false, true);
		Add(EItemId::Torch, 3,     { S(EItemId::Wood, 2), S(EItemId::Coal, 1), S(EItemId::Fiber, 2) }, false, true);
		Add(EItemId::Jerky, 3,     { S(EItemId::RawMeat, 2), S(EItemId::Fiber, 1) }, true);
		Add(EItemId::MeatStew, 1,  { S(EItemId::RawMeat, 2), S(EItemId::Coconut, 1) }, true);
		Add(EItemId::Coal, 1,      { S(EItemId::Wood, 4) }, true);            // 숯 굽기
		Add(EItemId::Rope, 3,      { S(EItemId::Hide, 1) }, false, true);     // 가죽끈
		Add(EItemId::BoneArmor, 1, { S(EItemId::Bone, 8), S(EItemId::Rope, 3) }, false, true);
		Add(EItemId::MedKit, 1,    { S(EItemId::Bandage, 2), S(EItemId::Hide, 1), S(EItemId::Coal, 1) }, false, true);
		Add(EItemId::Arrow, 8,     { S(EItemId::Wood, 2), S(EItemId::Bone, 1), S(EItemId::PalmLeaf, 1) }, false, true);
		Add(EItemId::CookedMeat, 3, { S(EItemId::RawMeat, 3), S(EItemId::Coal, 1) }, true);
		// 3쪽: 용광로 · 금속 도구
		AddF(EItemId::CopperIngot, 1, { S(EItemId::CopperOre, 2), S(EItemId::Coal, 1) });
		AddF(EItemId::IronIngot, 1, { S(EItemId::IronOre, 2), S(EItemId::Coal, 2) });
		Add(EItemId::CopperAxe, 1, { S(EItemId::CopperIngot, 3), S(EItemId::Wood, 2), S(EItemId::Rope, 1) }, false, true);
		Add(EItemId::CopperPick, 1, { S(EItemId::CopperIngot, 3), S(EItemId::Wood, 2), S(EItemId::Rope, 1) }, false, true);
		Add(EItemId::IronAxe, 1,   { S(EItemId::IronIngot, 3), S(EItemId::Plank, 2), S(EItemId::Rope, 1) }, false, true);
		Add(EItemId::IronPick, 1,  { S(EItemId::IronIngot, 4), S(EItemId::Plank, 2), S(EItemId::Rope, 1) }, false, true);
		Add(EItemId::IronShovel, 1, { S(EItemId::IronIngot, 2), S(EItemId::Plank, 2) }, false, true);
		Add(EItemId::IronSpear, 1, { S(EItemId::IronIngot, 2), S(EItemId::Plank, 2), S(EItemId::Rope, 1) }, false, true);
		Add(EItemId::Machete, 1,   { S(EItemId::IronIngot, 3), S(EItemId::Hide, 1) }, false, true);
		Add(EItemId::CopperSpear, 1, { S(EItemId::CopperIngot, 2), S(EItemId::Wood, 3), S(EItemId::Rope, 1) }, false, true);
		Add(EItemId::CopperSword, 1, { S(EItemId::CopperIngot, 3), S(EItemId::Hide, 1) }, false, true);
		Add(EItemId::IronSword, 1, { S(EItemId::IronIngot, 4), S(EItemId::Hide, 1), S(EItemId::Plank, 1) }, false, true);
		Add(EItemId::WarHammer, 1, { S(EItemId::IronIngot, 5), S(EItemId::Plank, 2), S(EItemId::Rope, 1) }, false, true);
		Add(EItemId::Crossbow, 1,  { S(EItemId::IronIngot, 2), S(EItemId::Plank, 3), S(EItemId::Rope, 3) }, false, true);
		Add(EItemId::IronArmor, 1, { S(EItemId::IronIngot, 8), S(EItemId::Hide, 4), S(EItemId::Rope, 2) }, false, true);
		return A;
	}();
	return R;
}

const FBuildDef& AdriftDB::Build(EBuildPiece Piece)
{
	static TArray<FBuildDef> B = []()
	{
		TArray<FBuildDef> A;
		A.SetNum(static_cast<int32>(EBuildPiece::Count));
		auto Set = [&A](EBuildPiece P, const TCHAR* Name, std::initializer_list<FItemStack> Cost)
		{
			A[(int32)P].Name = FText::FromString(Name);
			A[(int32)P].Cost = Cost;
		};
		Set(EBuildPiece::Foundation, TEXT("나무 바닥"),   { S(EItemId::Wood, 8), S(EItemId::Fiber, 2) });
		Set(EBuildPiece::Wall,       TEXT("나무 벽"),     { S(EItemId::Wood, 6), S(EItemId::Fiber, 2) });
		Set(EBuildPiece::Doorway,    TEXT("출입구"),      { S(EItemId::Wood, 5), S(EItemId::Fiber, 2) });
		Set(EBuildPiece::Roof,       TEXT("야자잎 지붕"), { S(EItemId::Wood, 4), S(EItemId::PalmLeaf, 6) });
		Set(EBuildPiece::Campfire,   TEXT("모닥불"),      { S(EItemId::Wood, 5), S(EItemId::Stone, 6), S(EItemId::Flint, 1) });
		Set(EBuildPiece::Bed,        TEXT("잠자리"),      { S(EItemId::PalmLeaf, 8), S(EItemId::Fiber, 4) });
		Set(EBuildPiece::Workbench,  TEXT("작업대"),      { S(EItemId::Wood, 10), S(EItemId::Stone, 4), S(EItemId::Rope, 2) });
		Set(EBuildPiece::WindowWall, TEXT("창문 벽"),     { S(EItemId::Plank, 6), S(EItemId::Rope, 2) });
		Set(EBuildPiece::Fence,      TEXT("울타리"),      { S(EItemId::Wood, 4), S(EItemId::Rope, 1) });
		Set(EBuildPiece::RainCollector, TEXT("빗물 받이"), { S(EItemId::Wood, 6), S(EItemId::PalmLeaf, 4), S(EItemId::Rope, 2) });
		Set(EBuildPiece::TorchStand, TEXT("횃불대"),      { S(EItemId::Wood, 2), S(EItemId::Torch, 1) });
		Set(EBuildPiece::Furnace,    TEXT("용광로"),      { S(EItemId::Stone, 14), S(EItemId::Clay, 6), S(EItemId::Wood, 4) });
		Set(EBuildPiece::SpikeFence, TEXT("가시 울타리"), { S(EItemId::Wood, 6), S(EItemId::Rope, 1), S(EItemId::Flint, 1) });
		return A;
	}();
	return B[FMath::Clamp((int32)Piece, 0, B.Num() - 1)];
}

FString AdriftDB::CostToString(const TArray<FItemStack>& Cost)
{
	FString Out;
	for (const FItemStack& C : Cost)
	{
		if (!Out.IsEmpty()) Out += TEXT("  ");
		Out += FString::Printf(TEXT("%s %d"), *Item(C.Id).Name.ToString(), C.Count);
	}
	return Out;
}

EItemId AdriftDB::BestTool(EToolKind Kind, TFunctionRef<int32(EItemId)> CountOf)
{
	EItemId Best = EItemId::None;
	int32 BestScore = -1;
	for (int32 i = 1; i < (int32)EItemId::Count; ++i)
	{
		const FItemDef& D = Item((EItemId)i);
		if (D.Kind != Kind || CountOf((EItemId)i) <= 0) continue;
		const int32 Score = D.Tier * 1000 + (int32)D.Damage;
		if (Score > BestScore) { BestScore = Score; Best = (EItemId)i; }
	}
	return Best;
}

const TArray<EItemId>& AdriftDB::MeleeWeapons()
{
	static TArray<EItemId> L = { EItemId::StoneKnife, EItemId::FlintKnife, EItemId::Spear, EItemId::Club, EItemId::BoneSpear,
		EItemId::CopperSword, EItemId::CopperSpear, EItemId::Machete, EItemId::IronSpear, EItemId::IronSword, EItemId::WarHammer };
	return L;
}

EItemId AdriftDB::BestArmor(TFunctionRef<int32(EItemId)> CountOf, float& OutFactor)
{
	OutFactor = 1.f;
	if (CountOf(EItemId::IronArmor) > 0) { OutFactor = 0.45f; return EItemId::IronArmor; }
	if (CountOf(EItemId::HideArmor) > 0) { OutFactor = 0.65f; return EItemId::HideArmor; }
	if (CountOf(EItemId::BoneArmor) > 0) { OutFactor = 0.8f; return EItemId::BoneArmor; }
	return EItemId::None;
}
