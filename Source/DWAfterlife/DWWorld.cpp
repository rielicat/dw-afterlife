#include "DWWorld.h"
#include "DWCreature.h"
#include "DWFigure.h"
#include "Components/DirectionalLightComponent.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

using namespace dwa;

static const FLinearColor Elements[] = {       // fire, battle, air, earth, ice, machine, filth
	{ 1, .32f, .04f }, { 1, .8f, .25f }, { .45f, .85f, 1 }, { .9f, .55f, .2f }, { .35f, .7f, 1 }, { .75f, .5f, 1 }, { .55f, .9f, .2f } };
static const float FarAway = 200000;           // original units; everything without ground behind it is drawn here
static const int32 Park = 3330;
static float GroundDepth(const DWDisc::FMap& M, const FVector3f& Ray);
static const FVector2f TrainingDoor(930, 385);   // where Central Park's training building opens, in its painting

ADWWorld::ADWWorld()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>("Root");
	auto Mesh = [this](const TCHAR* Name) { auto* M = CreateDefaultSubobject<UProceduralMeshComponent>(Name); M->SetupAttachment(RootComponent); M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetCastShadow(false); return M; };
	Backdrop = Mesh(TEXT("Backdrop")); Blots = Mesh(TEXT("Blots")); Glitter = Mesh(TEXT("Glitter"));
	Blots->SetTranslucentSortPriority(-1); Glitter->SetTranslucentSortPriority(1000); Glitter->BoundsScale = 50;
	Sun = CreateDefaultSubobject<UDirectionalLightComponent>("Sun"); Sun->SetupAttachment(RootComponent); Sun->SetMobility(EComponentMobility::Movable);
	Sun->DynamicShadowDistanceMovableLight = 60000; Sun->LightSourceAngle = 2.5f;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> B(TEXT("/Game/Materials/M_Backdrop")), P(TEXT("/Game/Materials/M_Piece")), A(TEXT("/Game/Materials/M_Blot")), S(TEXT("/Game/Materials/M_Spark"));
	BackdropBase = B.Object; PieceBase = P.Object; BlotBase = A.Object; SparkBase = S.Object;
}

ADWWorld* ADWWorld::Get(const UObject* Context)
{
	for (TActorIterator<ADWWorld> It(Context->GetWorld()); It; ++It) return *It;
	return nullptr;
}
ADWCreature* ADWWorld::View(int32 Id) const { const auto* V = Views.Find(Id); return V ? V->Get() : nullptr; }
void ADWWorld::Say(const FString& Text, FLinearColor Colour)
{
	if (Messages.Num() && Messages.Last().Text == Text) { Messages.Last().Age = 0; return; }
	Messages.Add({ Text, Colour }); if (Messages.Num() > 2) Messages.RemoveAt(0);
}
FLinearColor ADWWorld::LightAt(FVector At) const
{
	const FVector O = At * DWDisc::UnitsPerMetre / 100; const FLinearColor C = Map.Nearby(Map.Project(FVector3f(O.X, -O.Z, -O.Y)));
	const float L = FMath::Max(.004f, C.GetLuminance()); auto Hue = [L](float V) { return FMath::Lerp(1.f, FMath::Clamp(V / L, .5f, 1.6f), .2f); };
	return FLinearColor(Hue(C.R), Hue(C.G), Hue(C.B)) * FMath::Lerp(.66f, 1.04f, FMath::SmoothStep(.005f, .22f, L)) * Shade;
}
float ADWWorld::Clock() const { return FMath::Frac(Sim.Time / DaySeconds + .35f) * 24; }

void ADWWorld::BeginPlay()
{
	Super::BeginPlay();
	if (!DWDisc::Ready()) return;       // the HUD explains what to do
	uint32 Seed = FMath::Rand() + 1; FParse::Value(FCommandLine::Get(), TEXT("DWSeed="), Seed);
	for (int32 I = 0; I < CoreForms; ++I) DWDisc::FormFor(Forms()[I].Model);
	Icons = DWDisc::Texture(TEXT("items.png"));
	Sim.Start(Seed, 0);
	float At; if (FParse::Value(FCommandLine::Get(), TEXT("DWHour="), At)) Sim.Time = FMath::Frac(At / 24 + .65f) * DaySeconds;      // for checking evening and night
	int32 First = Park; FParse::Value(FCommandLine::Get(), TEXT("DWMap="), First);
	bReady = Travel(First, 0);
}

