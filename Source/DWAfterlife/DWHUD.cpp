#include "DWHUD.h"
#include "DWCreature.h"
#include "DWPlayer.h"
#include "DWWorld.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "TextureResource.h"
#include "UObject/ConstructorHelpers.h"

using namespace dwa;

namespace
{
	FLinearColor H(uint32 C, float A = 1) { FLinearColor L = ADWWorld::Hex(C); L.A = A; return L; }
	const uint32 Ink = 0x0A1030, Edge = 0x5566B8, Ice = 0xE9EFFF, Dim = 0xA9B6E6, Signal = 0xFF7A1A, Green = 0x3DDC84, Blue = 0x45A8FF, Red = 0xFF4D6D;
	const TCHAR* GradeNames[] = { TEXT("Miss"), TEXT("OK"), TEXT("Good"), TEXT("Great"), TEXT("Perfect") };
	FString Doings(const Creature& C)
	{
		static const TCHAR* N[] = { TEXT("Wandering"), TEXT("Looking for food"), TEXT("Hunting"), TEXT("Fighting back"), TEXT("Resting"), TEXT("Fleeing"), TEXT("Following"), TEXT("Defending"), TEXT("Down") };
		if (C.Who != Owner::Wild && C.Now == Doing::Hunt) return TEXT("Attacking");
		if (C.Who != Owner::Wild && C.Now == Doing::Flee) return TEXT("Keeping away");
		return N[int(C.Now)];
	}
}

ADWHUD::ADWHUD()
{
	static ConstructorHelpers::FObjectFinder<UFont> F(TEXT("/Engine/EngineFonts/Roboto"));
	Font = F.Object;
}

void ADWHUD::Poly(TArrayView<const FVector2D> P, FLinearColor C)
{
	for (int32 I = 2; I < P.Num(); ++I) { FCanvasTriangleItem T(P[0] * K, P[I - 1] * K, P[I] * K, GWhiteTexture); T.SetColor(C); T.BlendMode = SE_BLEND_Translucent; Canvas->DrawItem(T); }
}
void ADWHUD::Rect(float X, float Y, float Wi, float He, FLinearColor C) { const FVector2D P[] = { { X, Y }, { X + Wi, Y }, { X + Wi, Y + He }, { X, Y + He } }; Poly(P, C); }
void ADWHUD::Line(FVector2D A, FVector2D B, float T, FLinearColor C)
{
	const FVector2D N = FVector2D(-(B - A).Y, (B - A).X).GetSafeNormal() * T / 2; const FVector2D P[] = { A - N, B - N, B + N, A + N }; Poly(P, C);
}
void ADWHUD::Panel(float X, float Y, float Wi, float He, bool bHot)
{
	auto Cut = [&](float In, FLinearColor C) { const float A = X + In, B = Y + In, R = X + Wi - In, D = Y + He - In, Q = 13; const FVector2D P[] = { { A + Q, B }, { R, B }, { R, D - Q }, { R - Q, D }, { A, D }, { A, B + Q } }; Poly(P, C); };
	Cut(0, H(bHot ? Signal : Edge)); Cut(2, H(Ink));
}
float ADWHUD::Text(const FString& S, float X, float Y, float Size, FLinearColor C, int32 Align, bool bBold)
{
	const FSlateFontInfo Info(Font, FMath::Max(6, FMath::RoundToInt(Size * K * .75f)), bBold ? FName("Bold") : FName("Regular"));
	const float Wide = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(S, Info).X / K;
	FCanvasTextItem T(FVector2D(X - Wide * Align / 2.f, Y) * K, FText::FromString(S), Info, C);
	T.BlendMode = SE_BLEND_Translucent; Canvas->DrawItem(T);
	return Wide;
}
void ADWHUD::Bar(float X, float Y, float Wi, float He, float V, FLinearColor C)
{
	const int32 N = FMath::FloorToInt(Wi / 11);
	for (int32 I = 0; I < N; ++I)
	{
		const float A = X + I * 11, S = He * .28f; const FVector2D P[] = { { A + S, Y }, { A + 8 + S, Y }, { A + 8, Y + He }, { A, Y + He } };
		Poly(P, I < FMath::CeilToInt(V * N - .001f) ? C : H(0x2A3570));
	}
}
void ADWHUD::Icon(int32 Item, float X, float Y, float S)     // pictures from the player's own disc
{
	const ADWWorld* F = ADWWorld::Get(this);
	if (!F || !F->Icons || !F->Icons->GetResource()) return;
	const FVector2D A((Item % 16) / 16.f, (Item / 16) / 8.f);
	FCanvasTileItem T(FVector2D(X, Y) * K, F->Icons->GetResource(), FVector2D(S, S) * K, A, A + FVector2D(1 / 16.f, 1 / 8.f), FLinearColor::White);
	T.BlendMode = SE_BLEND_Translucent; Canvas->DrawItem(T);
}
void ADWHUD::TypeMark(int32 T, float X, float Y, float S)
{
	if (T == int32(Type::Vaccine)) { const FVector2D P[] = { { X, Y }, { X + S, Y }, { X + S, Y + S * .6f }, { X + S / 2, Y + S }, { X, Y + S * .6f } }; Poly(P, H(Green)); }
	else if (T == int32(Type::Data)) Rect(X, Y, S, S, H(Blue));
	else { const FVector2D P[] = { { X + S / 2, Y }, { X + S, Y + S }, { X, Y + S } }; Poly(P, H(Red)); }
}
bool ADWHUD::Place(FVector At, FVector2D& Out) const
{
	const FVector P = Canvas->Project(At);
	Out = FVector2D(P.X, P.Y) / K;
	return P.Z > 0 && Out.X > -100 && Out.X < W + 100 && Out.Y > -100 && Out.Y < 960;
}

