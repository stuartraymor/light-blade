#include "Player/CastSway.h"

#include <algorithm>
#include <cmath>

namespace dbsway
{
	namespace
	{
		Vec operator+(Vec A, Vec B) { return { A.X + B.X, A.Y + B.Y, A.Z + B.Z }; }
		Vec operator-(Vec A, Vec B) { return { A.X - B.X, A.Y - B.Y, A.Z - B.Z }; }
		Vec operator*(Vec A, float S) { return { A.X * S, A.Y * S, A.Z * S }; }
		float Dot(Vec A, Vec B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
		Vec Cross(Vec A, Vec B) { return { A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X }; }
		float Size(Vec A) { return std::sqrt(Dot(A, A)); }

		Quat Mul(Quat A, Quat B)	// B first, then A
		{
			return { A.W * B.X + A.X * B.W + A.Y * B.Z - A.Z * B.Y, A.W * B.Y - A.X * B.Z + A.Y * B.W + A.Z * B.X,
				A.W * B.Z + A.X * B.Y - A.Y * B.X + A.Z * B.W, A.W * B.W - A.X * B.X - A.Y * B.Y - A.Z * B.Z };
		}
		Quat Back(Quat A) { return { -A.X, -A.Y, -A.Z, A.W }; }
		Quat Tidy(Quat A)
		{
			const float L = std::sqrt(A.X * A.X + A.Y * A.Y + A.Z * A.Z + A.W * A.W);
			return L > 1e-8f ? Quat{ A.X / L, A.Y / L, A.Z / L, A.W / L } : Quat{};
		}
		Vec Turn(Quat Q, Vec V)
		{
			const Vec A{ Q.X, Q.Y, Q.Z }, T = Cross(A, V) * 2.f;
			return V + T * Q.W + Cross(A, T);
		}
		Quat Blend(Quat A, Quat B, float S)
		{
			if (A.X * B.X + A.Y * B.Y + A.Z * B.Z + A.W * B.W < 0.f) B = { -B.X, -B.Y, -B.Z, -B.W };
			return Tidy({ A.X + (B.X - A.X) * S, A.Y + (B.Y - A.Y) * S, A.Z + (B.Z - A.Z) * S, A.W + (B.W - A.W) * S });
		}
		Quat Swing(Vec A, Vec B)
		{
			const float L = Size(A) * Size(B);
			if (L < 1e-6f) return {};
			const float D = Dot(A, B) / L;
			if (D < -.9995f)
			{
				const Vec Side = std::fabs(A.X) < .8f * Size(A) ? Cross(A, { 1.f, 0.f, 0.f }) : Cross(A, { 0.f, 1.f, 0.f });
				const float K = 1.f / Size(Side);
				return { Side.X * K, Side.Y * K, Side.Z * K, 0.f };
			}
			const Vec C = Cross(A, B) * (1.f / L);
			return Tidy({ C.X, C.Y, C.Z, 1.f + D });
		}
		Pose Chainwise(const Pose& Parent, const Pose& Local)
		{
			return { Mul(Parent.Turn, Local.Turn), Parent.Place + Turn(Parent.Turn, Local.Place) };
		}
		bool Starts(const std::string& S, const char* With) { return S.rfind(With, 0) == 0; }
	}

	Sway::Nature Sway::KindOf(const std::string& N)
	{
		//                                Pull  Hang  Drag  Calm
		if (Starts(N, "cape")) return { 16.f, .80f, .62f, 3.2f };
		if (Starts(N, "cap")) return { 170.f, .25f, .5f, 9.f };
		if (Starts(N, "sleeve")) return { 90.f, .55f, .8f, 6.f };
		if (Starts(N, "hair") || Starts(N, "lock")) return { 46.f, .75f, .75f, 5.0f };
		if (Starts(N, "plait") || Starts(N, "tail")) return { 40.f, .85f, .55f, 4.5f };
		if (Starts(N, "sash") || Starts(N, "front")) return { 30.f, .65f, .7f, 4.4f };
		return { 52.f, .55f, .6f, 6.f };	// skirts and coats
	}

