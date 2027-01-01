#pragma once

#include <array>
#include <vector>

/**
 * The hanging part of a traveller's cloak, as real cloth. Free of the engine, like CombatCore,
 * so that it can be run and measured on its own.
 *
 * Everything is in the outfit's mesh space, in centimetres: +X is the wearer's left, +Y is
 * forward and +Z is up. A coarse net of points carries the weight, the wind and the contacts.
 * The visible surface is drawn through it, with pleats that deepen where the net is gathered.
 */
namespace dbcape
{
	struct Vec
	{
		float X = 0.f, Y = 0.f, Z = 0.f;
		Vec operator+(Vec B) const { return { X + B.X, Y + B.Y, Z + B.Z }; }
		Vec operator-(Vec B) const { return { X - B.X, Y - B.Y, Z - B.Z }; }
		Vec operator*(float S) const { return { X * S, Y * S, Z * S }; }
		Vec& operator+=(Vec B) { X += B.X; Y += B.Y; Z += B.Z; return *this; }
		Vec& operator-=(Vec B) { X -= B.X; Y -= B.Y; Z -= B.Z; return *this; }
	};
	float Dot(Vec A, Vec B);
	Vec Cross(Vec A, Vec B);
	float Length(Vec A);
	Vec Unit(Vec A);

	/** Takes a point of the bind pose to where the upper spine carries it now. */
	struct Frame
	{
		Vec X{ 1, 0, 0 }, Y{ 0, 1, 0 }, Z{ 0, 0, 1 }, Origin;
		Vec Out(Vec P) const { return X * P.X + Y * P.Y + Z * P.Z + Origin; }
		Vec In(Vec P) const { const Vec D = P - Origin; return { Dot(D, X), Dot(D, Y), Dot(D, Z) }; }
	};

	struct Capsule { Vec A, B; float Radius = 0.f; };

	struct Wearer
	{
		Frame Spine;
		std::vector<Capsule> Body;
		Vec Velocity;     // of the wearer over the ground, in mesh space, cm/s
		float Turn = 0.f; // radians turned about Z since the last step, from +X towards +Y
	};

	class Cloth
	{
	public:
		static constexpr int Columns = 21, Rows = 23;  // simulated net
		static constexpr int Across = 128, Down = 72;  // quads in the visible surface
		static constexpr int Vertices = (Across + 1) * (Down + 1);

		/** Dye is linear, from 0 to 255, for a vertex colour. */
		struct Point { Vec P, N, T, Dye; };
		/** How far the lining lies inside the outer face. Real wool has an edge you can see. */
		static constexpr float Thickness = .55f;

		Cloth();
		void Reset(const Wearer& W);
		void Step(float Seconds, const Wearer& W);
		void Surface(std::vector<Point>& Out) const;

		const std::array<Vec, Columns * Rows>& Net() const { return Now; }
		bool Started() const { return bStarted; }

	private:
		struct Link { int A, B; float Rest, Pull, Push; };
		static Vec Hang(float U, float T);
		void Contacts(const Wearer& W);

		std::array<Vec, Columns * Rows> Now, Before;
		std::array<float, Columns * Rows> Reach; // furthest cloth can be from its own shoulder point
		std::vector<Link> Links;
		Wearer Last;
		Frame Calm;     // the shoulders without the twist of each stride
		Vec Air;        // eased wind of travel
		float Clock = 0.f;
		bool bStarted = false;
	};
}
