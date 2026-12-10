// 에디터에서 한 번 실행: 실사풍 에셋과 섬 레벨을 생성하고 프로젝트 설정에 연결
// 파이썬:  unreal.AdriftWorldBuilder.build_all(True)
#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "AdriftWorldBuilder.generated.h"

UCLASS()
class UAdriftWorldBuilder : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** 텍스처 → 머티리얼 → 메시 → (선택) 섬 레벨. 설정(DefaultGame.ini / DefaultEngine.ini) 자동 갱신 */
	UFUNCTION(BlueprintCallable, Category = "ADRIFT")
	static bool BuildAll(bool bBuildLevel);
};
