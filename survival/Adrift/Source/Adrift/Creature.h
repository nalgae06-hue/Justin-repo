// 섬의 생물: 멧돼지(건드리면 돌진) · 게(해변, 가까이 가면 문다) · 할로우(밤과 동굴의 산송장)
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AdriftInteractable.h"
#include "Creature.generated.h"

class UStaticMeshComponent;
class UPoseableMeshComponent;
class UAnimSequence;
class AAdriftCharacter;
class AIslandGenerator;

UENUM()
enum class ECreatureKind : uint8
{
	Boar,
	Crab,
	Hollow,
	Goat,   // 산비탈의 야생 염소: 겁이 많다
	Dog,    // 들개: 무리지어 사냥한다
	Snake,  // 수풀의 독사: 똬리를 틀고 있다가 문다
	Gull,   // 해안 위를 맴도는 갈매기 떼
	Turtle, // 해변의 바다거북: 느리고 순하다
	Lizard  // 왕도마뱀: 물가의 사냥꾼
};

UCLASS()
class ADRIFT_API ACreature : public ACharacter, public IAdriftInteractable
{
	GENERATED_BODY()

public:
	ACreature();

	/** 스폰 직후 호출: 종류에 맞는 몸과 능력치 */
	void Setup(ECreatureKind InKind, AIslandGenerator* InIsland, bool bInCaveDweller = false);

	/** 플레이어의 공격 · 화살 · 가시 울타리 */
	void TakeHit(float Amount, AActor* From, const FVector& HitPoint);
	/** 새벽 햇빛: 할로우가 무너져 내린다 */
	void Burn();

	bool IsDead() const { return bDead; }
	bool IsCaveDweller() const { return bCaveDweller; }
	ECreatureKind GetKind() const { return Kind; }
	/** 체력 비율 (HUD 조준 표시용) */
	float HealthFrac() const { return MaxHealth > 0.f ? Health / MaxHealth : 0.f; }
	FString DisplayName() const;

	virtual FText GetInteractPrompt(const AAdriftCharacter* By) const override;
	virtual bool CanInteract(const AAdriftCharacter* By) const override;
	virtual void Interact(AAdriftCharacter* By) override;

	virtual void Tick(float DeltaSeconds) override;

private:
	enum class EState : uint8 { Wander, Idle, Chase, Flee, Dead };

	struct FLimb
	{
		UStaticMeshComponent* Comp = nullptr;
		FRotator Rest;
		float Phase = 0.f;
		float Amp = 25.f;
		bool bRoll = false;   // 게 다리: 옆으로
	};

	UPROPERTY() TObjectPtr<USceneComponent> Visual;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Head;
	TArray<FLimb> Legs;
	TArray<FLimb> Arms;
	FRotator HeadRest;
	// 뱀 몸통 · 도마뱀 꼬리 마디 (물결처럼 흔들린다)
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Segs;
	TArray<FVector> SegRest;
	float SegAmp = 0.f;
	// 갈매기: 맴도는 비행
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Wings;
	float Orbit = 0.f, OrbitR = 900.f, Alt = 900.f, FlyFall = 0.f;
	void TickGull(float DeltaSeconds, AAdriftCharacter* P);
	// 몸 기울기 · 들썩임
	float LastYaw = 0.f, Lean = 0.f, Graze = 0.f, Rise = 0.f;

	// 할로우: 사람 골격 + 애니메이션 (마네킹 메시를 썩은 피부로)
	UPROPERTY() TObjectPtr<UPoseableMeshComponent> HollowMesh;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimIdle;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimWalk;
	UPROPERTY() TObjectPtr<UAnimSequence> AnimRun;
	TArray<int32> SkelIdx;
	float GaitPhase = 0.f, IdleTime = 0.f, RunBlend = 0.f, MoveBlend = 0.f;
	float Quirk = 0.f, TwitchTimer = 0.f, Twitch = 0.f;
	FVector2D TwitchDir = FVector2D::ZeroVector;
	int32 AttackSide = 0;
	bool SetupHollowBody();
	void PoseHollow(float DeltaSeconds);

	TWeakObjectPtr<AIslandGenerator> Island;
	ECreatureKind Kind = ECreatureKind::Boar;
	EState State = EState::Wander;
	bool bCaveDweller = false;
	bool bDead = false;
	bool bLooted = false;
	bool bProvoked = false;
	bool bBurning = false;

	float Health = 50.f, MaxHealth = 50.f;
	float AttackDamage = 10.f, AttackRange = 160.f, AttackCooldownTime = 1.4f;
	float WalkSpeed = 150.f, RunSpeed = 450.f;
	float AggroRange = 800.f;

	float StateTime = 0.f;
	float AttackCooldown = 0.f;
	float AttackAnim = 0.f;
	float WalkCycle = 0.f;
	float HitFlash = 0.f;
	float DeathTime = 0.f;
	float ThinkTimer = 0.f;
	float SpikeTimer = 0.f;
	FVector Home = FVector::ZeroVector;
	FVector MoveTarget = FVector::ZeroVector;

	UStaticMeshComponent* AddPart(FName Key, UStaticMesh* Fallback, const FVector& Loc, const FRotator& Rot, const FVector& FallbackScale, const FLinearColor& FallbackColor);
	FLimb& AddLimb(TArray<FLimb>& Into, UStaticMeshComponent* C, float Phase, float Amp, bool bRoll = false);
	AAdriftCharacter* Player() const;
	void Think(AAdriftCharacter* P);
	void MoveToward(const FVector& Target, float Speed);
	void PickWanderTarget();
	void TryAttack(AAdriftCharacter* P, float Dist);
	void Animate(float DeltaSeconds);
	void Die(bool bBurned);
	/** 이 지점 근처에 불 (모닥불 · 횃불대) 이 있으면 그 위치 */
	bool FireNear(const FVector& P, float Radius, FVector& OutFire) const;
	void CheckSpikes();
};
