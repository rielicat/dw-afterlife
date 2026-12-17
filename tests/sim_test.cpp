// g++ -std=c++17 -O2 -Wall -Wextra -ISource/DWAfterlife tests/sim_test.cpp Source/DWAfterlife/Sim/Sim.cpp -o work/sim_test
#include "Sim/Sim.h"
#include <cmath>
#include <cstdio>
#include <map>
using namespace dwa;
static int Failed = 0;
#define CHECK(X) do { if (!(X)) { ++Failed; std::printf("FAIL line %d: %s\n", __LINE__, #X); } } while (0)

int main()
{
	CHECK(std::fabs(KeptShare(10) - .15f) < 1e-5f); CHECK(std::fabs(KeptShare(40) - .30f) < 1e-5f); CHECK(KeptShare(99) == .5f);
	{ // gear helps only the body part it covers, and only bodies that have it
		World W; W.Start(1, 0); Creature& P = *W.Partner();
		const float Fist = P.AttackWith(P.F().Basic), Beam = P.AttackWith(P.F().Special);
		CHECK(W.Equip(P, IronGauntlets)); CHECK(P.AttackWith(P.F().Basic) == Fist + 18); CHECK(P.AttackWith(P.F().Special) == Beam);
		CHECK(!W.Equip(W.Spawn(Birdramon, {}, Owner::Wild), IronGauntlets));
	}
	{ // training depends on the minigame result
		World W; W.Start(1, 0); Creature& P = *W.Partner();
		CHECK(W.Train(P, Stat::Attack, GradeTiming(1)) == 0); CHECK(W.Train(P, Stat::Attack, GradeTiming(.01f)) == 6); CHECK(W.Train(P, Stat::Attack, GradeTiming(.2f)) == 3);
	}
	{ // the partner is reborn with a share of its strength; a recruit is not
		World W; W.Start(1, 0); Creature& P = *W.Partner(); P.Level = 40; P.Base[Stat::Attack] = 200; P.Age = P.Lifespan;
		W.Step(.1f); CHECK(W.Partner()); CHECK(W.Partner()->Generation == 2); CHECK(std::fabs(W.Partner()->Base[Stat::Attack] - 60) < .01f); CHECK(W.Partner()->FormIdx == Koromon);
		const int Id = W.Spawn(Agumon, { 1, 1 }, Owner::Wild).Id;
		for (int I = 0; I < 8 && !W.Recruit(); ++I) W.Gift(*W.Find(Id));
		CHECK(W.Recruit()); const float A = W.Recruit()->Age; W.Step(1); CHECK(W.Recruit()->Age > A);
		const int Second = W.Spawn(Agumon, { 1, 1 }, Owner::Wild).Id; for (int I = 0; I < 8; ++I) CHECK(!W.Gift(*W.Find(Second)));
		W.Recruit()->Age = W.Recruit()->Lifespan; W.Step(.1f); CHECK(!W.Recruit()); CHECK(!W.Find(Id));
	}
	{ // a downed recruit can be saved in time, otherwise it dies
		for (int Save = 0; Save < 2; ++Save)
		{
			World W; W.Start(3, 0); Creature& R = W.Spawn(Agumon, {}, Owner::Recruit); R.Hp = 1;
			Creature& E = W.Spawn(Greymon, { 1, 0 }, Owner::Wild);
			W.Hurt(E, *W.Recruit(), E.F().Basic); CHECK(W.Recruit()->Now == Doing::Downed);
			W.All.back().Alive = false;
			if (Save) CHECK(W.Revive(*W.Recruit()));
			for (int I = 0; I < 200; ++I) W.Step(.1f);
			CHECK((W.Recruit() != nullptr) == (Save == 1));
		}
	}
	{ // deeds decide the evolution
		Creature C; C.FormIdx = Agumon; C.Level = 8;
		C.Did = { 9, 1, 1, 0 }; CHECK(EvolutionFor(C) == Greymon); C.Did = { 1, 9, 1, 0 }; CHECK(EvolutionFor(C) == Birdramon);
		C.Did = { 1, 1, 9, 0 }; CHECK(EvolutionFor(C) == Tyrannomon); C.Did = { 1, 1, 1, 9 }; CHECK(EvolutionFor(C) == Numemon); C.Level = 7; CHECK(EvolutionFor(C) == -1);
	}
	{ // an ordered attack on a weak creature is carried out
		World W; W.Start(5, 0); const int T = W.Spawn(Koromon, { 8, 0 }, Owner::Wild).Id; W.Partner()->Discipline = 1; W.Partner()->Mood = 1;
		while (!W.GiveOrder(*W.Partner(), Order::Attack, T)) {}
		for (int I = 0; I < 600 && W.Find(T); ++I) W.Step(.1f);
		CHECK(!W.Find(T)); CHECK(W.Partner()->Wins == 1);
	}
	{ // left alone, wild creatures never fight, age, die, gain experience or evolve
		World W; W.Start(9, 18); W.All.erase(W.All.begin()); std::map<int, float> Ages; for (auto& C : W.All) Ages[C.Id] = C.Age;
		for (int I = 0; I < 30 * 6000; ++I) W.Step(.1f);
		CHECK(W.TakeLog().empty()); CHECK(W.WildAlive() == 18);
		for (auto& C : W.All) { CHECK(C.Exp == 0); CHECK(C.Age == Ages[C.Id]); CHECK(C.Hp > 0); }
	}
	{ // the region refills by spawning, away from the player
		World W; W.Start(9, 18); W.All.resize(5);
		for (int I = 0; I < 12000 && W.WildAlive() < 18; ++I) { const size_t N = W.All.size(); W.Step(.1f); if (W.All.size() > N) CHECK(Distance(W.All.back().Pos, W.Player) >= 23); }
		CHECK(W.WildAlive() == 18);
	}
	{ // beating your Digimon gives experience; so does a friendly-fire kill; nothing hit by friendly fire retaliates
		World W; W.Start(4, 0); Creature& E = W.Spawn(Agumon, { 4, 0 }, Owner::Wild); W.Partner()->Hp = 1;
		W.Hurt(E, *W.Partner(), E.F().Basic); CHECK(E.Level > 3); CHECK(E.Wins == 1); CHECK(E.Calm > 0);
		const float Exp = E.Exp; const int Level = E.Level, Id = E.Id;
		const int Ally = W.Spawn(Koromon, { 5, 0 }, Owner::Wild).Id; Creature& A = *W.Find(Id);
		W.Find(Ally)->Hp = 500; W.Hurt(A, *W.Find(Ally), A.F().Basic); CHECK(W.Find(Ally)->Target == -1);
		W.Find(Ally)->Hp = 1; W.Hurt(A, *W.Find(Ally), A.F().Basic); CHECK(!W.Find(Ally)); CHECK(A.Level > Level || A.Exp > Exp);
	}
	{ // walls: creatures walk around them, stay on open ground, and a region remembers who lives there
		Region R; R.Id = 7; R.Crowd = 5; R.Plants = 4; R.Walk.assign(10000, 0); R.Enter = { -10, 0 };
		for (int Y = 20; Y < 80; ++Y) for (int X = 20; X < 80; ++X) R.Walk[Y * 100 + X] = X != 50 || Y > 74;
		World W; W.Start(6, 0); W.Enter(R); CHECK(W.WildAlive() == 5); CHECK(W.Plants.size() == 4);
		W.All.resize(1); W.Crowd = 0; const int T = W.Spawn(Koromon, { 10, 0 }, Owner::Wild).Id; Creature& P = *W.Partner(); P.Discipline = P.Mood = 1;
		CHECK(!W.Clear(P.Pos, { 10, 0 })); while (!W.GiveOrder(*W.Partner(), Order::Attack, T)) {}
		W.Find(T)->Aggression = W.Find(T)->Territorial = 0; bool Inside = true;
		for (int I = 0; I < 900 && W.Find(T); ++I) { W.Player = W.Partner()->Pos; W.Step(.05f); for (auto& C : W.All) Inside &= W.Walkable(C.Pos); }
		CHECK(Inside); CHECK(!W.Find(T));
		const int Stay = W.Spawn(Agumon, { 5, 5 }, Owner::Wild).Id; Region Q = R; Q.Id = 8; W.Enter(Q); CHECK(!W.Find(Stay)); CHECK(W.Partner()); W.Enter(R); CHECK(W.Find(Stay));
	}
	std::map<std::string, int> Evolved; // a passive player keeps losing: the winners evolve according to how they fought
	for (uint32_t Seed = 1; Seed <= 12; ++Seed)
	{
		World W; W.Start(Seed * 7919, 18); int Downs = 0, Evos = 0;
		for (int I = 0; I < 20 * 6000; ++I)
		{
			const float T = I * .0004f; W.Player = { std::cos(T) * 35, std::sin(T * 1.7f) * 35 };
			W.Step(.1f); W.Partner()->Hunger = .2f; W.Partner()->Age = 0;
			for (auto& H : W.TakeLog()) { Downs += H.What == Event::Downed; if (H.What == Event::Evolved && W.Find(H.Who) && W.Find(H.Who)->Who == Owner::Wild) { ++Evos; ++Evolved[H.Text]; } }
		}
		std::printf("seed %u: partner downed %d times, wild evolutions %d, wild now %d\n", Seed, Downs, Evos, W.WildAlive());
		CHECK(W.WildAlive() <= 18);
	}
	for (auto& E : Evolved) std::printf("  %4d  %s\n", E.second, E.first.c_str());
	for (const char* F : { "Greymon", "Tyrannomon" }) CHECK(Evolved[std::string("Agumon evolved into ") + F] > 0);
	std::printf(Failed ? "%d checks FAILED\n" : "all checks passed\n", Failed);
	return Failed != 0;
}
