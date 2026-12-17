#include "DWPlayer.h"
#include "DWCreature.h"
#include "DWFigure.h"
#include "DWHUD.h"
#include "DWWorld.h"
#include "Engine/Light.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UnrealClient.h"
#include "Misc/ConfigCacheIni.h"

using namespace dwa;

ADWGameMode::ADWGameMode() { DefaultPawnClass = ADWPlayer::StaticClass(); HUDClass = ADWHUD::StaticClass(); }
void ADWGameMode::StartPlay()
{
	// The engine's bare map comes with a few sample objects. The field builds everything it needs.
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It) It->Destroy();
	for (TActorIterator<ALight> It(GetWorld()); It; ++It) It->Destroy();
	GetWorld()->SpawnActor<ADWWorld>();
	Super::StartPlay();
}

// Animation numbers of the tamer.
enum { Stand = 0, StandReady = 1, Walking = 2, Running = 3, Throw = 6, Cheering = 7, Point = 8, Victory = 11, PickUp = 12 };

ADWPlayer::ADWPlayer()
{
	PrimaryActorTick.bCanEverTick = true;
	Figure = CreateDefaultSubobject<UDWFigure>("Figure");
	RootComponent = Figure;
	AutoPossessPlayer = EAutoReceiveInput::Disabled;
}

void ADWPlayer::BeginPlay()
{
	Super::BeginPlay();
	Field = ADWWorld::Get(this);
	Figure->Show(0); Remember(false); Dress();
	if (FParse::Param(FCommandLine::Get(), TEXT("DWDemo"))) DemoTime = 0;
	FString Maps; if (FParse::Value(FCommandLine::Get(), TEXT("DWTour="), Maps, false))
	{
		TArray<FString> L; Maps.ParseIntoArray(L, TEXT(",")); for (const FString& M : L) Tour.Add(FCString::Atoi(*M));
		DemoTime = 0;
	}
}

