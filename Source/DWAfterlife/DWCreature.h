#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Sim/Sim.h"
#include "DWCreature.generated.h"

class UDWFigure;

/** Shows one simulated creature. It holds no rules: position, state and gear come from the simulation. */
UCLASS()
class ADWCreature : public AActor
{
	GENERATED_BODY()
public:
	ADWCreature();
	void Sync(const dwa::Creature& C, const class ADWWorld& World, float Dt);
	void Attack(int32 Anim, FVector Towards);
	void Flinch(bool bHard);
	void Cheer();
	void Fade(float Dt, FLinearColor Light);       // after death: falls, then breaks up. Destroyed by the world
	float TopHeight() const;
	FVector Middle() const { return GetActorLocation() + FVector(0, 0, TopHeight() * .5f); }
	UPROPERTY() TObjectPtr<UDWFigure> Figure;
	float Dying = 0;

private:
	int32 ShownForm = -1;
	float Speed = 0, White = 0, Yaw = 0;
	bool bPlaced = false, bLying = false;
};
