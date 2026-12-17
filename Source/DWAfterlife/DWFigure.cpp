#include "DWFigure.h"
#include "Sim/Sim.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

using namespace DWDisc;

UDWFigure::UDWFigure(const FObjectInitializer& Init) : Super(Init)
{
	PrimaryComponentTick.bCanEverTick = true;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> F(TEXT("/Game/Materials/M_Figure"));
	Base = F.Object;
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BoundsScale = 2;
}

float UDWFigure::Height() const { return M ? M->Height * 100 / UnitsPerMetre : 100; }
FVector UDWFigure::Mouth() const { return GetComponentTransform().TransformPosition(FVector(0, Height() * .3f, Height() * .68f)); }

void UDWFigure::Show(int32 Id)
{
	if (Id == ShownId) return;
	ShownId = Id; M = DWDisc::Model(Id); Anim = -1; bActing = bHolding = false; LoopAnim = 0;
	Build();
	if (M) Start(0, 1);
	Blend = 1;
}
void UDWFigure::Dress(UTexture2D* T) { Dressing = T; if (Skin && M) if (UTexture2D* Use = T ? T : M->Tex) Skin->SetTextureParameterValue(TEXT("Tex"), Use); }
void UDWFigure::Wear(int32 G) { if (G != Gear) { Gear = G; Build(); } }
void UDWFigure::Loop(int32 Id, float InRate)
{
	if (M && !M->Anims.Contains(Id)) Id = 0;
	LoopAnim = Id; LoopRate = InRate;
	if (bActing) return;
	if (Id != Anim) Start(Id, InRate); else Rate = InRate;
}
void UDWFigure::Act(int32 Id, float InRate, bool bHold)
{
	if (!M || !M->Anims.Contains(Id)) return;
	Start(Id, InRate); bActing = true; bHolding = bHold;
}
void UDWFigure::Start(int32 Id, float InRate)
{
	if (!M || !M->Anims.Contains(Id)) return;
	Before = Now; Blend = Before.Num() == M->Bones ? 0 : 1;
	Anim = Id; At = 0; Rate = InRate;
}

void UDWFigure::Build()
{
	ClearAllMeshSections(); Parts.Reset();
	if (!M) return;
	for (int32 B = 0; B < M->Bones; ++B) if (M->Mesh[B].Num()) Parts.Add({ B, M->Mesh[B] });
	if (Gear >= 0)
		for (int32 Side : M->Hand)
		{
			if (Side < 0) continue;
			// A shell around the hand itself, so it fits every species.
			FBox3f Box(ForceInit); for (const FCorner& V : M->Mesh[Side]) Box += V.P;
			const FVector3f C = Box.GetCenter(), E = Box.GetExtent(); const FVector3f Away = C.GetSafeNormal();   // the joint is at the origin: this points at the fingers
			const bool bClaws = Gear == dwa::ClawBlades;
			FPart P{ Side };
			for (int32 T = 0; T + 2 < M->Mesh[Side].Num(); T += 3)
			{
				const FCorner* S = &M->Mesh[Side][T]; const FVector3f Mid = (S[0].P + S[1].P + S[2].P) / 3 - C;
				const float Along = (Mid | Away) / FMath::Max(1.f, E.GetAbsMax());
				const FVector3f Steel = Along > .45f ? FVector3f(1, .36f, .04f) : Along < -.35f ? FVector3f(.16f, .2f, .34f) : FVector3f(.62f, .7f, .84f);
				if (bClaws && Along > .2f) continue;
				for (int32 K = 0; K < 3; ++K) { FCorner V = S[K]; V.P = C + (V.P - C) * 1.22f + V.N * 5; V.C = Steel; V.UV = FVector2f(-1, -1); P.V.Add(V); }
			}
			auto Spike = [&P](FVector3f From, FVector3f To, float R, FVector3f Col)
			{
				const FVector3f D = (To - From).GetSafeNormal(), U = (FMath::Abs(D.Y) < .8f ? D ^ FVector3f(0, 1, 0) : D ^ FVector3f(1, 0, 0)).GetSafeNormal(), W = D ^ U;
				for (int32 K = 0; K < 4; ++K)
				{
					auto Rim = [&](int32 I) { const float A = I * UE_PI / 2; return (U * FMath::Cos(A) + W * FMath::Sin(A)); };
					const FVector3f A = Rim(K), B = Rim(K + 1), N = (A + B).GetSafeNormal();
					P.V.Add({ From + A * R, N, FVector2f(-1, -1), Col }); P.V.Add({ From + B * R, N, FVector2f(-1, -1), Col }); P.V.Add({ To, N, FVector2f(-1, -1), Col });
				}
			};
			const FVector3f Wide = (Away ^ FVector3f(0, 0, 1)).GetSafeNormal(); const float Size = FMath::Max(12.f, E.GetAbsMax());
			for (int32 K = -1; K < 2; ++K)
			{
				const FVector3f From = C + Away * Size * .8f + Wide * (K * Size * .45f);
				if (bClaws) Spike(From - Away * Size * .4f, From + Away * Size * 1.6f, Size * .16f, FVector3f(.85f, .92f, 1));
				else Spike(From, From + Away * Size * .55f, Size * .2f, FVector3f(.9f, .95f, 1));
			}
			Parts.Add(P);
		}
	TArray<int32> Index; TArray<FVector2D> UV; TArray<FLinearColor> Col; TArray<FProcMeshTangent> None;
	for (const FPart& P : Parts)
		for (int32 I = 0; I + 2 < P.V.Num(); I += 3)
		{
			const int32 N = UV.Num(); const FCorner* V = &P.V[I];
			for (int32 K = 0; K < 3; ++K) { const bool bTex = V[K].UV.X >= 0; UV.Add(FVector2D(V[K].UV)); Col.Add(FLinearColor(V[K].C.X, V[K].C.Y, V[K].C.Z, bTex ? 1 : 0)); }
			const FVector3f A = ToEngine(V[0].P), B = ToEngine(V[1].P), C = ToEngine(V[2].P);
			const bool bFlip = (((C - A) ^ (B - A)) | Turned(V[0].N + V[1].N + V[2].N)) < 0;   // keep the lit side outwards
			Index.Append({ N, bFlip ? N + 2 : N + 1, bFlip ? N + 1 : N + 2 });
		}
	Points.Init(FVector::ZeroVector, UV.Num()); Normals.Init(FVector::UpVector, UV.Num());
	if (!Skin) Skin = UMaterialInstanceDynamic::Create(Base, this);
	if (UTexture2D* Use = Dressing ? Dressing.Get() : M->Tex) Skin->SetTextureParameterValue(TEXT("Tex"), Use);
	if (Anim < 0) Anim = 0;
	Pose();
	CreateMeshSection_LinearColor(0, Points, Index, Normals, UV, Col, None, false, false);
	SetMaterial(0, Skin);
}