// The original camera never moves. It only shifts which part of its picture is on screen, so this does exactly that.
void ADWPlayer::CalcCamera(float Dt, FMinimalViewInfo& Out)
{
	Super::CalcCamera(Dt, Out);
	if (!Field || !Field->bReady) return;
	const DWDisc::FMap& M = Field->Map;
	FVector2D Screen(16, 9); if (GEngine && GEngine->GameViewport) GEngine->GameViewport->GetViewportSize(Screen);
	const float Aspect = Screen.Y > 0 ? Screen.X / Screen.Y : 16 / 9.f;
	auto Keep = [](float At, float Half, float Size) { return Size < Half * 2 ? Size / 2 : FMath::Clamp(At, Half, Size - Half); };      // small rooms sit in the middle
	auto Painted = [&M](FVector At) { At *= DWDisc::UnitsPerMetre / 100; return M.Project(FVector3f(At.X, -At.Z, -At.Y)); };
	const ADWCreature* Shown = !bMenu || !Field->Sim.Partner() ? nullptr : Page == PartnerPage ? Field->View(Field->Sim.Partner()->Id) : Page == RecruitPage && Field->Sim.Recruit() ? Field->View(Field->Sim.Recruit()->Id) : nullptr;
	const bool bClose = bMenu && (Page == Look || Shown);
	const float Usual = M.bStage ? (Zoom == 0 ? 200 : Zoom == 1 ? 248 : 310) : FMath::Min3(Zoom == 0 ? 230.f : 288.f, float(M.H), M.W / Aspect);      // World 3 itself showed 240 lines
	float WantHigh = Usual; FVector2D Want;
	if (bClose)
	{	// step up to whoever the page is about, and leave room for the page
		const float Body = Shown ? Shown->TopHeight() : Figure->Height(); const FVector Feet = Shown ? Shown->GetActorLocation() : GetActorLocation();
		const FVector2f Lo = Painted(Feet), Hi = Painted(Feet + FVector(0, 0, Body)); WantHigh = FMath::Clamp((Lo.Y - Hi.Y) * 1.9f, 40.f, Usual);
		Want = FVector2D((Lo.X + Hi.X) / 2 - WantHigh * Aspect * .27f, (Lo.Y + Hi.Y) / 2);
	}
	else
	{
		FVector2f P = Painted(GetActorLocation() + FVector(0, 0, 40)); const float Wide = Usual * Aspect;
		if (const Creature* T = Field->Sim.Find(Target)) { const FVector2f To = Painted(Field->Ground(T->Pos)) - P; P += To * (.45f * FMath::Min(1.f, 110 / FMath::Max(1.f, To.Size()))); }   // keep the fight in view
		Want = FVector2D(Keep(P.X, Wide / 2, M.W), Keep(P.Y - Usual * .04f, Usual / 2, M.H));
	}
	if (LastMap != M.Id || High <= 0) { Focus = Want; High = WantHigh; } else if (Dt > 0) { Focus = FMath::Vector2DInterpTo(Focus, Want, Dt, 7); High = FMath::FInterpTo(High, WantHigh, Dt, 7); }
	const float Wide = High * Aspect;
	LastMap = M.Id;

	Out.Location = FVector(DWDisc::ToEngine(M.Eye));
	Out.Rotation = FRotationMatrix::MakeFromXY(FVector(DWDisc::Turned(M.Forward)), FVector(DWDisc::Turned(M.Right))).Rotator();
	Out.AspectRatio = Aspect; Out.bConstrainAspectRatio = false;
	Out.FOV = FMath::RadiansToDegrees(2 * FMath::Atan(Wide / 2 / M.Lens));
	Out.OffCenterProjectionOffset = FVector2D((Focus.X - M.W / 2) / (Wide / 2), -(Focus.Y - M.H / 2) / (High / 2));
	FPostProcessSettings& S = Out.PostProcessSettings; Out.PostProcessBlendWeight = 1;
	auto Fix = [](auto& Flag, float& Value, float To) { Flag = true; Value = To; };
	S.bOverride_AutoExposureMethod = true; S.AutoExposureMethod = AEM_Manual;              // the painted colours come out exactly as painted
	S.bOverride_AutoExposureApplyPhysicalCameraExposure = true; S.AutoExposureApplyPhysicalCameraExposure = false;
	S.bOverride_AutoExposureBias = true; S.AutoExposureBias = 0;
	S.bOverride_ToneCurveAmount = true; S.ToneCurveAmount = 0; S.bOverride_ExpandGamut = true; S.ExpandGamut = 0; S.bOverride_BlueCorrection = true; S.BlueCorrection = 0;
	S.bOverride_MotionBlurAmount = true; S.MotionBlurAmount = 0; S.bOverride_VignetteIntensity = true; S.VignetteIntensity = .15f;
	S.bOverride_BloomIntensity = true; S.BloomIntensity = .35f; S.bOverride_BloomThreshold = true; S.BloomThreshold = 1.05f;
	S.bOverride_AmbientOcclusionIntensity = true; S.AmbientOcclusionIntensity = .5f;
}

bool ADWPlayer::InFight() const
{
	if (SinceOrder < 5) return true;
	for (const Creature& C : Field->Sim.All) if (C.Now == Doing::Hunt || C.Now == Doing::Guard) if (C.Who != Owner::Wild || Distance(C.Pos, Field->Sim.Player) < 9) return true;
	return false;
}
Creature* ADWPlayer::Commanded() const { Creature* R = bRecruitSelected ? Field->Sim.Recruit() : nullptr; return R ? R : Field->Sim.Partner(); }
Stat ADWPlayer::StatOf(int32 Station)
{
	static const Stat S[] = { Stat::HP, Stat::MP, Stat::Attack, Stat::Defence, Stat::Speed, Stat::Brains };
	return S[FMath::Clamp(Station, 0, 5)];
}

