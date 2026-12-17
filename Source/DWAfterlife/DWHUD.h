#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "DWHUD.generated.h"

namespace dwa { struct Creature; }

/** The tamer's device. The field stays clear, as in World 1: Digimon show their needs over their heads, and figures
 *  slide in only while they matter. Indigo panels, ice text, one orange signal colour; laid out 860 units high. */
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
	float PartnerShown = 0, RecruitShown = 0, ClockShown = 0, OrdersShown = 0;       // 0 away, 1 on screen
	void Disc(FVector2D At, float R, FLinearColor C);
	void Clear(const FString& S, float X, float Y, float Size, FLinearColor C, int32 Align = 0);      // text that reads on top of the painting
	void Strip(const dwa::Creature& C, float X, float Y, float A, bool bSelected);
	void Bubble(const dwa::Creature& C, FVector2D At, float Time);
	void Dial(float X, float Y, float A, float Clock, int32 Day);
	void Menu(const class ADWPlayer& P, const class ADWWorld& F);
	void About(const dwa::Creature& C, float X, float Y);
	bool Place(FVector At, FVector2D& Out) const;
};