// ---- places ----

int32 ADWWorld::Mark(Vec P) const
{
	const int32 S = Map.Side, X = FMath::FloorToInt(P.X / Map.Cell) + S / 2, Y = FMath::FloorToInt(P.Y / Map.Cell) + S / 2;
	return Map.Ground.Num() == S * S && X >= 0 && Y >= 0 && X < S && Y < S ? Map.Ground[Y * S + X] : 128;
}
int32 ADWWorld::Station() const
{
	return Map.Id == Park && FVector::Dist2D(Ground(Sim.Player), TrainingPlace()) < 260 ? 0 : -1;
}
FVector ADWWorld::TrainingPlace() const
{
	if (Map.Id != Park) return FVector::ZeroVector;
	const FVector3f R = Map.Ray(TrainingDoor.X, TrainingDoor.Y);
	return FVector(DWDisc::ToEngine(Map.Eye + R * GroundDepth(Map, R)));
}

void ADWWorld::TravelSoon(int32 Id, int32 Door) { if (NextMap >= 0) return; NextMap = Id; NextDoor = Door; FadeTo = 1; }
bool ADWWorld::Travel(int32 Id, int32 Door)
{
	DWDisc::FMap M;
	if (!DWDisc::LoadMap(Id, M)) return false;
	const bool bNew = M.Id != Map.Id; Map = MoveTemp(M);
	Region R; R.Id = Id; R.Side = Map.Side; R.Cell = Map.Cell; R.Walk.resize(Map.Ground.Num());
	for (int32 I = 0; I < Map.Ground.Num(); ++I) R.Walk[I] = Map.Ground[I] < 128;
	const bool bPeople = Map.Code.StartsWith(TEXT("TWN")) || Map.Code.StartsWith(TEXT("ROOM")) || Map.Code.StartsWith(TEXT("TEND")) || Map.Code.StartsWith(TEXT("MGEN"));   // towns and houses
	if (Map.bStage) for (const FIntPoint& C : Map.Creatures) { const int32 F = DWDisc::FormFor(C.X); if (F >= 0) R.Roster.push_back({ F, FMath::Clamp(C.Y, 1, 60) }); }
	else if (!bPeople) for (const FIntPoint& C : Map.Creatures)
	{
		const int32 F = C.Y < 9000 ? DWDisc::FormFor(C.X) : -1;        // the rest are shopkeepers and story characters
		if (F >= 0 && GetForm(F).Stage < 3) R.Roster.push_back({ F, FMath::Clamp(FMath::RoundToInt(C.Y / 130.f), 2, 40) });
	}
	Ways.Reset();
	for (int32 N = Map.FirstExit; N < Map.FirstExit + Map.Exits; ++N)
	{
		FVector Sum(0); int32 Count = 0;
		for (int32 I = 0; I < Map.Ground.Num(); ++I) if (Map.Ground[I] == N) { Sum += Map.Middle(I); ++Count; }
		if (Count) Ways.Add(Sum / Count);
	}
	R.Crowd = R.Roster.empty() ? 0 : Map.bStage ? 10 : FMath::Min<int32>(R.Roster.size(), 6); R.Plants = !R.Crowd ? 0 : Map.bStage ? 7 : 4;
	const DWDisc::FEntrance E = Map.Doors.IsValidIndex(Door) ? Map.Doors[Door] : Map.Doors.Num() ? Map.Doors[0] : DWDisc::FEntrance{};
	R.Enter = { E.X / DWDisc::UnitsPerMetre, -E.Z / DWDisc::UnitsPerMetre };
	for (auto& V : Views) V.Value->Destroy();
	for (ADWCreature* G : Ghosts) G->Destroy();
	Views.Reset(); Ghosts.Reset(); Plans.Reset(); Shots.Reset(); Sparks.Reset(); Numbers.Reset(); Pops.Reset();
	Sim.Enter(R);
	BuildScenery();
	if (bNew) SinceArrival = 0;
	return true;
}

// ---- scenery ----
// The original world is painted pictures seen by a fixed camera. The picture is laid over the ground as seen from
// exactly that point, so 3D characters stand in it and drop real shadows. Trees and walls in front are separate pieces.