void ADWPlayer::CycleTarget()
{
	TArray<TPair<float, int32>> Near;
	for (const Creature& C : Field->Sim.All) if (C.Who == Owner::Wild) { const float D = Distance(C.Pos, Field->Sim.Player); if (D < 14) Near.Add({ D, C.Id }); }
	if (!Near.Num()) { Target = -1; return; }
	Near.Sort([](const auto& A, const auto& B) { return A.Key < B.Key; });
	const int32 At = Near.IndexOfByPredicate([this](const auto& P) { return P.Value == Target; });
	Target = Near[(At + 1) % Near.Num()].Value;
}
void ADWPlayer::Give(Order O)
{
	Creature* C = Commanded();
	if (!C) return;
	if ((O == Order::Attack || O == Order::Technique) && !Field->Sim.Find(Target)) { CycleTarget(); if (Target < 0) { Field->Say(TEXT("No target nearby"), ADWWorld::Hex(0xA9B6E6)); return; } }
	if (O == Order::Technique && C->Mp < C->F().Special.Cost) { Field->Say(TEXT("Not enough MP"), ADWWorld::Hex(0xFF4D6D)); return; }
	LastOrder = O; SinceOrder = 0; Figure->Act(Point, 1.3f);
	Field->Sim.GiveOrder(*C, O, Target);
}
void ADWPlayer::GiveGift()
{
	Creature* T = Field->Sim.Find(Target);
	if (!T) { CycleTarget(); T = Field->Sim.Find(Target); }
	const FLinearColor Dim = ADWWorld::Hex(0xA9B6E6);
	if (!T || Distance(T->Pos, Field->Sim.Player) > 4) { Field->Say(TEXT("Get closer to give a gift"), Dim); return; }
	if (Gifts <= 0) { Field->Say(TEXT("No gifts left. Pick ripe fruit to find more"), Dim); return; }
	--Gifts; Figure->Act(Throw, 1.3f);
	const FVector To = Field->Ground(T->Pos) - GetActorLocation(); Yaw = To.Rotation().Yaw - 90;
	const FString Name = UTF8_TO_TCHAR(T->F().Name.c_str());
	if (Field->Sim.Gift(*T)) { Target = -1; return; }
	if (T->Friendship >= 1 && Field->Sim.Recruit()) Field->Say(Name + TEXT(" would join, but you already have a recruit"), Dim);
	else Field->Say(FString::Printf(TEXT("%s likes it. Friendship %d%%"), *Name, FMath::RoundToInt(FMath::Max(0.f, T->Friendship) * 100)), ADWWorld::Hex(0x3DDC84));
}
void ADWPlayer::StartTraining()
{
	const int32 At = Field->Station();
	if (bTraining || At < 0) return;
	if (Field->Sim.Partner()->Tired > .9f) { Field->Say(TEXT("Too tired to train"), ADWWorld::Hex(0xFF4D6D)); return; }
	bMenu = Field->bPaused = true; Page = Training; Row = int32(Trained);      // the building offers every drill: choose one
}
void ADWPlayer::BeginTraining(Stat S)
{
	bMenu = false; Trained = S; bTraining = true; Beat = 0; Marker = -1; ErrorSum = 0; ResultAge = 99; Field->bPaused = true;
}
void ADWPlayer::Strike()
{
	if (!bTraining || Beat >= Beats) return;
	const float E = FMath::Min(1.f, FMath::Abs(Marker));
	BeatErrors[Beat++] = E; ErrorSum += E; Marker = -1;
	if (ADWCreature* V = Field->View(Field->Sim.Partner()->Id)) V->Attack(Field->Sim.Partner()->F().Basic.Anim, V->GetActorLocation());
	if (Beat < Beats) return;
	bTraining = false; Field->bPaused = false; ResultAge = 0;
	LastGrade = GradeTiming(ErrorSum / Beats);
	Gain = Field->Sim.Train(*Field->Sim.Partner(), Trained, LastGrade);
	Figure->Act(LastGrade >= Grade::Great ? Victory : Cheering);
}