void ADWHUD::Disc(FVector2D At, float R, FLinearColor C)
{
	TArray<FVector2D> P; for (int32 I = 0; I < 24; ++I) P.Add(At + FVector2D(FMath::Cos(I * UE_PI / 12), FMath::Sin(I * UE_PI / 12)) * R);
	Poly(P, C);
}
void ADWHUD::Clear(const FString& S, float X, float Y, float Size, FLinearColor C, int32 Align)
{
	for (const FVector2D& D : { FVector2D(-1.5, 0), FVector2D(1.5, 0), FVector2D(0, -1.5), FVector2D(0, 1.5), FVector2D(1.5, 2.5) }) Text(S, X + D.X, Y + D.Y, Size, H(Ink, .8f * C.A), Align);
	Text(S, X, Y, Size, C, Align);
}

// Name, health and energy on one thin strip. Everything else about a Digimon is in the menu.
void ADWHUD::Strip(const Creature& C, float X, float Y, float A, bool bSelected)
{
	if (A < .02f) return;
	X -= (1 - A) * 60; const float Wi = 236, HP = C.Hp / C.Base[Stat::HP]; const bool bDanger = HP < .3f;
	const FVector2D Q[] = { { X, Y }, { X + Wi, Y }, { X + Wi - 14, Y + 50 }, { X, Y + 50 } }; Poly(Q, H(Ink, .74f * A));
	Rect(X, Y, 4, 50, H(bSelected ? Signal : Edge, A));
	Text(UTF8_TO_TCHAR(C.F().Name.c_str()), X + 14, Y + 4, 18, H(Ice, A)); Text(FString::FromInt(FMath::CeilToInt(C.Hp)), X + Wi - 22, Y + 5, 17, H(bDanger ? Red : Ice, A), 2);
	const float Full = Wi - 40; Rect(X + 14, Y + 29, Full, 7, H(0x2A3570, A)); Rect(X + 14, Y + 29, Full * FMath::Clamp(HP, 0.f, 1.f), 7, H(bDanger ? Red : Green, A));
	Rect(X + 14, Y + 39, Full, 4, H(0x2A3570, A)); Rect(X + 14, Y + 39, Full * FMath::Clamp(C.Mp / C.Base[Stat::MP], 0.f, 1.f), 4, H(Blue, A));
}

