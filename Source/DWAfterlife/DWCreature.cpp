#include "DWCreature.h"
#include "DWFigure.h"
#include "DWWorld.h"

using namespace dwa;

// Animation numbers shared by every species in the original game.
enum { Idle = 0, Weary = 1, Walk = 2, WearyWalk = 3, Run = 4, Sleep = 9, Happy = 11, FightIdle = 33, HurtIdle = 34, FightWalk = 35, FightRun = 36, Block = 37, HitLight = 40, HitHard = 41, Fall = 43, GetUp = 44 };

ADWCreature::ADWCreature()
{
	Figure = CreateDefaultSubobject<UDWFigure>("Figure");
	RootComponent = Figure;
}
float ADWCreature::TopHeight() const { return Figure->Height(); }

void ADWCreature::Attack(int32 Anim, FVector Towards)
{
	const FVector D = Towards - GetActorLocation();
	if (!D.IsNearlyZero()) Yaw = D.Rotation().Yaw - 90;
	Figure->Act(Anim, 1.25f);
}
void ADWCreature::Flinch(bool bHard) { White = .55f; if (!bLying && !Figure->Acting()) Figure->Act(bHard ? HitHard : HitLight, 1.5f); }
void ADWCreature::Cheer() { if (!bLying) Figure->Act(Happy); }

void ADWCreature::Fade(float Dt, FLinearColor Light)
{
	if (Dying <= 0) Figure->Act(Fall, 1, true);
	Dying += Dt;
	const float Gone = FMath::Clamp((Dying - 1.5f) / .7f, 0.f, 1.f);
	Figure->Tint = Light; Figure->Flash = FLinearColor(.25f, .5f, 1) * Gone;
	SetActorScale3D(FVector(1 - Gone * .9f, 1 - Gone * .9f, 1 + Gone * 1.2f));
}

void ADWCreature::Sync(const Creature& C, const ADWWorld& World, float Dt)
{
	if (C.FormIdx != ShownForm)
	{
		Figure->Show(C.F().Model);
		if (ShownForm >= 0) White = 2.5f;
		ShownForm = C.FormIdx; bLying = false;
	}
	Figure->Wear(C.Worn[int(Slot::Hands)]);

	const FVector Was = GetActorLocation(), Want = World.Ground(C.Pos);
	const FVector Now = bPlaced && FVector::Dist(Was, Want) < 400 ? FMath::VInterpTo(Was, Want, Dt, 12) : Want;
	const float Moved = bPlaced && Dt > 0 ? FVector::Dist2D(Was, Now) / Dt : 0;
	Speed = FMath::FInterpTo(Speed, Moved, Dt, 12);
	const float Face = FMath::RadiansToDegrees(C.Facing) - 90;
	if (!bPlaced) Yaw = Face; else if (!Figure->Acting() && !bLying) Yaw += FMath::FindDeltaAngleDegrees(Yaw, Face) * FMath::Min(1.f, Dt * 10);
	SetActorLocationAndRotation(Now, FRotator(0, Yaw, 0));
	bPlaced = true;

	White = FMath::Max(0.f, White - Dt * 2.4f);
	Figure->Tint = World.LightAt(Now); Figure->Flash = FLinearColor(.75f, .9f, 1) * White;

	const bool bDown = C.Now == Doing::Downed, bSleeps = C.Now == Doing::Rest;
	if (bDown || bSleeps) { if (!bLying && !Figure->Acting()) { bLying = true; Figure->Act(bDown ? Fall : Sleep, 1, true); } return; }
	if (bLying) { bLying = false; Figure->Release(); Figure->Act(GetUp); }
	const bool bFight = C.Target >= 0 && (C.Now == Doing::Hunt || C.Now == Doing::Guard), bWeak = C.Hp < C.Base[Stat::HP] * .3f || C.Tired > .85f;
	if (C.Now == Doing::Defend && Speed < 20) { Figure->Loop(Block, 0); return; }
	if (Speed < 14) { Figure->Loop(bFight ? (bWeak ? HurtIdle : FightIdle) : bWeak ? Weary : Idle); return; }
	const DWDisc::FModel* M = Figure->Model();
	auto Drift = [M](int32 Id) { const DWDisc::FAnim* A = M ? M->Anims.Find(Id) : nullptr; return A ? A->Drift * 100 / DWDisc::UnitsPerMetre : 0.f; };
	const int32 Slow = bFight ? FightWalk : bWeak ? WearyWalk : Walk, Fast = bFight ? FightRun : Run;
	const int32 Use = Speed > FMath::Max(150.f, Drift(Slow) * 1.5f) ? Fast : Slow;
	const float D = Drift(Use);
	Figure->Loop(Use, D > 10 ? FMath::Clamp(Speed / D, .6f, 2.f) : 1);
}
