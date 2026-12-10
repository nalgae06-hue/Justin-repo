// 건축물: 바닥 · 벽 · 출입구 · 지붕 · 모닥불 · 잠자리
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AdriftTypes.h"
#include "AdriftInteractable.h"
#include "BuildPiece.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class UNiagaraComponent;
class UAudioComponent;

UCLASS()
class ADRIFT_API ABuildPiece : public AActor, public IAdriftInteractable
{
	GENERATED_BODY()

public:
	ABuildPiece();

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> FireLight;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UNiagaraComponent> FireFX;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UAudioComponent> FireSound;

	UPROPERTY(VisibleAnywhere, Category = "Build") EBuildPiece Piece = EBuildPiece::Foundation;

	/** 모양을 만든다. bPreview 면 충돌 없이 반투명 미리보기 */
	void Build(EBuildPiece InPiece, bool bInPreview);
	/** 미리보기 색 (설치 가능 = 초록, 불가 = 빨강) */
	void SetPreviewValid(bool bValid);

	bool IsPreview() const { return bPreview; }
	bool IsLit() const { return bLit; }
	bool WasEverLit() const { return bEverLit; }
	void RestoreLit(bool bOn, bool bEver) { bEverLit = bEver; if (bOn) SetLit(true); }

	/** 바닥 위 기준 높이 (바닥 윗면) */
	static float FoundationTop() { return AdriftDB::FoundationThickness; }

	// 모닥불: E 로 불 켜기/끄기, 잠자리: E 로 잠자기
	virtual FText GetInteractPrompt(const AAdriftCharacter* By) const override;
	virtual bool CanInteract(const AAdriftCharacter* By) const override;
	virtual void Interact(AAdriftCharacter* By) override;

	virtual void Tick(float DeltaSeconds) override;

	/** 빗물 받이에 고인 물 양 */
	float CollectedWater() const;

private:
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	bool bPreview = false;
	bool bLit = false;
	bool bEverLit = false;
	float FlickerT = 0.f;
	float LightBase = 900.f;   // 모닥불 900, 횃불대 450
	float LightZ = 60.f;
	double CollectSince = 0.0; // 빗물 받이: 마지막으로 비운 시각

	UStaticMeshComponent* AddPart(UStaticMesh* Mesh, const FVector& Loc, const FVector& SizeCm, const FRotator& Rot, UMaterialInterface* Mat);
	void SetLit(bool bOn);
};
