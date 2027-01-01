#include "Settlement/DBTownsfolk.h"

#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DBAssets.h"
#include "Encounters/DBGameMode.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/Paths.h"
#include "Player/DBHero.h"
#include "Settlement/DBHavenSquare.h"
#include "Settlement/DBTownWalk.h"
#include "World/DBWorld.h"

// ---------------------------------------------------------------- animation

struct FDBTownsfolkProxy : public FAnimInstanceProxy
{
	explicit FDBTownsfolkProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	const UAnimSequence* Current = nullptr;
	const UAnimSequence* Previous = nullptr;
	float CurrentTime = 0.f, PreviousTime = 0.f, Blend = 1.f, LookYaw = 0.f, LookPitch = 0.f, HipScale = 1.f;

	virtual void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override
	{
		FAnimInstanceProxy::PreUpdate(Instance, DeltaSeconds);
		const auto* Source = CastChecked<UDBTownsfolkAnim>(Instance);
		Current = Source->Current;
		Previous = Source->Previous;
		CurrentTime = Source->CurrentTime;
		PreviousTime = Source->PreviousTime;
		Blend = Source->Blend;
		LookYaw = Source->LookYaw;
		LookPitch = Source->LookPitch;
		HipScale = Source->HipScale;
	}

	virtual bool Evaluate(FPoseContext& Output) override
	{
		if (!Current)
		{
			Output.ResetToRefPose();
			return true;
		}
		if (!Previous || Blend >= 1.f)
		{
			FAnimationPoseData Pose(Output);
			Current->GetAnimationPose(Pose, FAnimExtractContext(static_cast<double>(CurrentTime)));
		}
		else
		{
			FPoseContext To(Output), From(Output);
			FAnimationPoseData ToData(To), FromData(From), Result(Output);
			Current->GetAnimationPose(ToData, FAnimExtractContext(static_cast<double>(CurrentTime)));
			Previous->GetAnimationPose(FromData, FAnimExtractContext(static_cast<double>(PreviousTime)));
			FAnimationRuntime::BlendTwoPosesTogether(ToData, FromData, FMath::SmoothStep(0.f, 1.f, Blend), Result);
		}
		FitBody(Output.Pose);
		return true;
	}

	/** The clips carry the hero's bone lengths. Give each body its own back, then turn the head. */
	void FitBody(FCompactPose& Pose) const
	{
		static const FName Hips(TEXT("pelvis")), Neck(TEXT("neck_01")), Head(TEXT("head"));
		const FBoneContainer& Bones = Pose.GetBoneContainer();
		const FReferenceSkeleton& Names = Bones.GetReferenceSkeleton();
		FCompactPoseBoneIndex Turning[2] = {FCompactPoseBoneIndex(INDEX_NONE), FCompactPoseBoneIndex(INDEX_NONE)};
		for (const FCompactPoseBoneIndex Index : Pose.ForEachBoneIndex())
		{
			if (Index.GetInt() == 0) continue;
			const FName Name = Names.GetBoneName(Bones.MakeMeshPoseIndex(Index).GetInt());
			if (Name == Hips) Pose[Index].SetTranslation(Pose[Index].GetTranslation() * HipScale);
			else Pose[Index].SetTranslation(Bones.GetRefPoseTransform(Index).GetTranslation());
			if (Name == Neck) Turning[0] = Index;
			else if (Name == Head) Turning[1] = Index;
		}
		if (FMath::Abs(LookYaw) + FMath::Abs(LookPitch) < .5f) return;
		// The body faces +Y in its own space, so nodding turns about X.
		const FQuat Turn = FQuat(FVector::UpVector, FMath::DegreesToRadians(LookYaw * .5f)) *
			FQuat(FVector::ForwardVector, FMath::DegreesToRadians(LookPitch * .5f));
		for (const FCompactPoseBoneIndex Index : Turning)
		{
			if (Index.GetInt() == INDEX_NONE) continue;
			FQuat Space = FQuat::Identity;
			for (auto Up = Bones.GetParentBoneIndex(Index); Up.GetInt() != INDEX_NONE; Up = Bones.GetParentBoneIndex(Up))
				Space = Pose[Up].GetRotation() * Space;
			Pose[Index].SetRotation((Space.Inverse() * Turn * Space * Pose[Index].GetRotation()).GetNormalized());
		}
	}
};

FAnimInstanceProxy* UDBTownsfolkAnim::CreateAnimInstanceProxy() { return new FDBTownsfolkProxy(this); }

void UDBTownsfolkAnim::Play(UAnimSequence* Clip, float BlendSeconds, float StartAt)
{
	if (!Clip || Clip == Current) return;
	Previous = Current;
	PreviousTime = CurrentTime;
	Current = Clip;
	CurrentTime = FMath::Fmod(StartAt, FMath::Max(Clip->GetPlayLength(), .01f));
	BlendLength = FMath::Max(BlendSeconds, .001f);
	Blend = Previous ? 0.f : 1.f;
}

void UDBTownsfolkAnim::Advance(float Seconds, float Rate)
{
	Blend = FMath::Min(1.f, Blend + Seconds / BlendLength);
	if (Current) CurrentTime = FMath::Fmod(CurrentTime + Seconds * Rate, FMath::Max(Current->GetPlayLength(), .01f));
	if (Previous && Blend < 1.f) PreviousTime = FMath::Fmod(PreviousTime + Seconds * Rate, FMath::Max(Previous->GetPlayLength(), .01f));
}

// ---------------------------------------------------------------- the town

static TAutoConsoleVariable<float> CrowdScale(TEXT("db.TownCrowd"), 1.f, TEXT("How full the towns are. Read when a town is entered."));

namespace
{
	enum class EPost : uint8 { Vendor, Browse, Chat, Read, Sit, Work, Stand, Door, Guard, Spar, Drill, Master, Pell, Seat };
	enum class ERole : uint8 { Stroller, Porter, Child, Vendor, Guard, Spar, Drill, Fan };
	enum class EDoing : uint8 { Waiting, Walking, Acting, Entering, Inside, Leaving };

	struct FPost
	{
		EPost Kind;
		FVector2D Spot;          // metres in the town's own frame
		float Yaw = 0.f;         // world heading while using it
		int32 Group = INDEX_NONE; // chat circle, sparring pair or stall
		int32 Cell = INDEX_NONE;
		int32 User = INDEX_NONE;
		float Lift = 0.f;        // a seat in the stands: metres above the field
		FVector Place = FVector::ZeroVector;
	};

	struct FPerson
	{
		FString Who;
		FString Carry;
		ERole Role = ERole::Stroller;
		EDoing Doing = EDoing::Waiting;
		USkeletalMeshComponent* Body = nullptr;
		USkeletalMeshComponent* Load = nullptr;
		UDBTownsfolkAnim* Anim = nullptr;
		FVector At = FVector::ZeroVector;
		float Yaw = 0.f, Goal = 0.f, Scale = 1.f, Pace = 95.f, Tempo = 1.f, Phase = 0.f;
		float Timer = 0.f, Beat = 0.f, Side = 0.f, Held = 0.f, Slide = 0.f, Moving = 0.f;
		FVector Shove = FVector::ZeroVector;
		FVector Trod = FVector(1.e9, 0, 0); // where the ground was last felt for
		float Late = 0.f;                   // time not yet lived, for people out of sight
		bool bShade = true;
		int32 Detail = 0;
		TArray<FVector> Path;
		int32 Leg = 0, Post = INDEX_NONE, Next = INDEX_NONE, Copy = 0, Own = INDEX_NONE;
		bool bOwl = false, bLoaded = false, bPlaced = false, bHomeward = false;
		int32 Friend = INDEX_NONE;
		float LookYaw = 0.f, LookPitch = 0.f;
	};

	struct FHen
	{
		UStaticMeshComponent* Mesh = nullptr;
		FVector Home, At, Goal;
		float Yaw = 0.f, Timer = 0.f, Clock = 0.f, Z = 0.f;
	};

	struct FPiece { FString Name; FVector2D Spot; float Yaw, Size, Lift; float Clear; bool Solid; };
	struct FLine { FString Name; FVector2D A, B; float Height; };

	/** The training ground west of Rivers Bend, in metres in that town's frame. */
	const FVector2D ArenaSpot(-146., 72.);

	bool Fixed(ERole Role) { return Role == ERole::Vendor || Role == ERole::Spar || Role == ERole::Guard || Role == ERole::Drill || Role == ERole::Fan; }

	bool Kid(const FString& Who) { return Who == TEXT("Lad") || Who == TEXT("Lass") || Who == TEXT("Urchin") || Who == TEXT("Minnow") || Who == TEXT("Pip") || Who == TEXT("Wren"); }

	FString PersonPath(const FString& Who) { return FString::Printf(TEXT("/Game/LightBlade/Towns/People/%s.%s"), *Who, *Who); }

	const TArray<FString>& Lowland()
	{
		static const TArray<FString> Names = {
			TEXT("Weaver"), TEXT("Carter"), TEXT("Baker"), TEXT("Grocer"), TEXT("Dyer"), TEXT("Potter"), TEXT("Goodwife"),
			TEXT("Docker"), TEXT("Seamstress"), TEXT("Cooper"), TEXT("Forager"), TEXT("Factor"), TEXT("Scholar"), TEXT("Reaper"),
			TEXT("Milkmaid"), TEXT("Mason"), TEXT("Granny"), TEXT("Drover"), TEXT("Fishwife"), TEXT("Tinker"), TEXT("Midwife"),
			TEXT("Alderman"), TEXT("Herbwife"), TEXT("Ploughboy"), TEXT("Grandad"), TEXT("Pilgrim")};
		return Names;
	}

	const TArray<FString>& Highland()
	{
		static const TArray<FString> Names = {
			TEXT("Shepherd"), TEXT("Spinner"), TEXT("Trapper"), TEXT("Goatherd"), TEXT("Smelter"), TEXT("Wisewoman"), TEXT("Huntsman"),
			TEXT("Carder"), TEXT("Miner"), TEXT("Stonewife"), TEXT("Grandad"), TEXT("Factor"), TEXT("Alderman")};
		return Names;
	}

	/** Spare cloth colours for a face that appears a second time in the same town. */
	const FLinearColor SpareDyes[] = {{.085f, .055f, .035f}, {.150f, .138f, .120f}, {.130f, .085f, .052f}, {.070f, .080f, .046f},
		{.042f, .037f, .033f}, {.165f, .080f, .042f}, {.034f, .052f, .082f}, {.270f, .215f, .145f}};
}

struct ADBTownsfolk::FTown
{
	ADBTownsfolk& Owner;
	const ADBWorld& Land;
	const int32 Stop;
	const bool bArena;
	FString Label;
	FVector Origin = FVector::ZeroVector;
	float Yaw = 0.f;
	FBox2D Extent;           // metres
	int32 Crowd = 20;
	FRandomStream Dice;
	FDBTownWalk Walk;
	TArray<FPost> Posts;
	TArray<FPiece> Pieces;
	TArray<FLine> Lines;
	TArray<FVector> Shut;    // places to walk round: x, y and radius in metres
	TArray<FVector2D> HenYards, Playgrounds;
	TArray<FPerson> People;
	TArray<FHen> Hens;
	TArray<USceneComponent*> Parts;
	FStreamableManager Loader;
	TArray<TSharedPtr<FStreamableHandle>> Loads;
	TSharedPtr<FStreamableHandle> Kit; // props and clips, fetched while the streets are being measured
	TArray<UMaterialInstanceDynamic*> Tints; // each is kept alive by the body wearing it
	int32 Frame = 0, Groups = 0, NextPiece = 0, NextPerson = 0, Turn = 0;
	double Clock = 0.;
	bool bMapped = false, bPeopled = false, bNight = false;
	FVector Hero = FVector::ZeroVector;
	FVector Eye = FVector::ZeroVector;
	FVector Cart = FVector::ZeroVector, CartWay = FVector::ZeroVector;
	bool bCart = false;

	FTown(ADBTownsfolk& InOwner, const ADBWorld& InLand, int32 InStop, bool bInArena = false)
		: Owner(InOwner), Land(InLand), Stop(InStop), bArena(bInArena), Dice(9101 + InStop * 77 + (bInArena ? 31 : 0))
	{
		const auto& Site = Land.Stops[Stop];
		Label = Site.Label;
		Origin = Site.Position;
		Yaw = Site.Yaw;
		if (bArena)
		{
			Origin = ArenaAt(Site.Position, Site.Yaw);
			Label = Label + TEXT(" arena");
			PlanArena();
			return; // its people come and go by the gates
		}
		Plan();
		UseRealDoors();
	}