static float GroundDepth(const DWDisc::FMap& M, const FVector3f& Ray)
{
	const float T = Ray.Y > 1e-4f ? -M.Eye.Y / Ray.Y : FarAway;
	return FMath::Clamp(T, 10.f, FarAway);
}

// In front of anything that can stand on this map, yet behind the camera's own nose.
static float NearDepth(const DWDisc::FMap& M) { return FMath::Abs(M.Eye.Y) * 2 * .6f; }

void ADWWorld::BuildScenery()
{
	Front = nullptr; FrontSkin = nullptr;
	Scenes.Reset(); Sheets.Reset(); Papers.Reset();
	for (int32 H = 0; H < FMath::Max(1, Map.Hours); ++H)
	{
		UTexture2D* Fine = DWDisc::Texture(FString::Printf(TEXT("maps/%03d_%dhd.jpg"), Map.Id, H));      // restored by tools/improve_art.py, when it has been run
		Scenes.Add(Fine ? Fine : DWDisc::Texture(FString::Printf(TEXT("maps/%03d_%d.jpg"), Map.Id, H)));
		Sheets.Add(Map.Pieces.Num() ? DWDisc::Texture(FString::Printf(TEXT("maps/%03d_%dp.png"), Map.Id, H)) : nullptr);
	}
	TArray<FVector> P, N; TArray<int32> T; TArray<FVector2D> UV; const int32 Step = 8, NX = Map.W / Step, NY = Map.H / Step;
	for (int32 Y = 0; Y <= NY; ++Y) for (int32 X = 0; X <= NX; ++X)
	{
		const FVector3f R = Map.Ray(X * Step, Y * Step);
		P.Add(FVector(DWDisc::ToEngine(Map.Eye + R * GroundDepth(Map, R)))); N.Add(FVector::UpVector); UV.Add(FVector2D(float(X) / NX, float(Y) / NY));
		if (X < NX && Y < NY) { const int32 I = P.Num() - 1; T.Append({ I, I + 1, I + NX + 2, I, I + NX + 2, I + NX + 1 }); }
	}
	// Both windings would light differently, so keep the one that faces the sky.
	const FVector Face = (P[T[2]] - P[T[0]]) ^ (P[T[1]] - P[T[0]]);
	if (Face.Z < 0) for (int32 I = 0; I < T.Num(); I += 3) Swap(T[I + 1], T[I + 2]);
	Backdrop->ClearAllMeshSections(); Backdrop->CreateMeshSection_LinearColor(0, P, T, N, UV, {}, {}, false);
	Scene = UMaterialInstanceDynamic::Create(BackdropBase, this); Backdrop->SetMaterial(0, Scene); Papers.Add(Scene);

	for (UProceduralMeshComponent* V : PieceViews) V->DestroyComponent();
	PieceViews.Reset(); PieceInfo.Reset();
	TArray<int32> Order; TArray<float> Depth;
	for (int32 I = 0; I < Map.Pieces.Num(); ++I) { float D; Map.Project(Map.Pieces[I].At, &D); if (Map.Pieces[I].At.Y == 10000 || D < 10) D = FarAway; Depth.Add(D); Order.Add(I); }
	Order.StableSort([&Depth](int32 A, int32 B) { return Depth[A] > Depth[B]; });
	for (int32 I = 0; I < Map.Pieces.Num(); ++I)
	{
		auto* V = NewObject<UProceduralMeshComponent>(this); V->SetupAttachment(RootComponent); V->SetCollisionEnabled(ECollisionEnabled::NoCollision); V->SetCastShadow(false);
		V->SetTranslucentSortPriority(Map.Pieces[I].Blend == 12 ? 301 : FMath::Min(299, Order.IndexOfByKey(I))); V->RegisterComponent();
		PieceViews.Add(V); PieceInfo.Add({ I }); DrawPiece(I, true);
		auto* Skin = UMaterialInstanceDynamic::Create(PieceBase, this);
		V->SetMaterial(0, Skin); Papers.Add(Skin);
	}
	if (Map.bFront)
	{
		auto* V = NewObject<UProceduralMeshComponent>(this); V->SetupAttachment(RootComponent); V->SetCollisionEnabled(ECollisionEnabled::NoCollision); V->SetCastShadow(false);
		V->SetTranslucentSortPriority(300); V->RegisterComponent(); PieceViews.Add(V);
		TArray<FVector> FP, FN; TArray<FVector2D> FUV;
		for (int32 K = 0; K < 4; ++K) { const float A = K == 1 || K == 2, B = K > 1; FP.Add(FVector(DWDisc::ToEngine(Map.Eye + Map.Ray(Map.W * A, Map.H * B) * NearDepth(Map)))); FN.Add(FVector::UpVector); FUV.Add(FVector2D(A, B)); }
		V->CreateMeshSection_LinearColor(0, FP, { 0, 1, 2, 0, 2, 3 }, FN, FUV, {}, {}, false);
		Front = DWDisc::Texture(FString::Printf(TEXT("maps/%03d_fhd.png"), Map.Id)); if (!Front) Front = DWDisc::Texture(FString::Printf(TEXT("maps/%03d_f.png"), Map.Id)); FrontSkin = UMaterialInstanceDynamic::Create(PieceBase, this);
		FrontSkin->SetTextureParameterValue(TEXT("Tex"), Front); FrontSkin->SetTextureParameterValue(TEXT("Next"), Front); V->SetMaterial(0, FrontSkin);
	}
	const float C = Clock(); SetHour(Map.Hours < 3 ? 0 : C >= 6 && C < 16 ? 0 : C >= 16 && C < 20 ? 1 : 2, true);

	const FVector R = FVector(DWDisc::Turned(Map.Right)), F = FVector(DWDisc::Turned(Map.Forward)).GetSafeNormal2D();
	const FVector Beam = (R * .5f + F * .3f - FVector::UpVector).GetSafeNormal();
	Sun->SetWorldRotation(Beam.Rotation()); Sun->SetIntensity(UE_PI / FMath::Max(.2f, float(-Beam.Z)));   // open ground keeps exactly the painted colour
	Sun->SetLightColor(FLinearColor::White);
	// Seen from 400 m away everything sits in the last shadow cascades, so those must be as fine as the near ones.
	Sun->SetDynamicShadowDistanceMovableLight(Map.bStage ? 50000 : 60000); Sun->SetCascadeDistributionExponent(Map.bStage ? 1 : 3); Sun->SetDynamicShadowCascades(Map.bStage ? 10 : 4);
}

