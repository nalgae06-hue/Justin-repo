#include "AdriftEnvironment.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Materials/MaterialInterface.h"

AAdriftEnvironment::AAdriftEnvironment()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	// 태양: 대기 산란의 광원. 부드러운 그림자를 위해 광원 각도를 약간 키움
	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(Root);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetAtmosphereSunLight(true);
	Sun->SetAtmosphereSunLightIndex(0);
	Sun->SetIntensity(10.f);
	Sun->LightSourceAngle = 0.8f;
	Sun->SetLightColor(FLinearColor(1.f, 0.96f, 0.9f));
	Sun->bUseTemperature = true;
	Sun->Temperature = 5900.f;
	Sun->SetCastShadows(true);

	// 달: 차갑고 약한 빛
	Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moon"));
	Moon->SetupAttachment(Root);
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->SetAtmosphereSunLight(true);
	Moon->SetAtmosphereSunLightIndex(1);
	Moon->SetIntensity(0.25f);
	Moon->SetLightColor(FLinearColor(0.55f, 0.65f, 1.f));
	Moon->SetCastShadows(true);

	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(Root);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(Root);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;
	SkyLight->SetIntensity(1.f);
	SkyLight->bLowerHemisphereIsBlack = false;

	Clouds = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("Clouds"));
	Clouds->SetupAttachment(Root);
	Clouds->SetLayerBottomAltitude(2.5f);
	Clouds->SetLayerHeight(5.f);

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(Root);
	Fog->SetFogDensity(0.012f);
	Fog->SetFogHeightFalloff(0.12f);
	Fog->SetVolumetricFog(true);
	Fog->SetVolumetricFogScatteringDistribution(0.75f);
	Fog->SetVolumetricFogExtinctionScale(0.6f);

	// 영화 같은 톤: 블룸·노출·색보정
	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcess"));
	PostProcess->SetupAttachment(Root);
	PostProcess->bUnbound = true;
	FPostProcessSettings& P = PostProcess->Settings;
	P.bOverride_BloomIntensity = true;            P.BloomIntensity = 0.6f;
	P.bOverride_AutoExposureMinBrightness = true; P.AutoExposureMinBrightness = 1.0f;  // 동굴·밤은 눈이 다 적응하지 못해 어둡다 (횃불이 필요)
	P.bOverride_AutoExposureMaxBrightness = true; P.AutoExposureMaxBrightness = 14.f;
	P.bOverride_AutoExposureSpeedUp = true;       P.AutoExposureSpeedUp = 1.5f;
	P.bOverride_AutoExposureSpeedDown = true;     P.AutoExposureSpeedDown = 0.8f;
	P.bOverride_ColorSaturation = true;           P.ColorSaturation = FVector4(1.05f, 1.03f, 0.98f, 1.f);
	P.bOverride_ColorContrast = true;             P.ColorContrast = FVector4(1.06f, 1.06f, 1.06f, 1.f);
	P.bOverride_SceneFringeIntensity = true;      P.SceneFringeIntensity = 0.25f;
	P.bOverride_AmbientOcclusionIntensity = true; P.AmbientOcclusionIntensity = 0.6f;
	P.bOverride_DynamicGlobalIlluminationMethod = true; P.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::Lumen;
	P.bOverride_ReflectionMethod = true;          P.ReflectionMethod = EReflectionMethod::Lumen;
}

void AAdriftEnvironment::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	// 엔진에 포함된 기본 볼류메트릭 구름 머티리얼
	if (!Clouds->GetMaterial())
	{
		if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst")))
		{
			Clouds->SetMaterial(M);
		}
	}
	ApplyTime();
}

void AAdriftEnvironment::SetHours(float H)
{
	Hours = FMath::Fmod(H + 24.f, 24.f);
	ApplyTime();
}

void AAdriftEnvironment::SkipTo(float TargetHours)
{
	if (TargetHours <= Hours) ++Day;
	SetHours(TargetHours);
}

FString AAdriftEnvironment::ClockString() const
{
	const int32 H = FMath::FloorToInt(Hours) % 24;
	const int32 M = FMath::FloorToInt(FMath::Frac(Hours) * 60.f);
	return FString::Printf(TEXT("%02d:%02d"), H, M);
}

float AAdriftEnvironment::GetDayFactor() const
{
	return FMath::SmoothStep(-0.12f, 0.2f, SunHeight);
}

void AAdriftEnvironment::ApplyTime()
{
	// 6시 일출(동쪽 +X), 12시 남중, 18시 일몰
	const float A = (Hours - 6.f) / 12.f * PI;
	const FVector SunDir = FVector(FMath::Cos(A), 0.32f, FMath::Sin(A) * 0.95f).GetSafeNormal(); // 태양이 있는 방향
	SunHeight = (float)SunDir.Z;
	Sun->SetWorldRotation((-SunDir).Rotation());   // 빛은 태양 → 지면 방향
	FVector MoonDir = -SunDir; MoonDir.Y = 0.25f; MoonDir.Normalize();
	Moon->SetWorldRotation((-MoonDir).Rotation());

	const float Day01 = GetDayFactor();
	Sun->SetVisibility(SunHeight > -0.08f);
	Moon->SetVisibility(MoonDir.Z > -0.05f);
	Moon->SetIntensity(0.25f * FMath::SmoothStep(-0.05f, 0.2f, (float)MoonDir.Z));
	// 낮은 태양일수록 색온도가 낮아짐 (노을)
	Sun->Temperature = FMath::Lerp(2600.f, 5900.f, FMath::SmoothStep(0.f, 0.45f, SunHeight));
	Sun->MarkRenderStateDirty();
	Fog->SetFogDensity(FMath::Lerp(0.02f, 0.01f, Day01));
}

void AAdriftEnvironment::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bRunning) return;
	Hours += DeltaSeconds / FMath::Max(SecondsPerGameHour, 0.01f);
	if (Hours >= 24.f) { Hours -= 24.f; ++Day; }
	ApplyTime();
}