	~FTown()
	{
		if (Kit.IsValid()) Kit->ReleaseHandle();
		for (auto& Load : Loads) if (Load.IsValid()) Load->ReleaseHandle();
		for (USceneComponent* Part : Parts) if (IsValid(Part)) Part->DestroyComponent();
	}

	// ---- layout. The numbers follow DBRegions.cpp, which builds the houses.

	FVector Flat(const FVector2D& Spot) const { return Origin + FRotator(0, Yaw, 0).RotateVector(FVector(Spot.X * 100., Spot.Y * 100., 0.)); }

	FVector2D Out(float Heading) const // a town heading as a direction in the town's own frame
	{
		return FVector2D(FMath::Cos(FMath::DegreesToRadians(Heading)), FMath::Sin(FMath::DegreesToRadians(Heading)));
	}

	FPost& Post(EPost Kind, FVector2D Spot, float Heading, int32 Group = INDEX_NONE)
	{
		FPost Item;
		Item.Kind = Kind;
		Item.Spot = Spot;
		Item.Yaw = Yaw + Heading;
		Item.Group = Group;
		return Posts[Posts.Add(Item)];
	}

	void Piece(const TCHAR* Name, FVector2D Spot, float Heading, float Size = 1.f, float Clear = .45f, float Lift = 0.f, bool Solid = true)
	{
		Pieces.Add({Name, Spot, Heading, Size, Lift, Clear, Solid});
	}

	/** Goods on show. Two crates deep beside a stall, facing the same way as its counter. */
	void Goods(FVector2D Spot, float Front, int32 Seed)
	{
		static const TCHAR* Kinds[] = {TEXT("life_apples"), TEXT("life_cabbages"), TEXT("life_roots"), TEXT("life_loaves")};
		const FVector2D Along = Out(Front + 90);
		for (int32 K = 0; K < 2; ++K)
		{
			const FVector2D P = Spot + Along * (K * .92);
			Piece(Kinds[(Seed + K) % 4], P, Front - 90 + Dice.FRandRange(-5, 5), 1.f, .55f);
			Piece(Kinds[(Seed + K + 2) % 4], P - Out(Front) * .30, Front - 90 + Dice.FRandRange(-7, 7), .96f, .1f, .24f, false);
		}
	}

	void Stall(FVector2D Spot, float Front, int32 Seed, float GoodsSide)
	{
		const FVector2D Ahead = Out(Front), Along = Out(Front + 90);
		const int32 Group = Groups++;
		Post(EPost::Vendor, Spot - Ahead * .42, Front, Group);
		for (int32 Side : {-1, 1}) Post(EPost::Browse, Spot + Ahead * 1.62 + Along * (Side * .58), Front + 180 - Side * 9, Group);
		if (GoodsSide != 0.f)
		{
			Goods(Spot + Ahead * .55 + Along * GoodsSide, Front, Seed);
			Post(EPost::Browse, Spot + Ahead * 1.75 + Along * (GoodsSide + .4), Front + 180, INDEX_NONE);
		}
	}

	void Circle(FVector2D Spot, int32 Count, float Radius = .66f)
	{
		const int32 Group = Groups++;
		const float First = Dice.FRandRange(0, 360);
		for (int32 K = 0; K < Count; ++K)
		{
			const float A = First + K * 360.f / FMath::Max(3, Count);
			Post(EPost::Chat, Spot + Out(A) * Radius, A + 180 + (Count == 2 ? (K ? 30 : -30) : 0), Group);
		}
	}

	void Bench(FVector2D Spot, float Front)
	{
		Piece(TEXT("life_bench"), Spot, Front - 90, 1.f, .35f);
		const int32 Group = Groups++;
		for (int32 Side : {-1, 1}) Post(EPost::Sit, Spot + Out(Front) * .29 + Out(Front + 90) * (Side * .42), Front - Side * 14, Group);
	}

	void Spar(FVector2D Spot, float Heading)
	{
		const int32 Group = Groups++;
		Post(EPost::Spar, Spot - Out(Heading) * .86, Heading, Group);
		Post(EPost::Spar, Spot + Out(Heading) * .86, Heading + 180, Group);
	}

	void Doorway(FVector2D Spot, float Front, bool Tubs = true)
	{
		Post(EPost::Door, Spot, Front + 180);
		if (!Tubs) return;
		for (int32 Side : {-1, 1})
			Piece(TEXT("life_flower_tub"), Spot + Out(Front + 90) * (Side * 1.25) - Out(Front) * .15, Dice.FRandRange(0, 360), Dice.FRandRange(.85f, 1.12f), .42f);
	}

	/** Buildings that report their own doors replace the planned ones, tubs and all. */
	void UseRealDoors()
	{
		TArray<FDoor> Real;
		for (const FDoor& Door : Doors())
		{
			const FVector D = FRotator(0, Yaw, 0).UnrotateVector(Door.Step - Origin);
			if (D.X * .01 > Extent.Min.X && D.X * .01 < Extent.Max.X && D.Y * .01 > Extent.Min.Y && D.Y * .01 < Extent.Max.Y) Real.Add({D * .01, Door.Yaw - Yaw});
		}
		if (!Real.Num()) return;
		Posts.RemoveAll([](const FPost& Item) { return Item.Kind == EPost::Door; });
		Pieces.RemoveAll([](const FPiece& Item) { return Item.Name == TEXT("life_flower_tub"); });
		for (const FDoor& Door : Real) Doorway(FVector2D(Door.Step.X, Door.Step.Y), Door.Yaw);
	}

	/** Pennants between two tall poles. */
	void Pennants(FVector2D A, FVector2D B, float Height = 5.1f)
	{
		Lines.Add({TEXT("life_pennants"), A, B, Height});
	}

	void Market(int32 Rows, float Gap)
	{
		for (int32 Sign : {-1, 1})
		{
			const float Front = Sign > 0 ? -90.f : 90.f;
			for (int32 K = 0; K < Rows; ++K)
			{
				const float X = K * 12.f - 6.f;
				if (K == 1 && Sign < 0) { Post(EPost::Stand, FVector2D(X - 1.5f, Sign * (Gap - 6.f)), Front); continue; }
				if (K % 2 == 0) Stall(FVector2D(X, Sign * (Gap - 6.2f)), Front, K + Sign + 1, Sign > 0 ? -3.2f : 2.25f);
				else
				{
					Doorway(FVector2D(X, Sign * (Gap - 5.1f)), Front);
					Piece(TEXT("life_pottery"), FVector2D(X + 2.9f, Sign * (Gap - 5.5f)), Front - 90, 1.f, .7f, 0.f, false);
				}
				if (K + 1 < Rows)
				{
					const FVector2D Alley(X + 6.f, Sign * (Gap - 6.4f));
					if ((K + (Sign < 0)) % 2) Bench(Alley, Front);
					else Piece(TEXT("life_washing"), FVector2D(X + 6.f, Sign * (Gap - 1.6f)), 90, 1.f, .3f, 0.f, false);
					Post(EPost::Stand, FVector2D(X + 4.2f, Sign * (Gap - 7.4f)), Front);
				}
				// A second row of stalls down the street in front of the doors. The middle stays open for carts.
				if (K % 2 == 1 && (Gap > 16.f || Sign == (K % 4 == 1 ? 1 : -1)))
				{
					const FVector2D Island(X, Sign * (Gap > 16.f ? 5.8f : 5.f));
					Piece(Sign > 0 ? TEXT("@stall_red") : TEXT("@stall_canvas"), Island, Front - 90, 1.f, 1.4f);
					Stall(Island, Front, K + Sign + 3, Sign > 0 ? 2.25f : -3.2f);
				}
				Circle(FVector2D(X + (K % 2 ? 5.4f : 6.8f), Sign * 4.6f), 2 + (K + Sign) % 3);
			}
			Post(EPost::Work, FVector2D(K0(Sign), Sign * 6.9f), 0.f);
			Post(EPost::Guard, FVector2D(42.5f, Sign * 4.6f), 180.f);
		}
		for (int32 K : {-1, 0, 1}) Post(EPost::Read, FVector2D(4.f + K * .62f, -Gap + 7.3f), -90.f + K * 8);
		for (int32 K = 0; K < Rows - 1; ++K) Pennants(FVector2D(K * 9.f + .4f, -Gap + 8.4f), FVector2D(K * 9.f + 1.4f, Gap - 8.4f), K % 2 ? 4.7f : 5.3f);
		HenYards.Add(FVector2D(18.f, Gap - 8.6f));
		HenYards.Add(FVector2D(6.f, -Gap + 9.f));
		Playgrounds.Add(FVector2D(18.f, 0.f));
	}
	static FVector ArenaAt(const FVector& Town, float TownYaw)
	{
		return Town + FRotator(0, TownYaw, 0).RotateVector(FVector(ArenaSpot.X * 100., ArenaSpot.Y * 100., 0.));
	}

	/** Twelve metres of seating. Spot is the left end of its front row, Front the way the spectators look. */
	void Seating(FVector2D Spot, float Front)
	{
		const FVector2D Back = Out(Front + 180), Along = Out(Front + 90);
		const int32 Group = Groups++;
		for (int32 Row = 0; Row < 5; ++Row) for (int32 K = 0; K < 13; ++K)
		{
			// Fuller in front, with gaps and neighbours who came together.
			if (Dice.FRand() > .36f - Row * .045f + (K % 5 < 2 ? .12f : 0.f)) continue;
			FPost& Seat = Post(EPost::Seat, Spot + Along * (.75 + K * .87 + Dice.FRandRange(-.08f, .08f)) + Back * (1.16 + Row * .95), Front + Dice.FRandRange(-9.f, 9.f), Group);
			Seat.Lift = .9f + Row * .52f;
		}
	}

	/** After River City Overview: two companies at drill, bouts in the ring, full stands. */
	void PlanArena()
	{
		auto At = [](double X, double Y) { return FVector2D(X, Y); };
		Extent = FBox2D(At(-31, -27), At(24, 18));
		Crowd = 12; // besides the soldiers and the stands
		for (int32 Company = 0; Company < 2; ++Company)
		{
			const int32 Group = Groups++;
			for (int32 Row = 0; Row < 4; ++Row) for (int32 K = 0; K < 5; ++K)
				Post(EPost::Drill, At(-15.2 + Company * 12.6 + K * 1.9 + Dice.FRandRange(-.07f, .07f), 1.6 + Row * 2.1 + Dice.FRandRange(-.07f, .07f)), 90, Group);
			Post(EPost::Master, At(-11.4 + Company * 12.6, 11.2), -90, Group);
		}
		Spar(At(10.1, -6.9), 25);
		Spar(At(14.0, -4.0), 110);
		for (int32 K = 0; K < 3; ++K) Post(EPost::Pell, At(-10 + K * 3.5, K == 1 ? -8.4 : -8.0), -90, INDEX_NONE);
		// Six stands: three along the river side, three along the south.
		for (int32 K = 0; K < 3; ++K) Seating(At(23, -8 + K * 12), 180);
		for (int32 K = 0; K < 3; ++K) Seating(At(4 - K * 12, 17), -90);
		for (float A : {20.f, 100.f, 200.f, 300.f}) Post(EPost::Stand, At(12, -5.5) + Out(A) * 6.3, A + 180); // leaning on the ring
		for (int32 K = 0; K < 4; ++K) Post(EPost::Stand, At(20.6, -11 + K * 6.5), 180);
		for (int32 K = 0; K < 3; ++K) Post(EPost::Stand, At(-19 + K * 13, 13), -90);
		Circle(At(17.6, 7.4), 3);
		Circle(At(-19.4, -9.5), 3);
		Circle(At(1.6, -11.5), 2);
		Circle(At(-13, -15.5), 3);
		for (int32 Side : {-1, 1}) Post(EPost::Guard, At(5 + Side * 3.6, -23.6), 90);
		for (int32 Side : {-1, 1}) Post(EPost::Guard, At(-27.4, Side * 3.6), 0);
		Post(EPost::Door, At(5, -26), -90);   // the north gate
		Post(EPost::Door, At(-30, 0), 180);   // the west gate
		Playgrounds.Add(At(-22, -13));
		// The arena's fence, posts and butts are thin and have no collision of their own.
		for (float A = 0.f; A < 360.f; A += 6.f) if (FMath::Abs(A - 135.f) > 14.f) Shut.Add(FVector(12 + Out(A).X * 5.2, -5.5 + Out(A).Y * 5.2, .3));
		for (int32 K = 0; K < 6; ++K) Shut.Add(FVector(-10 + K % 3 * 3.5, K < 3 ? -9.1 : -12.6, .5));
		for (int32 K = 0; K < 4; ++K) Shut.Add(FVector(-20.7, 10 - K * 3.5, .7));
	}

