#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "DWHUD.generated.h"

namespace dwa { struct Creature; }

/** The tamer's device: indigo panels, ice text, one orange signal colour. Laid out for 1280 x 720 and scaled. */
UCLASS()
class ADWHUD : public AHUD
{
	GENERATED_BODY()
public:
	ADWHUD();
	virtual void DrawHUD() override;

private:
	UPROPERTY() TObjectPtr<UFont> Font;
	float K = 1, W = 1280;
	void Poly(TArrayView<const FVector2D> P, FLinearColor C);
	void Rect(float X, float Y, float Wi, float H, FLinearColor C);
	void Panel(float X, float Y, float Wi, float H, bool bHot = false);
	void Line(FVector2D A, FVector2D B, float T, FLinearColor C);
	float Text(const FString& S, float X, float Y, float Size, FLinearColor C, int32 Align = 0, bool bBold = true);
	void Bar(float X, float Y, float Wi, float H, float V, FLinearColor C);
	void Icon(int32 Item, float X, float Y, float S);
	void TypeMark(int32 Type, float X, float Y, float S);
	void Card(const dwa::Creature& C, float X, float Y, bool bPartner, bool bSelected);
	bool Place(FVector At, FVector2D& Out) const;
};
