#pragma once

#include "Core/CombatCore.h"
#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

/**
 * How the sculpted monsters move. Free of the engine, like CombatCore, so the same code can be
 * run on the real models and looked at without starting the game.
 *
 * Everything is in centimetres. World space is the game's. The monster's own space has its
 * origin at the actor, +X toward the nose, +Y to its right and +Z up. A bone's turn is measured
 * from the sculpted stance, so the axes of the individual bones never matter here.
 * Nothing in this file changes damage, reach or timing.
 */
namespace dbmotion
{
	struct Vec
	{
		double X = 0., Y = 0., Z = 0.;
		Vec operator+(Vec B) const { return { X + B.X, Y + B.Y, Z + B.Z }; }
		Vec operator-(Vec B) const { return { X - B.X, Y - B.Y, Z - B.Z }; }
		Vec operator-() const { return { -X, -Y, -Z }; }
		Vec operator*(double S) const { return { X * S, Y * S, Z * S }; }
		Vec& operator+=(Vec B) { X += B.X; Y += B.Y; Z += B.Z; return *this; }
	};

	/** A rotation, as the same X, Y, Z, W the engine uses. */
	struct Spin
	{
		double X = 0., Y = 0., Z = 0., W = 1.;
		Spin operator*(const Spin& B) const;
		Vec operator*(Vec V) const;
		Spin Back() const { return { -X, -Y, -Z, W }; }
	};

	struct Bone { std::string Name; int Parent = -1; Vec Rest; };

	/** A lunge of three metres or more leaves the ground this long before it lands its blow. */
	constexpr int LeapTicks = 16;
	constexpr double LeapLunge = 3.;

	struct Moment
	{
		dblade::Species Kind = dblade::Species::Wolf;
		dblade::MonsterState State = dblade::MonsterState::Rest;
		int Frame = 0, Windup = 1, Active = 1, Recovery = 1, Attack = 0;
		double Lunge = 0.;
		Vec Place;                 // the actor, in the world
		double Yaw = 0.;           // degrees
		Vec Hero;                  // the hero's feet, in the world
		bool Held = false;         // stopped for a few frames by a blow
		double Watch = 0., Stare = 0., Tilt = 0.; // what Menace decided; degrees
	};

	enum class Plan : uint8_t { Beast, Upright, Crawler, Glider, Spider, Toad, Chain, Coil };

	enum Channel
	{
		HX, HY, HZ,            // hips forward, right, up, in leg lengths
		HP, HW, HR,            // hips pitch (nose up), yaw (right), roll (right side down)
		CP, CW, CR,            // chest, on top of the hips
		NP, NW, NR, EP, EW, ER, // neck and head
		JAW, TAILP, TAILW, WING, FANG, ABDOMEN, CLAW, CURL,
		LIMB,                  // then five for each of four limbs
		ChannelCount = LIMB + 20
	};
	enum LimbChannel { LX, LY, LZ, LFREE, LPITCH }; // forward, outward, up, off the ground, toes up

	struct Pose
	{
		std::array<double, ChannelCount> C{};
		double& operator[](int I) { return C[I]; }
		double operator[](int I) const { return C[I]; }
		void Add(const Pose& P, double S) { for (int I = 0; I < ChannelCount; ++I) C[I] += P.C[I] * S; }
	};

	class Body
	{
	public:
		/** Bones in the sculpted stance, parents first, already at the size used in the game. */
		void Build(dblade::Species Kind, std::vector<Bone> Bones, uint64_t Seed);
		bool Ready() const { return !Skeleton.empty(); }
		/** Forgets momentum and footing, after a load or a long jump. */
		void Reset() { bFresh = true; }
		/** A blow landed. From points from the attacker to this monster, in the world. */
		void Struck(Vec From, double Force);
		void Advance(const Moment& Now, double Seconds, const std::function<double(double, double)>& Ground);

		// The result, in the monster's own space.
		std::vector<Spin> Turn;
		std::vector<Vec> At;
		std::vector<bool> Moves; // bones whose position is set as well as their turn
		Vec Muzzle;
		/** How hard the ground was struck since this was last read, zero to about one. */
		double TakeThud() { const double T = Thud; Thud = 0.; return T; }

