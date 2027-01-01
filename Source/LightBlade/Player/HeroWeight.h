#pragma once

#include "Core/CombatCore.h"
#include "Creatures/MonsterMotion.h"
#include <array>

/**
 * Weight for the hero, laid over the authored clips. Free of the engine, like MonsterMotion, and in the
 * same space: centimetres, +X ahead of the hero, +Y to the right, +Z up.
 * Contact, damage and move lengths stay exactly where CombatCore puts them.
 */
namespace dbweight
{
	using dbmotion::Spin;
	using dbmotion::Vec;

	/** Which moment of a move's clip to show, in clip frames, or below zero to leave the clip alone. */
	double SwingClock(dblade::Move Move, double Frame);

	struct HeroMoment
	{
		dblade::HeroState State = dblade::HeroState::Ready;
		dblade::Move Move = dblade::Move::None;
		int Frame = 0;
		Vec Place; double Yaw = 0.;         // in the world, degrees
		bool Held = false;                  // stopped for a few frames by a blow
		bool Fight = false;
		double Stamina = 1., Health = 1.;   // shares, zero to one
	};

	/** What to add to the clip this frame. Turns are about the hero's own axes. */
	struct HeroLean
	{
		Vec Shift;                          // of the hips; the feet stay where the clip put them
		Spin Hips, Chest, Neck, Head;       // Chest is on top of Hips, and so on
		double Shoulders = 0.;              // raised, degrees
		bool Active = false;
	};

	enum HeroJoint { Pelvis, SpineLow, SpineMid, SpineHigh, NeckBone, HeadBone, CollarL, CollarR, ThighL, CalfL, FootL, ThighR, CalfR, FootR, HeroJointCount };
	/** A joint in the body's space: where it is and how it is turned, whatever its own axes are. */
	struct HeroBone { Vec At; Spin Turn; };

	class HeroWeight
	{
	public:
		/** A blow, or a blow caught on the ward. Away points from the attacker to the hero, in the world. */
		void Struck(Vec Away, double Force);
		HeroLean Advance(const HeroMoment& Now, double Seconds);
		void Reset() { bFresh = true; }

	private:
		enum Channel { FWD, SIDE, UP, HIPP, HIPY, HIPR, CHESTP, CHESTY, CHESTR, HEADP, HEADY, Count };
		struct Spring { double X = 0., V = 0.; };
		using Pose = std::array<double, Count>;
		static bool Swing(dblade::Move Move, Pose& Coil, Pose& Hit, Pose& Through);

		bool bFresh = true, bMirror = false;
		Vec Last, Velocity, Push;
		double LastYaw = 0., YawRate = 0., Age = 0., Breath = 0., Effort = 0., Yaw = 0., Shiver = 0., Share = 1.;
		std::array<Spring, Count> Flow, Knock;
	};

	/** Lays the lean over a posed body. The body must be turned to face +X. */
	void Carry(const HeroLean& Lean, std::array<HeroBone, HeroJointCount>& Body);
}