void ADWPlayer::Tick(float Dt)
{
	Super::Tick(Dt);
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !Field) return;
	if (!Field->bReady) { if (PC->WasInputKeyJustPressed(EKeys::Escape)) PC->ConsoleCommand(TEXT("quit")); return; }
	ResultAge += Dt; SinceOrder += Dt; SinceStart += Dt;
	const bool bLive = DemoTime < 0;   // the scripted check must not react to a real keyboard
	auto Down = [PC, bLive](FKey K) { return bLive && PC->IsInputKeyDown(K); };
	auto Hit = [PC, bLive](FKey A, FKey B = FKey()) { return bLive && (PC->WasInputKeyJustPressed(A) || (B.IsValid() && PC->WasInputKeyJustPressed(B))); };

	if (DemoTime >= 0) Demo(Dt);
	bPeek = Down(EKeys::C) || Down(EKeys::Gamepad_Special_Left);
	Grow = FMath::FInterpConstantTo(Grow, bMenu, Dt, 6);

	if (bTraining)
	{
		Marker += Dt * (1.25f + .22f * Beat + Field->Sim.Partner()->Tired * .8f);   // a tired partner is harder to time
		if (Hit(EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom) || Marker >= 1) Strike();
		return;
	}
	const Creature* Close = !bMenu ? nullptr : Page == PartnerPage ? Field->Sim.Partner() : Page == RecruitPage ? Field->Sim.Recruit() : nullptr;
	Field->OnlyShow = Close ? Close->Id : bMenu && Page == Look ? -2 : -1; SetActorHiddenInGame(Close != nullptr);
	if (bMenu)
	{
		MenuKeys(Hit); Figure->Tint = Field->LightAt(GetActorLocation());
		if (Page == Look) { Yaw += Dt * 35; Figure->Loop(Stand); } SetActorRotation(FRotator(0, Yaw, 0));
		return;
	}
	if (Field->bTravelling()) { Figure->Loop(Stand); SetActorLocation(Field->Ground(Field->Sim.Player)); return; }
	FVector2D Move(Down(EKeys::W) - Down(EKeys::S) + Down(EKeys::Up) - Down(EKeys::Down) + PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY), Down(EKeys::D) - Down(EKeys::A) + Down(EKeys::Right) - Down(EKeys::Left) + PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX));
	if (!bLive || Move.Size() < .25f) Move = FVector2D::ZeroVector; else if (Move.Size() > 1) Move.Normalize();
	if (LastMap != Field->Map.Id) { bDoorsOpen = false; Target = -1; }
	const FVector Ahead = FVector(DWDisc::Turned(Field->Map.Forward)).GetSafeNormal2D(), Aside = FVector(DWDisc::Turned(Field->Map.Right)).GetSafeNormal2D();
	const FVector Dir = Ahead * Move.X + Aside * Move.Y;
	Vec& P = Field->Sim.Player;
	const bool bWalk = Down(EKeys::LeftShift) || Down(EKeys::Gamepad_LeftTrigger) || (Move.Size() < .6f && Move.Size() > 0);
	const float Speed = bWalk ? 2.3f : Field->Map.bStage ? 6 : 4.4f;
	if (!Dir.IsNearlyZero())
	{
		const Vec To{ P.X + float(Dir.X) * Speed * Dt, P.Y + float(Dir.Y) * Speed * Dt };
		for (const Vec& V : { To, Vec{ To.X, P.Y }, Vec{ P.X, To.Y } }) if (Field->Sim.Walkable(V)) { P = V; break; }   // slide along walls
		Yaw += FMath::FindDeltaAngleDegrees(Yaw, Dir.Rotation().Yaw - 90) * FMath::Min(1.f, Dt * 14);
		Figure->Release();
	}
	SetActorLocationAndRotation(Field->Ground(P), FRotator(0, Yaw, 0));
	Figure->Tint = Field->LightAt(GetActorLocation());
	Figure->Loop(Dir.IsNearlyZero() ? (Field->Sim.Find(Target) ? StandReady : Stand) : bWalk ? Walking : Running, Dir.IsNearlyZero() ? 1 : bWalk ? Speed / 2.67f : Speed / 6.67f);

	const int32 Exit = Field->Map.Exit(Field->Mark(P));
	if (!Field->Map.Doors.IsValidIndex(Exit)) bDoorsOpen = true;
	else if (bDoorsOpen) { bDoorsOpen = false; const DWDisc::FEntrance& E = Field->Map.Doors[Exit]; Field->TravelSoon(E.Map, E.Entrance); }

	for (dwa::Food& F : Field->Sim.Plants)   // picking ripe fruit also takes it from the wild ones
		if (F.Amount > .95f && Distance(F.Pos, P) < 1.1f) { F.Amount = 0; ++Food; ++Gifts; Figure->Act(PickUp, 1.5f); Field->Pops.Add({ Field->Ground(F.Pos) + FVector(0, 0, 90), ADWWorld::FruitKind(&F - Field->Sim.Plants.data()), TEXT("+1") }); }
	const Creature* T = Field->Sim.Find(Target);
	if (T && (T->Who != Owner::Wild || Distance(T->Pos, P) > 18)) T = nullptr;
	if (!T) Target = -1;

	Creature* C = Commanded();
	if (Hit(EKeys::Tab, EKeys::Gamepad_RightShoulder)) CycleTarget();
	if (Hit(EKeys::One, EKeys::Gamepad_FaceButton_Top)) Give(Order::Attack);
	if (Hit(EKeys::Two, EKeys::Gamepad_FaceButton_Left)) Give(Order::Technique);
	if (Hit(EKeys::Three, EKeys::Gamepad_FaceButton_Right)) Give(Order::Defend);
	if (Hit(EKeys::Four, EKeys::Gamepad_FaceButton_Bottom)) Give(Order::KeepAway);
	if (Hit(EKeys::Five, EKeys::Gamepad_LeftShoulder)) Give(Order::Free);
	if (Hit(EKeys::Q, EKeys::Gamepad_RightThumbstick) && Field->Sim.Recruit()) bRecruitSelected = !bRecruitSelected;
	if (Hit(EKeys::F, EKeys::Gamepad_DPad_Right)) GiveGift();
	if (Hit(EKeys::E, EKeys::Gamepad_DPad_Down) && C && Food > 0) { --Food; Field->Sim.Feed(*C); Field->Say(FString(UTF8_TO_TCHAR(C->F().Name.c_str())) + TEXT(" eats happily"), ADWWorld::Hex(0x3DDC84)); }
	if (Hit(EKeys::R, EKeys::Gamepad_DPad_Up) && Chips > 0)
		for (Creature* D : { Field->Sim.Recruit(), Field->Sim.Partner() }) if (D && Field->Sim.Revive(*D)) { --Chips; break; }
	if (Hit(EKeys::G, EKeys::Gamepad_DPad_Left) && C)
		if (!Field->Sim.Equip(*C, IronGauntlets)) Field->Say(FString(UTF8_TO_TCHAR(C->F().Name.c_str())) + TEXT(" has no hands for gauntlets"), ADWWorld::Hex(0xA9B6E6));
	if (Hit(EKeys::T, EKeys::Gamepad_LeftThumbstick)) StartTraining();
	if (Hit(EKeys::Escape, EKeys::Gamepad_Special_Right) || Hit(EKeys::Enter) || Hit(EKeys::M)) { bMenu = Field->bPaused = true; Page = Root; Row = RootRow; Figure->Loop(Stand); }
}

