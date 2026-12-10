#include "SurvivalComponent.h"

USurvivalComponent::USurvivalComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// 수치는 초당 수십 번 갱신할 필요가 없다
	PrimaryComponentTick.TickInterval = 0.1f;
}

bool USurvivalComponent::TrySpendStamina(float Amount)
{
	if (Stamina < Amount) return false;
	Stamina -= Amount;
	return true;
}

void USurvivalComponent::Consume(float Food, float Water, float Heal)
{
	Hunger = FMath::Clamp(Hunger + Food, 0.f, 100.f);
	Thirst = FMath::Clamp(Thirst + Water, 0.f, 100.f);
	Health = FMath::Clamp(Health + Heal, 0.f, 100.f);
	if (Heal > 0.f) Poison = FMath::Max(0.f, Poison - Heal * 1.5f); // 붕대 · 구급약이 독을 덜어 준다
}

void USurvivalComponent::ApplyDamage(float Amount, const FString& Cause)
{
	if (bDead || Amount <= 0.f) return;
	Health = FMath::Max(0.f, Health - Amount);
	OnDamaged.Broadcast();
	if (Health <= 0.f) Die(Cause);
}

void USurvivalComponent::Die(const FString& Cause)
{
	if (bDead) return;
	bDead = true;
	DeathCause = Cause;
	OnDeath.Broadcast(Cause);
}

void USurvivalComponent::Once(FName Key, bool bCondition, const TCHAR* Text, bool bRepeatable)
{
	if (bCondition && !Said.Contains(Key))
	{
		Said.Add(Key);
		OnThought.Broadcast(Text);
	}
	else if (!bCondition && bRepeatable)
	{
		Said.Remove(Key);
	}
}

void USurvivalComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (bDead) return;

	const float Heat = 1.f + 0.4f * FMath::SmoothStep(0.5f, 0.9f, SunHeight); // 한낮 더위
	Hunger -= DeltaTime * HungerRate;
	Thirst -= DeltaTime * ThirstRate * Heat * (bSprinting ? 1.8f : 1.f);

	if (bSprinting)                    Stamina -= DeltaTime * SprintStaminaRate;
	else if (bSwimming && bMoving)     Stamina -= DeltaTime * SwimStaminaRate;
	else                               Stamina += DeltaTime * (bMoving ? 6.f : StaminaRegen) * (Hunger > 15.f ? 1.f : 0.5f);

	// 체온: 밤·물속에서 떨어지고, 모닥불·지붕 아래·낮에 회복
	float WarmDelta = 0.f;
	if (bNearFire)            WarmDelta = 6.f;
	else if (bSwimming)       WarmDelta = -1.2f;
	else if (DayFactor < 0.3f) WarmDelta = bSheltered ? -0.05f : -0.35f;
	else                      WarmDelta = 1.5f;
	Warmth += DeltaTime * WarmDelta;

	if (Hunger <= 0.f)  Health -= DeltaTime * 0.25f;
	if (Thirst <= 0.f)  Health -= DeltaTime * 0.45f;
	if (Warmth <= 0.f)  Health -= DeltaTime * 0.3f;
	if (bSwimming && Stamina <= 0.f) Health -= DeltaTime * 7.f;
	if (Poison > 0.f) { Health -= DeltaTime * 0.9f; Poison = FMath::Max(0.f, Poison - DeltaTime); }
	if (Hunger > 50.f && Thirst > 50.f && Warmth > 30.f && Health < 100.f) Health += DeltaTime * 0.08f;

	Hunger  = FMath::Clamp(Hunger, 0.f, 100.f);
	Thirst  = FMath::Clamp(Thirst, 0.f, 100.f);
	Stamina = FMath::Clamp(Stamina, 0.f, 100.f);
	Warmth  = FMath::Clamp(Warmth, 0.f, 100.f);
	Health  = FMath::Clamp(Health, 0.f, 100.f);

	Once("th50", Thirst < 50.f, TEXT("입술이 갈라지기 시작했다."));
	Once("th25", Thirst < 25.f, TEXT("물... 물이 필요해. 머리가 울린다."));
	Once("hu40", Hunger < 40.f, TEXT("속이 쓰리다. 마지막으로 먹은 게 기내식이었나."));
	Once("hu15", Hunger < 15.f, TEXT("손이 떨린다. 뭐라도 먹어야 한다."));
	Once("cold", Warmth < 35.f, TEXT("이가 덜덜 떨린다. 불이 필요하다."), true);
	Once("venom", Poison > 0.f, TEXT("물린 자리가 화끈거리고 부어오른다... 독이다. 붕대라도 감아야 한다."), true);
	Once("hp30", Health < 30.f, TEXT("이대로는... 오래 못 버틴다."), true);
	Once("drown", bSwimming && Stamina <= 0.f, TEXT("팔에 힘이 들어가지 않는다... 숨이..."), true);
	Once("night", DayFactor < 0.1f, TEXT("해가 졌다. 어둠 속에서 무언가 움직이는 소리가 들린다."));

	if (Health <= 0.f)
	{
		Die(Thirst <= 0.f ? TEXT("탈수") : Hunger <= 0.f ? TEXT("굶주림") : Poison > 0.f ? TEXT("뱀독") : bSwimming ? TEXT("익사") : Warmth <= 0.f ? TEXT("저체온증") : TEXT("부상"));
	}
}
