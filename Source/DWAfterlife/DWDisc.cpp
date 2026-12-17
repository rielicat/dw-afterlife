#include "DWDisc.h"
#include "Sim/Sim.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace DWDisc
{
struct FReader
{
	TArray<uint8> B; int32 At = 0; bool bOk = true;
	bool Open(const FString& File) { return FFileHelper::LoadFileToArray(B, *File, FILEREAD_Silent); }
	bool Has(int64 N) { bOk &= N >= 0 && At + N <= B.Num(); return bOk; }
	template <class T> T Get() { T V{}; if (Has(sizeof(T))) { FMemory::Memcpy(&V, &B[At], sizeof(T)); At += sizeof(T); } return V; }
	template <class T> void Many(TArray<T>& Out, int64 N) { if (N < 0 || N > 50000000 || !Has(N * sizeof(T))) { bOk = false; return; } Out.SetNumUninitialized(N); if (N) FMemory::Memcpy(Out.GetData(), &B[At], N * sizeof(T)); At += N * sizeof(T); }
	FString Text(int32 N) { TArray<ANSICHAR> T; Many(T, N); T.Add(0); return bOk ? FString(UTF8_TO_TCHAR(T.GetData())) : FString(); }
};

FString Folder() { return FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("work/cache")); }
bool Ready() { return FPaths::FileExists(Folder() / TEXT("models/003.bin")) && FPaths::FileExists(Folder() / TEXT("maps/3200.bin")); }
UTexture2D* Texture(const FString& File)
{
	UTexture2D* T = FImageUtils::ImportFileAsTexture2D(Folder() / File);
	if (T) { T->AddressX = T->AddressY = TA_Clamp; T->Filter = TF_Bilinear; T->UpdateResource(); }
	return T;
}

static bool Pixels(const FString& File, FImage& Out, ERawImageFormat::Type Format, EGammaSpace Gamma)
{
	FImage I; if (!FImageUtils::LoadImage(*(Folder() / File), I)) return false;
	I.CopyTo(Out, Format, Gamma); return true;
}

UTexture2D* Dressed(const TArray<FLinearColor>& Colours)
{
	static FImage Skin, Parts; static float Usual[PartCount + 1] = {}; static bool bRead = false;
	if (!bRead)
	{
		bRead = true;
		if (!Pixels(TEXT("models/000.png"), Skin, ERawImageFormat::BGRA8, EGammaSpace::sRGB) || !Pixels(TEXT("models/tamer.png"), Parts, ERawImageFormat::G8, EGammaSpace::sRGB) || Skin.SizeX != Parts.SizeX || Skin.SizeY != Parts.SizeY) Skin = FImage();
		double Sum[PartCount + 1] = {}; int32 Count[PartCount + 1] = {};
		if (Skin.SizeX) { const FColor* C = (const FColor*)Skin.RawData.GetData(); for (int64 I = 0; I < Parts.RawData.Num(); ++I) if (const int32 P = FMath::Min<int32>(Parts.RawData[I] / 30, PartCount)) { Sum[P] += C[I].R * .3 + C[I].G * .59 + C[I].B * .11; ++Count[P]; } }
		for (int32 P = 1; P <= PartCount; ++P) Usual[P] = Count[P] ? Sum[P] / Count[P] : 128;
	}
	if (!Skin.SizeX) return nullptr;
	UTexture2D* T = UTexture2D::CreateTransient(Skin.SizeX, Skin.SizeY, PF_B8G8R8A8); if (!T) return nullptr;
	FColor To[PartCount + 1]; for (int32 P = 1; P <= PartCount; ++P) To[P] = Colours.IsValidIndex(P - 1) ? Colours[P - 1].ToFColorSRGB() : FColor(0, 0, 0, 0);
	const FColor* From = (const FColor*)Skin.RawData.GetData(); FColor* Out = (FColor*)T->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
	for (int64 I = 0; I < Parts.RawData.Num(); ++I)
	{
		const int32 P = FMath::Min<int32>(Parts.RawData[I] / 30, PartCount); Out[I] = From[I];
		if (!P || !To[P].A) continue;
		const float L = (From[I].R * .3f + From[I].G * .59f + From[I].B * .11f) / Usual[P];      // folds and shading stay
		auto Mix = [L](uint8 V) { return uint8(FMath::Clamp(L <= 1 ? V * L : V + (255 - V) * (L - 1) * .6f, 0.f, 255.f)); };
		Out[I] = FColor(Mix(To[P].R), Mix(To[P].G), Mix(To[P].B), From[I].A);
	}
	T->GetPlatformData()->Mips[0].BulkData.Unlock(); T->SRGB = true; T->AddressX = T->AddressY = TA_Clamp; T->Filter = TF_Bilinear; T->UpdateResource();
	return T;
}

