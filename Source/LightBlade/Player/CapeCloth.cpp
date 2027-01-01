#include "Player/CapeCloth.h"

#include <algorithm>
#include <cmath>

namespace dbcape
{
	float Dot(Vec A, Vec B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
	Vec Cross(Vec A, Vec B) { return { A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X }; }
	float Length(Vec A) { return std::sqrt(Dot(A, A)); }
	Vec Unit(Vec A) { const float L = Length(A); return L > 1e-6f ? A * (1.f / L) : Vec{ 0, 0, 1 }; }

	namespace
	{
		constexpr float Drop = 113.f;       // shoulder to hem
		constexpr float Gravity = 980.f;
		constexpr float Tick = 1.f / 120.f;
		constexpr int Passes = 5;

		float Clamp(float V, float A, float B) { return std::min(B, std::max(A, V)); }
		float Ease(float A, float B, float V) { V = Clamp((V - A) / (B - A), 0.f, 1.f); return V * V * (3.f - 2.f * V); }
		Vec Mix(Vec A, Vec B, float S) { return A + (B - A) * S; }
		/** Half the width of the cut cloth. It is gathered at the shoulders and flares to the hem. */
		float Cut(float T) { return 23.f + 35.f * std::pow(T, 1.15f); }
		float Lattice(int X, int Y)
		{
			unsigned H = unsigned(X) * 374761393u + unsigned(Y) * 668265263u;
			H = (H ^ (H >> 13)) * 1274126177u;
			return float((H ^ (H >> 16)) & 0xffffu) / 32767.5f - 1.f;
		}
		/** Smooth noise from -1 to 1. */
		float Noise(float X, float Y)
		{
			const float FX = std::floor(X), FY = std::floor(Y), A = Ease(0.f, 1.f, X - FX), B = Ease(0.f, 1.f, Y - FY);
			const int I = int(FX), J = int(FY);
			const float Top = Lattice(I, J) + (Lattice(I + 1, J) - Lattice(I, J)) * A;
			const float Low = Lattice(I, J + 1) + (Lattice(I + 1, J + 1) - Lattice(I, J + 1)) * A;
			return Top + (Low - Top) * B;
		}
		/** A patch sewn over an old burn, low on the right. Positive inside, in centimetres from its edge. */
		float Patch(float U, float T, float& Seam)
		{
			const float X = (U - .285f) * 2.f * Cut(T), Y = (T - .665f) * Drop;
			const float A = X * .97f + Y * .24f, B = Y * .97f - X * .24f;
			const float Inside = std::min(7.2f + .5f * Noise(B * .5f, 3.f) - std::fabs(A), 8.6f + .6f * Noise(A * .5f, 9.f) - std::fabs(B));
			// Big uneven hand stitches cross the edge.
			const float Along = std::fabs(A) * 1.19f > std::fabs(B) ? B : A;
			Seam = std::fabs(Inside - .3f) < .95f && std::sin(Along * 2.05f + Noise(Along, 5.f)) > .25f ? 1.f : 0.f;
			return Inside;
		}
		/** How firmly the shoulders, the straps and the pack hold a row. Free below the pack. */
		float Hold(float T) { return 1.f - Ease(.06f, .27f, T); }
	}

	Vec Cloth::Hang(float U, float T)
	{
		const float S = U * U;
		return { U * (22.5f + 13.f * T), -15.f + 13.f * S * (1.f - T) - 7.f * T, 150.f - 7.f * S * (1.f - T) - 109.f * T };
	}

	Cloth::Cloth()
	{
		auto Id = [](int I, int J) { return J * Columns + I; };
		auto Pattern = [](int I, int J)
		{
			const float T = float(J) / (Rows - 1);
			return Vec{ (2.f * I / (Columns - 1) - 1.f) * Cut(T), 0.f, -Drop * T };
		};
		auto Join = [&](int I, int J, int K, int L, float Pull, float Push)
		{
			if (K < 0 || K >= Columns || L >= Rows) return;
			Links.push_back({ Id(I, J), Id(K, L), Length(Pattern(I, J) - Pattern(K, L)), Pull, Push });
		};
		for (int J = 0; J < Rows; ++J) for (int I = 0; I < Columns; ++I)
		{
			// Wool hardly stretches. Sideways it gathers into pleats almost for
			// free, which the surface then shows; lengthways it resists a crumple.
			Join(I, J, I, J + 1, 1.f, .8f);
			Join(I, J, I + 1, J, 1.f, .16f);
			Join(I, J, I + 1, J + 1, .5f, .08f);
			Join(I, J, I - 1, J + 1, .5f, .08f);
			Join(I, J, I, J + 2, .0f, .22f);
			Join(I, J, I + 2, J, .0f, .18f);
			Join(I, J, I + 5, J, .0f, .16f);
			Join(I, J, I, J + 4, .0f, .20f);
			Reach[Id(I, J)] = Length(Pattern(I, J) - Pattern(I, 0)) * 1.01f;
		}
	}

	void Cloth::Reset(const Wearer& W)
	{
		for (int J = 0; J < Rows; ++J) for (int I = 0; I < Columns; ++I)
			Now[J * Columns + I] = W.Spine.Out(Hang(2.f * I / (Columns - 1) - 1.f, float(J) / (Rows - 1)));
		Before = Now;
		Last = W;
		Air = W.Velocity * -1.f;
		Calm = W.Spine;
		bStarted = true;
	}

	void Cloth::Contacts(const Wearer& W)
	{
		for (int J = 1; J < Rows; ++J) for (int I = 0; I < Columns; ++I)
		{
			Vec& P = Now[J * Columns + I];
			const Vec Was = P;
			for (const Capsule& C : W.Body)
			{
				const Vec Axis = C.B - C.A;
				const float S = Clamp(Dot(P - C.A, Axis) / std::max(1.f, Dot(Axis, Axis)), 0.f, 1.f);
				Vec D = P - (C.A + Axis * S);
				if (Dot(D, D) >= C.Radius * C.Radius) continue;
				// Lean the way out towards the back, so that a fast heel
				// lifts the cloth and never pulls it through between the legs.
				D.Y -= .45f * C.Radius;
				P = C.A + Axis * S + Unit(D) * C.Radius;
			}
			// The pack and the slung scabbard lie on top of the cloak and move with the shoulders.
			Vec L = W.Spine.In(P);
			bool bMoved = false;
			// Treat the pack as a wall with no sides, so there is nothing for the cloth to snag on or loop round.
			// Rows the straps hold go forward to the back; free cloth below may also slip down under the pack.
			if (L.Z > 103.f && L.Z < 150.f && L.Y < -19.f && std::fabs(L.X) < 45.f)
			{
				const float Up = L.Z - 103.f, Out = -19.f - L.Y;
				if (J * 5 > Rows * 2 && Up < Out) L.Z -= Up * .6f; else L.Y += Out * .6f;
				bMoved = true;
			}
			if (L.Z > 73.f && L.Z < 108.f)
			{
				const float S = (108.f - L.Z) / 33.f;
				const float Side = std::fabs(L.X - (12.f + 16.f * S));
				const float Under = -31.f - 9.f * S - 1.1f * std::max(0.f, Side - 3.f);
				if (Side < 12.f && L.Y < Under) { L.Y += (Under - L.Y) * .5f; bMoved = true; }
			}
			if (bMoved) P = W.Spine.Out(L);
			P.Z = std::max(P.Z, 1.5f);
			// Wool gives when it is pushed. It doesn't bounce off with the speed of the push.
			Before[J * Columns + I] += (P - Was) * 1.f;
		}
	}

	void Cloth::Step(float Seconds, const Wearer& W)
	{
		if (!bStarted) { Reset(W); return; }
		if (Seconds <= 0.f) return;
		// After a very long frame let the cloth lose the time, never the shape.
		Seconds = std::min(Seconds, .1f);
		const int Count = std::max(1, int(std::ceil(Seconds / Tick - .01f)));
		const float H = Seconds / Count;

		// Mesh space turns with the wearer. Give back part of the turn, so the cloth trails round a corner.
		const float Angle = Clamp(-.6f * W.Turn, -.5f, .5f), C = std::cos(Angle), S = std::sin(Angle);
		auto Spin = [C, S](Vec P) { return Vec{ P.X * C - P.Y * S, P.X * S + P.Y * C, P.Z }; };
		for (int I = Columns; I < Columns * Rows; ++I) { Now[I] = Spin(Now[I]); Before[I] = Spin(Before[I]); }
		Air = Spin(Air);
		Calm.X = Spin(Calm.X); Calm.Y = Spin(Calm.Y); Calm.Z = Spin(Calm.Z);

		// A start leaves the cloth behind and a stop lets it swing on past the legs.
		Vec Jerk = (W.Velocity - Last.Velocity) * .10f;
		const float Jolt = Length(Jerk);
		if (Jolt > 60.f) Jerk = Jerk * (60.f / Jolt);
		for (int I = Columns; I < Columns * Rows; ++I) Before[I] += Jerk * H;

		Wearer Mid = W;
		for (int K = 1; K <= Count; ++K)
		{
			const float A = float(K) / Count;
			Clock += H;
			// Carry the shoulders and limbs smoothly between two drawn poses.
			Mid.Spine.Origin = Mix(Last.Spine.Origin, W.Spine.Origin, A);
			Mid.Spine.X = Unit(Mix(Last.Spine.X, W.Spine.X, A));
			Mid.Spine.Y = Mix(Last.Spine.Y, W.Spine.Y, A);
			Mid.Spine.Z = Unit(Cross(Mid.Spine.X, Mid.Spine.Y));
			Mid.Spine.Y = Cross(Mid.Spine.Z, Mid.Spine.X);
			// The shoulders twist a long way each stride. The collar and straps
			// take up about half of that before it reaches the hanging cloth.
			const float Settle = 1.f - std::exp(-4.f * H);
			Calm.X = Unit(Mix(Calm.X, Mid.Spine.X, Settle));
			Calm.Y = Mix(Calm.Y, Mid.Spine.Y, Settle);
			Calm.Z = Unit(Cross(Calm.X, Calm.Y));
			Calm.Y = Cross(Calm.Z, Calm.X);
			Frame Hung;
			Hung.X = Unit(Mix(Mid.Spine.X, Calm.X, .6f));
			Hung.Z = Unit(Cross(Hung.X, Mix(Mid.Spine.Y, Calm.Y, .6f)));
			Hung.Y = Cross(Hung.Z, Hung.X);
			// Turn about the nape, not about the ground under it.
			const Vec Nape{ 0.f, -6.f, 146.f };
			Hung.Origin = Mid.Spine.Out(Nape) - (Hung.X * Nape.X + Hung.Y * Nape.Y + Hung.Z * Nape.Z);
			if (Last.Body.size() == W.Body.size()) for (size_t B = 0; B < W.Body.size(); ++B)
			{
				Mid.Body[B].A = Mix(Last.Body[B].A, W.Body[B].A, A);
				Mid.Body[B].B = Mix(Last.Body[B].B, W.Body[B].B, A);
			}

			const Vec Travel = W.Velocity * -1.f;
			Air += (Travel - Air) * (1.f - std::exp(-3.5f * H));
			const float Speed = Length(Air);
			// Wool this heavy trails behind a runner, it doesn't stream out flat like silk.
			const float Force = 345.f * (1.f - std::exp(-Speed / 430.f));
			const Vec Back = Speed > 1.f ? Air * (Force / Speed) : Vec{};
			const float Run = Force / 345.f;

			for (int J = 1; J < Rows; ++J) for (int I = 0; I < Columns; ++I)
			{
				const int Q = J * Columns + I;
				const float T = float(J) / (Rows - 1), U = 2.f * I / (Columns - 1) - 1.f;
				// Gusts run down the cloth and across it, quicker at a sprint.
				const float Beat = 1.3f + 4.1f * Run;
				const float Gust = std::sin(Clock * Beat - 4.4f * T + .5f * U) + .55f * std::sin(Clock * Beat * 1.73f - 6.2f * T - .9f * U + 1.f);
				const float Lull = std::sin(Clock * .83f) + .6f * std::sin(Clock * .37f + 2.f);
				// The breeze of the pictures: always a little from behind the right shoulder.
				Vec Wind = Back * (1.f + .16f * Gust);
				Wind.X += 34.f + 9.f * Lull + 128.f * Run + (6.f + 16.f * Run) * Gust;
				// Air spills out round the back of the wearer and keeps the cloth spread.
				Wind.X += U * (16.f + 50.f * Run) * T;
				Wind.Y += -22.f - 5.f * Lull - 7.f * Gust;
				Wind.Z += Run * (10.f + 18.f * Gust);

				const int L = Q - (I > 0), R = Q + (I < Columns - 1), Up = Q - Columns, Dn = J < Rows - 1 ? Q + Columns : Q;
				const Vec N = Unit(Cross(Now[R] - Now[L], Now[Dn] - Now[Up]));
				Vec Velocity = (Now[Q] - Before[Q]) * (1.f / H);
				const Vec Flow = Wind - Velocity;
				Vec Push = N * (Dot(N, Flow) * 5.4f) + Flow * (1.7f + 2.5f * (1.f - Run));
				Push.Z -= Gravity;
				Velocity += Push * H;
				const float Fast = Length(Velocity);
				if (Fast > 900.f) Velocity = Velocity * (900.f / Fast);
				Before[Q] = Now[Q];
				Now[Q] += Velocity * H;
			}
			for (int I = 0; I < Columns; ++I) { Before[I] = Now[I]; Now[I] = Hung.Out(Hang(2.f * I / (Columns - 1) - 1.f, 0.f)); }

			for (int Pass = 0; Pass < Passes; ++Pass)
			{
				for (const Link& E : Links)
				{
					const Vec D = Now[E.B] - Now[E.A];
					const float Long = Length(D);
					const float Stiff = Long > E.Rest ? E.Pull : E.Push;
					if (Stiff <= 0.f || Long < 1e-4f) continue;
					const Vec Fix = D * (Stiff * (Long - E.Rest) / Long);
					if (E.A < Columns) { if (E.B >= Columns) Now[E.B] -= Fix; }
					else { Now[E.A] += Fix * .5f; Now[E.B] -= Fix * .5f; }
				}
				for (int J = 1; J < Rows; ++J)
				{
					const float T = float(J) / (Rows - 1), Grip = Hold(T);
					for (int I = 0; I < Columns; ++I)
					{
						Vec& P = Now[J * Columns + I];
						if (Grip > 0.f) P = Mix(P, Hung.Out(Hang(2.f * I / (Columns - 1) - 1.f, T)), Grip * Grip);
						const Vec D = P - Now[I];
						const float Far = Length(D), Most = Reach[J * Columns + I];
						if (Far > Most) P = Now[I] + D * (Most / Far);
					}
				}
				// The pack presses the cloak to the back. A row may slide a little under it as a whole, but not creep out to one side.
				for (int J = 1; J < Rows; ++J)
				{
					const float T = float(J) / (Rows - 1), Press = .3f * (1.f - Ease(.25f, .6f, T));
					if (Press <= 0.f) break;
					float Off = 0.f;
					for (int I = 0; I < Columns; ++I) Off += Dot(Now[J * Columns + I] - Hung.Out(Hang(0.f, T)), Hung.X) / Columns;
					for (int I = 0; I < Columns; ++I) Now[J * Columns + I] -= Hung.X * (Off * Press);
				}
				Contacts(Mid);
			}
			// A roll can catch the cloth under the body. Slide it out rather than let it stretch.
			const float Most = Drop / (Rows - 1) * 1.35f;
			for (int Q = Columns; Q < Columns * Rows; ++Q)
			{
				const Vec D = Now[Q] - Now[Q - Columns];
				const float Long = Length(D);
				if (Long > Most) { Now[Q] = Now[Q - Columns] + D * (Most / Long); Before[Q] = Mix(Before[Q], Now[Q], .5f); }
			}
		}
		Last = W;
	}

	void Cloth::Surface(std::vector<Point>& Out) const
	{
		Out.resize(Vertices);
		// Cubic weights through four neighbours, fixed for the life of the program.
		struct Blend { int I; float W[4]; };
		auto Make = [](int Fine, int Coarse)
		{
			std::vector<Blend> List;
			for (int K = 0; K <= Fine; ++K)
			{
				const float X = float(K) / Fine * (Coarse - 1);
				const int I = std::min(int(X), Coarse - 2);
				const float F = X - I, F2 = F * F, F3 = F2 * F;
				List.push_back({ I, { .5f * (-F + 2.f * F2 - F3), .5f * (2.f - 5.f * F2 + 3.f * F3), .5f * (F + 4.f * F2 - 3.f * F3), .5f * (F3 - F2) } });
			}
			return List;
		};
		static const std::vector<Blend> Wide = Make(Across, Columns), Tall = Make(Down, Rows);
		auto Knot = [&](int I, int J) -> Vec
		{
			// Extend past the edges in a straight line, so a corner keeps its shape.
			auto Row = [&](int K) -> Vec
			{
				if (I < 0) return Now[K * Columns] * 2.f - Now[K * Columns + 1];
				if (I >= Columns) return Now[K * Columns + Columns - 1] * 2.f - Now[K * Columns + Columns - 2];
				return Now[K * Columns + I];
			};
			if (J < 0) return Row(0) * 2.f - Row(1);
			if (J >= Rows) return Row(Rows - 1) * 2.f - Row(Rows - 2);
			return Row(J);
		};

		// Pleats start under the collar and open towards the hem. Uneven on purpose.
		struct Pleat { float U, Drift, Width, Depth, From; };
		static const Pleat Pleats[] = {
			{ .055f, -.030f, .036f, .80f, .05f }, { .155f, -.028f, .044f, 1.0f, .00f }, { .270f, -.034f, .040f, .72f, .22f },
			{ .375f, -.012f, .050f, 1.1f, .03f }, { .500f, .010f, .042f, .78f, .30f }, { .600f, .028f, .050f, 1.05f, .04f },
			{ .725f, .020f, .040f, .75f, .26f }, { .830f, .030f, .046f, 1.0f, .00f }, { .940f, .022f, .034f, .70f, .10f } };
		struct Finish { float Crease, Raise; Vec Dye; };
		static const std::vector<Finish> Finishes = []
		{
			std::vector<Finish> F(Vertices);
			for (int J = 0; J <= Down; ++J) for (int I = 0; I <= Across; ++I)
			{
				const float U = float(I) / Across, T = float(J) / Down, X = U * 2.f * Cut(T), Y = T * Drop;
				// Creases run mostly down the cloth, drawn a little towards the shoulders.
				const float Lean = X + .22f * (U - .5f) * Y;
				const float Crease = .60f * Noise(Lean * .19f + 3.f, Y * .045f) + .30f * Noise(Lean * .43f, Y * .10f + 7.f) + .16f * Noise(X * .5f + Y * .3f, Y * .34f - X * .2f);
				float Seam = 0.f;
				const float In = Patch(U, T, Seam);
				const float Sewn = Ease(-.2f, .9f, In);
				// The hem is folded over and stitched, which leaves a shallow ridge.
				const float Edge = std::min(Drop - Y, std::min(X, 2.f * Cut(T) - X));
				const float Ridge = 1.f - Ease(2.2f, 3.6f, Edge);
				Finish& Q = F[J * (Across + 1) + I];
				Q.Crease = Crease;
				Q.Raise = .34f * Sewn + .20f * Ridge - .14f * Seam;

				const float Cloud = Noise(X * .055f, Y * .045f + 4.f), Fine = Noise(X * .62f, Y * .55f);
				float Tone = 1.f + .13f * Cloud + .07f * Fine;
				// Sun has bleached the shoulders, and the pack keeps the middle dark.
				Tone *= 1.f + .16f * (1.f - Ease(.0f, .3f, T)) * std::fabs(2.f * U - 1.f) - .10f * Ridge;
				if (Edge > 2.4f && Edge < 3.5f) Tone *= .80f;
				Vec Dye = Vec{ 12.f, 18.f, 9.f } * Tone;
				Dye = Mix(Dye, Vec{ 21.f, 18.f, 9.5f } * (1.f + .12f * Fine), Sewn * .8f);
				if (In > -1.2f && In < 0.f) Dye = Dye * .74f;
				// Mud climbs in uneven tongues from the hem, with dried spatter above it.
				const float Climb = .80f + .10f * Noise(X * .13f, 2.f) + .05f * Noise(X * .5f, 6.f);
				const float Mud = .62f * Ease(Climb, Climb + .17f, T) + .42f * Ease(.50f, .72f, Noise(X * .75f + 5.f, Y * .75f)) * Ease(.52f, .92f, T);
				Dye = Mix(Dye, Vec{ 25.f, 18.f, 10.f } * (1.f + .22f * Fine), Clamp(Mud, 0.f, .72f));
				if (Seam > 0.f) Dye = Vec{ 44.f, 37.f, 23.f };
				Q.Dye = Dye;
			}
			return F;
		}();
		static const std::vector<float> Fold = []
		{
			std::vector<float> F(Vertices);
			for (int J = 0; J <= Down; ++J) for (int I = 0; I <= Across; ++I)
			{
				const float U = float(I) / Across, T = float(J) / Down;
				float Sum = 0.f;
				for (const Pleat& P : Pleats)
				{
					const float X = (U - P.U - P.Drift * T - .010f * std::sin(5.f * T + 9.f * P.U)) / (P.Width * (.72f + .5f * T));
					Sum += P.Depth * std::exp(-X * X) * Ease(P.From, P.From + .3f, T);
				}
				F[J * (Across + 1) + I] = Sum;
			}
			return F;
		}();

		static thread_local std::vector<Vec> Smooth, Normal;
		Smooth.resize(Vertices);
		Normal.resize(Vertices);
		for (int J = 0; J <= Down; ++J)
		{
			const Blend& V = Tall[J];
			Vec Line[Columns + 2];
			for (int I = -1; I <= Columns; ++I)
				Line[I + 1] = Knot(I, V.I - 1) * V.W[0] + Knot(I, V.I) * V.W[1] + Knot(I, V.I + 1) * V.W[2] + Knot(I, V.I + 2) * V.W[3];
			for (int I = 0; I <= Across; ++I)
			{
				const Blend& H = Wide[I];
				Smooth[J * (Across + 1) + I] = Line[H.I] * H.W[0] + Line[H.I + 1] * H.W[1] + Line[H.I + 2] * H.W[2] + Line[H.I + 3] * H.W[3];
			}
		}
		auto Normals = [&](auto Get, auto Set)
		{
			for (int J = 0; J <= Down; ++J) for (int I = 0; I <= Across; ++I)
			{
				const int Q = J * (Across + 1) + I;
				const Vec DX = Get(Q + (I < Across)) - Get(Q - (I > 0));
				const Vec DY = Get(Q + (J < Down) * (Across + 1)) - Get(Q - (J > 0) * (Across + 1));
				Set(Q, Unit(Cross(DY, DX)), DX);
			}
		};
		Normals([&](int Q) { return Smooth[Q]; }, [&](int Q, Vec N, Vec) { Normal[Q] = N; });
		for (int J = 0; J <= Down; ++J)
		{
			const float T = float(J) / Down, Flat = 2.f * Cut(T) / Across;
			for (int I = 0; I <= Across; ++I)
			{
				const int Q = J * (Across + 1) + I;
				// Cloth that is narrower than its cut has gone somewhere: into the pleats.
				const int A = std::max(0, I - 10), B = std::min(Across, I + 10);
				const float Taken = Length(Smooth[J * (Across + 1) + B] - Smooth[J * (Across + 1) + A]) / (Flat * (B - A));
				const float Deep = std::sqrt(std::max(0.f, 1.f - Taken * Taken));
				const float Depth = (1.9f + 7.6f * Deep) * Ease(0.f, .4f, T) + .5f;
				const Finish& F = Finishes[Q];
				// Slack cloth creases. Cloth pulled tight by the wind smooths out.
				const float Crease = F.Crease * (.45f + 1.5f * Deep) * Ease(.02f, .25f, T);
				Out[Q].P = Smooth[Q] + Normal[Q] * (Depth * Fold[Q] + Crease + F.Raise);
				// Dye rubs pale on the crests and stays deep in the pleats.
				Out[Q].Dye = F.Dye * Clamp(.94f + .30f * std::min(Fold[Q], 1.2f) + .16f * Crease, .62f, 1.5f);
			}
		}
		// A worn hem: small bites, and two longer tears.
		constexpr int Worn = 4;
		for (int J = Down - Worn + 1; J <= Down; ++J) for (int I = 0; I <= Across; ++I)
		{
			const float U = float(I) / Across, X = 40.f * std::fabs(U - .219f), Y = 34.f * std::fabs(U - .705f);
			const float Bite = 2.1f * Noise(U * 11.f, 1.f) + 1.2f * Noise(U * 31.f, 4.f) + .45f * Noise(U * 90.f, 8.f) + 1.3f + 6.5f * std::max(0.f, 1.f - X) + 4.6f * std::max(0.f, 1.f - Y);
			const int Q = J * (Across + 1) + I;
			const Vec Along = Unit(Smooth[Q] - Smooth[Q - (Across + 1)]);
			Out[Q].P -= Along * (std::max(0.f, Bite) * (J - Down + Worn) / Worn);
		}
		Normals([&](int Q) { return Out[Q].P; }, [&](int Q, Vec N, Vec DX) { Out[Q].N = N; Out[Q].T = Unit(DX); });
	}
}