	void Sway::Build(const std::vector<Bone>& Rig)
	{
		Bones = Rig;
		Chains.clear();
		Limbs.clear();
		Bind.assign(Rig.size(), {});
		Placed = Bind;
		bStarted = false;
		auto Find = [&](const char* Name)
		{
			for (size_t I = 0; I < Bones.size(); ++I) if (Bones[I].Name == Name) return int(I);
			return -1;
		};
		for (size_t I = 0; I < Rig.size(); ++I)
			Bind[I] = Rig[I].Parent < 0 ? Rig[I].Rest : Chainwise(Bind[Rig[I].Parent], Rig[I].Rest);

		auto Add = [&](const char* A, const char* B, float Radius, float Beyond = 0.f)
		{
			const int From = Find(A), To = Find(B);
			if (From >= 0 && To >= 0) Limbs.push_back({ From, To, Radius, Beyond });
		};
		Add("neck_01", "head", 8.2f, 9.f);
		Add("spine_02", "neck_01", 11.5f);
		Add("pelvis", "spine_02", 12.5f);
		Add("upperarm_l", "upperarm_r", 6.5f);
		for (const char* Side : { "_l", "_r" })
		{
			const std::string S = Side;
			Add(("thigh" + S).c_str(), ("calf" + S).c_str(), 9.f);
			Add(("calf" + S).c_str(), ("foot" + S).c_str(), 6.5f);
			Add(("foot" + S).c_str(), ("ball" + S).c_str(), 5.f);
			Add(("upperarm" + S).c_str(), ("lowerarm" + S).c_str(), 5.2f);
			Add(("lowerarm" + S).c_str(), ("hand" + S).c_str(), 4.6f);
		}

		for (size_t I = 0; I < Rig.size(); ++I)
		{
			const std::string& Name = Rig[I].Name;
			const size_t Cut = Name.rfind('_');
			if (!Starts(Name, "sim_") || Cut == std::string::npos || Name.substr(Cut) != "_0" || Rig[I].Parent < 0) continue;
			Chain C;
			C.Kind = KindOf(Name.substr(4));
			C.Anchor = Rig[I].Parent;
			const std::string Stem = Name.substr(0, Cut + 1);
			for (int At = int(I), Next = 1; At >= 0; ++Next)
			{
				C.Bones.push_back(At);
				C.Rest.push_back(Bind[At].Place);
				At = Find((Stem + std::to_string(Next)).c_str());
			}
			const Vec End = C.Rest.back();
			const Vec Before = C.Rest.size() > 1 ? C.Rest[C.Rest.size() - 2] : End + Vec{ 0.f, 0.f, 12.f };
			C.Rest.push_back(End + (End - Before));
			// A cape clears the coat worn under it, not just the body.
			const float Bulk = Starts(Name, "sim_cape") ? 1.6f : 1.f;
			for (const Vec& P : C.Rest)
				for (const Limb& L : Limbs)
				{
					const Vec A = Bind[L.From].Place, Axis = Bind[L.To].Place - A;
					const float Long = Size(Axis);
					const float S = std::clamp(Dot(P - A, Axis) / (Long * Long), 0.f, 1.f + L.Beyond / Long);
					C.Room.push_back(std::min(L.Radius * Bulk, .97f * Size(P - (A + Axis * S))));
				}
			C.Speed.assign(C.Rest.size(), {});
			C.Now = C.Rest;
			Chains.push_back(std::move(C));
		}
	}

