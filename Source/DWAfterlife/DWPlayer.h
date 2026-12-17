#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "Sim/Sim.h"
#include "DWPlayer.generated.h"

class ADWWorld;
class UDWFigure;

UCLASS()
class ADWGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	ADWGameMode();
	virtual void StartPlay() override;
};

/** The tamer: walks around and gives orders. */
UCLASS()
class ADWPlayer : public APawn
{
	GENERATED_BODY()
public:
	ADWPlayer();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void CalcCamera(float Dt, FMinimalViewInfo& Out) override;

	int32 Target = -1;
	int32 Food = 4, Gifts = 5, Chips = 2;
	dwa::Order LastOrder = dwa::Order::Free;
	bool bRecruitSelected = false;
	float SinceOrder = 99, HelpFor = 45;        // seconds; the HUD shows orders and keys only while they matter
	bool InFight() const;

	// Training: press on the beat as the marker crosses the centre.
	static constexpr int32 Beats = 5;
	bool bTraining = false;
	dwa::Stat Trained = dwa::Stat::Attack;
	int32 Beat = 0;
	float Marker = 0, ErrorSum = 0, ResultAge = 99, Gain = 0;
	dwa::Grade LastGrade = dwa::Grade::Miss;
	float BeatErrors[Beats] = {};

	static dwa::Stat StatOf(int32 Station);
	dwa::Creature* Commanded() const;
	void StartTraining();
	void Strike();
	void Give(dwa::Order O);
	void CycleTarget();
	void GiveGift();

private:
	UPROPERTY() TObjectPtr<UDWFigure> Figure;
	UPROPERTY() TObjectPtr<ADWWorld> Field;
	float Yaw = 0;
	int32 LastMap = -1;
	bool bDoorsOpen = false;            // ways out only work once you have stepped off the one you came in by
	FVector2D Focus = FVector2D::ZeroVector;   // centre of the view, in pixels of the painted picture
	TArray<int32> Tour;
	void Demo(float Dt);
	float DemoTime = -1;
	int32 DemoStep = 0;
};