// ---- the menu ----

TArrayView<const uint32> ADWPlayer::Colours(int32 Part)
{
	static const uint32 Cloth[] = { 0xE8E8EC, 0x3A3D48, 0xC8323C, 0xE2762C, 0xF0C53A, 0x4FA84E, 0x2E9C94, 0x3F78D8, 0x3A3F8E, 0x8A4FC0, 0xE07AA8, 0x8A6038 };
	static const uint32 Hairs[] = { 0x2A2420, 0x5A3A22, 0x9A6230, 0xE0B850, 0xC24A24, 0xD8D8E0, 0x4878D0, 0xD070A0, 0x58A868 };
	static const uint32 Skins[] = { 0xFBE0C8, 0xF0C8A0, 0xD8A070, 0xB07848, 0x80502E, 0x583620 };
	if (Part == DWDisc::Hair) return Hairs; if (Part == DWDisc::SkinTone) return Skins; return Cloth;
}
void ADWPlayer::Dress()
{
	TArray<FLinearColor> C; bool bAny = false;
	for (int32 P = 0; P < DWDisc::PartCount; ++P) { const auto L = Colours(P); const bool bOwn = Wears[P] > 0 && Wears[P] <= L.Num(); bAny |= bOwn; C.Add(bOwn ? ADWWorld::Hex(L[Wears[P] - 1]) : FLinearColor(0, 0, 0, 0)); }
	Dressing = bAny ? DWDisc::Dressed(C) : nullptr; Figure->Dress(Dressing);
	SetActorScale3D(FVector(.88f + .06f * Tall));
}
void ADWPlayer::Remember(bool bSave)
{
	const TCHAR* In = TEXT("DWAfterlife.Tamer"); const FString& File = GGameUserSettingsIni;
	auto Keep = [&](const FString& Name, int32& V, int32 Max) { if (bSave) GConfig->SetInt(In, *Name, V, File); else if (GConfig->GetInt(In, *Name, V, File)) V = FMath::Clamp(V, 0, Max); };
	Keep(TEXT("Interface"), Interface, 2); Keep(TEXT("Zoom"), Zoom, 2); Keep(TEXT("Height"), Tall, 4);
	for (int32 P = 0; P < DWDisc::PartCount; ++P) Keep(FString::Printf(TEXT("Colour%d"), P), Wears[P], Colours(P).Num());
	if (bSave) GConfig->Flush(false, File);
}

