// 활로 쏜 화살 (포물선) · 삽으로 판 구덩이
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ArrowProjectile.generated.h"

class UStaticMeshComponent;

UCLASS()
class ADRIFT_API AArrowProjectile : public AActor
{
	GENERATED_BODY()

public:
	AArrowProjectile();
	void Launch(const FVector& Velocity, float InDamage, AActor* InShooter);
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Mesh;
	TWeakObjectPtr<AActor> Shooter;
	FVector Vel = FVector::ZeroVector;
	float Damage = 40.f;
	bool bStuck = false;
};

/** 삽으로 판 자리: 깊이 1~3, 깊을수록 좋은 광석이 나온다 */
UCLASS()
class ADRIFT_API ADigSite : public AActor
{
	GENERATED_BODY()

public:
	ADigSite();
	int32 Depth = 0;
	/** 한 번 더 판다 (모양이 깊어진다). 더 팔 수 없으면 false */
	bool Deepen();

private:
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Hole;
};
