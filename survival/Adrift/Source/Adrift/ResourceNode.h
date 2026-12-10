// 채집 가능한 자원: 나무/야자수(목재·야자잎·코코넛), 바위(돌·부싯돌), 덤불(섬유)
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AdriftTypes.h"
#include "ResourceNode.generated.h"

class UStaticMeshComponent;
class AAdriftCharacter;

UENUM(BlueprintType)
enum class EResourceKind : uint8
{
	Palm,
	Tree,
	Rock,
	Bush,
	OreCopper,   // 구리 광맥 (돌곡괭이 이상)
	OreIron,     // 철 광맥 (구리곡괭이 이상)
	OreCoal      // 석탄층 (돌곡괭이 이상)
};

UCLASS()
class ADRIFT_API AResourceNode : public AActor
{
	GENERATED_BODY()

public:
	AResourceNode();

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Body;       // 줄기 / 바위 / 덤불
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Crown;      // 수관 (기본 도형일 때만)

	UPROPERTY(EditAnywhere, Category = "Resource") EResourceKind Kind = EResourceKind::Tree;
	UPROPERTY(EditAnywhere, Category = "Resource") float MaxHealth = 100.f;
	UPROPERTY(EditAnywhere, Category = "Resource") float RespawnSeconds = 900.f;
	/** 동굴 바위: 부싯돌이 잘 나온다 */
	UPROPERTY(EditAnywhere, Category = "Resource") bool bFlintRich = false;

	/** 생성기가 호출: 종류와 크기에 맞게 모양·체력·충돌 설정 */
	void Setup(EResourceKind InKind, float InScale, FRandomStream& Rng);

	/**
	 * 도구로 한 번 내려친다. 반환값: 이번 타격으로 실제 피해를 줬는지.
	 * 도구가 맞지 않으면(바위를 맨손으로) 거의 피해가 없다.
	 */
	bool Hit(AAdriftCharacter* By, EItemId Tool, const FVector& HitPoint);

	bool IsDepleted() const { return bDepleted; }
	bool IsOre() const { return Kind == EResourceKind::OreCopper || Kind == EResourceKind::OreIron || Kind == EResourceKind::OreCoal; }
	FText DescribeFor(EItemId Tool) const;

	virtual void Tick(float DeltaSeconds) override;

private:
	float Health = 100.f;
	float ScaleFactor = 1.f;
	bool bDepleted = false;
	float ShakeTime = 0.f;
	FTransform BodyRest;
	FTimerHandle RespawnTimer;
	FTimerHandle HideTimer;

	void Deplete(AAdriftCharacter* By, const FVector& HitPoint);
	void Respawn();
	void GiveYield(AAdriftCharacter* By, bool bFinal);
};