// World 1 says what a Digimon needs with a bubble that pops up over its head for a moment, then comes back later.
void ADWHUD::Bubble(const Creature& C, FVector2D At, float Time)
{
	const bool bOwn = C.Who != Owner::Wild, bAngry = !bOwn && (C.Now == Doing::Hunt || C.Now == Doing::Guard), bDown = C.Now == Doing::Downed, bSleep = C.Now == Doing::Rest;
	int32 Pic = -1; const TCHAR* Sign = nullptr; uint32 Ton = Ink;
	if (bDown) { Pic = 12; Ton = Red; } else if (bAngry) { Sign = TEXT("!"); Ton = Red; } else if (bSleep) Sign = TEXT("Zz");
	else if (bOwn && C.Hunger > .6f) Pic = 38; else if (bOwn && C.Tired > .75f) { Sign = TEXT("Zz"); Ton = 0x4468B0; } else if (bOwn && C.Old()) { Sign = TEXT("..."); Ton = Red; }
	else if (!bOwn && C.Friendship > .3f) { Sign = TEXT("\x2665"); Ton = 0xE0467A; } else return;
	const float Every = bDown || bAngry ? 3 : 11, T = FMath::Fmod(Time + C.Id * 1.7f, Every); if (T > 2.6f) return;
	const float Pop = FMath::Min3(1.f, T / .18f, (2.6f - T) / .12f), R = (bOwn ? 25 : 19) * FMath::Max(.05f, Pop) * (1 + .12f * FMath::Max(0.f, 1 - FMath::Abs(T - .2f) / .1f));
	At.Y -= R + 12 + FMath::Sin(T * 4) * 2; At.Y = FMath::Max<double>(At.Y, R + 8);
	const FVector2D A[] = { At + FVector2D(-R * .4, R * .75), At + FVector2D(R * .4, R * .75), At + FVector2D(0, R * 1.5) }, B[] = { At + FVector2D(-R * .28, R * .7), At + FVector2D(R * .28, R * .7), At + FVector2D(0, R * 1.3) };
	Disc(At, R + 2.5f, H(Ink)); Poly(A, H(Ink)); Disc(At, R, H(0xF6F8FF)); Poly(B, H(0xF6F8FF));
	if (Pop < .6f) return;
	if (Pic >= 0) Icon(Pic, At.X - R * .68f, At.Y - R * .68f, R * 1.36f); else Text(Sign, At.X, At.Y - R * .72f, R * 1.15f, H(Ton), 1);
}

void ADWHUD::Dial(float X, float Y, float A, float Clock, int32 Day)
{
	if (A < .02f) return;
	X -= (1 - A) * 120; const FVector2D M(X + 30, Y + 30); const bool bNight = Clock < 6 || Clock >= 19;
	Disc(M, 30, H(Ink, .85f * A)); Disc(M, 26, H(bNight ? 0x26347D : 0xF2C14A, A)); Disc(M, 21, H(Ink, A));
	auto Hand = [&](float Turn, float Long, float Thick, uint32 C) { const float V = Turn * 2 * UE_PI - UE_PI / 2; Line(M, M + FVector2D(FMath::Cos(V), FMath::Sin(V)) * Long, Thick, H(C, A)); };
	Hand(Clock / 12, 11, 4, Ice); Hand(FMath::Frac(Clock), 17, 2.5f, Signal); Disc(M, 2.5f, H(Ice, A));
	Clear(FString::Printf(TEXT("Day %d"), Day), X + 70, Y + 8, 19, H(Ice, A)); Clear(Clock < 5 || Clock >= 21 ? TEXT("Night") : Clock < 8 ? TEXT("Morning") : Clock < 16 ? TEXT("Daytime") : TEXT("Evening"), X + 70, Y + 31, 16, H(Dim, A));
}

