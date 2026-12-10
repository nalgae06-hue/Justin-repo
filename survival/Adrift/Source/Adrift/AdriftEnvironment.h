// 실사 하늘 + 낮/밤: 물리 기반 대기(SkyAtmosphere), 볼류메트릭 구름, 볼류메트릭 안개,
// 실시간 스카이라이트(Lumen), 태양·달, 포스트프로세스
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AdriftEnvironment.generated.h"

class UDirectionalLightComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class UVolumetricCloudComponent;
class UExponentialHeightFogComponent;
class UPostProcessComponent;

UCLASS()
class ADRIFT_API AAdriftEnvironment : public AActor
{
	GENERATED_BODY()

public:
	AAdriftEnvironment();

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UDirectionalLightComponent> Moon;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkyAtmosphereComponent> Atmosphere;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UVolumetricCloudComponent> Clouds;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UExponentialHeightFogComponent> Fog;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPostProcessComponent> PostProcess;

	/** 게임 1시간 = 실제 몇 초 */
	UPROPERTY(EditAnywhere, Category = "Time") float SecondsPerGameHour = 50.f;
	UPROPERTY(EditAnywhere, Category = "Time") float Hours = 17.4f;
	UPROPERTY(VisibleAnywhere, Category = "Time") int32 Day = 1;
	bool bRunning = false;

	void SetHours(float H);
	/** 다음 날 아침(또는 지정 시각)까지 시간을 건너뜀 */
	void SkipTo(float TargetHours);
	FString ClockString() const;

	/** 0 = 밤, 1 = 낮 */
	float GetDayFactor() const;
	/** 태양 고도 sin 값 (-1..1) */
	float GetSunHeight() const { return SunHeight; }

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;

private:
	float SunHeight = 0.f;
	void ApplyTime();
};