TArray<ADWPlayer::FEntry> ADWPlayer::Entries() const
{
	const dwa::World& S = Field->Sim; const Creature* C = Commanded(); const FString Who = C ? UTF8_TO_TCHAR(C->F().Name.c_str()) : TEXT("");
	const bool bRecruit = const_cast<dwa::World&>(S).Recruit() != nullptr; auto Worn = [C](int32 G) { return C && C->Worn[int(GetGear(G).Where)] == G ? TEXT("worn") : TEXT(""); };
	switch (Page)
	{
	case Root: return { { TEXT("Partner") }, { TEXT("Recruit"), bRecruit ? TEXT("") : TEXT("none"), -1, !bRecruit }, { TEXT("Bag") }, { TEXT("Your look") }, { TEXT("Options") }, { TEXT("Controls") }, { TEXT("Quit game") } };
	case Bag:
	{
		TArray<FEntry> E = { { TEXT("For"), Who }, { TEXT("Meat"), FString::Printf(TEXT("x%d"), Food), 38, Food < 1 }, { TEXT("Revival chip"), FString::Printf(TEXT("x%d"), Chips), 12, Chips < 1 || !C || C->Now != Doing::Downed }, { TEXT("Gifts"), FString::Printf(TEXT("x%d"), Gifts), 49, true } };
		for (int32 G : { int32(IronGauntlets), int32(ClawBlades) }) E.Add({ UTF8_TO_TCHAR(GetGear(G).Name), Worn(G), -1, !C || !(C->F().Slots & 1) });
		return E;
	}
	case Look:
	{
		static const TCHAR* N[] = { TEXT("Cap"), TEXT("Jacket"), TEXT("Backpack"), TEXT("Trousers"), TEXT("Shoes"), TEXT("Hair"), TEXT("Skin") }; static const TCHAR* H[] = { TEXT("Very short"), TEXT("Short"), TEXT("Normal"), TEXT("Tall"), TEXT("Very tall") };
		TArray<FEntry> E; for (const TCHAR* X : N) E.Add({ X }); E.Add({ TEXT("Height"), H[Tall] }); E.Add({ TEXT("Surprise me") }); E.Add({ TEXT("Original look") }); return E;
	}
	case Training:
	{
		static const TCHAR* N[] = { TEXT("Endurance run"), TEXT("Meditation"), TEXT("Sparring"), TEXT("Shield drill"), TEXT("Sprints"), TEXT("Puzzles") }, *V[] = { TEXT("HP"), TEXT("MP"), TEXT("Attack"), TEXT("Defence"), TEXT("Speed"), TEXT("Brains") };
		TArray<FEntry> E; for (int32 I = 0; I < 6; ++I) E.Add({ N[I], FString::Printf(TEXT("%s %d"), V[I], C ? FMath::RoundToInt(C->Base[StatOf(I)]) : 0) }); return E;
	}
	case Options:
	{
		static const TCHAR* I[] = { TEXT("When needed"), TEXT("Always"), TEXT("Hidden") }; static const TCHAR* Z[] = { TEXT("Near"), TEXT("Normal"), TEXT("Far") };
		return { { TEXT("Status display"), I[Interface] }, { TEXT("Camera"), Z[Zoom] } };
	}
	}
	return {};
}