FLinearColor FMap::Nearby(FVector2f P) const
{
	if (!AroundW) return FLinearColor(.2f, .2f, .2f);
	const float X = FMath::Clamp(P.X / W * AroundW - .5f, 0.f, AroundW - 1.f), Y = FMath::Clamp(P.Y / H * AroundH - .5f, 0.f, AroundH - 1.f);
	const int32 A = X, B = Y, C = FMath::Min(A + 1, AroundW - 1), D = FMath::Min(B + 1, AroundH - 1);
	return FMath::Lerp(FMath::Lerp(Around[B * AroundW + A], Around[B * AroundW + C], X - A), FMath::Lerp(Around[D * AroundW + A], Around[D * AroundW + C], X - A), Y - B);
}

FJoint FModel::Joint(const FAnim& A, int32 Frame, int32 Bone) const
{
	const int16* D = &A.Data[(FMath::Clamp(Frame, 0, A.Frames - 1) * Bones + Bone) * 10];
	return { FVector3f(D[0], D[1], D[2]), FVector3f(D[7], D[8], D[9]) / 4096.f, FQuat4f(D[3], D[4], D[5], D[6]).GetNormalized() };
}
const FMove* FModel::Basic() const
{
	const FMove* Best = nullptr;   // the cheapest blow at close range, otherwise the cheapest attack of any kind
	for (const FMove& M : Moves) if (M.Power > 0 && M.Reach != 4 && Anims.Contains(M.Anim) && (!Best || (M.Reach == 1) > (Best->Reach == 1) || ((M.Reach == 1) == (Best->Reach == 1) && M.Cost < Best->Cost))) Best = &M;
	return Best;
}
const FMove* FModel::Special() const
{
	for (int32 I = Moves.Num() - 1; I >= 0; --I) if (Moves[I].Power > 0 && Moves[I].Reach != 4 && Anims.Contains(Moves[I].Anim)) return &Moves[I];   // the last one listed is its own finishing move
	return nullptr;
}

// Hands are the outermost parts on each side that hang clear of the ground.
static void FindHands(FModel& M)
{
	const FAnim* Idle = M.Anims.Find(0);
	if (!Idle) return;
	TArray<FVector3f> Where; TArray<FQuat4f> Turn; TArray<bool> Leaf; Leaf.Init(true, M.Bones);
	float Foot = -1e9f, Top = 1e9f; TArray<FBox3f> Box;
	for (int32 B = 0; B < M.Bones; ++B)
	{
		const FJoint J = M.Joint(*Idle, 0, B); const int32 P = M.Parent[B];
		Where.Add(P >= 0 ? Where[P] + Turn[P].RotateVector(J.P) : J.P); Turn.Add(P >= 0 ? Turn[P] * J.Q : J.Q);
		if (P >= 0 && M.Mesh[B].Num()) Leaf[P] = false;
		FBox3f X(ForceInit); for (const FCorner& V : M.Mesh[B]) X += Where[B] + Turn[B].RotateVector(V.P);
		Box.Add(X); if (X.IsValid) { Foot = FMath::Max(Foot, X.Max.Y); Top = FMath::Min(Top, X.Min.Y); }
	}
	float Far[2] = { 0, 0 };
	for (int32 B = 1; B < M.Bones; ++B)
	{
		if (!Leaf[B] || !Box[B].IsValid) continue;
		const FVector3f C = Box[B].GetCenter(); const float Up = (Foot - C.Y) / FMath::Max(1.f, Foot - Top);
		const int32 S = C.X > 0; const float Out = FMath::Abs(C.X);
		if (Up < .1f || Up > .7f || Foot - Box[B].Max.Y < (Foot - Top) * .05f || Out < (Foot - Top) * .08f || C.Z > (Foot - Top) * .25f) continue;
		if (Out > Far[S]) { Far[S] = Out; M.Hand[S] = B; }
	}
	if (M.Hand[0] < 0 || M.Hand[1] < 0) M.Hand[0] = M.Hand[1] = -1;
}

