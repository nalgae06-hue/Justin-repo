// 아이템 · 제작법 · 건축물 정의 (게임 데이터 한 곳에 모음)
#pragma once

#include "CoreMinimal.h"
#include "AdriftTypes.generated.h"

UENUM(BlueprintType)
enum class EItemId : uint8
{
	None,
	Wood,        // 목재
	Stone,       // 돌
	Fiber,       // 섬유(덩굴)
	PalmLeaf,    // 야자잎
	Coconut,     // 코코넛
	Flint,       // 부싯돌
	StoneAxe,    // 돌도끼
	StonePick,   // 돌곡괭이
	Spear,       // 나무창
	Torch,       // 횃불
	Bandage,     // 붕대
	Waterskin,   // 물통(코코넛 껍질)
	Rope,        // 밧줄
	Plank,       // 판자
	// ---- 광물 · 사냥 재료 (저장 호환: 항상 뒤에 추가)
	CopperOre,   // 구리 광석
	IronOre,     // 철광석
	Coal,        // 석탄
	Clay,        // 점토
	CopperIngot, // 구리 주괴
	IronIngot,   // 철 주괴
	Hide,        // 가죽
	RawMeat,     // 날고기
	CookedMeat,  // 구운 고기
	Bone,        // 뼈
	Arrow,       // 화살
	// ---- 도구 · 무기
	FlintKnife,  // 부싯돌 칼
	Club,        // 곤봉
	Bow,         // 활
	Shovel,      // 삽
	CopperAxe,   // 구리 도끼
	CopperPick,  // 구리 곡괭이
	IronAxe,     // 철 도끼
	IronPick,    // 철 곡괭이
	IronSpear,   // 철창
	Machete,     // 마체테
	BoneSpear,   // 뼈창
	HideArmor,   // 가죽 갑옷 (소지하면 자동 착용)
	// ---- 추가 무기 · 장비 · 음식
	CopperSpear, // 구리창
	CopperSword, // 구리검
	IronSword,   // 철검
	WarHammer,   // 철 전투망치
	Crossbow,    // 석궁
	IronShovel,  // 철 삽
	BoneArmor,   // 뼈 갑옷
	IronArmor,   // 철 갑옷
	Jerky,       // 육포
	MeatStew,    // 고기 수프
	MedKit,      // 구급 상자
	StoneKnife,  // 돌칼
	Count UMETA(Hidden)
};

UENUM(BlueprintType)
enum class EBuildPiece : uint8
{
	Foundation,  // 바닥
	Wall,        // 벽
	Doorway,     // 출입구 벽
	Roof,        // 지붕
	Campfire,    // 모닥불
	Bed,         // 야자잎 잠자리
	Workbench,   // 작업대 (판자 등 고급 제작)
	WindowWall,  // 창문 벽
	Fence,       // 울타리
	RainCollector, // 빗물 받이 (식수)
	TorchStand,  // 횃불대 (밤 조명)
	Furnace,     // 용광로 (제련)
	SpikeFence,  // 가시 울타리 (짐승·할로우에게 상처)
	Count UMETA(Hidden)
};

struct FItemStack
{
	EItemId Id = EItemId::None;
	int32 Count = 0;
};

/** 손에 든 물건이 하는 일 */
enum class EToolKind : uint8
{
	None, Axe, Pick, Shovel, Melee, Bow, Light
};

struct FItemDef
{
	FText Name;
	FString Short;          // HUD 아이콘 대신 쓰는 짧은 표기
	int32 MaxStack = 50;
	bool bTool = false;     // 손에 드는 도구
	bool bConsumable = false;
	float Food = 0.f;
	float Water = 0.f;
	float Heal = 0.f;
	// 도구 · 무기
	EToolKind Kind = EToolKind::None;
	int32 Tier = 0;          // 1 돌 · 2 구리 · 3 철 (광맥 · 나무 채집 등급)
	float Gather = 0.f;      // 자원에 주는 피해
	float Damage = 5.f;      // 생물에게 주는 피해
	float Cooldown = 0.75f;  // 휘두르는 간격 (초)
	float Reach = 250.f;     // 닿는 거리 (cm)
};

struct FRecipe
{
	EItemId Output = EItemId::None;
	int32 OutputCount = 1;
	TArray<FItemStack> Inputs;
	bool bNeedsFire = false; // 모닥불 근처에서만
	bool bNeedsBench = false; // 작업대 근처에서만
	bool bNeedsFurnace = false; // 용광로 근처에서만
};

struct FBuildDef
{
	FText Name;
	TArray<FItemStack> Cost;
};

namespace AdriftDB
{
	ADRIFT_API const FItemDef& Item(EItemId Id);
	ADRIFT_API const TArray<FRecipe>& Recipes();
	ADRIFT_API const FBuildDef& Build(EBuildPiece Piece);
	ADRIFT_API FString CostToString(const TArray<FItemStack>& Cost);
	/** 이 종류의 도구 중 가장 좋은 것 (없으면 None) */
	ADRIFT_API EItemId BestTool(EToolKind Kind, TFunctionRef<int32(EItemId)> CountOf);
	/** 손에 들 수 있는 근접 무기 목록 (약한 것부터) */
	ADRIFT_API const TArray<EItemId>& MeleeWeapons();
	/** 가진 갑옷 중 가장 좋은 것 (없으면 None) 과 받는 피해 배율 */
	ADRIFT_API EItemId BestArmor(TFunctionRef<int32(EItemId)> CountOf, float& OutFactor);

	// 건축 격자 (cm)
	constexpr float Grid = 300.f;
	constexpr float FoundationThickness = 30.f;
	constexpr float WallHeight = 300.f;
	constexpr float WallThickness = 20.f;
}