void ADWPlayer::Choose(int32 Step)
{
	const TArray<FEntry> E = Entries(); if (!E.IsValidIndex(Row)) return;
	auto Turn = [Step](int32& V, int32 N) { V = (V + (Step ? Step : 1) + N) % N; };
	Creature* C = Commanded();
	if (Page == Root)
	{
		if (Step || E[Row].bOff) return;
		RootRow = Row; if (Row == 6) { if (APlayerController* PC = Cast<APlayerController>(GetController())) PC->ConsoleCommand(TEXT("quit")); return; }
		Page = Row + 1; Row = 0; if (Page == Look) Yaw = (-DWDisc::Turned(Field->Map.Forward)).Rotation().Yaw - 90;
	}
	else if (Page == Training) { if (!Step) BeginTraining(StatOf(Row)); }
	else if (Page == Options) { if (Row == 0) Turn(Interface, 3); else Turn(Zoom, 3); Remember(true); }
	else if (Page == Look)
	{
		if (Row < DWDisc::PartCount) Turn(Wears[Row], Colours(Row).Num() + 1); else if (Row == 7) Turn(Tall, 5); else if (Step) return;
		else for (int32 P = 0; P < DWDisc::PartCount; ++P) Wears[P] = Row == 8 ? FMath::RandRange(1, Colours(P).Num()) : 0;
		if (Row == 9) Tall = 2;
		Dress(); Remember(true);
	}
	else if (Page == Bag)
	{
		if (Row == 0) { if (Field->Sim.Recruit()) bRecruitSelected = !bRecruitSelected; return; }
		if (Step || E[Row].bOff || !C) return;
		if (Row == 1) { --Food; Field->Sim.Feed(*C); if (ADWCreature* V = Field->View(C->Id)) V->Cheer(); }
		if (Row == 2 && Field->Sim.Revive(*C)) --Chips;
		if (Row > 3) Field->Sim.Equip(*C, Row == 4 ? IronGauntlets : ClawBlades);
	}
}

void ADWPlayer::MenuKeys(TFunctionRef<bool(FKey, FKey)> Hit)
{
	const int32 N = Entries().Num(); auto Either = [&Hit](FKey A, FKey B, FKey C) { const bool X = Hit(A, B); return Hit(C, FKey()) || X; };
	if (N) { if (Either(EKeys::Down, EKeys::S, EKeys::Gamepad_DPad_Down)) Row = (Row + 1) % N; if (Either(EKeys::Up, EKeys::W, EKeys::Gamepad_DPad_Up)) Row = (Row + N - 1) % N; }
	if (Either(EKeys::Left, EKeys::A, EKeys::Gamepad_DPad_Left)) Choose(-1);
	if (Either(EKeys::Right, EKeys::D, EKeys::Gamepad_DPad_Right)) Choose(1);
	if (Either(EKeys::Enter, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom)) Choose(0);
	if (Either(EKeys::Escape, EKeys::BackSpace, EKeys::Gamepad_FaceButton_Right)) { if (Page == Root || Page == Training) bMenu = Field->bPaused = false; else { Page = Root; Row = RootRow; } }
	else if (Either(EKeys::M, EKeys::Gamepad_Special_Right, EKeys::Gamepad_Special_Right)) bMenu = Field->bPaused = false;
}

