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

void ADWHUD::Card(const Creature& C, float X, float Y, bool bPartner, bool bSelected)
{
	const float Wi = bPartner ? 330 : 290, HP = C.Hp / C.Base[Stat::HP];
	Panel(X, Y, Wi, bPartner ? 176 : 152, bSelected);
	TypeMark(int32(C.F().Kind), X + 16, Y + 17, 16);
	Text(UTF8_TO_TCHAR(C.F().Name.c_str()), X + 40, Y + 10, 23, H(Ice)); Text(FString::Printf(TEXT("Level %d"), C.Level), X + Wi - 16, Y + 15, 16, H(Dim), 2, false);
	const bool bDanger = HP < .3f;
	Text(TEXT("HP"), X + 16, Y + 42, 16, H(Dim), 0, false); Text(FString::Printf(TEXT("%d / %d"), FMath::CeilToInt(C.Hp), FMath::CeilToInt(C.Base[Stat::HP])), X + Wi - 16, Y + 41, 17, H(bDanger ? Red : Ice), 2);
	Bar(X + 16, Y + 64, Wi - 32, 13, HP, H(bDanger ? Red : Green));
	Text(TEXT("MP"), X + 16, Y + 81, 15, H(Dim), 0, false); Bar(X + 48, Y + 88, Wi - 64, 7, C.Mp / C.Base[Stat::MP], H(Blue));
	FString Need; FLinearColor NC = H(Dim);
	if (C.Now == Doing::Downed) { Need = FString::Printf(TEXT("Down! Revive within %.0f s"), FMath::Max(0.f, 8 - C.DownFor)); NC = H(Red); }
	else if (C.Hunger > .6f) { Need = TEXT("Hungry"); NC = H(Signal); }
	else if (C.Tired > .75f) { Need = TEXT("Tired"); NC = H(Signal); }
	else Need = Doings(C);
	Text(Need, X + 16, Y + 103, 17, NC);
	const float Left = C.Lifespan - C.Age;
	Text(FString::Printf(TEXT("Age %.0f days, %s"), FMath::FloorToFloat(C.Age), Left < 1 ? TEXT("near the end") : *FString::Printf(TEXT("about %.0f left"), Left)), X + 16, Y + 125, 16, H(C.Old() ? Red : Dim), 0, false);
	if (bPartner) Text(FString::Printf(TEXT("Life %d   Attack %.0f   Lives %d"), C.Generation, C.AttackWith(C.F().Basic), C.Lives), X + 16, Y + 148, 16, H(Dim), 0, false);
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
	for (const Creature& C : S.All)   // body language first: a small sign over creatures that need something
	{
		const ADWCreature* V = F->View(C.Id); FVector2D At;
		if (!V || C.Id == P->Target || Distance(C.Pos, S.Player) > 24 || !Place(V->GetActorLocation() + FVector(0, 0, V->TopHeight() + 25), At)) continue;
		const bool bAngry = C.Who == Owner::Wild && (C.Now == Doing::Hunt || C.Now == Doing::Guard);
		const TCHAR* Sign = C.Now == Doing::Rest ? TEXT("z z") : bAngry ? TEXT("!") : C.Hunger > .7f ? TEXT("...") : nullptr;
		if (Sign) Text(Sign, At.X, At.Y - 14, 22, H(bAngry ? Red : Ice), 1);
	}

	for (const FVector& Way : F->Ways)     // arrows bob over the ways out
	{
		FVector2D At; if (FVector::Dist2D(Way, P->GetActorLocation()) > 1500 || !Place(Way + FVector(0, 0, 60 + 8 * FMath::Sin(S.Time * 4)), At)) continue;
		At.X = FMath::Clamp(At.X, 30.f, W - 30); At.Y = FMath::Clamp(At.Y, 40.f, 800.f);
		const FVector2D A[] = { At + FVector2D(-15, -12), At + FVector2D(15, -12), At + FVector2D(0, 10) }; const FVector2D B[] = { At + FVector2D(-10, -9), At + FVector2D(10, -9), At + FVector2D(0, 5) };
		Poly(A, H(Ink)); Poly(B, H(Signal));
	}
	const Creature* T = Sim.Find(P->Target); const ADWCreature* TV = F->View(P->Target);
	if (T && TV)
	{
		FVector2D Hi, Lo; const FVector G = TV->GetActorLocation();
		if (Place(G + FVector(0, 0, TV->TopHeight() + 12), Hi) && Place(G - FVector(0, 0, 10), Lo))
		{
			const float R = FMath::Clamp((Lo.Y - Hi.Y) * .6f, 24.f, 190.f), Q = R * .35f; const FVector2D M((Hi.X + Lo.X) / 2, FMath::Clamp((Hi.Y + Lo.Y) / 2, R + 12, 848 - R)); const FLinearColor O = H(Signal);
			for (int SX = -1; SX < 2; SX += 2) for (int SY = -1; SY < 2; SY += 2) { const FVector2D C = M + FVector2D(SX * R, SY * R); Line(C, C - FVector2D(SX * Q, 0), 4, O); Line(C, C - FVector2D(0, SY * Q), 4, O); }
			const FVector2D Box(FMath::Clamp(M.X + R + 40, 440.f, W - 290), FMath::Clamp(M.Y - R - 70, 70.f, 470.f));
			Line(FVector2D(M.X + R, M.Y - R), Box + FVector2D(0, 50), 2, O);
			Panel(Box.X, Box.Y, 270, 112, true); TypeMark(int32(T->F().Kind), Box.X + 16, Box.Y + 17, 16);
			Text(UTF8_TO_TCHAR(T->F().Name.c_str()), Box.X + 40, Box.Y + 10, 22, H(Ice)); Text(FString::Printf(TEXT("Level %d"), T->Level), Box.X + 254, Box.Y + 14, 16, H(Dim), 2, false);
			Bar(Box.X + 16, Box.Y + 43, 238, 12, T->Hp / T->Base[Stat::HP], H(Red));
			Text(Doings(*T) + (T->Friendship > 0 ? FString::Printf(TEXT(", friendship %d%%"), FMath::RoundToInt(T->Friendship * 100)) : FString()), Box.X + 16, Box.Y + 62, 16, H(Ice), 0, false);
			Text(T->Wins > 0 ? FString::Printf(TEXT("Has beaten your team %d time%s"), T->Wins, T->Wins > 1 ? TEXT("s") : TEXT("")) : FString::Printf(TEXT("About %.0f days of life left"), FMath::Max(0.f, T->Lifespan - T->Age)), Box.X + 16, Box.Y + 83, 16, H(Dim), 0, false);
		}
	}

	const float Clock = F->Clock();
	Panel(24, 20, 214, 42); Text(FString::Printf(TEXT("Day %d"), int32(S.Time / DaySeconds + .35f) + 1), 42, 29, 19, H(Ice)); Text(FString::Printf(TEXT("%02d:%02d"), int32(Clock), int32(FMath::Frac(Clock) * 6) * 10), 220, 31, 17, H(Dim), 2, false);
	Panel(24, 68, 214, 46);
	const int32 Items[] = { 38, 49, 12 }, Counts[] = { P->Food, P->Gifts, P->Chips };
	for (int32 I = 0; I < 3; ++I) { Icon(Items[I], 38 + I * 64, 76, 30); Text(FString::FromInt(Counts[I]), 72 + I * 64, 80, 19, H(Ice)); }

	const Creature* Pa = Sim.Partner(); const Creature* Re = Sim.Recruit(); const bool bR = P->bRecruitSelected && Re;
	if (Pa) Card(*Pa, 24, 660, true, Re && !bR);
	if (Re && !P->bTraining) Card(*Re, 370, 684, false, bR);

	float Y = 128;
	for (const FDWMessage& M : F->Messages) { const float A = FMath::Clamp(6 - M.Age, 0.f, 1.f); const float Wide = Text(M.Text, 0, -90, 18, H(Ice)); Rect(24, Y, Wide + 24, 30, H(Ink, .8f * A)); Text(M.Text, 36, Y + 4, 18, M.Colour.CopyWithNewOpacity(A)); Y += 34; }

	const TCHAR* Names[] = { TEXT("Attack"), TEXT("Technique"), TEXT("Defend"), TEXT("Keep away"), TEXT("Your call") };
	const Order Os[] = { Order::Attack, Order::Technique, Order::Defend, Order::KeepAway, Order::Free };
	const Creature* Cm = bR ? Re : Pa;
	float OY = 560;
	const bool bOrders = P->InFight() && !P->bTraining;
	for (int32 I = 0; I < 5 && Cm && bOrders; ++I)
	{
		const bool bOn = Cm->Told == Os[I]; const float Wi = bOn ? 290 : 250, He = bOn ? 54 : 46;
		const FVector2D Q[] = { { W - Wi + 20, OY }, { W, OY }, { W, OY + He }, { W - Wi, OY + He } }; Poly(Q, H(bOn ? Signal : Ink, bOn ? 1 : .94f));
		const FLinearColor C = H(bOn ? 0x1A0900 : Ice);
		Text(FString::FromInt(I + 1), W - Wi + 40, OY + (bOn ? 15 : 12), 18, C); Text(I == 1 ? FString(UTF8_TO_TCHAR(Cm->F().Special.Name.c_str())) : FString(Names[I]), W - Wi + 68, OY + (bOn ? 10 : 9), bOn ? 25 : 20, C);
		OY += He + 6;
	}
	if (P->HelpFor > 0) Rect(W - 760, 20, 760, 30, H(Ink, .8f)); else Text(TEXT("H  keys"), W - 24, 24, 16, H(Ice, .8f), 2, false);
	if (P->HelpFor > 0) Text(TEXT("WASD move   1-5 orders   Tab target   F gift   E feed   R revive   G gauntlets   Q switch   Shift walk"), W - 24, 24, 16, H(Ice), 2, false);

	static const TCHAR* Places[] = { TEXT("Boulder"), TEXT("Waterfall"), TEXT("Log"), TEXT("Punching bag"), TEXT("Track"), TEXT("Blackboard") };
	static const TCHAR* Stats[] = { TEXT("HP"), TEXT("MP"), TEXT("Attack"), TEXT("Defence"), TEXT("Speed"), TEXT("Brains") };
	const int32 Spot = F->Station();
	if (Spot >= 0 && !P->bTraining && P->ResultAge > 4) { Panel(W / 2 - 170, 600, 340, 50, true); Text(FString::Printf(TEXT("T   %s: train %s"), Places[Spot], Stats[int(ADWPlayer::StatOf(Spot))]), W / 2, 613, 19, H(Ice), 1); }
	if (P->bTraining)
	{
		Panel((W / 2 + 60) - 300, 640, 600, 190, true); Text(Places[FMath::Max(0, Spot)], (W / 2 + 60), 656, 28, H(Ice), 1); Text(TEXT("Press Space as the marker crosses the centre"), (W / 2 + 60), 692, 17, H(Dim), 1, false);
		const float X = (W / 2 + 60) - 260; Rect(X, 730, 520, 26, H(0x2A3570)); Rect((W / 2 + 60) - 260 * .32f, 730, 520 * .32f, 26, H(0x26347D)); Rect((W / 2 + 60) - 260 * .16f, 730, 520 * .16f, 26, H(Blue)); Rect((W / 2 + 60) - 260 * .06f, 724, 520 * .06f, 38, H(Signal));
		Rect((W / 2 + 60) + P->Marker * 260 - 3, 718, 6, 50, H(Ice));
		for (int32 I = 0; I < ADWPlayer::Beats; ++I) { const float BX = (W / 2 + 60) - 220 + I * 110; Rect(BX - 45, 784, 90, 28, H(I < P->Beat ? 0x26347D : 0x141D4D)); if (I < P->Beat) Text(GradeNames[int(GradeTiming(P->BeatErrors[I]))], BX, 789, 16, H(Ice), 1); }
	}
	else if (P->ResultAge < 4) { Panel(W / 2 - 190, 260, 380, 116, true); Text(GradeNames[int(P->LastGrade)], W / 2, 274, 42, H(Signal), 1); Text(FString::Printf(TEXT("%s +%.1f"), Stats[int(P->Trained)], P->Gain), W / 2, 332, 22, H(Ice), 1); }
	if (F->Fade > 0) Rect(0, 0, W, 860, FLinearColor(0, 0, 0, F->Fade));
}
