#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DWDisc.h"
#include "Sim/Sim.h"
#include "DWWorld.generated.h"

class ADWCreature;
class UProceduralMeshComponent;

struct FDWMessage { FString Text; FLinearColor Colour; float Age = 0; };
struct FDWNumber { FVector At; int32 Value; FLinearColor Colour; float Age = 0; bool bBig = false; };
struct FDWPop { FVector At; int32 Icon; FString Text; float Age = 0; };        // something picked up
struct FDWSpark { FVector At, Vel; float Size, Life, Full; FLinearColor Colour; bool bSquare; float Pull; };
struct FDWShot { TWeakObjectPtr<ADWCreature> To; FVector At; int32 Element; TFunction<void()> Land; float Age = 0; };
struct FDWLater { float In; TFunction<void()> Do; };
struct FDWPieceView { int32 Index; float Timer = 0; int32 Frame = 0; };

/** Runs the simulation and shows the original scenery around it. */
UCLASS()
class ADWWorld : public AActor
{
	GENERATED_BODY()
public:
	ADWWorld();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;

	FVector Ground(dwa::Vec P) const { return FVector(P.X, P.Y, 0) * 100; }
	FLinearColor Light() const { return Shade; }
	FLinearColor LightAt(FVector At) const;                     // the hour, and how light the painting is around that spot
	ADWCreature* View(int32 Id) const;
	void Say(const FString& Text, FLinearColor Colour);
	static ADWWorld* Get(const UObject* Context);
	static FLinearColor Hex(uint32 C) { return FLinearColor(FColor(C >> 16, C >> 8, C)); }

	bool Travel(int32 MapId, int32 Entrance);                   // at once; false when that map is not on the disc
	void TravelSoon(int32 MapId, int32 Entrance);               // fades out first
	int32 Mark(dwa::Vec P) const;                               // what the original map marks on this square
	int32 Station() const;                                      // 0 at the door of the training building, otherwise -1
	FVector TrainingPlace() const;
	float Clock() const;                                        // 0..24
	bool bTravelling() const { return FadeTo > 0 || Fade > .6f; }

	dwa::World Sim;
	DWDisc::FMap Map;
	TArray<FDWMessage> Messages;
	TArray<FDWNumber> Numbers;
	TArray<FDWPop> Pops;
	float SinceArrival = 0;
	static int32 FruitKind(int32 Plant);
	TArray<FVector> Ways;               // the middle of every way out
	float Fade = 1, FadeTo = 0;
	bool bPaused = false, bReady = false;
	int32 OnlyShow = -1;                // in close-ups: this Digimon alone, or -2 for none
	UPROPERTY() TObjectPtr<UTexture2D> Icons;

private:
	UPROPERTY() TMap<int32, TObjectPtr<ADWCreature>> Views;
	UPROPERTY() TArray<TObjectPtr<ADWCreature>> Ghosts;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Backdrop;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Blots;
	UPROPERTY() TArray<TObjectPtr<class UDWFigure>> Crops;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Glitter;
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> PieceViews;
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> Scenes;
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> Sheets;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Papers;        // everything that fades between times of day
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Scene;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> FrontSkin;
	UPROPERTY() TObjectPtr<UTexture2D> Front;
	UPROPERTY() TObjectPtr<class UDirectionalLightComponent> Sun;
	UPROPERTY() TObjectPtr<UMaterialInterface> BackdropBase;
	UPROPERTY() TObjectPtr<UMaterialInterface> PieceBase;
	UPROPERTY() TObjectPtr<UMaterialInterface> BlotBase;
	UPROPERTY() TObjectPtr<UMaterialInterface> SparkBase;
	TArray<FDWPieceView> PieceInfo;
	TArray<FDWSpark> Sparks;
	TArray<FDWShot> Shots;
	TArray<FDWLater> Plans;
	FLinearColor Shade = FLinearColor::White;
	float Carry = 0, Mix = 0;
	int32 Hour = 0, NextMap = -1, NextDoor = 0;

	void BuildScenery();
	void DrawPiece(int32 I, bool bNew);
	void SetHour(int32 H, bool bNow);
	void Later(float In, TFunction<void()> Do) { Plans.Add({ In, MoveTemp(Do) }); }
	void Burst(FVector At, int32 Count, FLinearColor Colour, float Speed, float Size, bool bSquare = false);
	void Rise(FVector At, float Height, int32 Count);
	void Hit(const dwa::Happening& H);
	void ReadLog();
	void DrawSparks(float Dt);
	void DrawFruit();
	void DrawBlots();
};