void ADWHUD::About(const Creature& C, float X, float Y)
{
	static const TCHAR* Stages[] = { TEXT("In-training"), TEXT("Rookie"), TEXT("Champion"), TEXT("Ultimate") }; static const TCHAR* Kinds[] = { TEXT("vaccine"), TEXT("data"), TEXT("virus") };
	static const TCHAR* Stats[] = { TEXT("HP"), TEXT("MP"), TEXT("Attack"), TEXT("Defence"), TEXT("Speed"), TEXT("Brains") };
	TypeMark(int32(C.F().Kind), X, Y + 9, 22); Text(UTF8_TO_TCHAR(C.F().Name.c_str()), X + 34, Y, 32, H(Ice));
	Text(FString::Printf(TEXT("%s, %s type, level %d"), Stages[FMath::Clamp(C.F().Stage, 0, 3)], Kinds[int(C.F().Kind)], C.Level), X, Y + 42, 18, H(Dim), 0, false);
	auto Gauge = [&](const TCHAR* N, float At, float V, FLinearColor Col, const FString& R) { Text(N, X, At, 17, H(Dim), 0, false); Bar(X + 96, At + 5, 250, 12, FMath::Clamp(V, 0.f, 1.f), Col); Text(R, X + 440, At, 17, H(Ice), 2); };
	Gauge(TEXT("HP"), Y + 78, C.Hp / C.Base[Stat::HP], H(Green), FString::Printf(TEXT("%d / %d"), FMath::CeilToInt(C.Hp), FMath::CeilToInt(C.Base[Stat::HP])));
	Gauge(TEXT("MP"), Y + 104, C.Mp / C.Base[Stat::MP], H(Blue), FString::Printf(TEXT("%d / %d"), FMath::CeilToInt(C.Mp), FMath::CeilToInt(C.Base[Stat::MP])));
	Gauge(TEXT("Food"), Y + 130, 1 - C.Hunger, H(C.Hunger > .6f ? Signal : Green), C.Hunger > .6f ? TEXT("hungry") : TEXT("fine")); Gauge(TEXT("Energy"), Y + 156, 1 - C.Tired, H(C.Tired > .75f ? Signal : Green), C.Tired > .75f ? TEXT("tired") : TEXT("fine"));
	Gauge(TEXT("Mood"), Y + 182, C.Mood, H(0xF2C14A), C.Mood > .6f ? TEXT("happy") : C.Mood > .3f ? TEXT("so-so") : TEXT("unhappy"));
	for (int32 I = 2; I < 6; ++I) { const float A = X + (I % 2) * 224, B = Y + 222 + (I / 2 - 1) * 30; Text(Stats[I], A, B, 18, H(Dim), 0, false); Text(FString::FromInt(FMath::RoundToInt(C.Base[Stat(I)])), A + 180, B, 19, H(Ice), 2); }
	const float Left = C.Lifespan - C.Age;
	Text(FString::Printf(TEXT("%.0f days old, %s"), FMath::FloorToFloat(C.Age), Left < 1 ? TEXT("near the end of its life") : *FString::Printf(TEXT("about %.0f left"), Left)), X, Y + 294, 18, H(C.Old() ? Red : Ice), 0, false);
	if (C.Who == Owner::Partner) Text(FString::Printf(TEXT("Life number %d, %d lives left"), C.Generation, C.Lives), X, Y + 320, 18, H(Ice), 0, false);
	else Text(TEXT("If it falls, it is gone for good"), X, Y + 320, 18, H(Dim), 0, false);
	Text(FString::Printf(TEXT("%s  and  %s"), UTF8_TO_TCHAR(C.F().Basic.Name.c_str()), UTF8_TO_TCHAR(C.F().Special.Name.c_str())), X, Y + 354, 18, H(Signal));
	for (int32 G : C.Worn) if (G >= 0) Text(FString(TEXT("Wearing ")) + UTF8_TO_TCHAR(GetGear(G).Name), X, Y + 380, 18, H(Dim), 0, false);
}

