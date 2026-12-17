// Game rules with no engine dependency, so they can be tested without Unreal.
// Units: metres, seconds. One in-game day lasts DaySeconds.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace dwa
{
constexpr float DaySeconds = 600.f;

struct Rng
{
	uint32_t S = 1;
	uint32_t Next() { S ^= S << 13; S ^= S >> 17; S ^= S << 5; return S; }
	float Unit() { return (Next() >> 8) / 16777216.f; }
	float Range(float A, float B) { return A + (B - A) * Unit(); }
};

enum class Type : uint8_t { Vaccine, Data, Virus };
enum class Part : uint8_t { Fist, Claw, Jaw, Tail, Beam };
enum class Slot : uint8_t { Hands, Jaw, Tail, Count };
enum class Stat : uint8_t { HP, MP, Attack, Defence, Speed, Brains, Count };
enum class Owner : uint8_t { Wild, Partner, Recruit };
enum class Order : uint8_t { Free, Attack, Technique, Defend, KeepAway };
enum class Doing : uint8_t { Wander, Forage, Hunt, Guard, Rest, Flee, Follow, Defend, Downed };
enum class Grade : uint8_t { Miss, Ok, Good, Great, Perfect };

struct Technique { std::string Name; Part Uses; float Power; float Cost; float Reach; int Anim = 0, Element = 0; };
struct Form
{
	std::string Name;
	int Stage;            // 0 in-training, 1 rookie, 2 champion, 3 ultimate
	Type Kind;
	uint8_t Slots;        // bit per Slot the body has
	float Radius;         // metres
	Technique Basic, Special;
	int Next[4] = { -1, -1, -1, -1 };   // what it becomes after a life of fighting, foraging, guarding or hardship
	int Model = -1;       // its number in the original game
};
// The partner's own line. Every other species is added when the player's disc has been read.
enum FormId { Koromon, Agumon, Greymon, Birdramon, Tyrannomon, Numemon, MetalGreymon, Phoenixmon, Megadramon, Monzaemon, CoreForms };
std::vector<Form>& Forms();
inline const Form& GetForm(int Id) { return Forms()[Id]; }
int FindForm(int Model);

struct Gear { const char* Name; Slot Where; Part Boosts; float Attack; float Speed; };
enum GearId { IronGauntlets, ClawBlades, SteelFangs, TailMace, GearCount };
const Gear& GetGear(int Id);

struct Stats
{
	float V[int(Stat::Count)] = {};
	float& operator[](Stat S) { return V[int(S)]; }
	float operator[](Stat S) const { return V[int(S)]; }
};

// What a creature has spent its life doing. This decides how it grows and evolves.
struct Deeds { float Fight = 0, Forage = 0, Guard = 0, Hardship = 0; };

struct Vec { float X = 0, Y = 0; };

struct Creature
{
	int Id = 0, FormIdx = Koromon, Level = 1, Lives = 3, Generation = 1, Wins = 0;
	Owner Who = Owner::Wild;
	Stats Base;               // trained and grown; excludes gear
	float Hp = 1, Mp = 1, Exp = 0;
	float Age = 0, Lifespan = 0;         // days; only your own Digimon age
	float Hunger = 0, Tired = 0, Mood = .7f, Discipline = .5f, Charge = 0;   // 0..1
	float Aggression = .5f, Territorial = .5f;                               // temperament
	float Friendship = 0;     // towards the player: -1 grudge .. 1 ready to join
	Deeds Did;
	int Worn[int(Slot::Count)] = { -1, -1, -1 };
	Vec Pos, Home, Goal, Way, WayTo;   // Way: the next corner on the path to WayTo
	float WayAge = 9;
	float Facing = 0;
	Doing Now = Doing::Wander;
	Order Told = Order::Free;
	int Target = -1;
	float Cooldown = 0, Think = 0, OrderDelay = 0, SinceHurt = 99, DownFor = 0, Calm = 0;   // Calm: seconds before it picks another fight
	bool Alive = true;

	const Form& F() const { return GetForm(FormIdx); }
	bool Old() const { return Age > Lifespan * .85f; }
	float AttackWith(const Technique& T) const;
	float Speed() const;
};

struct Food { Vec Pos; float Amount = 1; };

enum class Event : uint8_t { Evolved, LevelUp, Died, OldAge, Reborn, Downed, Recruited, Obeyed, Ignored, Hit };
struct Happening { Event What; int Who; int Other; float Amount; std::string Text; bool bSpecial = false; };

/** One screen of the world: where you can walk and who lives there. */
struct Region
{
	int Id = -1, Crowd = 0, Plants = 0;
	std::vector<uint8_t> Walk;                    // Side x Side squares, 1 = open ground. Empty = an open field
	int Side = 100;
	float Cell = 2 / 3.f;
	std::vector<std::pair<int, int>> Roster;      // form and level of each kind of wild creature
	Vec Enter;
};

struct World
{
	Rng Rand;
	float Half = 60;          // the field is a square, +/- Half
	float Time = 0;
	int Crowd = 0;            // wild creatures this region keeps spawning up to
	Vec Player;
	std::vector<Creature> All;
	std::vector<Food> Plants;
	std::vector<Happening> Log;  // since the last TakeLog

	Region Here;

	void Start(uint32_t Seed, int WildCount);
	void Enter(const Region& R);                             // leaves the old region as it is, and comes back to it later
	bool Walkable(Vec P) const;
	bool Clear(Vec A, Vec B) const;                          // a straight walk with nothing in the way
	void Step(float Dt);
	std::vector<Happening> TakeLog() { std::vector<Happening> L; L.swap(Log); return L; }

	Creature* Find(int Id);
	Creature* Partner() { return Owned(Owner::Partner); }
	Creature* Recruit() { return Owned(Owner::Recruit); }

	bool GiveOrder(Creature& C, Order O, int Target = -1);   // false when ignored
	bool Gift(Creature& C);                                  // true when it joins
	void Release(Creature& C);
	void Feed(Creature& C);
	bool Revive(Creature& C);
	bool Equip(Creature& C, int GearIdx);
	float Train(Creature& C, Stat S, Grade G);               // returns the stat gain
	int WildAlive() const;

	Creature& Spawn(int FormIdx, Vec At, Owner Who, int Level = -1);
	void Hurt(Creature& From, Creature& To, const Technique& T, bool bSpecial = false);
	void Rebirth(Creature& C);
	void AddExp(Creature& C, float Amount);

private:
	struct Left { std::vector<Creature> Wild; std::vector<Food> Plants; };
	std::map<int, Left> Elsewhere;
	int NextId = 1;
	Vec Nearest(Vec P) const;
	Vec Route(Creature& C, Vec To);
	void KeepApart(float Dt);
	Creature* Owned(Owner W);
	void Decide(Creature& C);
	void Act(Creature& C, float Dt);
	void Live(Creature& C, float Dt);
	void Fight(Creature& C, Creature& T, float Dt);
	bool MoveTo(Creature& C, Vec To, float Dt, float Stop, float Pace = 1);
	void Die(Creature& C, bool OfAge);
	void TryEvolve(Creature& C);
	void Say(Event E, const Creature& C, std::string Text, int Other = -1, float Amount = 0);
	Vec RandomSpot(Vec Around, float Radius);
	Creature* NearestOwned(const Creature& C, float Radius);
	void SpawnWild(float AwayFromPlayer);
};

float TypeBonus(Type A, Type B);
float KeptShare(int Level);                  // share of stats kept at rebirth
Grade GradeTiming(float Error);              // 0 = exactly on the beat, 1 = a full miss
float GradeFactor(Grade G);
int EvolutionFor(const Creature& C);         // -1 when not ready
float Distance(Vec A, Vec B);
}
