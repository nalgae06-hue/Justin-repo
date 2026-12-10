// 생존 수치: 체력 · 허기 · 갈증 · 기력 · 체온
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SurvivalComponent.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FOnSurvivalThought, const FString& /*Text*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnSurvivalDeath, const FString& /*Cause*/);
DECLARE_MULTICAST_DELEGATE(FOnSurvivalDamaged);

UCLASS(ClassGroup = (Adrift), meta = (BlueprintSpawnableComponent))
class ADRIFT_API USurvivalComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USurvivalComponent();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival") float Health = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival") float Hunger = 82.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival") float Thirst = 70.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival") float Stamina = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival") float Warmth = 100.f;
	/** 뱀독: 남은 초만큼 체력이 서서히 깎인다 */
	UPROPERTY(BlueprintReadOnly, Category = "Survival") float Poison = 0.f;

	/** 초당 감소량 */
	UPROPERTY(EditAnywhere, Category = "Survival|Rates") float HungerRate = 0.045f;
	UPROPERTY(EditAnywhere, Category = "Survival|Rates") float ThirstRate = 0.07f;
	UPROPERTY(EditAnywhere, Category = "Survival|Rates") float SprintStaminaRate = 15.f;
	UPROPERTY(EditAnywhere, Category = "Survival|Rates") float SwimStaminaRate = 2.6f;
	UPROPERTY(EditAnywhere, Category = "Survival|Rates") float StaminaRegen = 11.f;

	// 매 프레임 캐릭터가 채워주는 상태
	bool bSprinting = false;
	bool bSwimming = false;
	bool bMoving = false;
	bool bNearFire = false;
	bool bSheltered = false;
	float DayFactor = 1.f;   // 0 = 밤, 1 = 낮
	float SunHeight = 1.f;   // 태양 고도 (-1..1)

	bool bDead = false;
	FString DeathCause;

	FOnSurvivalThought OnThought;
	FOnSurvivalDeath OnDeath;
	FOnSurvivalDamaged OnDamaged;

	bool TrySpendStamina(float Amount);
	void Consume(float Food, float Water, float Heal);
	void ApplyDamage(float Amount, const FString& Cause);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	TSet<FName> Said;
	void Once(FName Key, bool bCondition, const TCHAR* Text, bool bRepeatable = false);
	void Die(const FString& Cause);
};