// Opens out of the tamer, as World 1's menu does.
void ADWHUD::Menu(const ADWPlayer& P, const ADWWorld& F)
{
	const float G = FMath::InterpEaseOut(0.f, 1.f, P.Grow, 3.f); if (G < .02f) return;
	static const TCHAR* Titles[] = { TEXT("Menu"), TEXT("Partner"), TEXT("Recruit"), TEXT("Bag"), TEXT("Your look"), TEXT("Options"), TEXT("Controls"), TEXT("Training") };
	const bool bClose = P.Page == ADWPlayer::Look || P.Page == ADWPlayer::PartnerPage || P.Page == ADWPlayer::RecruitPage;
	if (!bClose) Rect(0, 0, W, 860, H(Ink, .3f * G));
	const TArray<ADWPlayer::FEntry> E = P.Entries(); dwa::World& S = const_cast<dwa::World&>(F.Sim);
	const float Wi = P.Page == ADWPlayer::Root ? 320 : P.Page == ADWPlayer::PartnerPage || P.Page == ADWPlayer::RecruitPage ? 500 : 480, He = P.Page == ADWPlayer::PartnerPage || P.Page == ADWPlayer::RecruitPage ? 510 : P.Page == ADWPlayer::Controls ? 420 : 100 + E.Num() * 44;
	const FVector2D Goal(P.Page == ADWPlayer::Root ? W / 2 - Wi - 70 : 90, FMath::Max(70.f, 400 - He / 2)); FVector2D From; if (!Place(P.GetActorLocation() + FVector(0, 0, 90), From)) From = FVector2D(W / 2, 430);
	const FVector2D At = FMath::Lerp(From, Goal, G); Panel(At.X, At.Y, Wi * G, He * G, false); if (G < .97f) return;
	const float X = At.X + 28, Y = At.Y + 20; Rect(At.X + 13, At.Y, 90, 4, H(Signal));
	if (P.Page == ADWPlayer::PartnerPage || P.Page == ADWPlayer::RecruitPage) { if (const Creature* C = P.Page == ADWPlayer::PartnerPage ? S.Partner() : S.Recruit()) About(*C, X, Y + 8); }
	else
	{
		Text(Titles[P.Page], X, Y, 26, H(Ice));
		if (P.Page == ADWPlayer::Root) Text(FString::Printf(TEXT("Day %d, %02d:%02d"), int32(F.Sim.Time / DaySeconds + .35f) + 1, int32(F.Clock()), int32(FMath::Frac(F.Clock()) * 6) * 10), At.X + Wi - 24, Y + 8, 16, H(Dim), 2, false);
		if (P.Page == ADWPlayer::Controls)
		{
			static const TCHAR* L[][2] = { { TEXT("WASD"), TEXT("move, Shift to walk") }, { TEXT("C"), TEXT("hold to see status, time and ways out") }, { TEXT("Tab"), TEXT("choose a wild Digimon") }, { TEXT("F"), TEXT("give it a gift") }, { TEXT("1 to 5"), TEXT("orders in a fight") }, { TEXT("E"), TEXT("feed") }, { TEXT("R"), TEXT("use a revival chip") }, { TEXT("G"), TEXT("put gauntlets on or off") }, { TEXT("Q"), TEXT("switch between partner and recruit") }, { TEXT("T"), TEXT("train, at the training building") } };
			for (int32 I = 0; I < 10; ++I) { Text(L[I][0], X, Y + 48 + I * 33, 19, H(Signal)); Text(L[I][1], X + 92, Y + 48 + I * 33, 18, H(Ice), 0, false); }
		}
	}
	for (int32 I = 0; I < E.Num(); ++I)
	{
		const float B = Y + 48 + I * 44; const bool bOn = I == P.Row; const FLinearColor C = H(bOn ? 0x1A0900 : E[I].bOff ? Edge : Ice);
		if (bOn) { const FVector2D Q[] = { { At.X + 12, B }, { At.X + Wi - 14, B }, { At.X + Wi - 26, B + 38 }, { At.X + 12, B + 38 } }; Poly(Q, H(E[I].bOff ? 0x7A4A2A : Signal)); }
		if (E[I].Icon >= 0) Icon(E[I].Icon, X, B + 3, 32);
		Text(E[I].Name, X + (E[I].Icon >= 0 ? 44 : 0), B + 7, 21, C); Text(E[I].Value, At.X + Wi - 40, B + 9, 18, bOn ? C : H(Dim), 2, false);
		if (P.Page != ADWPlayer::Look || I >= DWDisc::PartCount) continue;
		const auto L = ADWPlayer::Colours(I); const int32 N = L.Num() + 1; const float Wd = 290.f / N;      // a row of swatches; the first is the painted colour
		for (int32 V = 0; V < N; ++V)
		{
			const float SX = X + 130 + V * Wd; const bool bPick = P.Wears[I] == V; if (bPick) Rect(SX - 3, B + 5, Wd + 1, 28, H(bOn ? Ink : Ice));
			if (V) Rect(SX, B + 8, Wd - 5, 22, H(L[V - 1])); else { Rect(SX, B + 8, Wd - 5, 22, H(0x2A3570)); Line(FVector2D(SX + 2, B + 28), FVector2D(SX + Wd - 7, B + 10), 2.5f, H(Ice)); }
		}
	}
	const FString Tip = P.Page == ADWPlayer::Root || P.Page == ADWPlayer::Training ? TEXT("Enter chooses, Escape closes") : P.Page == ADWPlayer::Look ? TEXT("Left and right change it, Escape goes back") : E.Num() ? TEXT("Enter chooses, Escape goes back") : TEXT("Escape goes back");
	Clear(Tip, At.X + 14, At.Y + He + 10, 17, H(Dim));
}