	static float K0(int32 Sign) { return Sign > 0 ? 11.f : 23.2f; }

	void Plan()
	{
		auto At = [](double X, double Y) { return FVector2D(X, Y); };
		Extent = FBox2D(At(-18, -14), At(44, 14));
		if (Label == TEXT("Hearthhaven"))
		{
			// The square was laid out in its own axes: here X runs along its y and Y along its x.
			Origin = FVector(224574, 23718, 6866);
			Yaw = 0.f;
			Extent = FBox2D(At(-12, -23), At(32, 19));
			Crowd = 42;
			const float Stalls[6][3] = {{-17.f, -4.5f, 78}, {-16.5f, 2.4f, 85}, {-15.2f, 8.6f, 60}, {17.5f, -3.6f, -70}, {-14.f, 17.f, 60}, {-13.f, 22.f, 65}};
			for (int32 K = 0; K < 6; ++K) Stall(At(Stalls[K][1], Stalls[K][0]), 180.f - Stalls[K][2], K, K == 3 ? 0.f : (K % 2 ? 2.3f : -3.1f));
			Spar(At(-1.6, 7.0), 35);
			Spar(At(.4, 11.2), 100);
			for (float A : {150.f, 200.f, 330.f}) Post(EPost::Stand, At(-1.2, 7.2) + FVector2D(Out(A).X * 6.7, Out(A).Y * 8.4), A + 180); // watching the bouts
			Circle(At(-1.5, -9.5), 3);
			Circle(At(5.2, -8.0), 3);
			Circle(At(-8.8, -14.6), 4, .8f);
			Circle(At(-9.6, 2.6), 3);
			Circle(At(19.5, -7.0), 3);
			Circle(At(-6.6, -5.2), 2);
			Circle(At(14.0, 7.0), 3);
			Bench(At(-7.6, -9.4), 0);
			Bench(At(7.0, -2.4), 180);
			Bench(At(24.6, -4.5), 200);
			Bench(At(12.4, 12.6), 150);
			for (int32 K : {-1, 0, 1}) Post(EPost::Read, At(15.2 - K * .12, 14.0 + K * .62), 20 + K * 8);
			for (float A : {40.f, 160.f, 280.f}) Post(EPost::Stand, At(-3.4, -11.6) + Out(A) * 2.1, A + 180); // the cook fire
			Post(EPost::Work, At(6.8, -5.4), 200);
			Post(EPost::Work, At(-3.4, -14.6), 90);
			Post(EPost::Guard, At(9.4, 1.2), 235);
			Post(EPost::Guard, At(9.9, 4.2), 235);
			Post(EPost::Guard, At(-10.5, -2.6), 180);
			const float Homes[5][4] = {{-25.5f, -3.5f, 0, 3.1f}, {-26.f, 8.f, -4, 3.7f}, {-23.5f, 19.f, -10, 3.1f}, {-14.f, 28.f, -25, 3.7f}, {24.f, 16.5f, 62, 3.7f}};
			for (const auto& Home : Homes)
			{
				const float A = FMath::DegreesToRadians(Home[2]), C = FMath::Cos(A), S = FMath::Sin(A);
				const double X = Home[0] + C * Home[3] + S * .85, Y = Home[1] + S * Home[3] - C * .85;
				Doorway(At(Y, X), FMath::RadiansToDegrees(FMath::Atan2(S, -C)));
			}
			Post(EPost::Door, At(10.0, -10.1), 7); // the smithy
			if (DBHaven::Ready()) // the market house on the terrace
			{
				const bool bStair = DBHaven::HasUpperTown();
				Extent.Max.Y = 31;
				Stall(At(10.2, 27.0), 180, 7, 0.f);
				if (bStair)
				{
					// The picture has some twenty people in front of the hall.
					Crowd = 64;
					Circle(At(11.9, 7.6), 3);
					Circle(At(12.8, 9.6), 4, .8f);
					Circle(At(11.0, 16.0), 3);
					Circle(At(11.5, 18.4), 3);
					Circle(At(8.5, 22.4), 2);
					Circle(At(13.9, 30.6), 3);
					Bench(At(10.9, 14.6), 180);
					Post(EPost::Guard, At(12.9, 21.9), 200);
					Post(EPost::Stand, At(10.9, 12.9), 180); // looks down on the bouts
					Post(EPost::Stand, At(9.4, 19.4), 190);
				}
			}
			if (!DBHaven::Ready()) // the picture has plain linen and no bunting
			{
				Pennants(At(-6.5, -13.4), At(5.6, -13.0));
				Pennants(At(5.6, -13.0), At(16.4, -11.2));
				Pennants(At(5.6, -13.0), At(7.6, -.8));
			}
			Piece(TEXT("life_washing"), At(14.6, -20.6), 5, 1.f, .3f, 0.f, false);
			Piece(TEXT("life_pottery"), At(5.4, -14.2), 95, 1.f, .7f, 0.f, false);
			HenYards.Add(At(8.6, -11.4));
			HenYards.Add(At(-8.4, -7.4));
			Playgrounds.Add(At(6, -7));
		}
		else if (Label == TEXT("Rivers Bend"))
		{
			Extent = FBox2D(At(-18, -15), At(60, 15));
			Crowd = 56;
			Market(6, 17);
			Circle(At(30, -9.2), 4, .8f);
			Playgrounds.Add(At(42, 0));
		}
		else if (Label == TEXT("Baywatch") || Label == TEXT("Ironridge")) { Crowd = 34; Market(4, 15); }
		else if (Label == TEXT("Shadowfen")) { Crowd = 20; Market(4, 15); }
		else if (Label == TEXT("Alder Hollow"))
		{
			Extent = FBox2D(At(-12, -26), At(46, 26));
			Crowd = 30;
			for (int32 H = 0; H < 10; ++H)
			{
				const float A = (H - 4.5f) * .493f, Turn2 = FMath::RadiansToDegrees(A);
				const float Reach = H == 5 ? 4.4f : 4.75f;
				const FVector2D Centre(17 + 26 * FMath::Cos(A), 25 * FMath::Sin(A));
				Doorway(Centre + Out(180 + Turn2) * Reach, 180 + Turn2, H != 5);
				if (H % 3 == 1) Bench(Centre + Out(180 + Turn2) * 5.4 + Out(270 + Turn2) * 3.4, 180 + Turn2);
			}
			for (int32 K = 0; K < 5; ++K) Post(EPost::Stand, At(15, 0) + Out(K * 72.f + 20) * 1.95, K * 72.f + 200);
			Bench(At(15, 3.6), -90);
			Bench(At(18.3, -1.6), 153);
			Stall(At(7, -6), 90, 1, -3.f);
			Circle(At(11, 7.5), 3);
			Circle(At(24, 6.5), 3);
			Circle(At(24.5, -8), 4, .8f);
			Circle(At(3, 4), 2);
			Post(EPost::Work, At(11.6, -5.2), -90);
			Post(EPost::Work, At(6.0, 7.2), 60);
			Post(EPost::Guard, At(-4, 3.6), 180);
			Pennants(At(8, 5.2), At(20.5, 9.2));
			Pennants(At(20.5, 9.2), At(22.4, -4.2));
			Pennants(At(22.4, -4.2), At(17.4, -9.6));
			Piece(TEXT("life_washing"), At(30, 13.6), 40, 1.f, .3f, 0.f, false);
			Piece(TEXT("life_pottery"), At(9.8, -7.8), 90, 1.f, .7f, 0.f, false);
			HenYards.Add(At(20, 11.5));
			HenYards.Add(At(28, -11));
			Playgrounds.Add(At(20, 0));
		}
		else if (Label == TEXT("Frostmere"))
		{
			Extent = FBox2D(At(-16, -16), At(46, 16));
			Crowd = 28;
			for (int32 Side : {-1, 1}) for (int32 K = 0; K < 5; ++K)
			{
				const float X = K * 12.f - 9.f, Front = Side > 0 ? -90.f : 90.f, Y = Side * (15 + K % 2 * 3 - 4.7f);
				if (X > 40) continue;
				Doorway(At(X, Y), Front, K % 2 == 0);
				if (K % 2 && !(K == 3 && Side > 0)) Bench(At(X + 3.6, Side * 8.8), Front); // the smithy stands there
				if (K == 1 || K == 3) Circle(At(X + (Side > 0 ? 1.5 : -3), Side * 7.8), 3);
				else Post(EPost::Stand, At(X + 2, Side * 5.6), Front);
			}
			Circle(At(9, -4.6), 2);
			Post(EPost::Work, At(20.4, 5.2), 60);
			Post(EPost::Read, At(22, 4.8), 90);
			for (int32 Side : {-1, 1}) Post(EPost::Guard, At(41, Side * 4.2), 180);
			Goods(At(-2.4, -9.4), 90, 2);
			Goods(At(8.4, 11.2), -90, 0);
			Pennants(At(3.2, -7.2), At(4.4, 7.4));
			Pennants(At(27.4, -7.4), At(28.2, 4.4));
			HenYards.Add(At(11, 8.6));
			Playgrounds.Add(At(14, 0));
		}
		else if (Label == TEXT("Lanternwood Trail"))
		{
			// The two at the fence, one looking down the road and one at whoever comes.
			Extent = FBox2D(At(-4, -8), At(26, 10));
			Crowd = 0;
			Post(EPost::Guard, At(8.9, 3.7), 190);
			Post(EPost::Guard, At(11.9, 3.35), 176);
		}
		else if (Label == TEXT("Lanternwood Gate"))
		{
			// Measured from the stop, 38 m before the gate. See World/DBLanternGate.cpp.
			Extent = FBox2D(At(27, -26), At(103, 25));
			Crowd = 9;
			Post(EPost::Guard, At(35.9, -3.5), 176);
			Post(EPost::Guard, At(35.7, 3.5), 184);
			Post(EPost::Guard, At(98.3, 3.6), 0);
			Post(EPost::Guard, At(60.8, 3.4), 130);
			Circle(At(64.6, 8.6), 3);
			Circle(At(73.5, -4.9), 2);
			Bench(At(68.6, 7.4), 205);
			Post(EPost::Work, At(52.2, -3.9), 200);
			Post(EPost::Stand, At(67.0, 2.6), 75);
			Playgrounds.Add(At(70, 1));
			HenYards.Add(At(79, -14));
		}
		else if (Label == TEXT("Rivergate Quay"))
		{
			Extent = FBox2D(At(-68, -26), At(12, 26));
			Crowd = 58;
			// The waterfront by the bridge, where travellers arrive: two stalls, landed goods and a cart being loaded.
			for (int32 Side : {-1, 1})
			{
				const float Front = Side > 0 ? -90.f : 90.f;
				Piece(Side > 0 ? TEXT("@stall_red") : TEXT("@stall_canvas"), At(6.2, Side * 8.0), Front - 90, 1.f, 1.4f);
				Stall(At(6.2, Side * 8.0), Front, 2 + Side, Side > 0 ? 2.4f : -3.3f);
				for (int32 K = 0; K < 3; ++K) Piece(K == 1 ? TEXT("@crate") : TEXT("@barrel"), At(10.6 + K % 2 * .85, Side * (5.9 + K * .62)), 40 * K + 15, 1.f, .5f);
				Post(EPost::Stand, At(11.3, Side * 8.6), 0); // looking over the river
				Pennants(At(2.2 + (Side > 0 ? 0 : 6.2), -5.3), At(2.6 + (Side > 0 ? 0 : 6.2), 5.3), Side > 0 ? 5.3f : 4.8f);
			}
			Piece(TEXT("@cart"), At(9.4, -10.6), 74, 1.f, 1.5f);
			Piece(TEXT("@sack"), At(8.0, -11.9), 20, 1.f, .4f);
			Piece(TEXT("@sack"), At(8.4, -12.5), 130, 1.f, .4f);
			Post(EPost::Work, At(7.7, -10.6), 0);
			Post(EPost::Work, At(9.6, 7.0), 0);
			Circle(At(8.0, 3.7), 3);
			Circle(At(2.6, -4.2), 3);
			Circle(At(9.3, 11.0), 4, .8f);
			for (int32 Side : {-1, 1})
			{
				const float Front = Side > 0 ? -90.f : 90.f;
				for (int32 K = 0; K < 5; ++K)
				{
					const float X = -15.f - K * 12.f;
					Doorway(At(X, Side * 9.1), Front);
					if (K < 4 && (K + (Side > 0)) % 2) Bench(At(X - 6, Side * 7.8), Front);
					if (K % 2 == 0) Circle(At(X - 3.4, Side * 4.9), 2 + (K + Side > 0));
					else Post(EPost::Stand, At(X - 1.5, Side * 5.2), Front);
				}
				for (int32 K = 0; K < 3; ++K) Stall(At(1 - K * 2, Side * (10 + 7 * K)), 180, K + Side + 1, 0.f);
				Goods(At(-3.4, Side * 7.2), 180, 1 + Side);
				Post(EPost::Guard, At(9, Side * 4.4), 0);
				Post(EPost::Work, At(-4.4, Side * 8.4), 90 - Side * 90);
				Pennants(At(-9, Side * 5.6), At(-21, Side * 5.4));
				HenYards.Add(At(-27, Side * 6.6));
			}
			Circle(At(-7.5, 6), 4, .8f);
			Playgrounds.Add(At(-22, 0));
			Playgrounds.Add(At(-46, 0));
		}
		else if (Label == TEXT("Greenvale"))
		{
			Extent = FBox2D(At(-10, -9), At(44, 30));
			Crowd = 30;
			for (int32 K = 0; K < 4; ++K)
			{
				Doorway(At(12 * K, 27.6), -85);
				if (K < 3) { if (K % 2) Bench(At(12 * K + 6, 26.4), -90); else Piece(TEXT("life_washing"), At(12 * K + 6, 28.4), 4, 1.f, .3f, 0.f, false); }
			}
			for (int32 K = 0; K < 5; ++K) Post(EPost::Work, At(2 + 6.2 * K, -7.4), -90 + K * 7);
			for (int32 K = 0; K < 3; ++K) Circle(At(4 + 11 * K, 6 + K % 2 * 5), 2 + K % 2);
			Circle(At(15, 20.5), 3);
			for (int32 K = 0; K < 4; ++K) Post(EPost::Stand, At(1 + 9.5 * K, 4.3), -90);
			Goods(At(6, 23.2), -90, 1);
			Goods(At(-.4, -5.8), 90, 0);
			Pennants(At(6, 17), At(18, 18.4));
			Pennants(At(18, 18.4), At(28.6, 16.2));
			HenYards.Add(At(11, 23));
			HenYards.Add(At(24, 22));
			Playgrounds.Add(At(14, 13));
		}
	}