void ADWWorld::DrawPiece(int32 I, bool bNew)
{
	const DWDisc::FPiece& Q = Map.Pieces[I]; const FVector4f& U = Q.Frames[PieceInfo[I].Frame].UV;
	float D; Map.Project(Q.At, &D); if (Q.At.Y == 10000 || D < 10) D = FarAway;
	const int32 NX = FMath::Max(1, Q.W / 12), NY = FMath::Max(1, Q.H / 12);
	TArray<FVector> P, N; TArray<int32> T; TArray<FVector2D> UV;
	for (int32 Y = 0; Y <= NY; ++Y) for (int32 X = 0; X <= NX; ++X)
	{
		const float A = float(X) / NX, B = float(Y) / NY; const FVector3f R = Map.Ray(Q.X + Q.W * A, Q.Y + Q.H * B);
		float At = D; const float G = GroundDepth(Map, R);
		if (Q.Blend == 11) At = R.Z > 1e-4f ? (Q.At.Z - Map.Eye.Z) / R.Z : FarAway;      // an upright wall on the line it stands on
		else if (Q.Blend == 12) At = NearDepth(Map) * .99f;
		P.Add(FVector(DWDisc::ToEngine(Map.Eye + R * FMath::Min(At, G - FMath::Min(G * .003f, 8.f)))));      // never behind the painted ground
		N.Add(FVector::UpVector); UV.Add(FVector2D(FMath::Lerp(U.X, U.Z, A), FMath::Lerp(U.Y, U.W, B)));
		if (X < NX && Y < NY) { const int32 K = P.Num() - 1; T.Append({ K, K + 1, K + NX + 2, K, K + NX + 2, K + NX + 1 }); }
	}
	if (bNew) PieceViews[I]->CreateMeshSection_LinearColor(0, P, T, N, UV, {}, {}, false);
	else PieceViews[I]->UpdateMeshSection_LinearColor(0, P, N, UV, {}, {});
}