const FModel* Model(int32 Id)
{
	static TMap<int32, TSharedPtr<FModel>> Known;
	if (const auto* K = Known.Find(Id)) return K->Get();
	TSharedPtr<FModel>& Slot = Known.Add(Id);
	FReader R; const FString Base = FString::Printf(TEXT("models/%03d"), Id);
	if (!R.Open(Folder() / Base + TEXT(".bin")) || R.Get<uint32>() != 0x314D5744) return nullptr;
	TSharedPtr<FModel> M = MakeShared<FModel>();
	M->Name = R.Text(32); M->Kind = R.Get<int32>(); M->Level = R.Get<int32>(); M->Radius = R.Get<int32>(); M->Height = R.Get<int32>(); M->Bones = R.Get<int32>();
	const int32 Anims = R.Get<int32>(), Moves = R.Get<int32>(), Grows = R.Get<int32>();
	if (M->Bones < 1 || M->Bones > 64) return nullptr;
	R.Many(M->Grows, Grows);
	for (int32 I = 0; I < Moves && R.bOk; ++I) { FMove V; V.Anim = R.Get<int32>(); V.Power = R.Get<int32>(); V.Cost = R.Get<int32>(); V.Reach = R.Get<int32>(); V.Element = R.Get<int32>(); V.Name = R.Text(32); M->Moves.Add(V); }
	for (int32 B = 0; B < M->Bones && R.bOk; ++B)
	{
		const int32 P = R.Get<int32>(); M->Parent.Add(P >= 0 && P < B ? P : -1);
		R.Many(M->Mesh.AddDefaulted_GetRef(), int64(R.Get<int32>()) * 3);
	}
	for (int32 I = 0; I < Anims && R.bOk; ++I)
	{
		const int32 Key = R.Get<int32>(); FAnim& A = M->Anims.Add(Key); A.Frames = R.Get<int32>(); R.Many(A.Data, int64(A.Frames) * M->Bones * 10);
		if (R.bOk && A.Frames > 1) { const FVector3f D = M->Joint(A, A.Frames - 1, 0).P - M->Joint(A, 0, 0).P; A.Drift = FVector2f(D.X, D.Z).Size() / (A.Frames - 1) * 20; }
	}
	if (!R.bOk) return nullptr;
	M->Tex = Texture(Base + TEXT(".png")); if (M->Tex) M->Tex->AddToRoot();
	FindHands(*M);
	Slot = M;
	return Slot.Get();
}

