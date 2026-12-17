#pragma once
#include "CoreMinimal.h"
#include "DWDisc.h"
#include "ProceduralMeshComponent.h"
#include "DWFigure.generated.h"

/** Shows one original model, plays its original animations and wears visible gear. */
UCLASS()
class UDWFigure : public UProceduralMeshComponent
{
	GENERATED_BODY()
public:
	UDWFigure(const FObjectInitializer& Init);
	virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Function) override;

	void Show(int32 ModelId);
	void Dress(UTexture2D* Over);                                          // another picture for the same body
	void Wear(int32 HandGear);                                             // -1 for nothing
	void Loop(int32 Anim, float Rate = 1);                                 // ignored while an action plays
	void Act(int32 Anim, float Rate = 1, bool bHold = false);              // bHold: stay on the last frame
	void Release() { bActing = bHolding = false; }
	bool Acting() const { return bActing && !bHolding; }
	float Height() const;                                                  // cm
	const DWDisc::FModel* Model() const { return M; }
	FVector Mouth() const;                                                 // where beams come from, in the world
	FLinearColor Tint = FLinearColor::White, Flash = FLinearColor::Black;

private:
	struct FPart { int32 Bone; TArray<DWDisc::FCorner> V; };
	const DWDisc::FModel* M = nullptr;
	int32 ShownId = -1, Gear = -1, Anim = -1, LoopAnim = 0;
	float At = 0, Rate = 1, LoopRate = 1, Blend = 1;
	bool bActing = false, bHolding = false;
	TArray<DWDisc::FJoint> Now, Before;
	TArray<FPart> Parts;
	TArray<FVector> Points, Normals;
	UPROPERTY() TObjectPtr<UTexture2D> Dressing;
	UPROPERTY() TObjectPtr<UMaterialInterface> Base;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Skin;
	void Start(int32 Id, float InRate);
	void Pose();
	void Build();
};