void ADWWorld::SetHour(int32 H, bool bNow)
{
	H = FMath::Clamp(H, 0, Scenes.Num() - 1);
	const int32 Was = bNow ? H : Hour;
	for (UMaterialInstanceDynamic* M : Papers)
	{
		const auto& From = M == Scene ? Scenes : Sheets;
		if (From[Was]) M->SetTextureParameterValue(TEXT("Tex"), From[Was]);
		if (From[H]) M->SetTextureParameterValue(TEXT("Next"), From[H]);
		M->SetScalarParameterValue(TEXT("Mix"), 0);
	}
	Mix = bNow || Was == H ? 1 : 0;
	const FVector3f A = Map.Tint[Was], B = Map.Tint[H]; Shade = FLinearColor(A.X, A.Y, A.Z); Hour = H; if (bNow) Shade = FLinearColor(B.X, B.Y, B.Z);
}

// ---- effects ----

void ADWWorld::Burst(FVector At, int32 Count, FLinearColor C, float Speed, float Size, bool bSquare)
{
	for (int32 K = 0; K < Count; ++K)
	{
		const float L = FMath::FRandRange(.25f, .6f);
		Sparks.Add({ At, FMath::VRand() * Speed * FMath::FRandRange(.3f, 1.f), Size * FMath::FRandRange(.5f, 1.2f), L, L, C * FMath::FRandRange(.7f, 1.4f), bSquare, 1 });
	}
}
void ADWWorld::Rise(FVector At, float Height, int32 Count)     // a column of data, for evolution, rebirth and death
{
	for (int32 K = 0; K < Count; ++K)
	{
		const float A = FMath::FRand() * 2 * UE_PI, R = Height * FMath::FRandRange(.1f, .55f), L = FMath::FRandRange(.5f, 1.5f);
		Sparks.Add({ At + FVector(FMath::Cos(A) * R, FMath::Sin(A) * R, FMath::FRand() * Height), FVector(-FMath::Sin(A) * 60, FMath::Cos(A) * 60, FMath::FRandRange(60.f, 260.f)), FMath::FRandRange(3.f, 9.f), L, L, K % 3 ? FLinearColor(.2f, .6f, 1) * 1.6f : FLinearColor(.9f, 1, 1) * 1.3f, true, -.3f });
	}
}

void ADWWorld::Hit(const Happening& H)
{
	ADWCreature* V = View(H.Who); ADWCreature* A = View(H.Other);
	const Creature* Victim = Sim.Find(H.Who); const Creature* From = Sim.Find(H.Other);
	if (!V) return;
	const bool bMine = Victim && Victim->Who != Owner::Wild, bSpecial = H.bSpecial;
	const Technique* Tech = From ? &(bSpecial ? From->F().Special : From->F().Basic) : nullptr;
	const int32 E = Tech ? FMath::Clamp(Tech->Element, 0, 6) : 1, Amount = FMath::RoundToInt(H.Amount);
	TWeakObjectPtr<ADWCreature> To = V, By = A;
	auto Land = [this, To, E, Amount, bMine, bSpecial]
	{
		ADWCreature* X = To.Get(); if (!X) return;
		if (X->Dying <= 0) X->Flinch(bSpecial);
		Numbers.Add({ X->GetActorLocation() + FVector(0, 0, X->TopHeight()), Amount, bMine ? Hex(0xFF4D6D) : Hex(0xFFFFFF), 0, bSpecial });
		Burst(X->Middle(), bSpecial ? 46 : 14, Elements[E] * 2, bSpecial ? 420 : 240, bSpecial ? 26 : 14);
		if (bSpecial) Burst(X->Middle(), 14, FLinearColor(1, 1, .9f), 120, 46);
	};
	if (A && Tech) A->Attack(Tech->Anim, V->GetActorLocation());
	if (A && Tech && Tech->Reach > 2) Later(.55f, [this, To, By, E, Land] { if (By.IsValid() && To.IsValid()) Shots.Add({ To, By->Figure->Mouth(), E, Land }); });
	else Later(.35f, Land);
}