FVector2f FMap::Project(const FVector3f& P, float* Depth) const
{
	const FVector3f D = P - Eye; const float Z = D | Forward;
	if (Depth) *Depth = Z;
	return FVector2f(W / 2 + (D | Right) * Lens / Z, H / 2 + (D | Down) * Lens / Z);
}
bool LoadMap(int32 Id, FMap& M)
{
	FReader R;
	if (!R.Open(Folder() / FString::Printf(TEXT("maps/%03d.bin"), Id)) || !R.Has(4)) return false;
	const uint32 Kind = R.Get<uint32>(); if (Kind != 0x31505744 && Kind != 0x32505744) return false;
	M = FMap(); M.bStage = Kind == 0x32505744; M.Id = Id; M.Code = R.Text(32);
	M.W = R.Get<int32>(); M.H = R.Get<int32>(); M.Hours = R.Get<int32>(); const int32 Pieces = R.Get<int32>(), Creatures = R.Get<int32>();
	M.Eye = R.Get<FVector3f>(); M.Target = R.Get<FVector3f>(); M.Lens = R.Get<float>();
	for (FVector3f& T : M.Tint) T = R.Get<FVector3f>();
	int32 Doors = 10;
	if (M.bStage) { M.Side = R.Get<int32>(); M.Cell = R.Get<float>(); Doors = R.Get<int32>(); M.bSky = R.Get<int32>() != 0; M.bFront = R.Get<int32>() != 0; M.FirstExit = 64; M.Exits = 32; }
	if (!R.bOk || M.Side < 2 || M.Side > 2000 || M.Cell <= 0) return false;
	R.Many(M.Doors, Doors); R.Many(M.Ground, int64(M.Side) * M.Side); R.Many(M.Creatures, Creatures);
	for (int32 I = 0; I < Pieces && R.bOk; ++I)
	{
		FPiece P; P.X = R.Get<int32>(); P.Y = R.Get<int32>(); P.W = R.Get<int32>(); P.H = R.Get<int32>(); P.At = R.Get<FVector3f>(); P.Blend = R.Get<int32>();
		for (int32 F = R.Get<int32>(); F > 0 && R.bOk; --F) { FPieceFrame X; X.Time = R.Get<int32>(); X.UV = R.Get<FVector4f>(); P.Frames.Add(X); }
		if (P.Frames.Num()) M.Pieces.Add(P);
	}
	M.Forward = (M.Target - M.Eye).GetSafeNormal();
	M.Right = FVector3f(M.Forward.Z, 0, -M.Forward.X).GetSafeNormal();          // down x forward
	M.Down = M.Forward ^ M.Right;
	FImage Tiny; if (Pixels(FString::Printf(TEXT("maps/%03d_a.png"), Id), Tiny, ERawImageFormat::BGRA8, EGammaSpace::sRGB))
	{
		M.AroundW = Tiny.SizeX; M.AroundH = Tiny.SizeY; const FColor* C = (const FColor*)Tiny.RawData.GetData();
		for (int32 I = 0; I < Tiny.SizeX * Tiny.SizeY; ++I) M.Around.Add(FLinearColor(C[I]));
	}
	return R.bOk;
}

int32 FormFor(int32 Id)
{
	using namespace dwa;
	static TMap<int32, int32> Done;
	if (const int32* D = Done.Find(Id)) return *D;
	const FModel* M = Model(Id);
	const FMove* B = M ? M->Basic() : nullptr; const FMove* S = M ? M->Special() : nullptr;
	if (!B || !S || M->Level < 1) return Done.Add(Id, -1);
	int32 At = FindForm(Id); const bool bNew = At < 0;
	if (bNew) { At = Forms().size(); Forms().push_back(Form()); }
	Done.Add(Id, At);
	Form F = Forms()[At];
	F.Name = TCHAR_TO_UTF8(*M->Name); F.Model = Id; F.Radius = FMath::Clamp(M->Radius / UnitsPerMetre, .35f, 1.5f);
	if (bNew)
	{
		F.Stage = M->Level <= 2 ? 0 : M->Level - 2; if (F.Stage > 3) F.Stage = 3;
		F.Kind = M->Kind == 1 ? Type::Data : M->Kind == 2 ? Type::Vaccine : Type::Virus;
		F.Slots = 2 | (M->Hand[0] >= 0 ? 1 : 0);
		for (int32& N : F.Next) N = -1;
	}
	auto Say = [](const FMove& V) { return std::string(TCHAR_TO_UTF8(*V.Name)); };
	const bool bClaw = B->Name.Contains(TEXT("Claw")), bFist = B->Name.Contains(TEXT("Jab")) || B->Name.Contains(TEXT("Punch")) || B->Name.Contains(TEXT("Fist"));
	F.Basic = { Say(*B), bClaw ? Part::Claw : bFist ? Part::Fist : Part::Jaw, 11.f + 4 * F.Stage, 0, B->Reach == 1 ? .4f : 3.5f, B->Anim, B->Element };
	F.Special = { Say(*S), S->Reach == 1 ? Part::Fist : Part::Beam, 16.f + 9 * F.Stage, 12.f + 10 * F.Stage, S->Reach == 1 ? .5f : 5.f + F.Stage, S->Anim, S->Element };
	Forms()[At] = F;
	if (bNew)
	{	// the disc lists what each species can become; spread those over the four ways to live
		TArray<int32> To; for (int32 G : M->Grows) if (const int32 N = FormFor(G); N >= 0) To.Add(N);
		for (int32 K = 0; K < 3 && To.Num(); ++K) Forms()[At].Next[K] = To[(K + Id) % To.Num()];
		if (F.Stage == 1) Forms()[At].Next[3] = Numemon;
	}
	return At;
}
}
