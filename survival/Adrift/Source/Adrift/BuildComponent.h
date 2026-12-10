// 건축 모드: 미리보기, 격자 스냅(바닥끼리 이어붙이기, 바닥 모서리에 벽, 벽 위에 지붕), 설치, 철거
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AdriftTypes.h"
#include "BuildComponent.generated.h"

class ABuildPiece;
class AAdriftCharacter;

UCLASS(ClassGroup = (Adrift), meta = (BlueprintSpawnableComponent))
class ADRIFT_API UBuildComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBuildComponent();

	UPROPERTY(EditAnywhere, Category = "Build") float Reach = 650.f;

	bool IsActive() const { return bBuilding; }
	EBuildPiece GetSelected() const { return Selected; }
	bool IsPlacementValid() const { return bValid; }
	const FString& GetReason() const { return Reason; }

	void Toggle();
	void Cycle(int32 Dir);
	void Select(EBuildPiece Piece);
	void RotatePiece();
	bool TryPlace();
	bool TryDemolish();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UPROPERTY() TObjectPtr<ABuildPiece> Preview;

	bool bBuilding = false;
	EBuildPiece Selected = EBuildPiece::Foundation;
	int32 RotSteps = 0;
	bool bValid = false;
	FString Reason;
	FTransform Target;

	AAdriftCharacter* Owner() const;
	void RefreshPreview();
	bool ComputePlacement(FTransform& Out, FString& Why) const;
	ABuildPiece* FindNearest(const FVector& P, TFunctionRef<bool(const ABuildPiece*)> Filter, float Radius) const;
	bool Occupied(const FVector& P, TFunctionRef<bool(const ABuildPiece*)> Filter, float Radius) const;
	bool GroundZ(const FVector& XY, float& OutZ) const;
};
