// 화면 UI: 타이틀, 컷신(레터박스·자막), 생존 바, 목표, 시계, 핫바, 제작/건축 패널, 사망·일시정지
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "AdriftHUD.generated.h"

class AAdriftCharacter;
class AAdriftGameMode;

UCLASS()
class ADRIFT_API AAdriftHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	float S = 1.f; // 해상도 배율 (1080p 기준)

	/** 캔버스용 런타임 폰트 (엔진 기본 Roboto + 한글 대체 폰트). Canvas 는 FontObject 가 있어야 글자를 그린다 */
	UPROPERTY(Transient) TObjectPtr<class UFont> UiFont;
	FSlateFontInfo MakeFont(float Size, FName Style) const;

	void Text(const FString& Str, float X, float Y, float Size, const FLinearColor& Color, bool bCenter = false, bool bShadow = true, const FName Style = TEXT("Regular"));
	float TextWidth(const FString& Str, float Size, const FName Style = TEXT("Regular")) const;
	void Rect(float X, float Y, float W, float H, const FLinearColor& Color);

	void DrawTitle(AAdriftGameMode* GM);
	void DrawCutscene(AAdriftGameMode* GM);
	void DrawPlaying(AAdriftGameMode* GM, AAdriftCharacter* C);
	void DrawBars(AAdriftCharacter* C);
	void DrawHotbar(AAdriftCharacter* C);
	void DrawCraftPanel(AAdriftCharacter* C);
	void DrawBuildPanel(AAdriftCharacter* C);
	void DrawDeath(AAdriftGameMode* GM);
};