void ADWWorld::ReadLog()
{
	const FLinearColor Ice = Hex(0xE9EFFF), Signal = Hex(0xFF7A1A), Red = Hex(0xFF4D6D), Green = Hex(0x3DDC84);
	for (const Happening& H : Sim.TakeLog())
	{
		ADWCreature* V = View(H.Who); const Creature* C = Sim.Find(H.Who);
		const bool bMine = C && C->Who != Owner::Wild;
		const FString Text = UTF8_TO_TCHAR(H.Text.c_str());
		TWeakObjectPtr<ADWCreature> W = V;
		switch (H.What)
		{
		case Event::Hit: Hit(H); break;
		case Event::Died: case Event::OldAge:
			if (V) { Views.Remove(H.Who); Ghosts.Add(V); if (H.What == Event::Died) { V->Dying = -.75f; Later(2.3f, [this, W] { if (W.IsValid()) Rise(W->GetActorLocation(), 120, 50); }); } else Rise(V->GetActorLocation(), 120, 60); }
			Say(Text, Text.StartsWith(TEXT("Your")) ? Red : Ice);
			break;
		case Event::Evolved: case Event::Reborn: if (V) Rise(V->GetActorLocation(), V->TopHeight() * 1.4f, 130); Say(Text, Signal); if (bMine) Later(1.1f, [W] { if (W.IsValid()) W->Cheer(); }); break;
		case Event::Recruited: Say(Text, Green); if (V) { V->Cheer(); Burst(V->Middle(), 30, Green, 200, 12, true); } break;
		case Event::Downed: Say(Text + TEXT(" Use a revival chip"), Red); break;
		case Event::Ignored: if (bMine) Say(Text, Red); break;
		case Event::LevelUp: if (bMine) { Say(Text, Green); Later(1, [W] { if (W.IsValid()) W->Cheer(); }); } break;
		default: break;
		}
	}
}

void ADWWorld::DrawSparks(float Dt)
{
	for (FDWSpark& S : Sparks) { S.Life -= Dt; S.Vel.Z -= 300 * S.Pull * Dt; S.Vel *= 1 - FMath::Min(1.f, 1.5f * Dt); S.At += S.Vel * Dt; }
	Sparks.RemoveAll([](const FDWSpark& S) { return S.Life <= 0; });
	TArray<FVector> P, N; TArray<int32> T; TArray<FVector2D> UV; TArray<FLinearColor> Col;
	const FVector R = FVector(DWDisc::Turned(Map.Right)), U = -FVector(DWDisc::Turned(Map.Down));
	auto Quad = [&](const FVector& At, float S, FLinearColor C, bool bSquare)
	{
		const int32 I = P.Num();
		P.Append({ At - R * S - U * S, At + R * S - U * S, At + R * S + U * S, At - R * S + U * S });
		if (bSquare) UV.Append({ { .5, .5 }, { .5, .5 }, { .5, .5 }, { .5, .5 } }); else UV.Append({ { 0, 1 }, { 1, 1 }, { 1, 0 }, { 0, 0 } });
		for (int32 K = 0; K < 4; ++K) { Col.Add(C); N.Add(U); }
		T.Append({ I, I + 1, I + 2, I, I + 2, I + 3 });
	};
	for (const FDWSpark& S : Sparks) { const float L = S.Life / S.Full; Quad(S.At, S.Size * (S.bSquare ? L : .5f + .5f * L), FLinearColor(S.Colour.R, S.Colour.G, S.Colour.B, FMath::Min(1.f, L * 1.6f)), S.bSquare); }
	Glitter->ClearAllMeshSections();
	if (P.Num()) { Glitter->CreateMeshSection_LinearColor(0, P, T, N, UV, Col, {}, false); Glitter->SetMaterial(0, SparkBase); }
}