	static FString PropPath(const FString& Name)
	{
		if (!Name.StartsWith(TEXT("@"))) return TEXT("Towns/Life/") + Name;
		const FString Built = Name.Mid(1); // from the set the town itself is built with
		return TEXT("Trial/Town/") + Built + TEXT("/") + Built + TEXT("/StaticMeshes/") + Built;
	}

	/** Ask early for everything the street needs, so that setting it up never waits for the disk. */
	void Fetch()
	{
		TArray<FSoftObjectPath> Wanted;
		auto Want = [&Wanted](const FString& Path)
		{
			const FString Full = FString(TEXT("/Game/LightBlade/")) + Path + TEXT(".") + FPaths::GetCleanFilename(Path);
			Wanted.AddUnique(FSoftObjectPath(Full));
		};
		for (const FPiece& Item : Pieces) Want(PropPath(Item.Name));
		for (const FLine& Item : Lines) Want(PropPath(Item.Name));
		for (const TCHAR* Name : {TEXT("life_hen_red"), TEXT("life_hen_white")}) Want(PropPath(Name));
		for (const TCHAR* Name : {TEXT("idle"), TEXT("talk"), TEXT("interact"), TEXT("sit"), TEXT("fix"), TEXT("torch"), TEXT("stroll"), TEXT("jog"),
			TEXT("ready"), TEXT("guard"), TEXT("light1"), TEXT("light2"), TEXT("light3"), TEXT("heavy")}) Want(FString(TEXT("Hero/A_")) + Name);
		Kit = Loader.RequestAsyncLoad(Wanted);
	}

	// ---- putting it on the ground

	/** False once finished. */
	bool Map(double Budget)
	{
		const double Until = FPlatformTime::Seconds() + Budget;
		auto Step = [this](const FVector& From, const FVector& To, FVector& Land3)
		{
			Land3 = Land.MoveOnGround(From, To, 26.f);
			return FVector::DistSquared2D(Land3, To) < 36. && FMath::Abs(Land3.Z - From.Z) < 34.;
		};
		if (!Walk.Started())
		{
			Walk.Begin(Origin, Yaw, Extent);
			// Start from open ground near the middle of the street.
			for (int32 K = 0; K < 24 && !Walk.Started(); ++K)
			{
				const FVector2D Seed = (Label == TEXT("Hearthhaven") ? FVector2D(4, -6) : Label == TEXT("Lanternwood Gate") ? FVector2D(42, 0) : Label == TEXT("Rivergate Quay") ? FVector2D(-10, 0) : FVector2D(3, 0))
					+ Out(K * 137.5f) * (K * .35);
				FVector From = Flat(Seed);
				From.Z = FMath::Max<double>(Land.Elevation(From.X, From.Y), Label == TEXT("Hearthhaven") ? Origin.Z : -1.e9);
				FVector Reached;
				if (Step(From, From + FVector(8, 0, 0), Reached)) Walk.Seed(Reached);
			}
			if (!Walk.Started()) return false;
		}
		while (FPlatformTime::Seconds() < Until) if (!Walk.Spread(Step, 6)) return false;
		return true;
	}

	void Settle()
	{
		auto Lane = [this](const FVector2D& Spot) // leave the middle of a street to carts and the traveller
		{
			return bArena || Label == TEXT("Hearthhaven") || Label == TEXT("Greenvale") || Label == TEXT("Alder Hollow") ? 0.f
				: FMath::Clamp(1.f - (FMath::Abs(static_cast<float>(Spot.Y)) - 1.6f) / 1.6f, 0.f, 1.f) * 1.4f;
		};
		Walk.Weigh(Lane);
		// The town was measured from the plan. Whatever turned out to stand inside a wall is left out.
		Pieces.RemoveAll([this](const FPiece& Item) { return Walk.Near(Item.Spot, .6f) == INDEX_NONE; });
		Posts.RemoveAll([this](const FPost& Item) { return Item.Kind == EPost::Sit && Walk.Near(Item.Spot, .6f) == INDEX_NONE; });
		Lines.RemoveAll([this](const FLine& Item) { return Walk.Near(Item.A, .8f) == INDEX_NONE || Walk.Near(Item.B, .8f) == INDEX_NONE; });
		for (const FPiece& Item : Pieces) if (Item.Clear > .2f) Walk.Block(Item.Spot, Item.Clear);
		for (const FVector& Item : Shut) Walk.Block(FVector2D(Item.X, Item.Y), float(Item.Z));
		for (const FLine& Item : Lines) { Walk.Block(Item.A, .3f); Walk.Block(Item.B, .3f); }
		Walk.Join();
		for (int32 I = Posts.Num() - 1; I >= 0; --I)
		{
			FPost& Item = Posts[I];
			if (Item.Kind == EPost::Seat)
			{
				// Nobody walks up there: the row itself says how high it is.
				const int32 Below = Walk.Near(Item.Spot, 9.f);
				if (Below == INDEX_NONE) { Posts.RemoveAt(I); continue; }
				Item.Place = Flat(Item.Spot);
				Item.Place.Z = Walk.Height(Below) + Item.Lift * 100.;
				Item.Place.Z = Ground(Item.Place);
				// No stand was built here.
				if (Item.Place.Z < Walk.Height(Below) + Item.Lift * 100. - 60.) { Posts.RemoveAt(I); continue; }
				Item.Place.Z += 10.; // the benches are a little higher than those the clip was made for
				continue;
			}
			// A seat, a counter and a doorstep are off the walking grid. Everyone else stands on it.
			const float Reach = Item.Kind == EPost::Vendor ? 3.2f : Item.Kind == EPost::Sit ? 1.6f : Item.Kind == EPost::Door ? 2.6f : 1.1f;
			Item.Cell = Walk.Near(Item.Spot, Reach);
			if (Item.Cell == INDEX_NONE) { Posts.RemoveAt(I); continue; }
			Item.Place = Flat(Item.Spot);
			Item.Place.Z = Walk.Height(Item.Cell);
			const bool Exact = Item.Kind == EPost::Vendor || Item.Kind == EPost::Sit || Walk.Open(Item.Spot);
			if (!Exact) Item.Place = Walk.Point(Item.Cell);
			if (Item.Kind != EPost::Vendor && Item.Kind != EPost::Sit && Item.Kind != EPost::Door) Walk.Crowd(Item.Cell);
		}
		Dress();
		Invite();
	}