void UDWFigure::Pose()
{
	const FAnim* A = M ? M->Anims.Find(Anim) : nullptr;
	if (!A || A->Frames < 1) return;
	const int32 F = FMath::FloorToInt(At); const float Part = At - F; const bool bLoop = !bActing;
	const int32 G = F + 1 < A->Frames ? F + 1 : bLoop ? 0 : F;
	auto Mix = [](const FJoint& X, const FJoint& Y, float K) { return FJoint{ FMath::Lerp(X.P, Y.P, K), FMath::Lerp(X.S, Y.S, K), FQuat4f::FastLerp(X.Q, Y.Q, K).GetNormalized() }; };
	Now.SetNum(M->Bones);
	for (int32 B = 0; B < M->Bones; ++B)
	{
		FJoint J = Mix(M->Joint(*A, F, B), M->Joint(*A, G, B), Part);
		if (B == 0) { J.P.X = 0; if (bLoop || Anim >= 33 && Anim <= 36) J.P.Z = 0; }          // the rules decide where it walks
		Now[B] = Blend < 1 ? Mix(Before[B], J, FMath::SmoothStep(0.f, 1.f, Blend)) : J;
	}
	TArray<FMatrix44f> World; World.SetNum(M->Bones);
	for (int32 B = 0; B < M->Bones; ++B)
	{
		const FJoint& J = Now[B];
		FMatrix44f L = FScaleMatrix44f(J.S) * FQuatRotationMatrix44f(J.Q); L.SetOrigin(J.P);
		World[B] = M->Parent[B] >= 0 ? L * World[M->Parent[B]] : L;
	}
	int32 I = 0;
	for (const FPart& P : Parts)
	{
		const FMatrix44f& W = World[P.Bone];
		for (const FCorner& V : P.V) { Points[I] = FVector(ToEngine(W.TransformPosition(V.P))); Normals[I++] = FVector(Turned(W.TransformVector(V.N))).GetSafeNormal(); }
	}
}

void UDWFigure::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Function)
{
	Super::TickComponent(Dt, Type, Function);
	const FAnim* A = M ? M->Anims.Find(Anim) : nullptr;
	if (!A || !Points.Num()) return;
	At += Dt * 20 * Rate; Blend = FMath::Min(1.f, Blend + Dt / .14f);          // the original ran at 20 frames a second
	if (bActing && At >= A->Frames - 1)
	{
		At = A->Frames - 1;
		if (!bHolding) { bActing = false; Pose(); Start(LoopAnim, LoopRate); }
	}
	else if (!bActing) At = FMath::Fmod(At, float(FMath::Max(1, A->Frames)));
	Pose();
	UpdateMeshSection_LinearColor(0, Points, Normals, {}, {}, {}, false);
	Skin->SetVectorParameterValue(TEXT("Tint"), Tint); Skin->SetVectorParameterValue(TEXT("Flash"), Flash);
}