int32 ADWWorld::FruitKind(int32 Plant)
{
	static const int32 Kinds[] = { 49, 44, 43, 55, 51, 48 };       // berries, mushrooms, greens and a banana, from the original pictures
	return Kinds[Plant % 6];
}
void ADWWorld::DrawFruit()
{
	const int32 Count = Sim.Plants.size();
	while (Crops.Num() < Count) { auto* F = NewObject<UDWFigure>(this); F->SetupAttachment(RootComponent); F->RegisterComponent(); Crops.Add(F); }
	const float Towards = (-DWDisc::Turned(Map.Forward)).Rotation().Yaw - 90;
	for (int32 I = 0; I < Crops.Num(); ++I)
	{
		UDWFigure* V = Crops[I]; const bool bShow = I < Count && Sim.Plants[I].Amount > .25f; V->SetVisibility(bShow); if (!bShow) continue;
		const Food& F = Sim.Plants[I]; const bool bRipe = F.Amount > .95f; const FVector At = Ground(F.Pos);
		V->Show(2000 + FruitKind(I)); V->Tint = LightAt(At); V->SetWorldScale3D(FVector(1.3f * FMath::Lerp(.45f, 1.f, F.Amount)));
		V->SetWorldLocationAndRotation(At, FRotator(0, Towards + FMath::Sin(I * 2.4f) * 30, 0));
		if (bRipe && FMath::FRand() < .012f) Sparks.Add({ At + FVector(0, 0, 45) + FMath::VRand() * 22, FVector(0, 0, 14), 9, .7f, .7f, FLinearColor(1, .95f, .6f), false, 0 });   // ripe: a glint now and then
	}
}

void ADWWorld::DrawBlots()
{
	TArray<FVector> P, N; TArray<int32> T; TArray<FVector2D> UV; TArray<FLinearColor> Col;
	const FVector Lift = -FVector(DWDisc::Turned(Map.Forward)) * 3;         // a hair towards the eye, so the ground never hides it
	auto Blot = [&](FVector At, float R, float A)
	{
		const int32 I = P.Num(); At.Z = 0; At += Lift;
		P.Append({ At + FVector(-R, -R, 0), At + FVector(R, -R, 0), At + FVector(R, R, 0), At + FVector(-R, R, 0) }); UV.Append({ { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } });
		for (int32 K = 0; K < 4; ++K) { N.Add(FVector::UpVector); Col.Add(FLinearColor(0, 0, .004f, A)); }
		T.Append({ I, I + 1, I + 2, I, I + 2, I + 3 });
	};
	auto Size = [](const DWDisc::FModel* M) { return M ? FMath::Clamp(M->Radius * .95f, 46.f, 260.f) : 60.f; };
	for (const auto& V : Views) if (V.Value) Blot(V.Value->GetActorLocation(), Size(V.Value->Figure->Model()), .55f);
	Blot(Ground(Sim.Player), 70, .55f);
	for (size_t I = 0; I < Sim.Plants.size(); ++I) if (Sim.Plants[I].Amount > .25f) Blot(Ground(Sim.Plants[I].Pos), 46 * FMath::Lerp(.45f, 1.f, Sim.Plants[I].Amount), .6f);
	Blots->ClearAllMeshSections(); Blots->CreateMeshSection_LinearColor(0, P, T, N, UV, Col, {}, false); Blots->SetMaterial(0, BlotBase);
}