	void Dress()
	{
		auto* Pole = DBAssets::Shape(TEXT("Cylinder"));
		auto* Oak = DBAssets::Find<UMaterialInterface>(TEXT("Trial/Framing/lb_oak"));
		auto Stand = [&](UStaticMesh* Mesh, const FTransform& Where, bool Solid, UMaterialInterface* Skin = nullptr) -> UStaticMeshComponent*
		{
			if (!Mesh) return nullptr;
			auto* Item = NewObject<UStaticMeshComponent>(&Owner);
			Item->SetupAttachment(Owner.GetRootComponent());
			Item->SetStaticMesh(Mesh);
			if (Skin) Item->SetMaterial(0, Skin);
			Item->SetWorldTransform(Where);
			Item->SetCollisionEnabled(Solid ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
			Item->SetCollisionResponseToAllChannels(ECR_Ignore);
			if (Solid) Item->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
			Item->SetCullDistance(11000.f);
			Item->RegisterComponent();
			Parts.Add(Item);
			return Item;
		};
		auto Prop = [](const FString& Name) { return DBAssets::Find<UStaticMesh>(PropPath(Name)); };
		int32 Placed = 0, AtDoors = 0;
		for (const FPiece& Item : Pieces)
		{
			const int32 Cell = Walk.Near(Item.Spot, 2.5f);
			if (Cell == INDEX_NONE) continue;
			FVector P = Flat(Item.Spot);
			if (Item.Solid && Land.AtRoomDoor(P, Item.Clear * 75.)) { ++AtDoors; continue; }
			P.Z = Ground(FVector(P.X, P.Y, Walk.Height(Cell))) + Item.Lift * 100.;
			Placed += Stand(Prop(Item.Name), FTransform(FRotator(0, Yaw + Item.Yaw, 0), P, FVector(Item.Size)), Item.Solid) != nullptr;
		}
		for (const FLine& Item : Lines)
		{
			FVector Tops[2];
			int32 Found = 0;
			for (const FVector2D& Spot : {Item.A, Item.B})
			{
				const int32 Cell = Walk.Near(Spot, 2.5f);
				if (Cell == INDEX_NONE) break;
				FVector P = Flat(Spot);
				P.Z = Ground(FVector(P.X, P.Y, Walk.Height(Cell)));
				Tops[Found++] = P + FVector(0, 0, Item.Height * 100.);
			}
			if (Found < 2) continue;
			for (const FVector& Top : Tops)
				Stand(Pole, FTransform(FRotator::ZeroRotator, Top - FVector(0, 0, Item.Height * 50. + 10.), FVector(.11, .11, Item.Height + .5)), true, Oak);
			const FVector Along = Tops[1] - Tops[0];
			const double Reach = Along.Size();
			Placed += Stand(Prop(Item.Name), FTransform(Along.Rotation(), Tops[0], FVector(Reach / 1200., 1., Reach / 1200.)), false) != nullptr;
		}
		for (int32 Yard = 0; Yard < HenYards.Num(); ++Yard) for (int32 K = 0; K < 3; ++K)
		{
			const int32 Cell = Walk.Near(HenYards[Yard] + Out(K * 120.f + Yard * 40) * .8, 2.f);
			if (Cell == INDEX_NONE) continue;
			FHen Hen;
			Hen.Mesh = Stand(Prop((K + Yard) % 2 ? TEXT("life_hen_white") : TEXT("life_hen_red")), FTransform(Walk.Point(Cell)), false);
			if (!Hen.Mesh) continue;
			Hen.Home = Hen.At = Hen.Goal = Walk.Point(Cell);
			Hen.Clock = Dice.FRandRange(0, 9);
			Hens.Add(Hen);
		}
		UE_LOG(LogTemp, Display, TEXT("Townsfolk %s: %d cells walkable, %d posts, %d of %d dressings, %d left out in front of doors, %d hens"), *Label, Walk.Count(), Posts.Num(), Placed, Pieces.Num() + Lines.Num(), AtDoors, Hens.Num());
	}

	double Ground(const FVector& P) const
	{
		FHitResult Hit;
		FCollisionQueryParams Params(NAME_None, true);
		return Owner.GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0, 0, 45), P - FVector(0, 0, 70), ECC_Visibility, Params) && Hit.ImpactNormal.Z > .5
			? Hit.ImpactPoint.Z : P.Z;
	}

	// ---- the people

	int32 FreePost(EPost Kind, int32 Group = INDEX_NONE) const
	{
		for (int32 I = 0; I < Posts.Num(); ++I) if (Posts[I].Kind == Kind && Posts[I].User == INDEX_NONE && (Group == INDEX_NONE || Posts[I].Group == Group)) return I;
		return INDEX_NONE;
	}

	void Invite()
	{
		const bool High = Label == TEXT("Ironridge") || Label == TEXT("Frostmere");
		TArray<FString> Names = High ? Highland() : Lowland();
		// Each town greets with a different set of faces.
		for (int32 I = Names.Num() - 1; I > 0; --I) Names.Swap(I, Dice.RandRange(0, I));
		TMap<FString, int32> Seen;
		int32 Next = 0;
		auto Join = [&](const FString& Who, ERole Part, int32 At)
		{
			FPerson P;
			P.Who = Who;
			P.Role = Part;
			P.Copy = Seen.FindOrAdd(Who)++;
			P.Scale = (Kid(Who) ? .72f : 1.f) * Dice.FRandRange(.965f, 1.035f);
			P.Tempo = Dice.FRandRange(.88f, 1.1f);
			P.Pace = (Part == ERole::Child ? 245.f : Part == ERole::Porter ? 112.f : Dice.FRandRange(82.f, 118.f));
			if (Who == TEXT("Granny") || Who == TEXT("Grandad") || Who == TEXT("Pilgrim")) P.Pace = 66.f;
			P.Phase = Dice.FRandRange(0.f, 5.f);
			P.bOwl = Part == ERole::Guard || Dice.FRand() < .14f;
			P.Post = At;
			const int32 I = People.Add(P);
			if (At != INDEX_NONE) Posts[At].User = I;
			return I;
		};
		auto Someone = [&] { return Names[Next++ % Names.Num()]; };
		const float Full = CrowdScale.GetValueOnGameThread();
		if (bArena)
		{
			static const TCHAR* Companies[2][3] = {{TEXT("Watchman"), TEXT("Pikeman"), TEXT("Squire")}, {TEXT("Swordsman"), TEXT("Corporal"), TEXT("Recruit")}};
			int32 First = INDEX_NONE, Soldiers = 0;
			for (int32 At = 0; At < Posts.Num(); ++At)
			{
				const FPost Item = Posts[At];
				const bool Sword = Item.Kind == EPost::Drill || Item.Kind == EPost::Spar || Item.Kind == EPost::Pell;
				if (Sword || Item.Kind == EPost::Master)
				{
					if (First == INDEX_NONE) First = Item.Group;
					if (Item.Kind == EPost::Drill && Dice.FRand() > Full) continue;
					const int32 Company = Item.Kind == EPost::Drill ? int32(Item.Group != First) : At % 2;
					const int32 I = Join(Sword ? Companies[Company][(Soldiers++ * 5 + At / 5) % 3] : TEXT("Sergeant"), ERole::Drill, At);
					People[I].Carry = Sword ? TEXT("carry_practice_sword") : TEXT("");
					People[I].Tempo = 1.f; // in step
					People[I].bOwl = false;
				}
				else if (Item.Kind == EPost::Seat && Dice.FRand() < Full)
				{
					const bool Small = Dice.FRand() < .12f;
					static const TCHAR* Little[] = {TEXT("Lad"), TEXT("Lass"), TEXT("Urchin"), TEXT("Minnow")};
					People[Join(Small ? FString(Little[At % 4]) : Someone(), ERole::Fan, At)].bOwl = false;
				}
			}
			for (FPerson& P : People) P.Own = P.Post;
		}
		for (int32 At = FreePost(EPost::Vendor); At != INDEX_NONE; At = FreePost(EPost::Vendor)) Join(Someone(), ERole::Vendor, At);
		int32 Watch = 0;
		for (int32 At = FreePost(EPost::Guard); At != INDEX_NONE; At = FreePost(EPost::Guard))
			People[Join(Watch++ % 2 ? TEXT("Sergeant") : TEXT("Watchman"), ERole::Guard, At)].Carry = TEXT("carry_halberd");
		for (int32 At = FreePost(EPost::Spar); At != INDEX_NONE; At = FreePost(EPost::Spar))
		{
			static const TCHAR* Fighters[] = {TEXT("Ploughboy"), TEXT("Docker"), TEXT("Drover"), TEXT("Mason")};
			const FString Who = Fighters[At % 4];
			Names.Remove(Who);
			People[Join(Who, ERole::Spar, At)].Carry = TEXT("carry_practice_sword");
		}
		Crowd = FMath::Clamp(FMath::RoundToInt32(Crowd * Full), 0, 90);
		static const TCHAR* Young[] = {TEXT("Lad"), TEXT("Lass"), TEXT("Urchin"), TEXT("Minnow")};
		const int32 Youngsters = bArena ? 2 : FMath::Clamp(Crowd / 7, 2, 5);
		for (int32 K = 0; K < Youngsters && Playgrounds.Num(); ++K)
		{
			static const TCHAR* Wrapped[] = {TEXT("Pip"), TEXT("Wren")};
			const int32 I = Join(High ? Wrapped[K % 2] : Young[(K + Stop) % 4], ERole::Child, INDEX_NONE);
			if (K % 2) { People[I].Friend = I - 1; People[I - 1].Friend = I; }
		}
		if (bArena) Crowd += People.Num();
		static const TCHAR* Loads2[] = {TEXT("carry_basket"), TEXT("carry_greens"), TEXT("carry_bucket")};
		for (int32 K = 0; People.Num() < Crowd; ++K)
		{
			const bool Porter = K % 4 == 1;
			const int32 I = Join(Someone(), Porter ? ERole::Porter : ERole::Stroller, INDEX_NONE);
			if (Porter || K % 5 == 3) People[I].Carry = Loads2[K % 3];
		}
		bPeopled = true;
	}

	/** Bring in one person at a time, so arriving in a town never stops the game. */
	void Welcome()
	{
		if (NextPerson < People.Num() && Loads.Num() - Ready() < 3)
		{
			FPerson& P = People[NextPerson++];
			TArray<FSoftObjectPath> Wanted = {FSoftObjectPath(PersonPath(P.Who))};
			if (!P.Carry.IsEmpty()) Wanted.Add(FSoftObjectPath(FString::Printf(TEXT("/Game/LightBlade/Towns/Life/%s.%s"), *P.Carry, *P.Carry)));
			Loads.Add(Loader.RequestAsyncLoad(Wanted));
		}
		for (int32 I = 0; I < Loads.Num(); ++I)
		{
			FPerson& P = People[I];
			if (P.bLoaded || (Loads[I].IsValid() && !Loads[I]->HasLoadCompleted())) continue;
#if WITH_EDITOR
			// Loaded is not yet ready: touching a model that is still being prepared stops the game until it is.
			const auto* Mesh = DBAssets::Find<USkeletalMesh>(TEXT("Towns/People/") + P.Who);
			const auto* Thing = P.Carry.IsEmpty() ? nullptr : DBAssets::Find<USkeletalMesh>(TEXT("Towns/Life/") + P.Carry);
			if ((Mesh && Mesh->IsCompiling()) || (Thing && Thing->IsCompiling())) continue;
#endif
			P.bLoaded = true;
			Embody(P, I);
			return;
		}
	}

	int32 Ready() const
	{
		int32 Done = 0;
		for (int32 I = 0; I < Loads.Num(); ++I) Done += People[I].bLoaded;
		return Done;
	}

	void Embody(FPerson& P, int32 I)
	{
		auto* Mesh = DBAssets::Find<USkeletalMesh>(TEXT("Towns/People/") + P.Who);
		if (!Mesh || !Mesh->GetSkeleton())
		{
			UE_LOG(LogTemp, Warning, TEXT("Townsfolk: no model for %s"), *P.Who);
			return;
		}
		Owner.Familiar.Add(Mesh);
		auto* Body = NewObject<USkeletalMeshComponent>(&Owner);
		Body->SetupAttachment(Owner.GetRootComponent());
		Body->SetSkeletalMeshAsset(Mesh);
		Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Body->SetCullDistance(13000.f);
		if (P.Role == ERole::Fan) Body->SetCastShadow(false); // the stands are roofed
		Body->bEnableUpdateRateOptimizations = true;
		Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
		Body->SetAnimInstanceClass(UDBTownsfolkAnim::StaticClass());
		Body->RegisterComponent();
		Body->SetWorldScale3D(FVector(P.Scale));
		P.Body = Body;
		P.Anim = Cast<UDBTownsfolkAnim>(Body->GetAnimInstance());
		Parts.Add(Body);
		if (P.Anim)
		{
			auto Hips = [](const FReferenceSkeleton& Bones)
			{
				const int32 At = Bones.FindBoneIndex(TEXT("pelvis"));
				return At == INDEX_NONE ? 0. : Bones.GetRefBonePose()[At].GetTranslation().Size();
			};
			const double Own = Hips(Mesh->GetRefSkeleton()), Model = Hips(Mesh->GetSkeleton()->GetReferenceSkeleton());
			P.Anim->HipScale = Own > 1. && Model > 1. ? FMath::Clamp(float(Own / Model), .7f, 1.3f) : 1.f;
		}
		if (P.Copy > 0 && P.Role != ERole::Drill) // a company wears one colour
		{
			const auto& Slots = Mesh->GetMaterials();
			for (int32 K = 0; K < Slots.Num(); ++K)
			{
				const FString Part = Slots[K].MaterialSlotName.ToString();
				const bool Wool = Part.StartsWith(TEXT("wool"));
				if (!Wool && !Part.StartsWith(TEXT("linen"))) continue;
				if (auto* Tint = Body->CreateDynamicMaterialInstance(K)) Tint->SetVectorParameterValue(TEXT("Dye"), SpareDyes[(I * 3 + P.Copy + (Wool ? 0 : 5)) % UE_ARRAY_COUNT(SpareDyes)]);
			}
		}
		if (!P.Carry.IsEmpty()) if (auto* Thing = DBAssets::Find<USkeletalMesh>(TEXT("Towns/Life/") + P.Carry))
		{
			P.Load = NewObject<USkeletalMeshComponent>(&Owner);
			P.Load->SetupAttachment(Body);
			P.Load->SetSkeletalMeshAsset(Thing);
			P.Load->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			P.Load->SetCullDistance(9000.f);
			P.Load->SetLeaderPoseComponent(Body);
			P.Load->bUseBoundsFromLeaderPoseComponent = true;
			P.Load->RegisterComponent();
			Parts.Add(P.Load);
		}
		Begin(P, I);
	}

	/** Already in the middle of something when the traveller first sees them. */
	void Begin(FPerson& P, int32 I)
	{
		P.bPlaced = true;
		const bool Home = bNight && !P.bOwl;
		if (P.Role == ERole::Fan)
		{
			P.At = Posts[P.Post].Place;
			P.Yaw = P.Goal = Posts[P.Post].Yaw;
			Act(P, 60.f);
			if (Home) { Hide(P, true); P.Doing = EDoing::Inside; }
			return;
		}
		if (Home) { Leave(P); Hide(P, true); P.Doing = EDoing::Inside; P.Timer = 1.f; P.At = Walk.Any(Dice.FRand()); return; }
		if (P.Post == INDEX_NONE && P.Role != ERole::Child && Dice.FRand() < .62f)
		{
			P.Post = Choose(P, I);
			if (P.Post != INDEX_NONE) Posts[P.Post].User = I;
		}
		if (P.Post != INDEX_NONE && Posts[P.Post].Kind != EPost::Door)
		{
			P.At = Posts[P.Post].Place;
			P.Yaw = P.Goal = Posts[P.Post].Yaw;
			P.Slide = 1.f;
			Act(P, Dice.FRandRange(2.f, 20.f));
			return;
		}
		Leave(P);
		P.At = P.Role == ERole::Child ? PlayPlace(P) : Walk.Any(Dice.FRand());
		P.Doing = EDoing::Waiting;
		P.Timer = 0.f;
	}

	void Leave(FPerson& P)
	{
		if (P.Post != INDEX_NONE) Posts[P.Post].User = INDEX_NONE;
		P.Post = INDEX_NONE;
	}

	void Hide(FPerson& P, bool Away)
	{
		if (P.Body) P.Body->SetVisibility(!Away, true);
	}

	FVector PlayPlace(FPerson& P)
	{
		const FVector2D Yard = Playgrounds[(P.Who.Len() + P.Copy) % Playgrounds.Num()];
		for (int32 Try = 0; Try < 12; ++Try)
		{
			const int32 Cell = Walk.Near(Yard + Out(Dice.FRandRange(0, 360)) * Dice.FRandRange(1.f, 9.f), 1.f);
			if (Cell != INDEX_NONE) return Walk.Point(Cell);
		}
		return Walk.Any(Dice.FRand());
	}

	int32 Choose(const FPerson& P, int32 I)
	{
		int32 Best = INDEX_NONE;
		float Score = -1.e9f;
		const FVector2D Here = Walk.Local(P.At);
		for (int32 K = 0; K < Posts.Num(); ++K)
		{
			const FPost& Item = Posts[K];
			if (Item.User != INDEX_NONE || Item.Kind == EPost::Vendor || Item.Kind == EPost::Guard || Item.Kind == EPost::Spar || Item.Kind >= EPost::Drill) continue;
			if (P.bPlaced && P.Next == K) continue; // where they have just been
			float Want = Dice.FRandRange(0.f, 6.f);
			switch (Item.Kind)
			{
				case EPost::Browse: Want += P.Role == ERole::Porter ? 4.2f : 2.6f; break;
				case EPost::Chat:
					for (const FPost& Other : Posts) if (Other.Group == Item.Group && Other.Kind == EPost::Chat && Other.User != INDEX_NONE && Other.User != I) Want += 2.6f;
					Want += P.Role == ERole::Porter ? -2.f : 1.6f;
					break;
				case EPost::Sit: Want += P.Role == ERole::Porter ? -9.f : P.Pace < 70.f ? 5.f : 1.8f; break;
				case EPost::Work: Want += P.Carry.IsEmpty() ? 1.2f : -9.f; break;
				case EPost::Door: Want += P.Role == ERole::Porter ? 2.5f : -1.f; break;
				default: Want += 2.4f; // reading the notices, watching, looking about
			}
			// Prefer places a short stroll away, not the far end of town every time.
			if (P.bPlaced && P.Doing != EDoing::Inside) Want -= FMath::Abs(float((Item.Spot - Here).Size()) - 14.f) * .09f;
			if (Want > Score) { Score = Want; Best = K; }
		}
		return Best;
	}

	void Act(FPerson& P, float Seconds)
	{
		P.Doing = EDoing::Acting;
		P.Timer = Seconds;
		P.Beat = 0.f;
		P.Moving = 0.f;
	}

	bool Route(FPerson& P, const FVector& Goal)
	{
		P.Path.Reset();
		P.Leg = 0;
		return Walk.Route(P.At, Goal, P.Path) && P.Path.Num() > 0;
	}

	void SetOff(FPerson& P, int32 I)
	{
		P.Next = P.Post;
		const bool Home = bNight && !P.bOwl;
		const bool bFixed = Fixed(P.Role);
		Leave(P);
		int32 Wanted = INDEX_NONE;
		P.bHomeward = Home;
		if (P.Role == ERole::Child && !Home)
		{
			FVector Goal = PlayPlace(P);
			// One runs, the other gives chase.
			if (People.IsValidIndex(P.Friend) && P.Friend < I && People[P.Friend].bPlaced && People[P.Friend].Path.Num()) Goal = People[P.Friend].Path.Last();
			if (Route(P, Goal)) { P.Doing = EDoing::Walking; return; }
			P.Doing = EDoing::Waiting; P.Timer = 1.f;
			return;
		}
		if (Home)
		{
			float Near = 1.e9f;
			for (int32 K = 0; K < Posts.Num(); ++K) if (Posts[K].Kind == EPost::Door)
			{
				const float Away = float(FVector::Dist2D(Posts[K].Place, P.At)) * Dice.FRandRange(.6f, 1.6f);
				if (Away < Near) { Near = Away; Wanted = K; }
			}
		}
		else if (P.Own != INDEX_NONE) Wanted = P.Own; // back to the same place in the ranks
		else if (bFixed) Wanted = FreePost(P.Role == ERole::Vendor ? EPost::Vendor : P.Role == ERole::Spar ? EPost::Spar : EPost::Guard);
		else Wanted = Choose(P, I);
		if (Wanted != INDEX_NONE && Route(P, Walk.Point(Posts[Wanted].Cell)))
		{
			P.Post = Wanted;
			if (!Home) Posts[Wanted].User = I; // several can share a home
			P.Doing = EDoing::Walking;
			P.Slide = 0.f;
			return;
		}
		P.Doing = EDoing::Waiting;
		P.Timer = Dice.FRandRange(1.f, 3.f);
	}

	void Arrive(FPerson& P)
	{
		P.Path.Reset();
		if (P.Post == INDEX_NONE) { P.Doing = EDoing::Waiting; P.Timer = Dice.FRandRange(.6f, 2.6f); return; }
		const FPost& Item = Posts[P.Post];
		P.Goal = Item.Yaw;
		if (Item.Kind == EPost::Door) { P.Doing = EDoing::Entering; P.Timer = 1.35f; return; }
		static const float Stay[][2] = {{60, 120}, {7, 18}, {14, 38}, {8, 18}, {20, 55}, {10.3f, 31}, {5, 14}, {1, 1}, {60, 120}, {60, 120}, {60, 120}, {60, 120}, {60, 120}, {60, 120}};
		const auto& Span = Stay[int32(Item.Kind)];
		Act(P, Dice.FRandRange(Span[0], Span[1]) * (P.Role == ERole::Porter ? .45f : Crowd < 32 ? 1.5f : 1.1f)); // calmer in a small place
	}

	UAnimSequence* Clip(const TCHAR* Name) const
	{
		const FName Key(Name);
		if (const auto* Found = Owner.Clips.Find(Key)) return *Found;
		auto* Loaded = DBAssets::Find<UAnimSequence>(FString(TEXT("Hero/A_")) + Name);
		Owner.Clips.Add(Key, Loaded);
		return Loaded;
	}

	void Do(FPerson& P, const TCHAR* Name, float Blend = .35f, float StartAt = -1.f) const
	{
		if (P.Anim) P.Anim->Play(Clip(Name), Blend, StartAt < 0.f ? P.Phase : StartAt);
	}

	/** What a body does while standing, sitting or working at its post. */
	void Perform(FPerson& P, int32 I, float Dt, FVector& Watch, bool& bWatch)
	{
		const FPost& Item = Posts[P.Post];
		P.Beat -= Dt;
		auto Company = [&](EPost Kind) -> int32
		{
			for (const FPost& Other : Posts) if (Other.Group == Item.Group && Other.Kind == Kind && Other.User != INDEX_NONE && Other.User != I
				&& People[Other.User].Doing == EDoing::Acting) return Other.User;
			return INDEX_NONE;
		};
		auto Face = [&](int32 Who) { Watch = People[Who].At + FVector(0, 0, 158 * People[Who].Scale); bWatch = true; };
		switch (Item.Kind)
		{
			case EPost::Chat:
			{
				// Everyone in the circle agrees whose turn it is without passing messages.
				TArray<int32, TInlineAllocator<4>> Here;
				for (const FPost& Other : Posts) if (Other.Group == Item.Group && Other.Kind == EPost::Chat && Other.User != INDEX_NONE && People[Other.User].Doing == EDoing::Acting) Here.Add(Other.User);
				if (Here.Num() < 2) { Do(P, TEXT("idle")); P.Timer -= Dt * .8f; break; }
				const int32 Speaker = Here[(int32(Clock / 4.7) * 7 + Item.Group) % Here.Num()];
				Do(P, Speaker == I ? TEXT("talk") : TEXT("idle"), .45f);
				Face(Speaker == I ? Here[(Here.Find(I) + 1 + int32(Clock / 2.3) % (Here.Num() - 1)) % Here.Num()] : Speaker);
				break;
			}
			case EPost::Vendor:
			{
				const int32 Buyer = Company(EPost::Browse);
				if (P.Beat <= 0.f)
				{
					P.Beat = Dice.FRandRange(3.f, 6.5f);
					const float Mood = Dice.FRand();
					Do(P, Buyer != INDEX_NONE ? (Mood < .62f ? TEXT("talk") : TEXT("interact")) : (Mood < .3f ? TEXT("talk") : Mood < .5f ? TEXT("interact") : TEXT("idle")));
				}
				if (Buyer != INDEX_NONE) Face(Buyer);
				break;
			}
			case EPost::Browse:
			{
				const int32 Seller = Item.Group == INDEX_NONE ? INDEX_NONE : Company(EPost::Vendor);
				if (P.Beat <= 0.f)
				{
					P.Beat = Dice.FRandRange(2.4f, 5.f);
					const float Mood = Dice.FRand();
					Do(P, Mood < .3f && Seller != INDEX_NONE ? TEXT("talk") : Mood < .6f ? TEXT("interact") : TEXT("idle"));
				}
				if (Seller != INDEX_NONE && FMath::Sin(Clock * .45 + I) > 0.) Face(Seller);
				else { Watch = P.At + FRotator(0, Item.Yaw + 14 * FMath::Sin(Clock * .5 + I), 0).Vector() * 120. + FVector(0, 0, 88); bWatch = true; }
				break;
			}
			case EPost::Read:
				Do(P, TEXT("idle"));
				Watch = P.At + FRotator(0, Item.Yaw + 13 * FMath::Sin(Clock * .7 + I), 0).Vector() * 110. + FVector(0, 0, 160 + 14 * FMath::Sin(Clock * .31 + I));
				bWatch = true;
				break;
			case EPost::Sit:
			{
				Do(P, TEXT("sit"), .5f);
				const int32 Beside = Company(EPost::Sit);
				if (Beside != INDEX_NONE && FMath::Sin(Clock * .38 + Item.Group) > -.1) Face(Beside);
				break;
			}
			case EPost::Work: Do(P, TEXT("fix"), .4f, 0.f); break;
			case EPost::Guard:
				Do(P, P.Load ? TEXT("torch") : TEXT("idle"));
				Watch = P.At + FRotator(0, Item.Yaw + 48 * FMath::Sin(Clock * .23 + I * 2), 0).Vector() * 500. + FVector(0, 0, 160);
				bWatch = true;
				break;
			case EPost::Spar:
			{
				const int32 Rival = Company(EPost::Spar);
				if (Rival == INDEX_NONE) { Do(P, TEXT("ready"), .3f); break; }
				Face(Rival);
				// Bouts of a few exchanges, then a breather. The two take turns.
				const double Bout = Clock * .62 + Item.Group * 3.3;
				const int32 Beat = int32(Bout);
				const float Within = float(Bout - Beat);
				if (Beat % 14 > 10) { Do(P, TEXT("ready"), .4f); break; }
				const bool Mine = (Beat + (I > Rival)) % 2 == 0;
				static const TCHAR* Cuts[] = {TEXT("light1"), TEXT("light2"), TEXT("light3"), TEXT("light1"), TEXT("heavy")};
				if (Mine && Within < .42f) Do(P, Cuts[(Beat * 3 + Item.Group) % 5], .12f, 0.f);
				else Do(P, !Mine && Within < .5f ? TEXT("guard") : TEXT("ready"), .16f, 0.f);
				break;
			}
			case EPost::Drill:
			case EPost::Pell:
			{
				// A whole company moves on one count, each rank a breath behind the one before.
				static const TCHAR* Drills[] = {TEXT("light1"), TEXT("ready"), TEXT("light2"), TEXT("ready"), TEXT("guard"), TEXT("light3"), TEXT("ready"), TEXT("heavy"), TEXT("ready"), TEXT("ready")};
				const bool Alone = Item.Kind == EPost::Pell;
				const double Count = 1.7, Now = Clock + (Alone ? I * 2.37 : Item.Group * 5.1 - FMath::Frac(I * .618) * .09 - Item.Spot.Y * .012);
				const int32 Beat = FMath::Max(0, int32(Now / Count));
				const double Within = Now - Beat * Count;
				const TCHAR* Name = Drills[Beat % UE_ARRAY_COUNT(Drills)];
				const UAnimSequence* Move = Clip(Name);
				const bool Over = !Move || Within > Move->GetPlayLength() - .12;
				if (Over || Beat % UE_ARRAY_COUNT(Drills) == 1) Do(P, TEXT("ready"), .22f);
				else Do(P, Name, .12f, 0.f);
				Watch = P.At + FRotator(0, Item.Yaw, 0).Vector() * 400. + FVector(0, 0, 150);
				bWatch = true;
				break;
			}
			case EPost::Master:
				Do(P, FMath::Frac((Clock + Item.Group * 5.1) / 17.) > .72 ? TEXT("talk") : TEXT("idle"), .4f);
				Watch = P.At + FRotator(0, Item.Yaw + 38 * FMath::Sin(Clock * .4 + I), 0).Vector() * 500. + FVector(0, 0, 140);
				bWatch = true;
				break;
			default:
				Do(P, TEXT("idle"));
				Watch = P.At + FRotator(0, Item.Yaw + 40 * FMath::Sin(Clock * .29 + I * 1.7), 0).Vector() * 400. + FVector(0, 0, 150);
				bWatch = true;
		}
	}

	/** Someone in the stands: watches the ring, turns to a neighbour, and gets up when their stand does. */
	void Cheer(FPerson& P, int32 I, float Dt, FVector& Watch, bool& bWatch)
	{
		const FPost& Item = Posts[P.Post];
		const float Own = FMath::Frac(I * .618f);
		// Excitement runs round the ground from stand to stand.
		const double Wave = FMath::Fmod(Clock + 60. - Item.Group * 1.5 - Own * .8, 29.);
		const bool Up = Own > .93f || (Wave < 5.5 + Own * 2. && Own > .25f);
		Do(P, Up ? TEXT("talk") : TEXT("sit"), .45f);
		// Off the bench to stand, back again to sit.
		P.At = FMath::VInterpTo(P.At, Item.Place + (Up ? FRotator(0, Item.Yaw, 0).Vector() * 20. - FVector(0, 0, 10) : FVector::ZeroVector), Dt, 5.f);
		P.Goal = Item.Yaw;
		const bool Ring = FMath::Sin(Clock * .11 + I * 1.9) > -.3;
		Watch = Flat(Ring ? FVector2D(12, -5.5) : FVector2D(-5, 5));
		Watch.Z = Walk.Floor(Watch) + 130.;
		bWatch = true;
	}

	void March(FPerson& P, int32 I, float Dt)
	{
		if (!P.Path.IsValidIndex(P.Leg)) { Arrive(P); return; }
		const FVector To = P.Path[P.Leg] - P.At;
		const double Left = To.Size2D();
		const bool Last = P.Leg == P.Path.Num() - 1;
		if (Left < (Last ? 9. : 42.)) { ++P.Leg; if (Last) Arrive(P); return; }
		const FVector Way = To.GetSafeNormal2D();
		const FVector Right(-Way.Y, Way.X, 0);
		// Keep to the right, more so when someone is coming, and wait for whoever is in the way.
		float Aside = 20.f, Speed = P.Pace;
		bool Blocked = false;
		for (int32 K = 0; K < People.Num(); ++K)
		{
			const FPerson& O = People[K];
			if (K == I || !O.bPlaced || O.Doing == EDoing::Inside) continue;
			const FVector D = O.At - P.At;
			const double Ahead = D | Way, Across = D | Right;
			if (Ahead < 0. || Ahead > 210. || FMath::Abs(Across) > 78.) continue;
			Aside = Across > 12. ? -34.f : 52.f;
			if (Ahead < 74. && FMath::Abs(Across - P.Side) < 42. && (O.Moving > .4f ? K < I : true)) Speed = FMath::Min(Speed, 38.f);
		}
		const FVector You = Hero - P.At;
		if ((You | Way) > 0. && (You | Way) < 125. && FMath::Abs(You | Right) < 58. && FMath::Abs(You.Z) < 150.) Blocked = true;
		if (bCart)
		{
			const FVector D = Cart - P.At;
			if (D.Size2D() < 560. && (D | Way) > 0.) Blocked = true;
		}
		// Do not wait for ever: step round after a moment.
		P.Held = Blocked ? P.Held + Dt : FMath::Max(0.f, P.Held - Dt);
		if (Blocked && P.Held < 2.6f) Speed = 0.f;
		else if (Blocked) Aside = (You | Right) > 0. ? -60.f : 60.f;
		if (Last) Aside *= FMath::Clamp(float(Left) / 160.f, 0.f, 1.f);
		if (!Walk.Open(Walk.Local(P.At + Right * Aside))) Aside = 0.f;
		P.Side = FMath::FInterpTo(P.Side, Aside, Dt, 2.2f);
		P.Moving = FMath::FInterpTo(P.Moving, Speed / FMath::Max(P.Pace, 1.f), Dt, 5.f);
		const float Step = P.Pace * P.Moving * Dt;
		P.At += Way * FMath::Min<double>(Step, Left);
		P.At.Z = FMath::FInterpTo(P.At.Z, Walk.Floor(P.At), Dt, 11.f);
		if (P.Moving > .05f) P.Goal = Way.Rotation().Yaw;
		const float Ground2 = 111.f * P.Scale * (P.Anim ? P.Anim->HipScale : 1.f);
		if (P.Moving < .12f) Do(P, TEXT("idle"), .3f);
		else if (P.Role == ERole::Child) Do(P, TEXT("jog"), .25f);
		else Do(P, TEXT("stroll"), .3f);
		if (P.Anim) P.Anim->Advance(Dt, P.Moving < .12f ? P.Tempo : P.Role == ERole::Child ? P.Pace * P.Moving / (330.f * P.Scale) : P.Pace * P.Moving / Ground2);
	}

	void Live(FPerson& P, int32 I, float Dt)
	{
		if (!P.bPlaced) return;
		FVector Watch = FVector::ZeroVector;
		bool bWatch = false, bAdvance = true;
		const bool Home = bNight && !P.bOwl;
		switch (P.Doing)
		{
			case EDoing::Waiting:
				Do(P, TEXT("idle"));
				P.Moving = 0.f;
				P.Timer -= Dt;
				if (P.Timer <= 0.f && Turn == I) SetOff(P, I);
				break;
			case EDoing::Walking:
				if (Home && !P.bHomeward && Turn == I) SetOff(P, I);
				if (P.Doing == EDoing::Walking) { March(P, I, Dt); bAdvance = P.Doing != EDoing::Walking; }
				break;
			case EDoing::Acting:
			{
				if (P.Role == ERole::Fan)
				{
					Cheer(P, I, Dt, Watch, bWatch);
					// The stands empty and fill a few at a time, and never right in front of the traveller.
					if (Home && (P.Timer -= Dt * (FVector::DistSquared(P.At, Hero) > FMath::Square(1800.) ? 1.f : .1f)) < 0.f) { Hide(P, true); P.Doing = EDoing::Inside; P.Timer = Dice.FRandRange(2.f, 50.f); }
					else if (!Home) P.Timer = 4.f + (I * 37 % 41);
					break;
				}
				const bool bFixed = Fixed(P.Role);
				P.Slide = FMath::Min(1.f, P.Slide + Dt / .8f);
				P.At = FMath::Lerp(P.At, Posts[P.Post].Place, FMath::Min(1.f, Dt * 5.f));
				P.Goal = Posts[P.Post].Yaw;
				Perform(P, I, Dt, Watch, bWatch);
				P.Timer -= Dt;
				if (Home ? P.Timer < 40.f : (!bFixed && P.Timer <= 0.f)) { if (Turn == I) { P.Slide = 0.f; SetOff(P, I); } }
				else if (Home) P.Timer = FMath::Min(P.Timer, 40.f + Dice.FRandRange(0.f, 25.f));
				else if (bFixed) P.Timer = FMath::Max(P.Timer, 60.f);
				break;
			}
			case EDoing::Entering:
			case EDoing::Leaving:
			{
				const bool In = P.Doing == EDoing::Entering;
				P.Goal = Posts[P.Post].Yaw + (In ? 0 : 180);
				P.Timer -= Dt;
				Do(P, TEXT("stroll"), .25f);
				if (!In || P.Timer < 1.15f) P.At += FRotator(0, P.Goal, 0).Vector() * (92. * Dt);
				if (P.Timer <= 0.f)
				{
					if (In) { Hide(P, true); P.Doing = EDoing::Inside; P.Timer = Home ? 1.e6f : Dice.FRandRange(6.f, 24.f); }
					else { Leave(P); P.Doing = EDoing::Waiting; P.Timer = 0.f; }
				}
				break;
			}
			case EDoing::Inside:
				bAdvance = false;
				P.Moving = 0.f;
				if (Home) break;
				if (P.Role == ERole::Fan)
				{
					P.Timer -= Dt;
					if (P.Timer < 0.f && FVector::DistSquared(P.At, Hero) > FMath::Square(1800.)) { Hide(P, false); Act(P, 40.f); }
					break;
				}
				P.Timer = FMath::Min(P.Timer, 45.f * Dice.FRand() + 1.f) - Dt;
				if (P.Timer > 0.f) break;
				if (P.Post == INDEX_NONE || Posts[P.Post].Kind != EPost::Door)
				{
					TArray<int32> Doors;
					for (int32 K = 0; K < Posts.Num(); ++K) if (Posts[K].Kind == EPost::Door) Doors.Add(K);
					if (!Doors.Num()) { Hide(P, false); P.Doing = EDoing::Waiting; break; }
					P.Post = Doors[Dice.RandRange(0, Doors.Num() - 1)];
				}
				P.At = Posts[P.Post].Place + FRotator(0, Posts[P.Post].Yaw, 0).Vector() * 100.;
				P.Yaw = Posts[P.Post].Yaw + 180;
				Hide(P, false);
				P.Doing = EDoing::Leaving;
				P.Timer = 1.1f;
				break;
		}
		if (P.Doing == EDoing::Inside || !P.Body) return;
		if (bAdvance && P.Anim) P.Anim->Advance(Dt, P.Doing == EDoing::Entering || P.Doing == EDoing::Leaving ? .85f : P.Tempo);

		// Make room for the traveller and for carts, then drift back. A rank or a row has nowhere to go.
		FVector Push = FVector::ZeroVector;
		const FVector Gap = P.At + P.Shove - Hero;
		if (Gap.Size2D() < 72. && FMath::Abs(Gap.Z) < 140. && P.Doing != EDoing::Entering && P.Role != ERole::Fan) Push = Gap.GetSafeNormal2D() * (72. - Gap.Size2D());
		if (bCart && P.Role != ERole::Vendor)
		{
			const FVector D = P.At + P.Shove - Cart;
			const double Across = D | FVector(-CartWay.Y, CartWay.X, 0);
			if (FMath::Abs(D | CartWay) < 420. && FMath::Abs(Across) < 190.) Push += FVector(-CartWay.Y, CartWay.X, 0) * ((Across < 0 ? -1. : 1.) * (190. - FMath::Abs(Across)));
		}
		FVector Shift = P.Shove + Push * FMath::Min(1.f, Dt * 7.f);
		if (Push.IsNearlyZero()) Shift = FMath::VInterpTo(Shift, FVector::ZeroVector, Dt, 1.4f);
		if (Shift.Size2D() < 190. && (P.Role == ERole::Vendor || Shift.IsNearlyZero(1.) || Walk.Open(Walk.Local(P.At + Shift)))) P.Shove = Shift;

		const float Away = float(FVector::Dist(P.At, Hero));
		const float Was = P.Yaw;
		P.Yaw = FMath::FixedTurn(P.Yaw, P.Goal, Dt * (P.Role == ERole::Child ? 420.f : 230.f));
		const FVector Right = FRotator(0, Was + 90, 0).Vector();
		if (P.Doing != EDoing::Walking) P.Side = FMath::FInterpTo(P.Side, 0.f, Dt, 4.f);
		FVector Feet = P.At + P.Shove + Right * P.Side;
		if (Away < 2600.f && P.Role != ERole::Fan && P.Doing != EDoing::Entering && P.Doing != EDoing::Leaving)
		{
			// Feel for the ground only after moving: most people are standing still.
			if (FVector::DistSquared2D(Feet, P.Trod) > 1. || FMath::Abs(P.Trod.Z - Feet.Z) > 70.) P.Trod = FVector(Feet.X, Feet.Y, Ground(Feet));
			Feet.Z = P.Trod.Z;
		}

		// A glance for the traveller, unless busy with something better.
		if (Away < 420.f && P.Role != ERole::Spar && (P.Role != ERole::Drill || P.Doing == EDoing::Walking) && (P.Doing == EDoing::Walking || FMath::Sin(Clock * .5 + I * 1.3) > -.25)) { Watch = Hero + FVector(0, 0, 60); bWatch = true; }
		float Yaw2 = 0.f, Pitch2 = 0.f;
		if (bWatch)
		{
			const FRotator Line = (Watch - Feet - FVector(0, 0, 158 * P.Scale)).Rotation();
			Yaw2 = FMath::FindDeltaAngleDegrees(P.Yaw, float(Line.Yaw));
			if (FMath::Abs(Yaw2) > 105.f) Yaw2 = 0.f;
			Yaw2 = FMath::Clamp(Yaw2, -62.f, 62.f);
			Pitch2 = FMath::Clamp(float(Line.Pitch), -34.f, 22.f);
		}
		P.LookYaw = FMath::FInterpTo(P.LookYaw, Yaw2, Dt, 3.6f);
		P.LookPitch = FMath::FInterpTo(P.LookPitch, Pitch2, Dt, 3.6f);
		if (P.Anim) { P.Anim->LookYaw = P.LookYaw; P.Anim->LookPitch = P.LookPitch; }
		P.Body->SetWorldLocationAndRotation(Feet, FRotator(0, P.Yaw - 90, 0));
	}

	void Peck(FHen& Hen, float Dt)
	{
		Hen.Clock += Dt;
		Hen.Timer -= Dt;
		const FVector Flee = Hen.At - Hero;
		const bool Scared = Flee.Size2D() < 170. && FMath::Abs(Flee.Z) < 150.;
		if (Scared) Hen.Goal = Hen.At + FRotator(0, float(Flee.Rotation().Yaw) + 25 * FMath::Sin(Hen.Clock * 5), 0).Vector() * 160.;
		else if (Hen.Timer <= 0.f)
		{
			Hen.Timer = Dice.FRandRange(1.6f, 6.f);
			Hen.Goal = Hen.Home + FRotator(0, Dice.FRandRange(0, 360), 0).Vector() * Dice.FRandRange(20, 190);
		}
		const FVector To = Hen.Goal - Hen.At;
		const bool Going = To.Size2D() > 12.;
		if (Going)
		{
			const FVector Next = Hen.At + To.GetSafeNormal2D() * ((Scared ? 210. : 34.) * Dt);
			if (Walk.Open(Walk.Local(Next))) Hen.At = Next; else Hen.Goal = Hen.At;
			Hen.Yaw = FMath::FixedTurn(Hen.Yaw, float(To.Rotation().Yaw), Dt * 340.f);
			Hen.At.Z = Walk.Floor(Hen.At);
		}
		const float Dip = Going ? 4.f * FMath::Sin(Hen.Clock * (Scared ? 26.f : 11.f)) : FMath::Max(0.f, FMath::Sin(Hen.Clock * 2.1f)) * FMath::Square(FMath::Sin(Hen.Clock * 7.f)) * 38.f;
		// The model faces +Y, so leaning forward rolls it.
		Hen.Mesh->SetWorldLocationAndRotation(Hen.At + FVector(0, 0, Going ? FMath::Abs(FMath::Sin(Hen.Clock * 11.f)) * 1.2 : 0.), FRotator(0, Hen.Yaw - 90, Dip));
	}

	/** The model for the distance from the camera: full to 5 m, then a quarter, an eighth and a sixteenth of the triangles. */
	void Lighten(FPerson& P)
	{
		if (!P.Body) return;
		const double Gap = FVector::Dist(P.At, Eye);
		static const double From[] = {500., 900., 1800.};
		int32 Want = 0;
		for (int32 K = 0; K < 3; ++K) Want += Gap > From[K] * (P.Detail > K + 1 ? .92 : 1.); // a margin, so nobody flickers between two
		Want = FMath::Min(Want + 1, FMath::Max(1, P.Body->GetNumLODs()));
		if (Want == P.Detail) return;
		P.Detail = Want;
		P.Body->SetForcedLOD(Want); // counts from 1; 0 would let the engine choose
	}

	bool Tick(float Dt, const FVector& InHero, bool bInNight, bool bArrived)
	{
		Hero = Eye = InHero;
		if (const APlayerController* Player = Owner.GetWorld()->GetFirstPlayerController())
			if (Player->PlayerCameraManager) Eye = Player->PlayerCameraManager->GetCameraLocation();
		bNight = bInNight;
		if (!bMapped)
		{
			if (!Kit.IsValid()) Fetch();
			if (Map(bArrived ? .006 : .0018)) return true;
			if (Kit.IsValid() && !Kit->HasLoadCompleted()) return true;
			bMapped = true;
			if (Walk.Count() < 150)
			{
				UE_LOG(LogTemp, Warning, TEXT("Townsfolk %s: no open street found (%d cells)"), *Label, Walk.Count());
				return true;
			}
			Settle();
			return true;
		}
		if (!bPeopled) return true;
		Clock += Dt;
		bCart = Land.CaravanPosition(Cart, CartWay) && FVector::Dist2D(Cart, Origin) < 14000.;
		CartWay = CartWay.GetSafeNormal2D();
		Welcome();
		Turn = (Turn + 1) % FMath::Max(1, People.Num()); // at most one new route a frame
		++Frame;
		for (int32 I = 0; I < People.Num(); ++I)
		{
			FPerson& P = People[I];
			if (!P.bPlaced) continue;
			P.Late += Dt;
			const double Away = P.Body ? FVector::DistSquared(P.At, Hero) : 0.;
			// Everyone in view moves every frame. Out of sight, or tiny in the distance, a few steps can be taken at once.
			const int32 Every = !P.Body || Away < FMath::Square(1200.) ? 1 : !P.Body->WasRecentlyRendered(.4f) ? 5 : Away > FMath::Square(6000.) ? 2 : 1;
			if (Turn != I && P.Late < .25f && (I + Frame) % Every) continue;
			Live(P, I, FMath::Min(P.Late, .3f));
			P.Late = 0.f;
			Lighten(P);
			// Beyond 35 m a person's shadow is a few pixels, but costs as much to draw as the person.
			const bool bNear = Away < FMath::Square(P.bShade ? 3800. : 3500.);
			if (P.Body && bNear != P.bShade && P.Role != ERole::Fan)
			{
				P.bShade = bNear;
				P.Body->SetCastShadow(bNear);
				if (P.Load) P.Load->SetCastShadow(bNear);
			}
		}
		for (FHen& Hen : Hens)
		{
			const bool Roost = bNight;
			if (Hen.Mesh->IsVisible() == Roost) Hen.Mesh->SetVisibility(!Roost);
			if (!Roost && FVector::DistSquared(Hen.At, Hero) < FMath::Square(6000.)) Peck(Hen, Dt);
		}
		return true;
	}

	void Report() const
	{
		int32 Walking = 0, Acting = 0, Inside = 0, Shown = 0, Lost = 0;
		for (const FPerson& P : People)
		{
			if (!P.bPlaced) continue;
			++Shown;
			Walking += P.Doing == EDoing::Walking;
			Acting += P.Doing == EDoing::Acting;
			Inside += P.Doing == EDoing::Inside;
			Lost += P.Doing != EDoing::Inside && P.Role != ERole::Fan && FMath::Abs(P.At.Z - Walk.Floor(P.At)) > 120.;
		}
		UE_LOG(LogTemp, Display, TEXT("Townsfolk %s: %d of %d here, %d walking, %d busy, %d indoors, %d off the ground, night %d"),
			*Label, Shown, People.Num(), Walking, Acting, Inside, Lost, int32(bNight));
	}
};