// -DWDemo plays a short scripted session and saves screenshots. -DWTour=1,2,3 photographs those maps.
void ADWPlayer::Demo(float Dt)
{
	DemoTime += Dt;
	dwa::World& W = Field->Sim;
	auto Shot = [](const FString& Name) { FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Demo") / Name, true, false); };
	if (Tour.Num())
	{
		const int32 I = DemoStep / 2;
		if (DemoStep % 2 == 0 && DemoTime > 3) { if (I >= Tour.Num()) { FPlatformMisc::RequestExit(false); return; } const bool bOk = Field->Travel(Tour[I], 0); UE_LOG(LogTemp, Display, TEXT("DWTOUR %d ok=%d wild=%d"), Tour[I], bOk, W.WildAlive()); DemoTime = 0; ++DemoStep; }
		else if (DemoStep % 2 == 1 && DemoTime > 2.5f) { Shot(FString::Printf(TEXT("map_%03d.png"), Tour[I])); ++DemoStep; }
		return;
	}
	auto At = [this](int32 Step, float Time) { if (DemoStep != Step || DemoTime < Time) return false; ++DemoStep; return true; };
	const FVector F = FVector(DWDisc::Turned(Field->Map.Forward)).GetSafeNormal2D(), R = FVector(DWDisc::Turned(Field->Map.Right)).GetSafeNormal2D();
	auto Beside = [&](float A, float B) { return Vec{ W.Player.X + float(R.X * A + F.X * B), W.Player.Y + float(R.Y * A + F.Y * B) }; };
	if (At(0, 4)) Shot(TEXT("1_start.png"));
	if (At(1, 4.5f)) Field->TravelSoon(3335, 0);
	if (At(2, 8)) Shot(TEXT("2_region.png"));
	if (At(3, 8.5f)) { Creature& E = W.Spawn(Greymon, Beside(3, 1.5f), Owner::Wild); E.Aggression = 1; E.Hunger = .2f; Target = E.Id; W.Partner()->Discipline = 1; W.Equip(*W.Partner(), IronGauntlets); }
	if (At(4, 9)) Give(Order::Attack);
	if (At(5, 11)) Shot(TEXT("3_battle.png"));
	if (At(6, 11.5f)) { W.Partner()->Hp = W.Partner()->Base[Stat::HP]; W.Partner()->Mp = 100; Give(Order::Technique); }
	if (At(7, 12.7f)) Shot(TEXT("4_technique.png"));
	if (At(8, 16)) { if (Creature* E = W.Find(Target)) W.Hurt(*W.Partner(), *E, { "", Part::Fist, 9999, 0, 1 }); Creature& N = W.Spawn(Birdramon, Beside(-2.5f, .5f), Owner::Wild); N.Aggression = 0; N.Territorial = 0; N.Age = 6; Target = N.Id; }
	if (At(9, 16.5f)) for (int32 K = 0; K < 4 && !W.Recruit(); ++K) GiveGift();
	if (At(10, 18.5f)) Shot(TEXT("5_recruit.png"));
	if (At(11, 19)) Field->TravelSoon(3330, 0);
	if (At(12, 21.5f)) { const FVector V = Field->TrainingPlace() / 100; W.Player = { float(V.X), float(V.Y) }; }
	if (At(13, 23)) StartTraining();
	if (DemoStep == 14 && DemoTime > 23.6f && bMenu) { Shot(TEXT("6a_drills.png")); BeginTraining(Stat::Attack); }
	if (DemoStep > 14 && DemoStep < 17 && bTraining && Marker >= -.02f) Strike();
	if (At(14, 24.9f)) Shot(TEXT("6_training.png"));
	if (At(15, 32)) Shot(TEXT("7_result.png"));
	if (At(16, 32.2f)) { bMenu = Field->bPaused = true; Page = PartnerPage; Row = 0; }
	if (At(17, 33.6f)) Shot(TEXT("9_partner.png"));
	if (At(18, 34)) { Page = Look; Wears[0] = 8; Wears[1] = 3; Wears[2] = 6; Wears[5] = 4; Dress(); Yaw = (-DWDisc::Turned(Field->Map.Forward)).Rotation().Yaw - 90; }
	if (At(19, 35.4f)) Shot(TEXT("10_look.png"));
	if (At(20, 35.8f)) { Page = Root; }
	if (At(21, 36.8f)) Shot(TEXT("11_menu.png"));
	if (At(22, 37.1f)) { bMenu = Field->bPaused = false; Remember(false); Dress(); }
	if (At(23, 38)) W.Partner()->Age = W.Partner()->Lifespan;
	if (At(24, 39)) Shot(TEXT("8_reborn.png"));
	if (At(25, 41)) { UE_LOG(LogTemp, Display, TEXT("DWDEMO done: recruit=%d generation=%d attack=%.1f grade=%d gain=%.1f wild=%d"), W.Recruit() != nullptr, W.Partner()->Generation, W.Partner()->Base[Stat::Attack], int(LastGrade), Gain, W.WildAlive()); FPlatformMisc::RequestExit(false); }
}
