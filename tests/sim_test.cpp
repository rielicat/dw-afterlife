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
		CHECK(!W.Equip(W.Spawn(Swiftail, {}, Owner::Wild), IronGauntlets));
	}
	{ // training depends on the minigame result
		World W; W.Start(1, 0); Creature& P = *W.Partner();
		CHECK(W.Train(P, Stat::Attack, GradeTiming(1)) == 0); CHECK(W.Train(P, Stat::Attack, GradeTiming(.01f)) == 6); CHECK(W.Train(P, Stat::Attack, GradeTiming(.2f)) == 3);
	}
	{ // the partner is reborn with a share of its strength; a recruit is not
		World W; W.Start(1, 0); Creature& P = *W.Partner(); P.Level = 40; P.Base[Stat::Attack] = 200; P.Age = P.Lifespan;
		W.Step(.1f); CHECK(W.Partner()); CHECK(W.Partner()->Generation == 2); CHECK(std::fabs(W.Partner()->Base[Stat::Attack] - 60) < .01f); CHECK(W.Partner()->FormIdx == Dotling);
		const int Id = W.Spawn(Emberkin, { 1, 1 }, Owner::Wild).Id;
		for (int I = 0; I < 8 && !W.Recruit(); ++I) W.Gift(*W.Find(Id));
		CHECK(W.Recruit()); const float A = W.Recruit()->Age; W.Step(1); CHECK(W.Recruit()->Age > A);
		const int Second = W.Spawn(Emberkin, { 1, 1 }, Owner::Wild).Id; for (int I = 0; I < 8; ++I) CHECK(!W.Gift(*W.Find(Second)));
		W.Recruit()->Age = W.Recruit()->Lifespan; W.Step(.1f); CHECK(!W.Recruit()); CHECK(!W.Find(Id));
	}
	{ // a downed recruit can be saved in time, otherwise it dies
		for (int Save = 0; Save < 2; ++Save)
		{
			World W; W.Start(3, 0); Creature& R = W.Spawn(Emberkin, {}, Owner::Recruit); R.Hp = 1;
			Creature& E = W.Spawn(Rendclaw, { 1, 0 }, Owner::Wild);
			W.Hurt(E, *W.Recruit(), E.F().Basic); CHECK(W.Recruit()->Now == Doing::Downed);
			W.All.back().Alive = false;
			if (Save) CHECK(W.Revive(*W.Recruit()));
			for (int I = 0; I < 200; ++I) W.Step(.1f);
			CHECK((W.Recruit() != nullptr) == (Save == 1));
		}
	}
	{ // deeds decide the evolution
		Creature C; C.FormIdx = Emberkin; C.Level = 8;
		C.Did = { 9, 1, 1, 0 }; CHECK(EvolutionFor(C) == Rendclaw); C.Did = { 1, 9, 1, 0 }; CHECK(EvolutionFor(C) == Swiftail);
		C.Did = { 1, 1, 9, 0 }; CHECK(EvolutionFor(C) == Bulwark); C.Did = { 1, 1, 1, 9 }; CHECK(EvolutionFor(C) == Husk); C.Level = 7; CHECK(EvolutionFor(C) == -1);
	}
	{ // an ordered attack on a weak creature is carried out
		World W; W.Start(5, 0); const int T = W.Spawn(Dotling, { 8, 0 }, Owner::Wild).Id; W.Partner()->Discipline = 1; W.Partner()->Mood = 1;
		while (!W.GiveOrder(*W.Partner(), Order::Attack, T)) {}
		for (int I = 0; I < 600 && W.Find(T); ++I) W.Step(.1f);
		CHECK(!W.Find(T)); CHECK(W.Partner()->Wins == 1);
	}
	std::map<std::string, int> Evolved; // the living world survives on its own for 60 days
	for (uint32_t Seed = 1; Seed <= 8; ++Seed)
	{
		World W; W.Start(Seed * 7919, 18); W.All.erase(W.All.begin());
		std::map<Event, int> N; int Lo = 999, Hi = 0, Top = 0;
		for (int I = 0; I < 60 * 6000; ++I)
		{
			W.Step(.1f);
			for (auto& H : W.TakeLog()) { ++N[H.What]; if (H.What == Event::Evolved) ++Evolved[H.Text]; }
			const int P = W.WildAlive(); if (P < Lo) Lo = P; if (P > Hi) Hi = P;
			for (auto& C : W.All) if (C.Level > Top) Top = C.Level;
		}
		std::printf("seed %u: population %d-%d (now %d), hatched %d, evolved %d, killed/starved %d, old age %d, top level %d\n", Seed, Lo, Hi, W.WildAlive(), N[Event::Hatched], N[Event::Evolved], N[Event::Died], N[Event::OldAge], Top);
		CHECK(Lo >= 4); CHECK(Hi <= 45);
	}
	for (auto& E : Evolved) std::printf("  %4d  %s\n", E.second, E.first.c_str());
	for (const char* F : { "Rendclaw", "Swiftail", "Bulwark" }) CHECK(Evolved[std::string("Emberkin evolved into ") + F] > 0);
	std::printf(Failed ? "%d checks FAILED\n" : "all checks passed\n", Failed);
	return Failed != 0;
}
