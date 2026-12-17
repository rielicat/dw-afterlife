#include "Sim/Sim.h"
#include <algorithm>
#include <cmath>
#include <deque>

namespace dwa
{
static constexpr uint8_t HandsBit = 1, JawBit = 2, TailBit = 4;

std::vector<Form>& Forms()
{
	static std::vector<Form> All = {
		{ "Koromon",      0, Type::Data,    JawBit,                      .45f, { "Bubble", Part::Jaw, 8, 0, .7f },        { "Bubble", Part::Beam, 14, 15, 5 },       { Agumon, Agumon, Agumon, Agumon }, 2 },
		{ "Agumon",       1, Type::Vaccine, HandsBit | JawBit | TailBit, .7f,  { "Sonic Jab", Part::Fist, 12, 0, .6f },   { "Pepper Breath", Part::Beam, 24, 25, 8 },{ Greymon, Birdramon, Tyrannomon, Numemon }, 3 },
		{ "Greymon",      2, Type::Vaccine, HandsBit | JawBit | TailBit, 1.1f, { "Claw Swipe", Part::Claw, 17, 0, .8f },  { "Mega Flame", Part::Beam, 36, 35, 9 },   { MetalGreymon, MetalGreymon, MetalGreymon, -1 }, 5 },
		{ "Birdramon",    2, Type::Vaccine, JawBit | TailBit,            1.f,  { "Peck", Part::Jaw, 14, 0, .9f },         { "Meteor Wing", Part::Beam, 32, 30, 10 }, { Phoenixmon, Phoenixmon, Phoenixmon, -1 }, 21 },
		{ "Tyrannomon",   2, Type::Data,    HandsBit | JawBit,           1.1f, { "Heavy Jab", Part::Fist, 16, 0, .9f },   { "Blaze Blast", Part::Beam, 34, 35, 8 },  { Megadramon, MetalGreymon, Megadramon, -1 }, 8 },
		{ "Numemon",      2, Type::Virus,   JawBit,                      .8f,  { "Gnaw", Part::Jaw, 11, 0, .7f },         { "Party Time", Part::Beam, 20, 25, 7 },   { Monzaemon, Monzaemon, Monzaemon, -1 }, 11 },
		{ "MetalGreymon", 3, Type::Virus,   HandsBit | JawBit | TailBit, 1.2f, { "Claw Swipe", Part::Claw, 21, 0, 1 },    { "Giga Blast", Part::Beam, 44, 45, 11 },  { -1, -1, -1, -1 }, 12 },
		{ "Phoenixmon",   3, Type::Vaccine, JawBit | TailBit,            1.2f, { "Peck", Part::Jaw, 18, 0, 1 },           { "Crimson Flare", Part::Beam, 42, 42, 12 }, { -1, -1, -1, -1 }, 59 },
		{ "Megadramon",   3, Type::Virus,   HandsBit | JawBit | TailBit, 1.3f, { "Claw Swipe", Part::Claw, 22, 0, 1 },    { "Genocide Attack", Part::Beam, 44, 45, 11 }, { -1, -1, -1, -1 }, 54 },
		{ "Monzaemon",    3, Type::Vaccine, HandsBit | JawBit,           1.f,  { "Heavy Jab", Part::Fist, 20, 0, 1 },     { "Lovely Attack", Part::Beam, 38, 38, 9 }, { -1, -1, -1, -1 }, 14 },
	};
	return All;
}
int FindForm(int Model)
{
	for (size_t I = 0; I < Forms().size(); ++I) if (Forms()[I].Model == Model) return int(I);
	return -1;
}
static const Gear Gears[GearCount] = {
	{ "Iron Gauntlets", Slot::Hands, Part::Fist, 18, -4 },
	{ "Claw Blades",    Slot::Hands, Part::Claw, 18, 0 },
	{ "Steel Fangs",    Slot::Jaw,   Part::Jaw,  14, 0 },
	{ "Tail Mace",      Slot::Tail,  Part::Tail, 20, -6 },
};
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
	static const int Needs[] = { 3, 8, 20 };
	const Form& F = C.F();
	if (F.Stage > 2 || C.Level < Needs[F.Stage]) return -1;
	const Deeds& D = C.Did;
	if (D.Hardship > D.Fight + D.Forage + D.Guard && F.Next[3] >= 0) return F.Next[3];
	if (D.Fight >= D.Forage && D.Fight >= D.Guard) return F.Next[0];
	return D.Forage >= D.Guard ? F.Next[1] : F.Next[2];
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

// ---- finding a way ----

static int SquareOf(const Region& R, Vec P)
{
	const int X = int(std::floor(P.X / R.Cell)) + R.Side / 2, Y = int(std::floor(P.Y / R.Cell)) + R.Side / 2;
	return X < 0 || Y < 0 || X >= R.Side || Y >= R.Side ? -1 : Y * R.Side + X;
}
static Vec CentreOf(const Region& R, int S) { return { (S % R.Side - R.Side / 2 + .5f) * R.Cell, (S / R.Side - R.Side / 2 + .5f) * R.Cell }; }
// Spreads out from a square over open ground. From[s] is the square it was reached from; stops early at Goal.
static std::vector<int> Spread(const Region& R, int Start, int Goal)
{
	std::vector<int> From(R.Walk.size(), -1); std::deque<int> Q{ Start }; From[Start] = Start;
	while (!Q.empty())
	{
		const int S = Q.front(), X = S % R.Side, Y = S / R.Side; Q.pop_front();
		if (S == Goal) break;
		static const int DX[] = { 1, -1, 0, 0, 1, 1, -1, -1 }, DY[] = { 0, 0, 1, -1, 1, -1, 1, -1 };
		for (int K = 0; K < 8; ++K)
		{
			const int NX = X + DX[K], NY = Y + DY[K], N = NY * R.Side + NX;
			if (NX < 0 || NY < 0 || NX >= R.Side || NY >= R.Side || !R.Walk[N] || From[N] >= 0) continue;
			if (K > 3 && (!R.Walk[Y * R.Side + NX] || !R.Walk[NY * R.Side + X])) continue;   // no cutting corners
			From[N] = S; Q.push_back(N);
		}
	}
	return From;
}
bool World::Walkable(Vec P) const
{
	if (Here.Walk.empty()) return std::fabs(P.X) <= Half && std::fabs(P.Y) <= Half;
	const int S = SquareOf(Here, P);
	return S >= 0 && Here.Walk[S];
}
bool World::Clear(Vec A, Vec B) const
{
	if (Here.Walk.empty()) return true;
	const int N = int(Distance(A, B) / .25f) + 1;
	for (int I = 1; I <= N; ++I) if (!Walkable({ A.X + (B.X - A.X) * I / N, A.Y + (B.Y - A.Y) * I / N })) return false;
	return true;
}
Vec World::Nearest(Vec P) const
{
	if (Walkable(P) || Here.Walk.empty()) return P;
	Vec Best = P; float D = 1e9f;
	for (int S = 0; S < int(Here.Walk.size()); ++S) if (Here.Walk[S]) { const Vec C = CentreOf(Here, S); const float E = Distance(C, P); if (E < D) { D = E; Best = C; } }
	return Best;
}
Vec World::Route(Creature& C, Vec To)
{
	if (Here.Walk.empty() || Clear(C.Pos, To)) return To;
	if (C.WayAge < .5f && Distance(C.WayTo, To) < 1.5f && Distance(C.Pos, C.Way) > .2f && Clear(C.Pos, C.Way)) return C.Way;
	C.WayTo = To; C.WayAge = 0; C.Way = C.Pos = Nearest(C.Pos);
	const int Start = SquareOf(Here, C.Pos), Goal = SquareOf(Here, Nearest(To));
	const std::vector<int> From = Spread(Here, Goal, Start);      // backwards, so the path can be read from here
	if (From[Start] < 0) return C.Pos;
	for (int S = Start; S != Goal; S = From[S]) { const Vec P = CentreOf(Here, From[S]); if (S != Start && !Clear(C.Pos, P)) break; C.Way = P; }
	return C.Way;
}
Vec World::RandomSpot(Vec A, float R)
{
	const float L = (Here.Walk.empty() ? Half : Here.Side * Here.Cell / 2) - 2;
	Vec P = A;
	for (int Try = 0; Try < 40; ++Try)
	{
		P = { std::min(L, std::max(-L, A.X + Rand.Range(-R, R))), std::min(L, std::max(-L, A.Y + Rand.Range(-R, R))) };
		if (Walkable(P)) return P;
	}
	return Nearest(P);
}
void World::Enter(const Region& R)
{
	Left& Old = Elsewhere[Here.Id]; Old.Wild.clear(); Old.Plants = std::move(Plants);
	std::vector<Creature> Party;
	for (Creature& C : All) if (C.Alive) (C.Who == Owner::Wild ? Old.Wild : Party).push_back(C);
	All = std::move(Party);
	Here = R; Crowd = R.Crowd; Player = R.Enter;
	if (!Here.Walk.empty())
	{	// only ground that can actually be reached counts
		Here.Enter = Player = Nearest(R.Enter);
		const std::vector<int> From = Spread(Here, SquareOf(Here, Player), -1);
		for (size_t S = 0; S < From.size(); ++S) Here.Walk[S] = From[S] >= 0;
	}
	for (Creature& C : All) { C.Pos = RandomSpot(Player, 1.6f); C.Target = -1; C.Told = Order::Free; C.WayAge = 9; if (C.Now != Doing::Downed) C.Now = Doing::Follow; }
	const auto Known = Elsewhere.find(R.Id);
	if (Known == Elsewhere.end())
	{
		Plants.clear();
		for (int I = 0; I < R.Plants; ++I) Plants.push_back({ RandomSpot({}, Half), Rand.Range(.4f, 1) });
		for (int I = 0; I < Crowd; ++I) SpawnWild(9);
		return;
	}
	Plants = std::move(Known->second.Plants);
	for (Creature C : Known->second.Wild)
	{
		C.Target = -1; C.Now = Doing::Wander;
		if (Distance(C.Pos, Player) < 6) C.Pos = C.Goal = RandomSpot({}, Half);
		All.push_back(C);
	}
}

Creature& World::Spawn(int FormIdx, Vec At, Owner Who, int Level)
{
	Creature C;
	C.Id = NextId++; C.FormIdx = FormIdx; C.Who = Who; C.Pos = C.Home = C.Goal = At;
	static const int Usual[] = { 1, 3, 8, 20 };
	C.Level = Level > 0 ? Level : Usual[C.F().Stage];
	const float K = (1 + .8f * C.F().Stage) * std::max(.6f, 1 + .07f * (C.Level - Usual[C.F().Stage]));
	const float B[] = { 100, 60, 18, 16, 16, 14 };
	for (int I = 0; I < int(Stat::Count); ++I) C.Base.V[I] = B[I] * K * Rand.Range(.9f, 1.1f);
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
	Creature& P = Spawn(Agumon, { 3, 0 }, Owner::Partner);
	P.Lifespan = 15; P.Hunger = .2f;
	Crowd = WildCount;
	for (int I = 0; I < WildCount; ++I) SpawnWild(16);
	Log.clear();
}
void World::SpawnWild(float Away)
{
	Vec At = RandomSpot({}, Half);
	for (int Try = 0; Try < 20 && Distance(At, Player) < Away; ++Try) At = RandomSpot({}, Half);
	std::pair<int, int> Kind{ Rand.Unit() < .35f ? Koromon : Agumon, -1 };
	if (!Here.Roster.empty()) Kind = Here.Roster[Rand.Next() % Here.Roster.size()];
	Creature& C = Spawn(Kind.first, At, Owner::Wild, Kind.second > 0 ? std::max(1, Kind.second + int(Rand.Next() % 3) - 1) : -1);
	C.Age = Rand.Range(0, 6);   // how old it will be if it joins you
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
			// Wild creatures have no gym: they grow in whatever they do most.
			const Deeds& D = C.Did;
			const float T = D.Fight + D.Forage + D.Guard + .01f;
			C.Base[Stat::Attack] += 4 * D.Fight / T;
			C.Base[Stat::Speed] += 3 * D.Forage / T; C.Base[Stat::Brains] += 3 * D.Forage / T;
			C.Base[Stat::Defence] += 3 * D.Guard / T; C.Base[Stat::HP] += 6 + 14 * D.Guard / T;
		}
		Say(Event::LevelUp, C, C.F().Name + " reached level " + std::to_string(C.Level));
		TryEvolve(C);
	}
}
void World::TryEvolve(Creature& C)
{
	const int To = EvolutionFor(C);
	if (To < 0) return;
	const std::string Was = C.F().Name;
	const bool bHard = To == C.F().Next[3] && To != C.F().Next[0];
	C.FormIdx = To;
	for (float& V : C.Base.V) V *= bHard ? 1.1f : 1.35f;
	C.Hp = C.Base[Stat::HP]; C.Mp = C.Base[Stat::MP];
	for (int S = 0; S < int(Slot::Count); ++S) if (!(C.F().Slots & (1 << S))) C.Worn[S] = -1;
	Say(Event::Evolved, C, Was + " evolved into " + C.F().Name);
}
void World::Rebirth(Creature& C)
{
	const float Keep = KeptShare(C.Level);
	const float Start[] = { 100, 60, 18, 16, 16, 14 };
	for (int I = 0; I < int(Stat::Count); ++I) C.Base.V[I] = std::max(Start[I], C.Base.V[I] * Keep);
	C.FormIdx = Koromon; C.Level = 1; C.Exp = 0; C.Age = 0; C.Lives = 3; ++C.Generation;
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
	if (Rand.Unit() > Will) { Say(Event::Ignored, C, C.F().Name + " ignores you"); return false; }
	C.Told = O; C.Target = Target; C.OrderDelay = .6f * (1 - C.Discipline); C.Think = 0;
	Say(Event::Obeyed, C, C.F().Name + ": understood");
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
	Say(Event::Recruited, C, C.F().Name + " joins you, with about " + std::to_string(std::max(0, int(C.Lifespan - C.Age))) + " days left");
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

Creature* World::NearestOwned(const Creature& C, float R)
{
	Creature* Best = nullptr;
	for (Creature& O : All)
	{
		if (!O.Alive || O.Who == Owner::Wild || O.Now == Doing::Downed) continue;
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
	// Wild creatures never turn on each other. Only your Digimon can be a target.
	Creature* Threat = Find(C.Target);
	const float Health = C.Hp / C.Base[Stat::HP];
	if (C.SinceHurt < 5 && Threat && Threat->Now != Doing::Downed)
	{
		C.Now = Health < .35f - .2f * C.Aggression ? Doing::Flee : C.Aggression > .6f ? Doing::Hunt : Doing::Guard;
		return;
	}
	C.Target = -1;
	if (C.Calm <= 0 && C.Friendship < .3f && C.F().Stage > 0 && Health > .4f)
	{
		const bool Hunter = C.Aggression > .6f, Keeper = C.Territorial > .6f;
		if (Creature* O = Hunter || Keeper ? NearestOwned(C, Hunter ? 11.f : 7.f) : nullptr)
			if (Distance(C.Pos, C.Home) < 26) { C.Target = O->Id; C.Now = Hunter ? Doing::Hunt : Doing::Guard; return; }
	}
	if (C.Hunger < .6f && (C.Tired > .85f || Health < .4f)) { C.Now = Doing::Rest; return; }
	if (C.Hunger > .45f) { C.Now = Doing::Forage; return; }
	C.Now = Doing::Wander;
	if (Distance(C.Pos, C.Goal) < 1.5f) C.Goal = RandomSpot(C.Territorial > .6f ? C.Home : C.Pos, 14);
}

bool World::MoveTo(Creature& C, Vec To, float Dt, float Stop, float Pace)
{
	if (Distance(C.Pos, To) <= Stop + .02f && Clear(C.Pos, To)) return true;   // the margin absorbs rounding, or it never quite arrives
	const Vec Via = Route(C, To);
	const bool bLast = Via.X == To.X && Via.Y == To.Y;
	const float D = Distance(C.Pos, Via);
	if (D < .01f) return false;
	const float M = std::min(bLast ? D - Stop : D, C.Speed() * Pace * Dt) / D;
	const Vec Step{ (Via.X - C.Pos.X) * M, (Via.Y - C.Pos.Y) * M };
	C.Facing = std::atan2(Step.Y, Step.X);
	for (const Vec& P : { Vec{ C.Pos.X + Step.X, C.Pos.Y + Step.Y }, Vec{ C.Pos.X + Step.X, C.Pos.Y }, Vec{ C.Pos.X, C.Pos.Y + Step.Y } })
		if (Walkable(P)) { C.Pos = P; break; }
	return false;
}
void World::KeepApart(float Dt)
{
	for (size_t I = 0; I < All.size(); ++I) for (size_t J = I + 1; J < All.size(); ++J)
	{
		Creature& A = All[I]; Creature& B = All[J];
		const float Want = (A.F().Radius + B.F().Radius) * .8f, D = Distance(A.Pos, B.Pos);
		if (D >= Want || A.Now == Doing::Downed || B.Now == Doing::Downed) continue;
		const float K = std::min(Want - D, 2 * Dt) / 2, X = D > .01f ? (A.Pos.X - B.Pos.X) / D : 1, Y = D > .01f ? (A.Pos.Y - B.Pos.Y) / D : 0;
		const Vec PA{ A.Pos.X + X * K, A.Pos.Y + Y * K }, PB{ B.Pos.X - X * K, B.Pos.Y - Y * K };
		if (Walkable(PA)) A.Pos = PA;
		if (Walkable(PB)) B.Pos = PB;
	}
}

void World::Hurt(Creature& A, Creature& B, const Technique& T, bool bSpecial)
{
	float Dmg = T.Power * A.AttackWith(T) / std::max(5.f, B.Base[Stat::Defence]) * TypeBonus(A.F().Kind, B.F().Kind) * Rand.Range(.85f, 1.15f);
	if (B.Now == Doing::Defend) { Dmg *= .4f; B.Did.Guard += .6f; }
	B.Hp -= Dmg; B.SinceHurt = 0; A.Charge = Clamp01(A.Charge + .06f); B.Charge = Clamp01(B.Charge + .05f);
	if (B.Who == Owner::Wild && A.Who != Owner::Wild) { B.Target = A.Id; B.Think = std::min(B.Think, .2f); B.Friendship = std::max(-1.f, B.Friendship - .2f); }
	(A.Now == Doing::Guard ? A.Did.Guard : A.Did.Fight) += .4f;
	Say(Event::Hit, B, "", A.Id, Dmg); Log.back().bSpecial = bSpecial;
	if (B.Hp > 0) return;
	B.Hp = 0;
	(A.Now == Doing::Guard ? A.Did.Guard : A.Did.Fight) += 2;
	++A.Wins; A.Target = -1; A.Told = Order::Free;
	if (B.Who != Owner::Wild)
	{
		// Beating your Digimon is how the wild grows stronger.
		B.Now = Doing::Downed; B.DownFor = 0;
		Say(Event::Downed, B, std::string(B.F().Name) + " is down!");
		for (Creature& O : All) if (O.Who == Owner::Wild && Distance(O.Pos, B.Pos) < 30 && (&O == &A || O.Target == B.Id)) { O.Calm = 40; O.Target = -1; }
		AddExp(A, 60 + B.Level * 10.f);
		return;
	}
	// Fighting something far weaker teaches little. This also covers friendly fire between wild creatures.
	const float Worth = (10 + B.Level * 4.f) * std::min(1.5f, std::max(.1f, float(B.Level) / A.Level));
	Die(B, false);
	AddExp(A, Worth);
}

void World::Fight(Creature& C, Creature& T, float Dt)
{
	const bool Special = C.Mp >= C.F().Special.Cost && (C.Who == Owner::Wild ? C.Charge > .7f : C.Told == Order::Technique);
	const Technique& Use = Special ? C.F().Special : C.F().Basic;
	const float Reach = Use.Reach + C.F().Radius + T.F().Radius;
	if (!MoveTo(C, T.Pos, Dt, Reach, 1.35f) || C.Cooldown > 0) return;
	C.Facing = std::atan2(T.Pos.Y - C.Pos.Y, T.Pos.X - C.Pos.X);
	C.Cooldown = Special ? 2.4f : 1.5f;
	if (Special) { C.Mp -= Use.Cost; C.Charge = 0; if (C.Told == Order::Technique) C.Told = Order::Attack; }
	const Vec At = T.Pos;
	Hurt(C, T, Use, Special);
	if (!Special || C.Who != Owner::Wild) return;
	for (Creature& O : All)   // a wild special is careless: it also catches wild creatures beside its target
		if (&O != &C && O.Alive && O.Who == Owner::Wild && Distance(O.Pos, At) < 2.5f) Hurt(C, O, Use, true);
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
			C.Did.Forage += Bite * .7f;
			if (C.Hunger > .08f && Best->Amount > .05f && C.SinceHurt > 2) C.Think = .5f;
		}
		break;
	}
	case Doing::Rest: C.Tired = Clamp01(C.Tired - Dt / 60); if (C.Tired > .1f && C.Hunger < .7f && C.SinceHurt > 2) C.Think = .5f; break;
	case Doing::Wander: MoveTo(C, C.Goal, Dt, 1, .55f); C.Did.Forage += Dt * .0005f; break;
	case Doing::Follow:
	{
		const float Far = Distance(C.Pos, Player), Gap = C.Who == Owner::Partner ? 1.1f : 1.9f;
		if (!MoveTo(C, Player, Dt, Gap + C.F().Radius * .6f, Far > 5 ? 2.5f : Far > 2.8f ? 1.5f : .8f)) C.Did.Forage += Dt * .004f;
		break;
	}
	default: break;
	}
}

