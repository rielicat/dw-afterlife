#pragma once
#include "CoreMinimal.h"

class UTexture2D;

/**
 * Reads the models and maps that tools/dw1_assets.py converted from the player's own disc.
 * Nothing from the disc is part of this project: without that local folder there is nothing to show.
 * Original space: x right, y down, z into the screen. 150 units make a metre here.
 */
namespace DWDisc
{
	constexpr float UnitsPerMetre = 150;
	inline FVector3f ToEngine(const FVector3f& P) { return FVector3f(P.X, -P.Z, -P.Y) * (100 / UnitsPerMetre); }
	inline FVector3f Turned(const FVector3f& N) { return FVector3f(N.X, -N.Z, -N.Y); }

	struct FCorner { FVector3f P, N; FVector2f UV; FVector3f C; };
	struct FMove { int32 Anim, Power, Cost, Reach, Element; FString Name; };      // Reach: 1 touch, 2 far, 3 wide, 4 self
	struct FAnim { int32 Frames = 0; TArray<int16> Data; float Drift = 0; };       // Drift: units walked per second

	struct FJoint { FVector3f P, S; FQuat4f Q; };
	struct FModel
	{
		FString Name;
		int32 Kind = 0, Level = 0, Radius = 0, Height = 0, Bones = 0;
		TArray<int32> Parent, Grows;
		TArray<TArray<FCorner>> Mesh;        // per bone, three per triangle
		TMap<int32, FAnim> Anims;
		TArray<FMove> Moves;
		UTexture2D* Tex = nullptr;
		int32 Hand[2] = { -1, -1 };
		FJoint Joint(const FAnim& A, int32 Frame, int32 Bone) const;
		const FMove* Basic() const;
		const FMove* Special() const;
	};

	struct FEntrance { int32 X, Y, Z, Turn, Map, Entrance; };
	struct FPieceFrame { int32 Time; FVector4f UV; };
	struct FPiece { int32 X, Y, W, H; FVector3f At; int32 Blend; TArray<FPieceFrame> Frames; };
	struct FMap
	{
		FString Code;
		int32 Id = -1, W = 0, H = 0, Hours = 0;
		FVector3f Eye, Target; float Lens = 1;
		FVector3f Tint[3];
		FEntrance Doors[10];
		TArray<uint8> Ground;              // 100 x 100: 0 open, 128 blocked, 110..119 a way out
		TArray<FIntPoint> Creatures;       // species, original health
		TArray<FPiece> Pieces;
		FVector3f Right, Down, Forward;

		FVector3f Ray(float PX, float PY) const { return Right * ((PX - W / 2) / Lens) + Down * ((PY - H / 2) / Lens) + Forward; }
		FVector2f Project(const FVector3f& P, float* Depth = nullptr) const;
	};

	FString Folder();
	bool Ready();
	const FModel* Model(int32 Id);         // kept for the whole session
	bool LoadMap(int32 Id, FMap& Out);
	UTexture2D* Texture(const FString& File);

	/** Makes sure the rules know this species, with the names and techniques found on the disc. */
	int32 FormFor(int32 ModelId);
}