void ADWHUD::DrawHUD()
{
	Super::DrawHUD();
	const ADWPlayer* P = Cast<ADWPlayer>(GetOwningPawn());
	const ADWWorld* F = ADWWorld::Get(this);
	if (!P || !F || !Canvas || !Canvas->SizeY) return;
	K = Canvas->SizeY / 860.f; W = Canvas->SizeX / K;
	if (!F->bReady)
	{
		Rect(0, 0, W, 860, H(Ink)); Panel(W / 2 - 400, 220, 800, 270, true);
		Text(TEXT("This game needs your own Digimon World 1, 2 and 3 discs"), W / 2, 238, 32, H(Ice), 1);
		Text(TEXT("Unpack each one, then convert them, from the project folder:"), W / 2, 290, 20, H(Dim), 1, false);
		static const TCHAR* Lines[] = { TEXT("python tools/psxdisc.py <folder with the disc image> dw1     (then dw2, dw3)"), TEXT("python tools/dw1_assets.py"), TEXT("python tools/dw2_assets.py"), TEXT("python tools/dw3_assets.py") };
		for (int32 I = 0; I < 4; ++I) Text(Lines[I], W / 2, 340 + I * 32, 20, H(Signal), 1);
		Text(TEXT("Escape to close"), W / 2, 474, 14, H(Dim), 1, false);
		return;
	}
	const dwa::World& S = F->Sim;
	dwa::World& Sim = const_cast<dwa::World&>(S);

	for (const FDWNumber& N : F->Numbers) { FVector2D At; if (Place(N.At, At)) Text(FString::FromInt(N.Value), At.X, At.Y, 26, N.Colour.CopyWithNewOpacity(1 - FMath::Max(0.f, N.Age - .5f) / .6f), 1); }
	const float Dt = GetWorld()->GetDeltaSeconds(); const bool bHide = P->Interface == 2, bAll = P->Interface == 1 || P->bPeek, bField = !P->bMenu && !P->bTraining, bFight = P->InFight();
	auto Slide = [Dt](float& V, bool bOn) { V = FMath::FInterpConstantTo(V, bOn, Dt, bOn ? 5 : 2.5f); };
	for (const FDWPop& O : F->Pops) { FVector2D At; if (Place(O.At, At)) { const float A = FMath::Clamp((1.4f - O.Age) * 3, 0.f, 1.f); if (A > .5f) Icon(O.Icon, At.X - 30, At.Y - 16, 30); Clear(O.Text, At.X + 4, At.Y - 13, 20, H(Ice, A)); } }
	for (const Creature& C : S.All)
	{
		const ADWCreature* V = F->View(C.Id); FVector2D At;
		if (bField && V && C.Id != P->Target && Distance(C.Pos, S.Player) < 16 && Place(V->GetActorLocation() + FVector(0, 0, V->TopHeight()), At)) Bubble(C, At, S.Time);
	}
	for (const FVector& Way : F->Ways)     // ways out show themselves when you come close
	{
		FVector2D At; const float D = FVector::Dist2D(Way, P->GetActorLocation()); if (!bField || D > (bAll ? 6000 : 650) || !Place(Way + FVector(0, 0, 50 + 8 * FMath::Sin(S.Time * 4)), At)) continue;
		At.X = FMath::Clamp(At.X, 30.f, W - 30); At.Y = FMath::Clamp(At.Y, 40.f, 820.f); const float A = bAll ? 1 : FMath::Clamp((650 - D) / 200, 0.f, 1.f);
		const FVector2D L = At + FVector2D(-11, -8), M = At + FVector2D(0, 4), R = At + FVector2D(11, -8); Line(L, M, 9, H(Ink, A)); Line(M, R, 9, H(Ink, A)); Line(L, M, 4, H(Signal, A)); Line(M, R, 4, H(Signal, A));
	}
	const Creature* T = Sim.Find(P->Target); const ADWCreature* TV = F->View(P->Target);
	if (T && TV && bField)
	{
		FVector2D Hi, Lo; const FVector G = TV->GetActorLocation();
		if (Place(G + FVector(0, 0, TV->TopHeight()), Hi) && Place(G, Lo))
		{
			const float R = FMath::Clamp((Lo.Y - Hi.Y) * .62f, 26.f, 170.f), Q = R * .3f; const FVector2D M((Hi.X + Lo.X) / 2, (Hi.Y + Lo.Y) / 2); const FLinearColor O = H(Signal);
			for (int SX = -1; SX < 2; SX += 2) for (int SY = -1; SY < 2; SY += 2) { const FVector2D C = M + FVector2D(SX * R, SY * R); Line(C, C - FVector2D(SX * Q, 0), 3, O); Line(C, C - FVector2D(0, SY * Q), 3, O); }
			const float X = FMath::Clamp(M.X, 110.f, W - 110), Y = FMath::Clamp(M.Y - R - 46, 10.f, 780.f);
			Clear(FString::Printf(TEXT("%s  %d"), UTF8_TO_TCHAR(T->F().Name.c_str()), T->Level), X, Y, 19, H(Ice), 1);
			Rect(X - 62, Y + 27, 124, 8, H(Ink, .9f)); Rect(X - 60, Y + 29, 120 * FMath::Clamp(T->Hp / T->Base[Stat::HP], 0.f, 1.f), 4, H(Red));
			const float Near = Distance(T->Pos, S.Player);
			if (!bFight) Clear(Near > 4 ? TEXT("1  attack") : FString::Printf(TEXT("1  attack     F  gift (%d)"), P->Gifts), X, M.Y + R + 8, 18, H(Ice), 1);
			if (T->Friendship > 0) Clear(FString::Printf(TEXT("Friendship %d%%"), FMath::RoundToInt(T->Friendship * 100)), X, M.Y + R + (bFight ? 8 : 32), 17, H(Green), 1);
		}
	}

	const Creature* Pa = Sim.Partner(); const Creature* Re = Sim.Recruit(); const bool bR = P->bRecruitSelected && Re;
	auto Matters = [&](const Creature* C) { return C && bField && !bHide && (bAll || bFight || C->Hp < C->Base[Stat::HP] * .5f || C->SinceHurt < 5 || C->Now == Doing::Downed); };
	Slide(PartnerShown, Matters(Pa)); Slide(RecruitShown, Matters(Re));
	if (Pa) Strip(*Pa, 24, 786, PartnerShown, Re && !bR); if (Re) Strip(*Re, Pa && PartnerShown > .02f ? 272 : 24, 786, RecruitShown, bR);
	const float Clock = F->Clock(); auto Turns = [Clock](float At) { return Clock >= At && Clock < At + .2f; };
	Slide(ClockShown, bField && !bHide && (bAll || (F->SinceArrival > .4f && F->SinceArrival < 4) || Turns(6) || Turns(16) || Turns(20)));
	Dial(24, 20, ClockShown, Clock, int32(S.Time / DaySeconds + .35f) + 1);
	if (bField && F->SinceArrival < 3.6f && F->Map.bStage && !F->Map.Code.IsEmpty())
	{
		const float A = FMath::Clamp(FMath::Min(F->SinceArrival - .4f, 3.6f - F->SinceArrival) * 2, 0.f, 1.f), Wd = 60 + 130 * A;
		Clear(F->Map.Code, W / 2, 84, 32, H(Ice, A), 1); Rect(W / 2 - Wd, 128, Wd * 2, 3, H(Signal, A));
	}
	if (bField && bAll && !bHide) { const int32 Items[] = { 38, 49, 12 }, Counts[] = { P->Food, P->Gifts, P->Chips }; for (int32 I = 0; I < 3; ++I) { Icon(Items[I], W - 220 + I * 68, 24, 32); Clear(FString::FromInt(Counts[I]), W - 184 + I * 68, 29, 19, H(Ice)); } }

	float Y = 742; if (bField) for (int32 I = F->Messages.Num() - 1; I >= 0; --I, Y -= 32) { const FDWMessage& M = F->Messages[I]; Clear(M.Text, W / 2, Y, 20, M.Colour.CopyWithNewOpacity(FMath::Clamp(FMath::Min(M.Age * 5, 4 - M.Age), 0.f, 1.f)), 1); }

	const TCHAR* Names[] = { TEXT("Attack"), TEXT("Technique"), TEXT("Defend"), TEXT("Keep away"), TEXT("Your call") };
	const Order Os[] = { Order::Attack, Order::Technique, Order::Defend, Order::KeepAway, Order::Free };
	const Creature* Cm = bR ? Re : Pa; Slide(OrdersShown, bField && bFight && Cm);
	for (int32 I = 0; I < 5 && Cm && OrdersShown > .02f; ++I)
	{
		const bool bOn = Cm->Told == Os[I]; const float OY = 618 + I * 42, A = OrdersShown, X = W - (bOn ? 208 : 186) * A; const FLinearColor C = H(bOn ? 0x1A0900 : Ice, A);
		const FVector2D Q[] = { { X + 12, OY }, { W, OY }, { W, OY + 36 }, { X, OY + 36 } }; Poly(Q, H(bOn ? Signal : Ink, bOn ? A : .68f * A));
		Text(FString::FromInt(I + 1), X + 22, OY + 8, 17, bOn ? C : H(Signal, A)); Text(I == 1 ? FString(UTF8_TO_TCHAR(Cm->F().Special.Name.c_str())) : FString(Names[I]), X + 44, OY + 7, I == 1 ? 17 : 18, C);
	}
	if (bField && P->SinceStart < 12) Clear(TEXT("Escape  menu        C  status"), W / 2, 806, 18, H(Ice, FMath::Clamp(12 - P->SinceStart, 0.f, 1.f)), 1);

	static const TCHAR* Places[] = { TEXT("Endurance run"), TEXT("Meditation"), TEXT("Sparring"), TEXT("Shield drill"), TEXT("Sprints"), TEXT("Puzzles") };
	static const TCHAR* Stats[] = { TEXT("HP"), TEXT("MP"), TEXT("Attack"), TEXT("Defence"), TEXT("Speed"), TEXT("Brains") };
	const int32 Spot = F->Station();
	if (Spot >= 0 && bField && P->ResultAge > 4) Clear(TEXT("T  train at the training building"), W / 2, 690, 21, H(Ice), 1);
	if (P->bTraining)
	{
		Panel((W / 2 + 60) - 300, 640, 600, 190, true); Text(Places[int(P->Trained)], (W / 2 + 60), 656, 28, H(Ice), 1); Text(TEXT("Press Space as the marker crosses the centre"), (W / 2 + 60), 692, 17, H(Dim), 1, false);
		const float X = (W / 2 + 60) - 260; Rect(X, 730, 520, 26, H(0x2A3570)); Rect((W / 2 + 60) - 260 * .32f, 730, 520 * .32f, 26, H(0x26347D)); Rect((W / 2 + 60) - 260 * .16f, 730, 520 * .16f, 26, H(Blue)); Rect((W / 2 + 60) - 260 * .06f, 724, 520 * .06f, 38, H(Signal));
		Rect((W / 2 + 60) + P->Marker * 260 - 3, 718, 6, 50, H(Ice));
		for (int32 I = 0; I < ADWPlayer::Beats; ++I) { const float BX = (W / 2 + 60) - 220 + I * 110; Rect(BX - 45, 784, 90, 28, H(I < P->Beat ? 0x26347D : 0x141D4D)); if (I < P->Beat) Text(GradeNames[int(GradeTiming(P->BeatErrors[I]))], BX, 789, 16, H(Ice), 1); }
	}
	else if (P->ResultAge < 4) { Panel(W / 2 - 190, 260, 380, 116, true); Text(GradeNames[int(P->LastGrade)], W / 2, 274, 42, H(Signal), 1); Text(FString::Printf(TEXT("%s +%.1f"), Stats[int(P->Trained)], P->Gain), W / 2, 332, 22, H(Ice), 1); }
	Menu(*P, *F);
	if (F->Fade > 0) Rect(0, 0, W, 860, FLinearColor(0, 0, 0, F->Fade));
}