void World::Live(Creature& C, float Dt)
{
	const float Days = Dt / DaySeconds;
	const bool Wild = C.Who == Owner::Wild;
	if (!Wild) C.Age += Days;
	C.WayAge += Dt; C.SinceHurt += Dt; C.Calm -= Dt; C.Cooldown -= Dt; C.Think -= Dt;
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
	if (C.Hunger >= 1 && !Wild) { C.Hp -= C.Base[Stat::HP] * Days * 1.5f; C.Did.Hardship += Days * 6; }
	else if (C.SinceHurt > 6) C.Hp = std::min(C.Base[Stat::HP], C.Hp + C.Base[Stat::HP] * Dt * (C.Now == Doing::Rest ? .03f : .008f));
	if (!Wild && C.Age >= C.Lifespan) Die(C, true);
	else if (C.Hp <= 0) { C.Hp = 0; Die(C, false); }
}

void World::Step(float Dt)
{
	Time += Dt;
	for (Food& P : Plants) P.Amount = std::min(1.f, P.Amount + Dt / (DaySeconds * .45f));
	if (WildAlive() < Crowd && Rand.Unit() < Dt / 20) SpawnWild(Here.Walk.empty() ? 24.f : 9.f);
	const size_t N = All.size();
	for (size_t I = 0; I < N; ++I)
	{
		if (!All[I].Alive) continue;
		Live(All[I], Dt);
		Creature& C = All[I];
		if (!C.Alive || C.Now == Doing::Downed) continue;
		if (C.OrderDelay > 0) C.OrderDelay -= Dt;
		else if (C.Think <= 0) { C.Think = Rand.Range(.6f, 1.2f); Decide(C); }
		Act(C, Dt);
	}
	KeepApart(Dt);
	All.erase(std::remove_if(All.begin(), All.end(), [](const Creature& C) { return !C.Alive; }), All.end());
}
}