ADBTownsfolk::ADBTownsfolk()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

ADBTownsfolk::~ADBTownsfolk() = default;

TArray<ADBTownsfolk::FDoor>& ADBTownsfolk::Doors()
{
	static TArray<FDoor> Known;
	return Known;
}

void ADBTownsfolk::BeginPlay()
{
	Super::BeginPlay();
	// The lowland towns share these people. Read them in behind the start screen, one at a time to spare
	// memory. Otherwise the first arrival in a town stutters for two seconds.
	const double From = FPlatformTime::Seconds();
	TArray<FString> Names = Lowland();
	Names.Append({TEXT("Watchman"), TEXT("Sergeant"), TEXT("Lad"), TEXT("Lass"), TEXT("Urchin"), TEXT("Minnow")});
	for (const FString& Who : Names)
		if (auto* Mesh = DBAssets::Find<USkeletalMesh>(TEXT("Towns/People/") + Who))
		{
			Mesh->GetResourceForRendering(); // waits until the model is ready
			Familiar.Add(Mesh);
		}
	UE_LOG(LogTemp, Display, TEXT("Townsfolk: %d models ready in %.1f s"), Familiar.Num(), FPlatformTime::Seconds() - From);
}

void ADBTownsfolk::EndPlay(const EEndPlayReason::Type Reason)
{
	Arena.Reset();
	Town.Reset();
	Super::EndPlay(Reason);
}

