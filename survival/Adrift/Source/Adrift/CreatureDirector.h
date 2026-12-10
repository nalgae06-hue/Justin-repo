// 생물 배치와 밤의 습격: 낮엔 멧돼지·게, 밤이 되면 할로우가 숲에서 걸어 나온다
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Creature.h"
#include "CreatureDirector.generated.h"

class AIslandGenerator;
class AAdriftEnvironment;

UCLASS()
class ADRIFT_API ACreatureDirector : public AActor
{
	GENERATED_BODY()

public:
	ACreatureDirector();
	void Init(AIslandGenerator* InIsland, AAdriftEnvironment* InEnv);
	virtual void Tick(float DeltaSeconds) override;

	/** 바깥의 할로우를 모두 치운다 */
	void ClearNightHollows();

private:
	TWeakObjectPtr<AIslandGenerator> Island;
	TWeakObjectPtr<AAdriftEnvironment> Env;
	bool bInitialSpawn = false;
	bool bWasNight = false;
	bool bSawHollow = false;
	int32 CaveDay = -1;
	float BoarTimer = 0.f, CrabTimer = 0.f, HollowTimer = 0.f, GoatTimer = 0.f, DogTimer = 0.f;
	float SnakeTimer = 0.f, TurtleTimer = 0.f, LizardTimer = 0.f, GullTimer = 0.f;
	void SpawnDogPack(const FVector& PL, float MinD);
	void SpawnGullFlock(const FVector& PL);

	int32 CountAlive(ECreatureKind Kind, bool bCave) const;
	ACreature* SpawnAt(ECreatureKind Kind, const FVector& Ground, bool bCave = false);
	/** 조건에 맞는 땅 위 지점 (MaxD > 0 이면 Around 에서 MinD~MaxD, 아니면 섬 전체에서 Around 와 MinD 이상) */
	bool FindSpot(FVector& Out, float MinH, float MaxH, float MinD, float MaxD, const FVector& Around) const;
	void SpawnCaveHollows();
};