	void Sway::Step(float Seconds, const Pose& World, std::vector<Pose>& Locals)
	{
		if (Locals.size() != Bones.size() || Chains.empty()) return;
		for (size_t I = 0; I < Bones.size(); ++I)
			Placed[I] = Chainwise(Bones[I].Parent < 0 ? World : Placed[Bones[I].Parent], Locals[I]);
		// A journey or a door moves the wearer at once. Hang everything afresh there.
		const bool bFresh = !bStarted || Size(World.Place - LastPlace) > std::max(260.f, 2600.f * Seconds);
		const Vec Carried = World.Place - LastPlace;
		LastPlace = World.Place;
		bStarted = true;
		const float Total = std::clamp(Seconds, 0.f, .1f);
		// Give up time lost in a very slow frame, along with the ground covered in it.
		if (!bFresh && Seconds > Total)
			for (Chain& C : Chains) for (Vec& P : C.Now) P = P + Carried * (1.f - Total / Seconds);
		const int Steps = std::max(1, int(std::ceil(Total * 90.f - .01f)));
		const float H = Total / Steps;
		Clock = std::fmod(Clock + Total, 1000.f);

		for (Chain& C : Chains)
		{
			const int N = int(C.Rest.size());
			const Pose& Holder = Placed[C.Anchor];
			const Quat Carry = Mul(Holder.Turn, Back(Bind[C.Anchor].Turn));
			const Quat Hung = Blend(Carry, World.Turn, C.Kind.Hang);
			const Vec Root = Chainwise(Holder, Bones[C.Bones[0]].Rest).Place;
			auto Goal = [&](int I) { return Root + Turn(Hung, C.Rest[I] - C.Rest[0]); };
			if (bFresh)
				for (int I = 0; I < N; ++I) { C.Now[I] = Goal(I); C.Speed[I] = {}; }

			const float Phase = C.Rest[0].X * .11f + C.Rest[0].Y * .05f;
			const float Gust = 26.f + 22.f * std::sin(Clock * .9f + Phase) + 14.f * std::sin(Clock * 2.3f - Phase * 1.7f);
			const Vec Air{ Gust, Gust * .55f, 0.f };
			const Vec Start = C.Now[0];
			const Vec Pace = Seconds > 0.f && !bFresh ? Carried * (1.f / std::max(Seconds, .001f)) : Vec{};
			auto Clear = [&](int I)
			{
				Vec& P = C.Now[I];
				const Vec Lag = C.Now[0] - Root;
				for (size_t J = 0; J < Limbs.size(); ++J)
				{
					const Limb& M = Limbs[J];
					const Vec A = Placed[M.From].Place + Lag, Axis = Placed[M.To].Place + Lag - A;
					const float LL = std::max(1.f, Dot(Axis, Axis));
					const float S = std::clamp(Dot(P - A, Axis) / LL, 0.f, 1.f + M.Beyond / std::sqrt(LL));
					const Vec Out = P - (A + Axis * S);
					const float Far = Size(Out), Near = C.Room[I * Limbs.size() + J];
					if (Far < Near && Far > 1e-3f) P = P + Out * ((Near - Far) / Far);
				}
			};
			for (int K = 1; K <= Steps && H > 0.f; ++K)
			{
				C.Now[0] = Start + (Root - Start) * (float(K) / Steps);
				const Vec Lag = C.Now[0] - Root;
				Was = C.Now;
				// The body's own speed is the calm frame, so that only a change of pace swings the cloth.
				for (int I = 1; I < N; ++I)
				{
					const float Along = float(I) / (N - 1);
					const float Pull = C.Kind.Pull * (1.f + 3.5f * (1.f - Along) * (1.f - Along));
					Vec V = C.Speed[I] + (Goal(I) + Lag - Was[I]) * (Pull * H) + (Air - C.Speed[I]) * (C.Kind.Drag * H);
					V = Pace + (V - Pace) * std::exp(-C.Kind.Calm * H);
					C.Now[I] = Was[I] + V * H;
				}
				// Settle lengths from both ends of every link. Pulling only from
				// the root would feed speed into the tip and make it whip.
				for (int Pass = 0; Pass < 6; ++Pass)
				{
					for (int I = 1; I < N; ++I)
					{
						const Vec D = C.Now[I] - C.Now[I - 1];
						const float L = std::max(1e-4f, Size(D)), Long = Size(C.Rest[I] - C.Rest[I - 1]);
						const Vec Fix = D * ((Long - L) / L);
						if (I == 1) C.Now[I] = C.Now[I] + Fix;
						else { C.Now[I] = C.Now[I] + Fix * .5f; C.Now[I - 1] = C.Now[I - 1] - Fix * .5f; }
					}
					// Cloth bends in a curve and never folds flat on itself.
					for (int I = 2; I < N; ++I)
					{
						const Vec D = C.Now[I] - C.Now[I - 2];
						const float L = std::max(1e-4f, Size(D)), Least = .93f * Size(C.Rest[I] - C.Rest[I - 2]);
						if (L >= Least) continue;
						const Vec Fix = D * (.4f * (Least - L) / L);
						C.Now[I] = C.Now[I] + Fix;
						if (I > 2) C.Now[I - 2] = C.Now[I - 2] - Fix;
					}
					if (Pass % 2) for (int I = 1; I < N; ++I) Clear(I);
				}
				for (int I = 1; I < N; ++I)
				{
					C.Speed[I] = (C.Now[I] - Was[I]) * (1.f / H);
					const float Rush = Size(C.Speed[I] - Pace);
					if (Rush > 420.f) C.Speed[I] = Pace + (C.Speed[I] - Pace) * (420.f / Rush);
				}
			}

			Quat Parent = Holder.Turn;
			for (int I = 0; I + 1 < N; ++I)
			{
				const int B = C.Bones[I];
				const Quat Rested = Mul(Hung, Bind[B].Turn);
				const Quat Faced = Mul(Swing(Turn(Hung, C.Rest[I + 1] - C.Rest[I]), C.Now[I + 1] - C.Now[I]), Rested);
				Locals[B].Turn = Tidy(Mul(Back(Parent), Faced));
				Locals[B].Place = Bones[B].Rest.Place;
				Parent = Faced;
			}
		}
	}
}
