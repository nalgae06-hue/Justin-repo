// 저장 파일: 플레이어 상태 · 인벤토리 · 시간 · 스토리 진행 · 지은 건축물 · 주운 물건
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "AdriftSaveGame.generated.h"

USTRUCT()
struct FSavedPiece
{
	GENERATED_BODY()
	UPROPERTY() uint8 Piece = 0;
	UPROPERTY() FTransform Transform;
	UPROPERTY() bool bLit = false;
	UPROPERTY() bool bEverLit = false;
};

UCLASS()
class ADRIFT_API UAdriftSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr const TCHAR* Slot = TEXT("Adrift_Save");

	UPROPERTY() int32 Version = 1;
	UPROPERTY() FDateTime SavedAt;

	// 스토리
	UPROPERTY() int32 Stage = 0;
	UPROPERTY() bool bSawCave = false;

	// 시간
	UPROPERTY() int32 Day = 1;
	UPROPERTY() float Hours = 9.f;

	// 플레이어
	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() FRotator ViewRotation = FRotator::ZeroRotator;
	UPROPERTY() float Health = 100.f;
	UPROPERTY() float Hunger = 80.f;
	UPROPERTY() float Thirst = 70.f;
	UPROPERTY() float Stamina = 100.f;
	UPROPERTY() float Warmth = 100.f;
	UPROPERTY() uint8 Equipped = 0;
	UPROPERTY() TArray<uint8> ItemIds;
	UPROPERTY() TArray<int32> ItemCounts;

	// 세계
	UPROPERTY() TArray<FSavedPiece> Pieces;
	UPROPERTY() TArray<FVector> TakenPickups;
};
