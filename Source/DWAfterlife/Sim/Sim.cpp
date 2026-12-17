#include "Sim/Sim.h"
#include <algorithm>
#include <cmath>

namespace dwa
{
static constexpr uint8_t HandsBit = 1, JawBit = 2, TailBit = 4;

static const Form Forms[FormCount] = {
	{ "Dotling",  0, Type::Data,    JawBit,                     .5f, { "Nip", Part::Jaw, 8, 0, 1.5f },          { "Spark", Part::Beam, 14, 15, 8 } },
	{ "Emberkin", 1, Type::Vaccine, HandsBit | JawBit | TailBit, .9f, { "Jab", Part::Fist, 12, 0, 2 },           { "Cinder Shot", Part::Beam, 24, 25, 12 } },
	{ "Rendclaw", 2, Type::Virus,   HandsBit | JawBit | TailBit, 1.5f, { "Rake", Part::Claw, 17, 0, 2.6f },       { "Tearing Rush", Part::Claw, 36, 35, 4 } },
	{ "Swiftail", 2, Type::Data,    JawBit | TailBit,            1.2f, { "Tail Flick", Part::Tail, 14, 0, 2.6f }, { "Static Lance", Part::Beam, 32, 30, 14 } },
	{ "Bulwark",  2, Type::Vaccine, HandsBit | JawBit,           1.7f, { "Hammer Fist", Part::Fist, 16, 0, 2.8f },{ "Quake Punch", Part::Fist, 34, 35, 5 } },
	{ "Husk",     2, Type::Virus,   JawBit,                      1.f, { "Gnaw", Part::Jaw, 11, 0, 2 },           { "Rot Breath", Part::Beam, 20, 25, 8 } },
};
static const Gear Gears[GearCount] = {
	{ "Iron Gauntlets", Slot::Hands, Part::Fist, 18, -4 },
	{ "Claw Blades",    Slot::Hands, Part::Claw, 18, 0 },
	{ "Steel Fangs",    Slot::Jaw,   Part::Jaw,  14, 0 },
	{ "Tail Mace",      Slot::Tail,  Part::Tail, 20, -6 },
};
const Form& GetForm(int Id) { return Forms[Id]; }
const Gear& GetGear(int Id) { return Gears[Id]; }

static float Clamp01(float V) { return std::min(1.f, std::max(0.f, V)); }
float Distance(Vec A, Vec B) { return std::hypot(A.X - B.X, A.Y - B.Y); }

float TypeBonus(Type A, Type B)
{
	if (A == B) return 1;
	const bool Wins = (A == Type::Vaccine && B == Type::Virus) || (A == Type::Virus && B == Type::Data) || (A == Type::Data && B == Type::Vaccine);
	return Wins ? 1.3f : .8f;
}
float KeptShare(int Level) { return std::min(.5f, .10f + .005f * Level); }
Grade GradeTiming(float E)
{
	E = std::fabs(E);
	return E < .06f ? Grade::Perfect : E < .16f ? Grade::Great : E < .32f ? Grade::Good : E < .55f ? Grade::Ok : Grade::Miss;
}
float GradeFactor(Grade G) { static const float F[] = { 0, .5f, 1, 1.5f, 2 }; return F[int(G)]; }

float Creature::AttackWith(const Technique& T) const
{
	float A = Base[Stat::Attack];
	for (int W : Worn) if (W >= 0 && GetGear(W).Boosts == T.Uses) A += GetGear(W).Attack;
	return A;
}
float Creature::Speed() const
{
	float S = Base[Stat::Speed];
	for (int W : Worn) if (W >= 0) S += GetGear(W).Speed;
	return (2.2f + std::sqrt(std::max(1.f, S)) * .3f) * (Old() ? .75f : 1.f);
}

int EvolutionFor(const Creature& C)
{
	const int Stage = C.F().Stage;
	if (Stage == 0) return C.Level >= 3 ? int(Emberkin) : -1;
	if (Stage != 1 || C.Level < 8) return -1;
	const Deeds& D = C.Did;
	if (D.Hardship > D.Fight + D.Forage + D.Guard) return Husk;
	if (D.Fight >= D.Forage && D.Fight >= D.Guard) return Rendclaw;
	return D.Forage >= D.Guard ? Swiftail : Bulwark;
}

Creature* World::Find(int Id)
{
	for (Creature& C : All) if (C.Id == Id && C.Alive) return &C;
	return nullptr;
}
Creature* World::Owned(Owner W)
{
	for (Creature& C : All) if (C.Who == W && C.Alive) return &C;
	return nullptr;
}
int World::WildAlive() const
{
	int N = 0;
	for (const Creature& C : All) N += C.Alive && C.Who == Owner::Wild;
	return N;
}
void World::Say(Event E, const Creature& C, std::string Text, int Other, float Amount)
{
	Log.push_back({ E, C.Id, Other, Amount, std::move(Text) });
}
Vec World::RandomSpot(Vec A, float R)
{
	const float L = Half - 2;
	return { std::min(L, std::max(-L, A.X + Rand.Range(-R, R))), std::min(L, std::max(-L, A.Y + Rand.Range(-R, R))) };
}

Creature& World::Spawn(int FormIdx, Vec At, Owner Who)
{
	Creature C;
	C.Id = NextId++; C.FormIdx = FormIdx; C.Who = Who; C.Pos = C.Home = C.Goal = At;
	const float K = 1 + .8f * C.F().Stage;
	const float B[] = { 100, 60, 18, 16, 16, 14 };
	for (int I = 0; I < int(Stat::Count); ++I) C.Base.V[I] = B[I] * K * Rand.Range(.9f, 1.1f);
	C.Level = C.F().Stage == 0 ? 1 : C.F().Stage == 1 ? 3 : 8;
	C.Hp = C.Base[Stat::HP]; C.Mp = C.Base[Stat::MP];
	C.Lifespan = Rand.Range(9, 14);
	C.Hunger = Rand.Range(.1f, .5f); C.Tired = Rand.Range(0, .4f);
	C.Aggression = Rand.Unit(); C.Territorial = Rand.Unit();
	All.push_back(C);
	return All.back();
}

void World::Start(uint32_t Seed, int WildCount)
{
	*this = World();
	Rand.S = Seed ? Seed : 1;
	for (int I = 0; I < 26; ++I) Plants.push_back({ RandomSpot({}, Half), Rand.Range(.4f, 1) });
	Creature& P = Spawn(Emberkin, { 3, 0 }, Owner::Partner);
	P.Lifespan = 15; P.Hunger = .2f;
	for (int I = 0; I < WildCount; ++I)
	{
		Creature& C = Spawn(Rand.Unit() < .4f ? Dotling : Emberkin, RandomSpot({}, Half), Owner::Wild);
		C.Age = Rand.Range(0, 6);
	}
	Log.clear();
}

// ---- growing up ----

void World::AddExp(Creature& C, float Amount)
{
	C.Exp += Amount;
	while (C.Alive && C.Exp >= 12 + C.Level * 8 && C.Level < 99)
	{
		C.Exp -= 12 + C.Level * 8;
		++C.Level;
		if (C.Who == Owner::Wild)
		{
			// Wild creatures have no gym: they grow in whatever they practise.
			const Deeds& D = C.Did;
			const float T = D.Fight + D.Forage + D.Guard + .01f;
			C.Base[Stat::Attack] += 4 * D.Fight / T;
			C.Base[Stat::Speed] += 3 * D.Forage / T; C.Base[Stat::Brains] += 3 * D.Forage / T;
			C.Base[Stat::Defence] += 3 * D.Guard / T; C.Base[Stat::HP] += 6 + 14 * D.Guard / T;
		}
		Say(Event::LevelUp, C, std::string(C.F().Name) + " reached level " + std::to_string(C.Level));
		TryEvolve(C);
	}
}
void World::TryEvolve(Creature& C)
{
	const int To = EvolutionFor(C);
	if (To < 0) return;
	const std::string Was = C.F().Name;
	C.FormIdx = To;
	for (float& V : C.Base.V) V *= To == Husk ? 1.1f : 1.35f;
	C.Hp = C.Base[Stat::HP]; C.Mp = C.Base[Stat::MP];
	for (int S = 0; S < int(Slot::Count); ++S) if (!(C.F().Slots & (1 << S))) C.Worn[S] = -1;
	Say(Event::Evolved, C, Was + " evolved into " + C.F().Name);
}
void World::Rebirth(Creature& C)
{
	const float Keep = KeptShare(C.Level);
	const float Start[] = { 100, 60, 18, 16, 16, 14 };
	for (int I = 0; I < int(Stat::Count); ++I) C.Base.V[I] = std::max(Start[I], C.Base.V[I] * Keep);
	C.FormIdx = Dotling; C.Level = 1; C.Exp = 0; C.Age = 0; C.Lives = 3; ++C.Generation;
	C.Lifespan = Rand.Range(13, 17); C.Did = {};
	C.Hunger = .4f; C.Tired = 0; C.Mood = .8f; C.Charge = 0;
	C.Hp = C.Base[Stat::HP]; C.Mp = C.Base[Stat::MP];
	C.Now = Doing::Follow; C.Told = Order::Free; C.Target = -1; C.DownFor = 0;
	for (int S = 0; S < int(Slot::Count); ++S) if (!(C.F().Slots & (1 << S))) C.Worn[S] = -1;
	Say(Event::Reborn, C, "Your partner is reborn, keeping " + std::to_string(int(Keep * 100 + .5f)) + "% of its strength");
}
void World::Die(Creature& C, bool OfAge)
{
	if (C.Who == Owner::Partner) { Rebirth(C); return; }
	C.Alive = false;
	Say(OfAge ? Event::OldAge : Event::Died, C, std::string(C.Who == Owner::Recruit ? "Your recruit " : "A wild ") + C.F().Name + (OfAge ? " died of old age" : " died"));
}

// ---- things the player does ----

bool World::GiveOrder(Creature& C, Order O, int Target)
{
	if (C.Now == Doing::Downed) return false;
	const float Will = C.Discipline * .6f + C.Mood * .3f + .25f - C.Hunger * .2f - C.Tired * .1f;
	if (Rand.Unit() > Will) { Say(Event::Ignored, C, std::string(C.F().Name) + " ignores you"); return false; }
	C.Told = O; C.Target = Target; C.OrderDelay = .6f * (1 - C.Discipline); C.Think = 0;
	Say(Event::Obeyed, C, std::string(C.F().Name) + ": understood");
	return true;
}
bool World::Gift(Creature& C)
{
	if (C.Who != Owner::Wild || !C.Alive) return false;
	C.Hunger = Clamp01(C.Hunger - .4f);
	C.Friendship = std::min(1.f, C.Friendship + .35f * (1.1f - .5f * C.Aggression));
	if (C.Target == 0) C.Target = -1;
	if (C.Friendship < 1 || Recruit()) return false;
	C.Who = Owner::Recruit; C.Told = Order::Free; C.Target = -1; C.Now = Doing::Follow;
	Say(Event::Recruited, C, std::string(C.F().Name) + " joins you, with about " + std::to_string(std::max(0, int(C.Lifespan - C.Age))) + " days left");
	return true;
}
void World::Release(Creature& C) { if (C.Who == Owner::Recruit) { C.Who = Owner::Wild; C.Home = C.Pos; C.Friendship = .6f; } }
void World::Feed(Creature& C) { C.Mood = Clamp01(C.Mood + (C.Hunger > .3f ? .1f : -.05f)); C.Hunger = Clamp01(C.Hunger - .5f); }
bool World::Revive(Creature& C)
{
	if (C.Now != Doing::Downed) return false;
	C.Now = Doing::Follow; C.Hp = C.Base[Stat::HP] * .4f; C.DownFor = 0;
	return true;
}
bool World::Equip(Creature& C, int G)
{
	const int S = int(GetGear(G).Where);
	if (!(C.F().Slots & (1 << S))) return false;
	C.Worn[S] = C.Worn[S] == G ? -1 : G;
	return true;
}
float World::Train(Creature& C, Stat S, Grade G)
{
	const float Gain = (S == Stat::HP || S == Stat::MP ? 12.f : 3.f) * GradeFactor(G);
	C.Base[S] += Gain;
	C.Tired = Clamp01(C.Tired + .08f); C.Hunger = Clamp01(C.Hunger + .04f);
	C.Mood = Clamp01(C.Mood + (G == Grade::Perfect ? .04f : G == Grade::Miss ? -.04f : 0));
	C.Discipline = Clamp01(C.Discipline + .01f);
	return Gain;
}

// ---- living ----

Creature* World::NearestFoe(const Creature& C, float R, bool PreyOnly)
{
	Creature* Best = nullptr;
	for (Creature& O : All)
	{
		if (&O == &C || !O.Alive || O.Now == Doing::Downed) continue;
		if (C.Who == Owner::Wild && O.Who == Owner::Wild && O.FormIdx == C.FormIdx) continue;
		if (C.Who != Owner::Wild && O.Who != Owner::Wild) continue;
		if (O.Who != Owner::Wild && C.Friendship > .3f) continue;
		if (PreyOnly && O.Base[Stat::HP] + O.Base[Stat::Attack] * 4 > (C.Base[Stat::HP] + C.Base[Stat::Attack] * 4) * 1.1f) continue;
		const float D = Distance(C.Pos, O.Pos);
		if (D < R) { R = D; Best = &O; }
	}
	return Best;
}

void World::Decide(Creature& C)
{
	if (C.Who != Owner::Wild)
	{
		C.Now = Doing::Follow;
		Creature* T = Find(C.Target);
		if (C.Told == Order::Defend) C.Now = Doing::Defend;
		else if (C.Told == Order::KeepAway) C.Now = Doing::Flee;
		else if (C.Told != Order::Free && T && T->Who == Owner::Wild) C.Now = Doing::Hunt;
		else if (C.Told != Order::Free) { C.Told = Order::Free; C.Target = -1; }
		if (C.Told == Order::Free)
			for (Creature& O : All)   // left to itself, it answers whoever attacks the party
				if (O.Alive && O.Who == Owner::Wild && (O.Now == Doing::Hunt || O.Now == Doing::Guard) && Distance(O.Pos, C.Pos) < 9)
				{
					const Creature* V = Find(O.Target);
					if (V && V->Who != Owner::Wild) { C.Target = O.Id; C.Now = Doing::Hunt; break; }
				}
		return;
	}
	Creature* Threat = Find(C.Target);
	const float Health = C.Hp / C.Base[Stat::HP];
	if (C.SinceHurt < 4 && Threat)
	{
		C.Now = Health < .35f - .2f * C.Aggression ? Doing::Flee : Doing::Guard;
		return;
	}
	C.Target = -1;
	if (C.Hunger < .6f && (C.Tired > .85f || Health < .4f)) { C.Now = Doing::Rest; return; }
	if (C.Territorial > .6f && C.F().Stage > 0)
		for (Creature& O : All)
			if (O.Alive && &O != &C && O.Now != Doing::Downed && O.Friendship < .3f && C.Friendship < .3f && O.FormIdx != C.FormIdx && O.F().Stage > 0
				&& Distance(O.Pos, C.Home) < 7 && Distance(C.Pos, C.Home) < 14)
			{
				C.Target = O.Id; C.Now = Doing::Guard; return;
			}
	if (C.Hunger > .45f)
	{
		if (C.Aggression > .55f && C.F().Stage > 0 && C.Hunger < .8f && Health > .5f)
			if (Creature* Prey = NearestFoe(C, 18, true)) { C.Target = Prey->Id; C.Now = Doing::Hunt; return; }
		C.Now = Doing::Forage;
		return;
	}
	C.Now = Doing::Wander;
	if (Distance(C.Pos, C.Goal) < 1.5f) C.Goal = RandomSpot(C.Territorial > .6f ? C.Home : C.Pos, 14);
}

bool World::MoveTo(Creature& C, Vec To, float Dt, float Stop, float Pace)
{
	const float D = Distance(C.Pos, To);
	if (D <= Stop + .02f) return true;   // the margin absorbs rounding, or it never quite arrives
	const float M = std::min(D - Stop, C.Speed() * Pace * Dt) / D;
	C.Facing = std::atan2(To.Y - C.Pos.Y, To.X - C.Pos.X);
	C.Pos.X = std::min(Half, std::max(-Half, C.Pos.X + (To.X - C.Pos.X) * M));
	C.Pos.Y = std::min(Half, std::max(-Half, C.Pos.Y + (To.Y - C.Pos.Y) * M));
	return false;
}

void World::Hurt(Creature& A, Creature& B, const Technique& T)
{
	float Dmg = T.Power * A.AttackWith(T) / std::max(5.f, B.Base[Stat::Defence]) * TypeBonus(A.F().Kind, B.F().Kind) * Rand.Range(.85f, 1.15f);
	if (B.Now == Doing::Defend) Dmg *= .4f;
	B.Hp -= Dmg; B.SinceHurt = 0; A.Charge = Clamp01(A.Charge + .06f); B.Charge = Clamp01(B.Charge + .05f);
	if (B.Who == Owner::Wild) { B.Target = A.Id; B.Think = std::min(B.Think, .2f); if (A.Who != Owner::Wild) B.Friendship = std::max(-1.f, B.Friendship - .2f); }
	(A.Now == Doing::Guard ? A.Did.Guard : A.Did.Fight) += .4f;
	Say(Event::Hit, B, "", A.Id, Dmg);
	if (B.Hp > 0) return;
	B.Hp = 0;
	// Beating something far weaker teaches little.
	const float Worth = (10 + B.Level * 4.f) * std::min(1.5f, std::max(.1f, float(B.Level) / A.Level));
	(A.Now == Doing::Guard ? A.Did.Guard : A.Did.Fight) += 2;
	++A.Wins; A.Target = -1; A.Told = Order::Free;
	if (A.Who == Owner::Wild) A.Hunger = Clamp01(A.Hunger - .7f);
	if (B.Who != Owner::Wild) { B.Now = Doing::Downed; B.DownFor = 0; Say(Event::Downed, B, std::string(B.F().Name) + " is down!"); }
	else if (A.Who == Owner::Wild && (A.Now == Doing::Guard || Rand.Unit() < .6f))
	{
		// Most wild fights end with the loser driven off, not killed.
		B.Hp = B.Base[Stat::HP] * .15f; B.Did.Hardship += 2.5f; B.Home = RandomSpot(B.Pos, 40); B.Goal = B.Home; B.Target = A.Id; B.Now = Doing::Flee; B.Think = 3;
	}
	else Die(B, false);
	AddExp(A, Worth);
}

void World::Fight(Creature& C, Creature& T, float Dt)
{
	const bool Special = C.Mp >= C.F().Special.Cost && (C.Who == Owner::Wild ? C.Charge > .7f : C.Told == Order::Technique);
	const Technique& Use = Special ? C.F().Special : C.F().Basic;
	const float Reach = Use.Reach + (C.F().Scale + T.F().Scale) * .4f;
	if (!MoveTo(C, T.Pos, Dt, Reach, 1.35f) || C.Cooldown > 0) return;
	C.Facing = std::atan2(T.Pos.Y - C.Pos.Y, T.Pos.X - C.Pos.X);
	C.Cooldown = Special ? 2.4f : 1.5f;
	if (Special) { C.Mp -= Use.Cost; C.Charge = 0; if (C.Told == Order::Technique) C.Told = Order::Attack; }
	Hurt(C, T, Use);
}

void World::Act(Creature& C, float Dt)
{
	Creature* T = Find(C.Target);
	switch (C.Now)
	{
	case Doing::Hunt: case Doing::Guard:
		if (T && T->Now != Doing::Downed && Distance(C.Pos, T->Pos) < 28) Fight(C, *T, Dt); else { C.Target = -1; C.Think = 0; }
		break;
	case Doing::Flee:
	{
		const Vec From = T ? T->Pos : C.Pos;
		const Vec Away = C.Who == Owner::Wild ? Vec{ C.Pos.X * 2 - From.X, C.Pos.Y * 2 - From.Y } : Vec{ Player.X * 2 - From.X, Player.Y * 2 - From.Y };
		MoveTo(C, T ? Away : C.Goal, Dt, .5f, 1.3f);
		break;
	}
	case Doing::Forage:
	{
		Food* Best = nullptr; float D = 1e9f;
		for (Food& P : Plants) if (P.Amount > .3f && Distance(P.Pos, C.Pos) < D) { D = Distance(P.Pos, C.Pos); Best = &P; }
		if (Best && MoveTo(C, Best->Pos, Dt, 1.2f))
		{
			const float Bite = std::min(Best->Amount, .25f * Dt);
			Best->Amount -= Bite; C.Hunger = Clamp01(C.Hunger - Bite * 1.2f);
			C.Did.Forage += Bite * .7f; AddExp(C, Bite * 40);
			if (C.Hunger > .08f && Best->Amount > .05f && C.SinceHurt > 2) C.Think = .5f;
		}
		break;
	}
	case Doing::Rest: C.Tired = Clamp01(C.Tired - Dt / 60); if (C.Tired > .1f && C.Hunger < .7f && C.SinceHurt > 2) C.Think = .5f; break;
	case Doing::Wander: MoveTo(C, C.Goal, Dt, 1, .55f); C.Did.Forage += Dt * .0005f; if (C.Who == Owner::Wild) AddExp(C, Dt * .03f); break;
	case Doing::Follow:
	{
		const float Side = C.Who == Owner::Partner ? 1.6f : -1.6f;
		MoveTo(C, { Player.X - 1.5f, Player.Y + Side }, Dt, .6f, Distance(C.Pos, Player) > 6 ? 2.f : 1.1f);
		break;
	}
	default: break;
	}
}

void World::Live(Creature& C, float Dt)
{
	const float Days = Dt / DaySeconds;
	C.Age += Days; C.SinceHurt += Dt; C.Cooldown -= Dt; C.Think -= Dt;
	C.Hunger = Clamp01(C.Hunger + Days * 1.6f); C.Tired = Clamp01(C.Tired + Days * .9f);
	C.Mp = std::min(C.Base[Stat::MP], C.Mp + Dt * 1.2f);
	if (C.Who != Owner::Wild) { C.Mood = Clamp01(C.Mood - Days * (C.Hunger > .7f ? 1.2f : .1f)); if (C.Now == Doing::Follow) C.Tired = Clamp01(C.Tired - Days * .5f); }
	if (C.Now == Doing::Downed)
	{
		bool Danger = false;
		for (const Creature& O : All) Danger |= O.Alive && O.Who == Owner::Wild && (O.Now == Doing::Hunt || O.Now == Doing::Guard) && O.Target != -1 && Distance(O.Pos, C.Pos) < 15;
		C.DownFor += Danger ? Dt * .5f : Dt;
		if (C.DownFor < 8) return;                          // time left to use a revival item
		if (C.Who == Owner::Partner && --C.Lives > 0)
		{
			C.Now = Doing::Follow; C.Hp = C.Base[Stat::HP] * .5f; C.Mood = Clamp01(C.Mood - .2f); C.Pos = Player;
		}
		else Die(C, false);
		return;
	}
	if (C.Hunger >= 1) { C.Hp -= C.Base[Stat::HP] * Days * 1.5f; C.Did.Hardship += Days * 6; }
	else if (C.SinceHurt > 6) C.Hp = std::min(C.Base[Stat::HP], C.Hp + C.Base[Stat::HP] * Dt * (C.Now == Doing::Rest ? .03f : .008f));
	if (C.Age >= C.Lifespan) Die(C, true);
	else if (C.Hp <= 0) { C.Hp = 0; Die(C, false); }
}

void World::Step(float Dt)
{
	Time += Dt;
	for (Food& P : Plants) P.Amount = std::min(1.f, P.Amount + Dt / (DaySeconds * .45f));
	// Newcomers wander in from neighbouring regions when this one is nearly empty.
	if (WildAlive() < 7 && Rand.Unit() < Dt / (DaySeconds * .25f))
	{
		Creature& C = Spawn(Rand.Unit() < .5f ? Dotling : Emberkin, { Rand.Unit() < .5f ? -Half : Half, Rand.Range(-Half, Half) }, Owner::Wild);
		C.Age = Rand.Range(0, 3); C.Home = C.Goal = RandomSpot({}, Half * .6f);
	}
	float Supply = 0;
	for (const Food& P : Plants) Supply += P.Amount;
	Supply /= std::max<size_t>(1, Plants.size());
	const int Wild = WildAlive();
	const size_t N = All.size();   // hatchlings start living next step
	for (size_t I = 0; I < N; ++I)
	{
		if (!All[I].Alive) continue;
		Live(All[I], Dt);
		Creature& C = All[I];
		if (!C.Alive || C.Now == Doing::Downed) continue;
		if (C.OrderDelay > 0) C.OrderDelay -= Dt;
		else if (C.Think <= 0) { C.Think = Rand.Range(.6f, 1.2f); Decide(C); }
		Act(C, Dt);
		if (C.Who == Owner::Wild && C.F().Stage > 0 && C.Age > 2 && !C.Old() && C.Hunger < .5f
			&& Rand.Unit() < Dt / DaySeconds * .6f * Supply * std::max(0.f, 1 - Wild / 45.f))
		{
			const float Ag = C.Aggression, Te = C.Territorial; const Vec At = RandomSpot(C.Pos, 4);
			Creature& B = Spawn(Dotling, At, Owner::Wild);   // invalidates C
			B.Aggression = Clamp01(Ag + Rand.Range(-.25f, .25f)); B.Territorial = Clamp01(Te + Rand.Range(-.25f, .25f));
			Say(Event::Hatched, B, "An egg hatched");
		}
	}
	All.erase(std::remove_if(All.begin(), All.end(), [](const Creature& C) { return !C.Alive; }), All.end());
}
}