void ADWWorld::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bReady) { Fade = 0; return; }
	Fade = FMath::FInterpConstantTo(Fade, FadeTo, Dt, 3.2f);
	if (NextMap >= 0 && Fade >= 1)
	{
		const int32 To = NextMap; NextMap = -1; FadeTo = 0;
		if (!Travel(To, NextDoor)) Say(TEXT("The way is blocked"), Hex(0xA9B6E6));
	}
	if (!bPaused && Fade < .8f) for (Carry = FMath::Min(Carry + Dt, .25f); Carry >= .05f; Carry -= .05f) Sim.Step(.05f);
	ReadLog();
	for (const Creature& C : Sim.All)
	{
		TObjectPtr<ADWCreature>& V = Views.FindOrAdd(C.Id);
		if (!V) V = GetWorld()->SpawnActor<ADWCreature>();
		V->Sync(C, *this, Dt);
	}
	for (auto& V : Views) if (V.Value) V.Value->SetActorHiddenInGame(OnlyShow != -1 && OnlyShow != V.Key);
	for (auto It = Views.CreateIterator(); It; ++It) if (!Sim.Find(It.Key())) { It.Value()->Destroy(); It.RemoveCurrent(); }
	for (ADWCreature* G : Ghosts) { if (G->Dying < 0) G->Dying = FMath::Min(0.f, G->Dying + Dt); else G->Fade(Dt, Shade); }
	for (int32 I = Ghosts.Num() - 1; I >= 0; --I) if (Ghosts[I]->Dying > 2.3f) { Ghosts[I]->Destroy(); Ghosts.RemoveAt(I); }

	for (int32 I = 0; I < Plans.Num(); ++I) if ((Plans[I].In -= Dt) <= 0) { const TFunction<void()> Do = MoveTemp(Plans[I].Do); Plans.RemoveAt(I--); Do(); }
	for (int32 I = 0; I < Shots.Num(); ++I)
	{
		FDWShot& S = Shots[I]; S.Age += Dt;
		if (!S.To.IsValid() || S.Age > 3) { Shots.RemoveAt(I--); continue; }
		const FVector To = S.To->Middle(); S.At = FMath::VInterpConstantTo(S.At, To, Dt, 1100);
		const FLinearColor C = Elements[S.Element] * 2;
		for (int32 K = 0; K < 3; ++K) { const float L = FMath::FRandRange(.15f, .4f); Sparks.Add({ S.At + FMath::VRand() * 9, FMath::VRand() * 50, FMath::FRandRange(14.f, 30.f), L, L, K ? C : FLinearColor(1, 1, .85f), false, -.4f }); }
		if (FVector::Dist(S.At, To) < 25) { const TFunction<void()> Do = S.Land; Shots.RemoveAt(I--); Do(); }
	}
	DrawFruit(); DrawBlots(); DrawSparks(Dt);

	for (int32 I = 0; I < PieceInfo.Num(); ++I)
	{
		const auto& F = Map.Pieces[I].Frames; if (F.Num() < 2) continue;
		FDWPieceView& V = PieceInfo[I]; V.Timer += Dt * 20;
		if (V.Timer >= FMath::Max(1, F[V.Frame].Time)) { V.Timer = 0; V.Frame = (V.Frame + 1) % F.Num(); DrawPiece(I, false); }
	}
	const float C = Clock(); const int32 Want = Map.Hours < 3 ? 0 : C >= 6 && C < 16 ? 0 : C >= 16 && C < 20 ? 1 : 2;
	if (Map.bStage)
	{	// World 3 was painted once, at noon: evening and night are light on top of it
		auto Near = [C](float From, float Full, float Until, float To) { return FMath::SmoothStep(From, Full, C) * (1 - FMath::SmoothStep(Until, To, C)); };
		const float Dusk = Near(16, 18, 19, 21) + Near(4.5f, 5.5f, 6, 7.5f), Night = FMath::Max(FMath::SmoothStep(19.f, 21.5f, C), 1 - FMath::SmoothStep(4.f, 6.f, C));
		Shade = Map.bSky ? FMath::Lerp(FMath::Lerp(FLinearColor::White, FLinearColor(1, .66f, .44f), Dusk * .8f), FLinearColor(.2f, .3f, .62f), Night * .85f) : FLinearColor::White;
		for (UMaterialInstanceDynamic* M : Papers) M->SetVectorParameterValue(TEXT("Shade"), Shade);
		if (FrontSkin) FrontSkin->SetVectorParameterValue(TEXT("Shade"), Shade);
	}
	if (Want != Hour && Mix >= 1) SetHour(Want, false);
	if (Mix < 1)
	{
		Mix = FMath::Min(1.f, Mix + Dt / 6);
		for (UMaterialInstanceDynamic* M : Papers) M->SetScalarParameterValue(TEXT("Mix"), Mix);
		const FVector3f B = Map.Tint[Hour]; Shade = FMath::Lerp(Shade, FLinearColor(B.X, B.Y, B.Z), FMath::Min(1.f, Dt));
		if (Mix >= 1) SetHour(Hour, true);
	}

	SinceArrival += Dt;
	for (FDWPop& O : Pops) { O.Age += Dt; O.At.Z += Dt * 55; }
	Pops.RemoveAll([](const FDWPop& O) { return O.Age > 1.4f; });
	for (FDWMessage& M : Messages) M.Age += Dt;
	Messages.RemoveAll([](const FDWMessage& M) { return M.Age > 4; });
	for (FDWNumber& N : Numbers) { N.Age += Dt; N.At.Z += Dt * 70; }
	Numbers.RemoveAll([](const FDWNumber& N) { return N.Age > 1.1f; });
}