void ADBTownsfolk::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const auto* Game = GetWorld()->GetAuthGameMode<ADBGameMode>();
	if (!Land || !Game || !Game->Hero) return;
	const FVector Hero = Game->Hero->GetActorLocation();
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now > NextSearch)
	{
		NextSearch = Now + 1.;
		static const TCHAR* Inhabited[] = {TEXT("Hearthhaven"), TEXT("Rivers Bend"), TEXT("Ironridge"), TEXT("Greenvale"),
			TEXT("Shadowfen"), TEXT("Baywatch"), TEXT("Alder Hollow"), TEXT("Frostmere"), TEXT("Rivergate Quay"),
			TEXT("Lanternwood Trail"), TEXT("Lanternwood Gate")};
		int32 Near = INDEX_NONE;
		double Best = FMath::Square(27000.);
		for (int32 I = 0; I < Land->Stops.Num(); ++I)
		{
			bool Known = false;
			for (const TCHAR* Name : Inhabited) Known |= Land->Stops[I].Label == Name;
			const double Away = FVector::DistSquared2D(Hero, Land->Stops[I].Position);
			if (Known && Away < Best) { Best = Away; Near = I; }
		}
		// Stay with a town until well clear of it, so its people do not come and go at the edge.
		if (Town && Near != Town->Stop && (Near != INDEX_NONE || FVector::DistSquared2D(Hero, Town->Origin) > FMath::Square(42000.))) Town.Reset();
		if (!Town && Near != INDEX_NONE) Town = MakeShared<FTown>(*this, *Land, Near);

		// Rivers Bend has a training ground beyond the river, if it was built: it lists its entrances as doors.
		bool Wanted = false;
		if (Town && Town->Label == TEXT("Rivers Bend"))
		{
			const FVector Field = FTown::ArenaAt(Town->Origin, Town->Yaw);
			bool Built = false;
			for (const FDoor& Door : Doors()) Built |= FVector::DistSquared2D(Door.Step, Field) < FMath::Square(1500.);
			Wanted = Built && FVector::DistSquared2D(Hero, Field) < FMath::Square(Arena ? 19000. : 15000.);
		}
		if (!Wanted) Arena.Reset();
		else if (!Arena) Arena = MakeShared<FTown>(*this, *Land, Town->Stop, true);
	}
	if (!Town) return;
	Town->Tick(FMath::Min(DeltaSeconds, .1f), Hero, Game->bNight, FVector::DistSquared2D(Hero, Town->Origin) < FMath::Square(9000.));
	if (Arena) Arena->Tick(FMath::Min(DeltaSeconds, .1f), Hero, Game->bNight, FVector::DistSquared2D(Hero, Arena->Origin) < FMath::Square(9000.));
	if (Now > NextReport && Town->bPeopled)
	{
		NextReport = Now + 10.;
		Town->Report();
		if (Arena && Arena->bPeopled) Arena->Report();
	}
}