	private:
		enum class Role : uint8_t
		{
			Follow, Fixed, Hip, Spine, Chest, Neck, Head, Jaw, Shoulder, Upper, Lower, End, Hip8, Finger,
			Trail, WingArm, WingFore, WingTip, Belly, Fang, Feeler, Link, LinkHead, LegRoot, LegMid
		};
		struct Limb
		{
			int Upper = -1, Lower = -1, End = -1, Coxa = -1, Slot = -1; // Slot picks its pose channels
			bool Arm = false, Fore = false;
			double Side = 1., Length = 1., Beat = 0.;
			Vec Sole, Home, Even;   // the sole under the foot bone; its place at rest and in a gait
			// footing, in the world
			Vec Foot, From; double Yaw = 0., FromYaw = 0., Step = 1., Lift = 0., Share = 0.;
			bool Swinging = false;
		};
		struct Trailer { int Bone = -1, After = -1; Vec Rest, Way, Speed; double Stiff = 1., Radius = 4.; int Order = 0; };
		struct Spring { double X = 0., V = 0.; };
		enum class Yield : uint8_t { Lift, Turn };
		/** The first guard is the trunk itself; the others are a neck, a wing, a hand or a foot. */
		struct Guard { int Pivot = -1; Yield How = Yield::Lift; std::vector<std::pair<int, Vec>> Points; Spin Fix; double Raise = 0.; };

		struct Strike { Pose Draw, Hit, Through; double Release = 7., Leap = 0., Quake = 0., Paw = 0., Shake = 0.; bool Rush = false; };
		Strike Choose(const Moment& Now) const;

		Pose Aim(const Moment& Now, double Dt);
		void Fallen(const Moment& Now, Pose& P);
		void Walk(const Moment& Now, double Dt, const std::function<double(double, double)>& Ground);
		void Trunk(const Moment& Now, const std::function<double(double, double)>& Ground);
		void Solve(Limb& L, const Moment& Now, const std::function<double(double, double)>& Ground);
		void Drag(const Moment& Now, double Dt, const std::function<double(double, double)>& Ground);
		void Slither(const Moment& Now, double Dt, const std::function<double(double, double)>& Ground);
		// The dragon stands rooted in its pool (DragonMotion.cpp).
		void BuildCoil();
		Pose AimCoil(const Moment& Now) const;
		void PoseCoil(const Moment& Now);
		double Loose(const Limb& L) const;
		double Noise(double T, int Lane) const;
		int Find(const char* Name) const;

		dblade::Species Kind = dblade::Species::Wolf;
		Plan Shape = Plan::Beast;
		std::vector<Bone> Skeleton;
		std::vector<Role> Roles;
		std::vector<int> Part;      // which limb, trailer or link a bone belongs to
		std::vector<Limb> Limbs;
		std::vector<Trailer> Trailers;
		std::vector<Guard> Guards;
		std::vector<int> Under;     // the guard a bone belongs to, or -1
		int Hips = -1, Breast = -1, Skull = -1;
		double Leg = 80., Heavy = .5, Girth = 20., Extent = 1., Unruly = 0.;
		uint32_t Salt = 1;

		bool bFresh = true, bDead = false;
		double Age = 0., Phase = 0., Going = 0., Running = 0., Airborne = 0., Fallen_ = 0., FallSide = 1., Shiver = 0.;
		double Breath = 0., TurnRate = 0., LastYaw = 0., Sink = 0., Thud = 0., LastThud = 0., Lead = 1.;
		int LastAttack = -1; dblade::MonsterState LastState = dblade::MonsterState::Rest;
		Vec Last, Velocity, Surge, Stagger, BlowWay;
		double Stiffness = 5.;
		std::array<Spring, ChannelCount> Flow;
		std::array<Spring, 7> Knock; // forward, right, up, pitch, yaw, roll, head
		Pose Now_;

		std::vector<int> Neck, Tail_; // the dragon: links from the water to the skull, and from the water to the tail
		int Arms[4][4] = {};          // upper arm, forearm, hand, first finger
		double TailLag = 0.;
		// Bodies made of one long chain
		std::vector<Vec> Path;      // where the head has been, in the world, newest first
		std::vector<Vec> Curve, CurveRest; // points along the spine, head first
		std::vector<double> Along, BoneAlong;
		double Weave = 0., Travelled = 0.; Vec HeadNow, HeadSpeed;
	};
}
