#include "Creatures/MonsterMotion.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <initializer_list>
#include <utility>

// How the sculpted monsters move. See the header for the conventions.

namespace dbmotion
{
using dblade::MonsterState;
using dblade::Species;

namespace
{
	constexpr double Pi = 3.14159265358979, Degree = Pi / 180.;

	double Dot(Vec A, Vec B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
	Vec Cross(Vec A, Vec B) { return { A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X }; }
	double Size(Vec A) { return std::sqrt(Dot(A, A)); }
	Vec Unit(Vec A, Vec Else = { 1., 0., 0. }) { const double S = Size(A); return S > 1e-6 ? A * (1. / S) : Else; }
	Vec Flat(Vec A) { return { A.X, A.Y, 0. }; }
	double Mix(double A, double B, double T) { return A + (B - A) * T; }
	Vec Mix(Vec A, Vec B, double T) { return A + (B - A) * T; }
	double Clip(double X, double A, double B) { return X < A ? A : X > B ? B : X; }
	double Smooth(double A, double B, double X) { const double T = Clip((X - A) / (B - A), 0., 1.); return T * T * (3. - 2. * T); }
	double Out(double T) { T = 1. - Clip(T, 0., 1.); return 1. - T * T * T; }
	double Wrap(double A) { A = std::fmod(A, 360.); return A > 180. ? A - 360. : A < -180. ? A + 360. : A; }
	double Fraction(double X) { return X - std::floor(X); }

	Spin Around(Vec Axis, double Angle)
	{
		const double H = Angle * Degree * .5, S = std::sin(H);
		return { Axis.X * S, Axis.Y * S, Axis.Z * S, std::cos(H) };
	}
	// Nose up, turn right, right side down.
	Spin Tip(double Pitch) { return Around({ 0., -1., 0. }, Pitch); }
	Spin Swing(double Yaw) { return Around({ 0., 0., 1. }, Yaw); }
	Spin Lean(double Roll) { return Around({ -1., 0., 0. }, Roll); }
	Spin Turned(double Pitch, double Yaw, double Roll) { return Swing(Yaw) * Tip(Pitch) * Lean(Roll); }

	Spin Between(Vec A, Vec B)
	{
		const double C = Dot(A, B);
		if (C < -.99999) return Around(Unit(Cross(A, std::fabs(A.Z) < .9 ? Vec{ 0., 0., 1. } : Vec{ 1., 0., 0. })), 180.);
		const Vec K = Cross(A, B);
		const double W = 1. + C, N = 1. / std::sqrt(Dot(K, K) + W * W);
		return { K.X * N, K.Y * N, K.Z * N, W * N };
	}
	Spin Blend(Spin A, Spin B, double T)
	{
		const double D = A.X * B.X + A.Y * B.Y + A.Z * B.Z + A.W * B.W, S = D < 0. ? -T : T;
		Spin Q{ A.X * (1. - T) + B.X * S, A.Y * (1. - T) + B.Y * S, A.Z * (1. - T) + B.Z * S, A.W * (1. - T) + B.W * S };
		const double N = 1. / std::sqrt(std::max(1e-12, Q.X * Q.X + Q.Y * Q.Y + Q.Z * Q.Z + Q.W * Q.W));
		return { Q.X * N, Q.Y * N, Q.Z * N, Q.W * N };
	}

	bool Starts(const std::string& S, const char* P) { return S.rfind(P, 0) == 0; }
	bool Ends(const std::string& S, const char* P)
	{
		const std::string E(P);
		return S.size() >= E.size() && S.compare(S.size() - E.size(), E.size(), E) == 0;
	}

	Pose Key(std::initializer_list<std::pair<int, double>> Parts)
	{
		Pose P;
		for (const auto& Part : Parts) P[Part.first] = Part.second;
		return P;
	}
	// Limbs in the order left fore, right fore, left hind, right hind.
	constexpr int At(int Limb, int What) { return LIMB + Limb * 5 + What; }
	constexpr double HopDuty = .56, HopStride = 6.; // a toad sits, then goes all at once
	constexpr int FL = 0, FR = 1, BL = 2, BR = 3;
	void Put(Pose& P, int Limb, double X, double Y, double Z, double Pitch = 0.)
	{
		P[At(Limb, LX)] = X; P[At(Limb, LY)] = Y; P[At(Limb, LZ)] = Z; P[At(Limb, LFREE)] = 1.; P[At(Limb, LPITCH)] = Pitch;
	}
	// Attacks are written for the right side. This turns one into its left-handed twin.
	Pose Mirror(const Pose& P)
	{
		Pose Q = P;
		for (int I : { HY, HW, HR, CW, CR, NW, NR, EW, ER, TAILW }) Q[I] = -P[I];
		for (int I = 0; I < 5; ++I)
		{
			std::swap(Q.C[At(FL, I)], Q.C[At(FR, I)]);
			std::swap(Q.C[At(BL, I)], Q.C[At(BR, I)]);
		}
		return Q;
	}

	/** A basis along a direction, kept upright: how a link of a long body is turned without twisting. */
	Spin Facing(Vec Way, double Roll)
	{
		const double Yaw = std::atan2(Way.Y, Way.X) / Degree, Pitch = std::atan2(Way.Z, std::hypot(Way.X, Way.Y)) / Degree;
		return Swing(Yaw) * Tip(Pitch) * Lean(Roll);
	}

#include "Creatures/MonsterFlesh.inl"
}

Spin Spin::operator*(const Spin& B) const
{
	return { W * B.X + X * B.W + Y * B.Z - Z * B.Y, W * B.Y - X * B.Z + Y * B.W + Z * B.X,
		W * B.Z + X * B.Y - Y * B.X + Z * B.W, W * B.W - X * B.X - Y * B.Y - Z * B.Z };
}

Vec Spin::operator*(Vec V) const
{
	const Vec Q{ X, Y, Z }, T = Cross(Q, V) * 2.;
	return V + T * W + Cross(Q, T);
}

double Body::Noise(double T, int Lane) const
{
	const auto Value = [&](double Cell)
	{
		uint32_t H = uint32_t(int64_t(Cell)) * 374761393u + uint32_t(Lane) * 668265263u + Salt * 2246822519u;
		H = (H ^ (H >> 13)) * 1274126177u;
		return double((H ^ (H >> 16)) & 0xffffu) / 32767.5 - 1.;
	};
	const double Cell = std::floor(T), F = T - Cell;
	return Mix(Value(Cell), Value(Cell + 1.), F * F * (3. - 2. * F));
}

int Body::Find(const char* Name) const
{
	for (size_t I = 0; I < Skeleton.size(); ++I) if (Skeleton[I].Name == Name) return int(I);
	return -1;
}

// ---------------------------------------------------------------- Reading a skeleton

void Body::Build(Species InKind, std::vector<Bone> Bones, uint64_t Seed)
{
	Kind = InKind;
	Skeleton = std::move(Bones);
	Salt = uint32_t(Seed * 2654435761u + 97u);
	const int Count = int(Skeleton.size());
	Turn.assign(Count, Spin());
	At.resize(Count);
	Moves.assign(Count, false);
	Roles.assign(Count, Role::Follow);
	Part.assign(Count, -1);
	Limbs.clear();
	Trailers.clear();
	bFresh = true;
	Lead = (Salt >> 7) & 1u ? 1. : -1.;

	switch (Kind)
	{
	case Species::Rootcoil: case Species::Centipede: case Species::Grub: Shape = Plan::Chain; break;
	case Species::Weaver: case Species::Bark: case Species::Queen: case Species::Moss: case Species::Spinner: Shape = Plan::Spider; break;
	case Species::Golem: case Species::Walker: case Species::Stag: case Species::Wendigo: case Species::Reaper:
	case Species::Stormwing: case Species::HornedDemon: Shape = Plan::Upright; break;
	case Species::Dragon: Shape = Plan::Coil; break;
	case Species::Spineback: case Species::Ghoul: case Species::Graveyard: Shape = Plan::Crawler; break;
	case Species::Wraith: Shape = Plan::Glider; break;
	case Species::Toad: Shape = Plan::Toad; break;
	default: Shape = Plan::Beast; break;
	}
	// How slowly it answers: a cat is quick, a golem is a landslide.
	switch (Kind)
	{
	case Species::Golem: case Species::Dragon: Heavy = 1.; break;
	case Species::Stormwing: Heavy = .7; break;
	case Species::HornedDemon: Heavy = .55; break;
	case Species::Stag: Heavy = .8; break;
	case Species::Queen: case Species::Walker: Heavy = .75; break;
	case Species::Croc: case Species::Boar: case Species::Wendigo: Heavy = .65; break;
	case Species::Crawler: case Species::Drake: Heavy = .6; break;
	case Species::Cat: case Species::Moss: case Species::Grub: case Species::Toad: Heavy = .15; break;
	case Species::Wolf: Heavy = .25; break;
	case Species::Wraith: Heavy = .2; break;
	default: Heavy = .4; break;
	}
	// How far it is from moving like a living thing.
	Unruly = Kind >= Species::Spineback && Kind < Species::Reaver ? 1. : Kind == Species::Wendigo ? .75 : 0.;

	for (int I = 0; I < Count; ++I)
	{
		const std::string& N = Skeleton[I].Name;
		if (Skeleton[I].Parent < 0) Roles[I] = Role::Fixed;
		else if (N == "hips" || N == "pelvis" || N == "body") { Roles[I] = Role::Hip; Hips = I; Moves[I] = true; }
		else if (N == "spine") Roles[I] = Role::Spine;
		else if (N == "chest") { Roles[I] = Role::Chest; Breast = I; }
		else if (N == "neck") Roles[I] = Role::Neck;
		else if (N == "head") { Roles[I] = Role::Head; Skull = I; }
		else if (N == "jaw") Roles[I] = Role::Jaw;
		else if (N == "abdomen") Roles[I] = Role::Belly;
		else if (Starts(N, "clavicle")) Roles[I] = Role::Shoulder;
		else if (Starts(N, "finger")) Roles[I] = Role::Finger;
		else if (Starts(N, "wing_upper")) Roles[I] = Role::WingArm;
		else if (Starts(N, "wing_lower")) Roles[I] = Role::WingFore;
		else if (Starts(N, "wing_finger")) Roles[I] = Role::WingTip;
		else if (Starts(N, "fang") || Starts(N, "pincer")) Roles[I] = Role::Fang;
		else if (Starts(N, "palp") || Starts(N, "antenna")) Roles[I] = Role::Feeler;
	}

	if (Shape == Plan::Coil) { BuildCoil(); return; }

	const auto Join = [&](const std::string& U, const std::string& K, const std::string& F, const std::string& C, int Slot, bool Fore, bool Arm, double Beat)
	{
		Limb L;
		L.Upper = Find(U.c_str()); L.Lower = Find(K.c_str()); L.End = F.empty() ? -1 : Find(F.c_str()); L.Coxa = C.empty() ? -1 : Find(C.c_str());
		if (L.Upper < 0 || L.Lower < 0) return;
		const int Which = int(Limbs.size());
		Roles[L.Upper] = Role::Upper; Roles[L.Lower] = Role::Lower;
		Part[L.Upper] = Part[L.Lower] = Which;
		if (L.End >= 0) { Roles[L.End] = Role::End; Part[L.End] = Which; }
		if (L.Coxa >= 0) { Roles[L.Coxa] = Role::Hip8; Part[L.Coxa] = Which; }
		L.Slot = Slot; L.Fore = Fore; L.Arm = Arm; L.Beat = Beat;
		L.Side = Ends(U, "_l") || Starts(U, "fl_") || Starts(U, "bl_") ? -1. : 1.;
		const Vec A = Skeleton[L.Upper].Rest, B = Skeleton[L.Lower].Rest, E = L.End >= 0 ? Skeleton[L.End].Rest : B;
		if (Shape == Plan::Spider) L.Sole = Flat(E - B) * .42 + Vec{ 0., 0., -E.Z };
		else if (L.End < 0) L.Sole = { 14., L.Side * 10., -E.Z };
		else L.Sole = { Arm ? 0. : E.Z * .32, 0., Arm ? 0. : -E.Z };
		L.Home = E + L.Sole;
		L.Length = Size(B - A) + Size(E - B);
		Limbs.push_back(L);
	};
	const std::string Sides[2] = { "_l", "_r" };
	if (Shape == Plan::Spider)
	{
		for (int Row = 0; Row < 4; ++Row) for (int S = 0; S < 2; ++S)
		{
			const std::string R = std::to_string(Row);
			// Two sets of four, each foot a little after the one behind it.
			Join("femur" + R + Sides[S], "tibia" + R + Sides[S], "tarsus" + R + Sides[S], "coxa" + R + Sides[S],
				Row < 2 ? Row * 2 + S : -1, Row == 0, false, ((Row + S) & 1) * .5 + (3 - Row) * .07);
		}
	}
	else if (Shape == Plan::Toad)
	{
		for (int S = 0; S < 2; ++S) Join("arm0" + Sides[S], "arm1" + Sides[S], "", "", S, true, false, 0.);
		for (int S = 0; S < 2; ++S) Join("leg0" + Sides[S], "leg1" + Sides[S], "leg2" + Sides[S], "", 2 + S, false, false, 0.);
	}
	else if (Shape == Plan::Beast)
	{
		const char* Names[4] = { "fl_", "fr_", "bl_", "br_" };
		const double Beats[4] = { .25, .75, 0., .5 };
		for (int I = 0; I < 4; ++I)
		{
			const std::string N = Names[I];
			Join(N + "upper", N + "lower", N + "foot", "", I, I < 2, false, Beats[I]);
		}
	}
	else if (Shape != Plan::Chain)
	{
		const bool Hands = Shape == Plan::Crawler;
		for (int S = 0; S < 2; ++S)
			Join("upperarm" + Sides[S], "lowerarm" + Sides[S], "hand" + Sides[S], "", S, true, !Hands, Hands ? .25 + S * .5 : (1 - S) * .5);
		for (int S = 0; S < 2; ++S)
			Join("thigh" + Sides[S], "calf" + Sides[S], "foot" + Sides[S], "", 2 + S, false, false, S * .5);
	}
	Leg = 0.;
	int Standing = 0;
	for (Limb& L : Limbs)
	{
		if (L.Arm) continue;
		Leg += Skeleton[L.Upper].Rest.Z;
		++Standing;
		// The sculptures are caught in mid-stride. A gait swings about the middle of each pair.
		L.Even = L.Home;
		for (const Limb& O : Limbs)
			if (&O != &L && O.Side != L.Side && O.Slot / 2 == L.Slot / 2 && O.Slot >= 0 && L.Slot >= 0)
				L.Even = { (L.Home.X + O.Home.X) * .5, L.Side * (std::fabs(L.Home.Y) + std::fabs(O.Home.Y)) * .5, 0. };
	}
	Leg = Standing ? std::max(20., Leg / Standing) : 60.;
	Girth = Leg * (Shape == Plan::Beast ? .30 : Shape == Plan::Upright ? .22 : Shape == Plan::Spider ? .45 : .24);

	// Tails, chains and feelers hang behind whatever carries them.
	const auto Hang = [&](int I, int After, double Stiff, double Radius, int Order)
	{
		Trailer T;
		T.Bone = I; T.After = After; T.Stiff = Stiff; T.Radius = Radius; T.Order = Order;
		int Next = -1;
		for (int J = I + 1; J < Count; ++J) if (Skeleton[J].Parent == I) { Next = J; break; }
		T.Rest = Next >= 0 ? Skeleton[Next].Rest - Skeleton[I].Rest : After >= 0 ? Trailers[After].Rest : Vec{ 30., 0., 0. };
		if (Skeleton[I].Name[0] == 't' && Skeleton[I].Name[1] == 'e')
		{
			// The mouth's fingers splay out from its middle.
			const Vec Out_ = Skeleton[I].Rest - Skeleton[Skeleton[I].Parent].Rest;
			T.Rest = { Leg * .72, Out_.Y * 1.6, Out_.Z * 1.6 };
		}
		T.Way = Unit(T.Rest);
		Roles[I] = Role::Trail; Part[I] = int(Trailers.size());
		if (After >= 0 && Kind == Species::Ghoul) Moves[I] = true;
		Trailers.push_back(T);
	};
	for (int I = 0; I < Count; ++I)
	{
		const std::string& N = Skeleton[I].Name;
		const bool Tail = Starts(N, "tail_"), Chained = Starts(N, "chain_");
		if (!Tail && !Chained && !Starts(N, "tentacle_")) continue;
		if (N == "tail_jaw") { Roles[I] = Role::Jaw; continue; }
		const int Up = Skeleton[I].Parent;
		const int After = Up >= 0 && Roles[Up] == Role::Trail ? Part[Up] : -1;
		const int Order = After >= 0 ? Trailers[After].Order + 1 : 0;
		// The hornbeast's tail is a snake that holds itself up. The ghoul's chain is dead iron.
		const double Stiff = Kind == Species::Stag ? 9. : Chained ? 2.1 : Tail ? 6.2 - .32 * std::min(Order, 9) : 7.;
		Hang(I, After, Stiff, Tail ? std::max(3., Girth * (.42 - .035 * Order)) : 4., Order);
	}

	if (Shape == Plan::Chain)
	{
		// The curve runs from the skull to the tip of the tail, whichever way the bones grow.
		std::vector<std::pair<double, int>> Links;
		const char* Stem = Kind == Species::Rootcoil ? "spine_" : "seg_";
		for (int I = 0; I < Count; ++I) if (Starts(Skeleton[I].Name, Stem))
			Links.push_back({ double(std::atoi(Skeleton[I].Name.c_str() + std::string(Stem).size())), I });
		std::sort(Links.begin(), Links.end());
		CurveRest.clear(); Along.clear();
		if (Kind == Species::Rootcoil && Skull >= 0) CurveRest.push_back(Skeleton[Skull].Rest);
		for (const auto& L : Links)
			if (CurveRest.empty() || Size(Skeleton[L.second].Rest - CurveRest.back()) > 1.) CurveRest.push_back(Skeleton[L.second].Rest);
		if (CurveRest.size() < 3) { Skeleton.clear(); return; }
		CurveRest.push_back(CurveRest.back() * 2. - CurveRest[CurveRest.size() - 2]);
		double Sum = 0.;
		for (size_t I = 0; I < CurveRest.size(); ++I) { if (I) Sum += Size(CurveRest[I] - CurveRest[I - 1]); Along.push_back(Sum); }
		Curve = CurveRest;
		BoneAlong.assign(Count, 0.);
		for (const auto& L : Links)
		{
			Roles[L.second] = Role::Link; Moves[L.second] = true;
			double Best = 1e18;
			for (size_t J = 0; J < CurveRest.size(); ++J)
			{
				const double D = Size(CurveRest[J] - Skeleton[L.second].Rest);
				if (D < Best) { Best = D; BoneAlong[L.second] = Along[J]; }
			}
		}
		Extent = std::max(1., Size(Skeleton[Links.front().second].Rest - Skeleton[Links.back().second].Rest));
		if (Skull >= 0) { Roles[Skull] = Role::LinkHead; Moves[Skull] = true; }
		for (int I = 0; I < Count; ++I) if (Starts(Skeleton[I].Name, "leg"))
			Roles[I] = Skeleton[I].Name.find("_0_") != std::string::npos ? Role::LegRoot : Role::LegMid;
		Leg = Kind == Species::Rootcoil ? 60. : Kind == Species::Centipede ? 50. : 25.;
		Girth = Kind == Species::Rootcoil ? 26. : Leg * .5;
	}
	else if (Hips < 0) { Skeleton.clear(); return; }

	// What must not go into the ground, and what gives way when it would.
	Guards.assign(1, Guard());
	Under.assign(Count, -1);
	for (int I = 0; I < Count; ++I)
	{
		if (Shape == Plan::Chain)
		{
			if (Roles[I] != Role::Link && Roles[I] != Role::LinkHead) continue;
			Under[I] = int(Guards.size()); Guards.push_back(Guard()); Guards.back().Pivot = I;
			continue;
		}
		const int Up = Skeleton[I].Parent;
		const Role R = Roles[I];
		Yield How = Yield::Turn;
		if (R == Role::Trail || R == Role::Upper || (R == Role::Lower && Limbs[Part[I]].End >= 0) || R == Role::Hip8) continue;
		if (R == Role::End) How = Limbs[Part[I]].Arm ? (Kind == Species::Reaper ? Yield::Turn : Yield::Lift) : Yield::Lift;
		else if (R == Role::Lower) How = Yield::Lift;
		else if (R == Role::Neck || R == Role::WingArm || (R == Role::Head && Up >= 0 && Under[Up] == 0 && Breast >= 0)) How = Yield::Turn;
		else { Under[I] = Up < 0 ? 0 : Under[Up]; continue; }
		Guard G; G.Pivot = I; G.How = How;
		Under[I] = int(Guards.size()); Guards.push_back(G);
	}
	for (const FleshOf& F : Flesh)
	{
		if (F.Kind != Kind) continue;
		const int I = Find(F.Bone);
		if (I < 0 || Under[I] < 0) continue;
		const double Scale = (Shape == Plan::Chain ? Extent : Skeleton[Hips].Rest.Z) / F.Hip * .1;
		for (int J = F.First; J < F.First + F.Count; ++J)
			Guards[Under[I]].Points.push_back({ I, Vec{ FleshPoints[J][0] * Scale, FleshPoints[J][1] * Scale, FleshPoints[J][2] * Scale } });
	}
}

void Body::Struck(Vec From, double Force)
{
	// Local: which way it is knocked. A heavy body gives less and takes longer to come back.
	const double A = -LastYaw * Degree;
	BlowWay = Unit(Vec{ From.X * std::cos(A) - From.Y * std::sin(A), From.X * std::sin(A) + From.Y * std::cos(A), 0. }, { -1., 0., 0. });
	const bool Braced = LastState == MonsterState::Windup || LastState == MonsterState::Strike;
	const double K = Force * (1.25 - .85 * Heavy) * (Braced ? .5 : 1.);
	const double Twist = (Noise(Age * 7.3, 60) > 0. ? 1. : -1.) * (.5 + .5 * std::fabs(Noise(Age * 5.1, 61)));
	const double Kick[7] = { BlowWay.X * 1.5, BlowWay.Y * 1.5, -.55, -BlowWay.X * 105., Twist * 95., BlowWay.Y * 130., 260. };
	for (int I = 0; I < 7; ++I)
	{
		Knock[I].V += Kick[I] * K * (I < 3 ? Leg : 1.);
		// The frames the blow stands still for must already show it.
		Knock[I].X += Kick[I] * K * (I < 3 ? Leg : 1.) * .035;
	}
	if (Force > .5) Stagger = BlowWay * (Leg * .34 * K);
	FallSide = std::fabs(BlowWay.Y) > .25 ? (BlowWay.Y > 0. ? 1. : -1.) : Twist > 0. ? 1. : -1.;
}

// ---------------------------------------------------------------- Attacks

/**
 * Each attack is three poses: drawn back, the instant of contact, and where the weight carries it.
 * Contact is always the first active tick, so the fangs arrive when the damage does.
 */
Body::Strike Body::Choose(const Moment& Now) const
{
	Strike S;
	const bool First = Now.Attack == 0;
	Pose &A = S.Draw, &C = S.Hit, &F = S.Through;
	const auto Rake = [&](double Rage)
	{
		A = Key({ {HX,-.14},{HY,-.05},{HZ,-.07},{HP,9*Rage},{CP,8*Rage},{CW,15},{CR,-6},{NP,3},{NW,-10},{EP,-10},{ER,8},{JAW,13},{CLAW,1},{TAILW,14} });
		Put(A, FR, -.10, .28, .62 * Rage, -48);
		C = Key({ {HX,.20},{HZ,-.05},{HP,2},{CP,-3},{CW,-17},{CR,9},{NP,-4},{NW,10},{EP,2},{ER,-9},{JAW,30},{TAILW,-16} });
		Put(C, FR, .72, -.16, .34, 16);
		F = Key({ {HX,.16},{HZ,-.10},{HP,-2},{CP,-9},{CW,-27},{CR,12},{NP,-6},{NW,17},{EP,-4},{JAW,12},{TAILW,-20} });
		Put(F, FR, .34, -.52, .05, -8);
	};
	const auto Pounce = [&](double Height)
	{
		S.Release = LeapTicks + 2; S.Leap = Height; S.Shake = 1.;
		A = Key({ {HX,-.24},{HZ,-.34},{HP,-3},{CP,-7},{NP,9},{EP,8},{JAW,10},{TAILP,16},{CLAW,1} });
		C = Key({ {HX,.12},{HZ,.02},{HP,9},{CP,9},{NP,-13},{EP,14},{JAW,38},{TAILP,-10},{CLAW,1} });
		Put(C, FL, .62, .16, .42, 24); Put(C, FR, .66, .14, .50, 28);
		Put(C, BL, -.52, .02, .26, -34); Put(C, BR, -.46, .02, .22, -30);
		F = Key({ {HX,.04},{HZ,-.24},{HP,-2},{CP,-5},{NP,-11},{EP,-4},{JAW,6},{TAILP,12} });
	};
	const auto Charge = [&]
	{
		S.Release = LeapTicks + 2; S.Rush = true; S.Paw = 1.; S.Quake = .45;
		A = Key({ {HX,-.24},{HZ,-.14},{HP,-3},{CP,-9},{NP,-24},{EP,-7},{JAW,8},{TAILP,14} });
		C = Key({ {HX,.20},{HZ,-.08},{HP,-3},{CP,-6},{NP,-20},{EP,-4},{JAW,16},{TAILP,-8} });
		F = Key({ {HX,.10},{HP,7},{CP,13},{NP,25},{NR,-12},{EP,12},{JAW,26} });
	};

	switch (Kind)
	{
	case Species::Boar:
		if (First)
		{
			// Drops a tusk to the ground, then rips it upward.
			A = Key({ {HX,-.16},{HP,-3},{CP,-9},{CW,7},{NP,-21},{NW,13},{NR,24},{EP,-9},{JAW,6} });
			C = Key({ {HX,.30},{HP,3},{CP,9},{CW,-8},{NP,20},{NW,-9},{NR,-16},{EP,10},{JAW,18} });
			F = Key({ {HX,.22},{HP,8},{CP,14},{CW,-14},{NP,25},{NW,-19},{NR,-26},{EP,10},{JAW,8} });
			S.Paw = .7; S.Quake = .15;
		}
		else Charge();
		break;
	case Species::Wolf: if (First) Rake(1.); else Pounce(.62); break;
	case Species::Cat: if (First) Rake(1.25); else Pounce(.78); break;
	case Species::Drake:
		if (First)
		{
			A = Key({ {HX,-.18},{HZ,-.06},{HP,20},{CP,9},{NP,8},{EP,-18},{JAW,16},{WING,1.15},{CLAW,1},{TAILP,-10} });
			Put(A, FL, .12, .12, .40, -34); Put(A, FR, .12, .12, .46, -30);
			C = Key({ {HX,.16},{HP,4},{CP,-5},{NP,-12},{EP,4},{JAW,40},{WING,-.85},{TAILP,12} });
			F = Key({ {HX,.12},{HP,-3},{CP,-9},{NP,-14},{JAW,24},{WING,-1.05} });
			S.Release = 9.; S.Quake = .3;
		}
		else
		{
			Pounce(1.05);
			A[WING] = 1.1; C[WING] = .35; F[WING] = .9; S.Quake = .35;
		}
		break;
	case Species::Croc: case Species::Crawler:
		if (First)
		{
			A = Key({ {HX,-.18},{HW,7},{CW,13},{CP,3},{NW,19},{NR,14},{EW,12},{JAW,24},{TAILW,-24},{CLAW,1} });
			C = Key({ {HX,.42},{HW,-3},{CW,-6},{CP,4},{NW,-8},{NR,-6},{EW,-9},{JAW,40},{TAILW,20},{CLAW,-.4} });
			F = Key({ {HX,.30},{CW,-13},{NW,-22},{NR,-18},{EW,-10},{JAW,-5},{TAILW,28},{CLAW,-1} });
		}
		else
		{
			S.Release = LeapTicks; S.Leap = .13; S.Rush = true;
			A = Key({ {HX,-.40},{HZ,-.20},{HP,3},{CP,9},{NP,9},{EP,5},{JAW,36},{TAILP,8},{TAILW,22},{CLAW,1} });
			C = Key({ {HX,.40},{HP,5},{CP,9},{NP,2},{EP,4},{JAW,46},{TAILP,-9},{CLAW,.2} });
			F = Key({ {HX,.26},{HZ,-.10},{CP,-3},{NP,-9},{JAW,-6},{CLAW,-1} });
		}
		S.Shake = 1.4;
		break;
	case Species::Golem: case Species::Walker:
		if (First)
		{
			A = Key({ {HX,-.10},{HY,.05},{HZ,-.02},{HP,5},{HW,13},{CP,11},{CW,27},{CR,-8},{NW,-22},{EW,-14},{EP,-8},{JAW,12},{CLAW,-1} });
			Put(A, FR, -.12, .12, 1.50); Put(A, FL, .34, .08, .34);
			C = Key({ {HX,.17},{HZ,-.15},{HP,-9},{HW,-8},{CP,-20},{CW,-22},{CR,8},{NW,14},{EP,12},{JAW,26},{CLAW,-1} });
			Put(C, FR, .74, -.30, .10); Put(C, FL, -.20, .14, .16);
			F = Key({ {HX,.17},{HZ,-.22},{HP,-11},{HW,-11},{CP,-26},{CW,-29},{CR,12},{NW,18},{EP,16},{JAW,16},{CLAW,-1} });
			Put(F, FR, .58, -.42, -.12); Put(F, FL, -.26, .18, .20);
			S.Release = 9.; S.Quake = .7;
		}
		else
		{
			A = Key({ {HX,-.06},{HZ,.03},{HP,8},{CP,21},{NP,10},{EP,-20},{JAW,28},{CLAW,-1} });
			Put(A, FL, -.10, -.20, 1.62); Put(A, FR, -.10, -.20, 1.62);
			C = Key({ {HX,.14},{HZ,-.34},{HP,-20},{CP,-31},{NP,10},{EP,16},{JAW,30},{CLAW,-1} });
			Put(C, FL, .70, -.22, -.02); Put(C, FR, .70, -.22, -.02);
			F = Key({ {HX,.14},{HZ,-.40},{HP,-23},{CP,-36},{NP,14},{EP,18},{JAW,18},{CLAW,-1} });
			Put(F, FL, .62, -.16, -.10); Put(F, FR, .62, -.16, -.10);
			S.Release = 10.; S.Quake = 1.;
		}
		break;
	case Species::Stag: case Species::Wendigo:
		if (First)
		{
			A = Key({ {HX,-.10},{HZ,-.10},{HW,17},{CP,5},{CW,36},{CR,-8},{NW,-24},{EW,-18},{ER,14},{JAW,16},{CLAW,1} });
			Put(A, FR, -.40, .42, .84); Put(A, FL, .42, .10, .42);
			C = Key({ {HX,.22},{HZ,-.10},{HW,-9},{CP,-13},{CW,-26},{CR,8},{NW,14},{EW,8},{JAW,36},{CLAW,1} });
			Put(C, FR, .84, -.08, .58); Put(C, FL, -.18, .28, .26);
			F = Key({ {HX,.22},{HZ,-.15},{HW,-15},{CP,-18},{CW,-45},{CR,12},{NW,24},{EW,14},{JAW,20},{CLAW,.4} });
			Put(F, FR, .34, -.78, .14); Put(F, FL, -.30, .36, .32);
			S.Release = 8.;
		}
		else
		{
			S.Release = LeapTicks + 2; S.Rush = true; S.Quake = .4;
			A = Key({ {HX,-.24},{HZ,-.20},{HP,-7},{CP,-13},{NP,-10},{EP,-16},{ER,12},{JAW,12},{CLAW,1} });
			Put(A, FL, -.30, .34, .22); Put(A, FR, -.30, .34, .22);
			C = Key({ {HX,.26},{HZ,-.13},{HP,-17},{CP,-20},{NP,-12},{EP,-20},{JAW,30},{CLAW,1} });
			Put(C, FL, .20, .44, .42); Put(C, FR, .26, .44, .46);
			F = Key({ {HX,.12},{HZ,-.04},{HP,-3},{CP,8},{NP,18},{EP,16},{ER,-14},{JAW,34},{CLAW,1} });
			Put(F, FL, .10, .62, .52); Put(F, FR, .10, .62, .46);
		}
		break;
	case Species::Stormwing: case Species::HornedDemon:
	{
		const bool Winged = Kind == Species::Stormwing;
		const int Which = Now.Attack;
		if (Which < 2)
		{
			// Hauled back past the shoulder, then ripped down and across.
			A = Key({ {HX,-.14},{HZ,-.11},{HP,5},{HW,18},{CP,9},{CW,34},{CR,-10},{NP,4},{NW,-24},{EW,-16},{ER,12},{JAW,18},{WING,.95},{CLAW,1} });
			Put(A, FR, -.42, .46, .98, -30); Put(A, FL, .44, .14, .46, 10);
			C = Key({ {HX,.24},{HZ,-.10},{HP,-3},{HW,-10},{CP,-11},{CW,-24},{CR,9},{NP,-4},{NW,15},{EW,8},{JAW,36},{WING,-.35},{CLAW,1} });
			Put(C, FR, .84, -.02, .56, 14); Put(C, FL, -.24, .34, .34);
			F = Key({ {HX,.24},{HZ,-.16},{HP,-5},{HW,-17},{CP,-17},{CW,-46},{CR,13},{NW,25},{EW,14},{JAW,20},{WING,-.5},{CLAW,.5} });
			Put(F, FR, .30, -.72, .16, -6); Put(F, FL, -.34, .42, .38);
			S.Release = 7.; S.Quake = .12;
		}
		else if (Winged && Which == 2)
		{
			// Both wings thrown high and wide, then beaten down and forward at the hero.
			A = Key({ {HX,-.16},{HZ,.03},{HP,12},{CP,18},{NP,8},{EP,-14},{JAW,16},{WING,1.35},{CLAW,1},{TAILP,-8} });
			Put(A, FL, -.34, .50, .70, -20); Put(A, FR, -.34, .50, .70, -20);
			C = Key({ {HX,.16},{HZ,-.14},{HP,-10},{CP,-16},{NP,4},{EP,14},{JAW,44},{WING,-1.05},{CLAW,1},{TAILP,12} });
			Put(C, FL, .30, .52, .36, 12); Put(C, FR, .30, .52, .36, 12);
			F = C; F[WING] = -1.25; F[CP] = -20.; F[JAW] = 26.;
			S.Release = 9.; S.Quake = .55;
		}
		else if (Winged && (Which == 3 || Which == 5))
		{
			// Gathers the storm in one claw and throws it.
			A = Key({ {HX,-.10},{HZ,-.06},{HP,4},{HW,20},{CP,8},{CW,32},{NW,-26},{EW,-18},{EP,-5},{JAW,14},{WING,.8},{CLAW,-1} });
			Put(A, FR, -.24, .40, .74, 60); Put(A, FL, .58, .12, .58, 30);
			C = Key({ {HX,.16},{HZ,-.07},{HP,-3},{HW,-12},{CP,-7},{CW,-24},{NW,16},{EW,10},{EP,4},{JAW,40},{WING,.25},{CLAW,1} });
			Put(C, FR, .96, .04, .78, 62); Put(C, FL, -.16, .34, .42);
			F = C; F[JAW] = 28.; F[CW] = -18.;
			S.Release = 6.; S.Shake = .7;
		}
		else if (Winged)
		{
			// Falling talons: a beat of the wings lifts it over the ground between them.
			S.Release = LeapTicks + 2; S.Leap = 1.05; S.Quake = .9;
			A = Key({ {HX,-.18},{HZ,-.34},{HP,-7},{CP,-9},{NP,10},{EP,8},{JAW,16},{WING,1.35},{CLAW,1} });
			Put(A, FL, -.34, .36, .36); Put(A, FR, -.34, .36, .36);
			C = Key({ {HX,.08},{HZ,.06},{HP,10},{CP,-10},{NP,-8},{EP,6},{JAW,46},{WING,.9},{CLAW,1} });
			Put(C, FL, .62, .30, .86, 20); Put(C, FR, .62, .30, .86, 20); Put(C, BL, .42, .06, .42, 30); Put(C, BR, .34, .06, .34, 30);
			F = Key({ {HX,.06},{HZ,-.40},{HP,-12},{CP,-22},{NP,10},{EP,14},{JAW,30},{WING,-.7},{CLAW,1} });
			Put(F, FL, .52, .20, .06); Put(F, FR, .52, .20, .06);
		}
		else if (Which == 2)
		{
			// Two fists over the head, then the ground.
			A = Key({ {HX,-.08},{HZ,.03},{HP,9},{CP,22},{NP,8},{EP,-18},{JAW,30},{CLAW,-1} });
			Put(A, FL, -.06, -.16, 1.52); Put(A, FR, -.06, -.16, 1.52);
			C = Key({ {HX,.18},{HZ,-.24},{HP,-18},{CP,-30},{NP,12},{EP,17},{JAW,38},{CLAW,-1} });
			Put(C, FL, .74, -.20, .50); Put(C, FR, .74, -.20, .50);
			F = Key({ {HX,.18},{HZ,-.30},{HP,-22},{CP,-35},{NP,15},{EP,18},{JAW,20},{CLAW,-1} });
			Put(F, FL, .66, -.16, .80); Put(F, FR, .66, -.16, .80);
			S.Release = 10.; S.Quake = 1.;
		}
		else if (Which == 3)
		{
			S.Release = LeapTicks + 2; S.Rush = true; S.Quake = .7;
			A = Key({ {HX,-.24},{HZ,-.22},{HP,-9},{CP,-16},{NP,-12},{EP,-18},{JAW,14},{CLAW,1},{TAILP,14} });
			Put(A, FL, -.34, .36, .26); Put(A, FR, .30, .20, .04);
			C = Key({ {HX,.28},{HZ,-.14},{HP,-19},{CP,-22},{NP,-14},{EP,-24},{JAW,34},{CLAW,1},{TAILP,-10} });
			Put(C, FL, -.12, .52, .40); Put(C, FR, -.12, .52, .40);
			F = Key({ {HX,.16},{HZ,-.03},{HP,3},{CP,14},{NP,24},{EP,20},{ER,-12},{JAW,44},{CLAW,1} });
			Put(F, FL, .16, .66, .62); Put(F, FR, .16, .66, .58);
		}
		else
		{
			A = Key({ {HX,-.16},{HP,7},{CP,12},{CW,10},{NP,14},{NW,-8},{EP,-12},{ER,16},{JAW,50},{CLAW,1} });
			Put(A, FL, .46, .32, .66, -10); Put(A, FR, .46, .32, .66, -10);
			C = Key({ {HX,.36},{HZ,-.14},{HP,-10},{CP,-18},{NP,-14},{EP,6},{ER,-8},{JAW,54},{CLAW,-1} });
			Put(C, FL, .62, -.02, .46, 10); Put(C, FR, .62, -.02, .46, 10);
			F = Key({ {HX,.26},{HZ,-.16},{HP,-9},{CP,-16},{CW,-14},{NP,-10},{NW,-20},{JAW,-4},{CLAW,-1} });
			Put(F, FL, .50, -.06, .36); Put(F, FR, .50, -.06, .36);
			S.Release = 6.; S.Shake = 1.7;
		}
		break;
	}
	case Species::Reaper:
		if (First)
		{
			A = Key({ {HX,-.10},{HZ,-.05},{HW,20},{CP,6},{CW,38},{CR,-8},{NW,-30},{EW,-22},{ER,10},{JAW,14} });
			Put(A, FR, -.34, .46, .66, 30); Put(A, FL, .52, -.10, .40);
			C = Key({ {HX,.22},{HZ,-.08},{HW,-6},{CP,-10},{CW,-14},{CR,6},{NW,8},{EW,6},{JAW,26} });
			Put(C, FR, .74, .22, .44, 6); Put(C, FL, .10, .30, .30);
			F = Key({ {HX,.20},{HZ,-.12},{HW,-18},{CP,-14},{CW,-52},{CR,12},{NW,34},{EW,18},{JAW,14} });
			Put(F, FR, .36, -.72, .20, -14); Put(F, FL, -.30, .42, .24);
			S.Release = 8.;
		}
		else
		{
			S.Release = LeapTicks; S.Leap = .10; S.Rush = true;
			A = Key({ {HX,-.18},{HZ,-.18},{HW,28},{CP,-6},{CW,50},{CR,8},{NW,-40},{EW,-26},{ER,-14},{JAW,20} });
			Put(A, FR, -.52, .52, .36, 20); Put(A, FL, .60, -.24, .30);
			C = Key({ {HX,.24},{HZ,-.17},{HW,-8},{CP,-16},{CW,-12},{CR,-6},{NW,10},{EW,4},{JAW,34} });
			Put(C, FR, .80, .26, .22, 0); Put(C, FL, -.05, .40, .36);
			F = Key({ {HX,.16},{HZ,-.20},{HW,-34},{CP,-14},{CW,-66},{CR,-10},{NW,44},{EW,26},{JAW,18} });
			Put(F, FR, .10, -.86, .34, -26); Put(F, FL, -.42, .50, .30);
		}
		break;
	case Species::Spineback:
		if (First) { Rake(1.4); S.Release = 5.; } else { Pounce(.46); S.Shake = 1.8; }
		break;
	case Species::Ghoul:
		if (First)
		{
			// Hauls the chain up off the ground and cracks it over the shoulder.
			A = Key({ {HX,-.10},{HP,17},{CP,20},{CW,30},{CR,-10},{NW,-20},{EP,-26},{EW,-10},{JAW,20} });
			Put(A, FR, -.42, .34, 1.34, 40);
			C = Key({ {HX,.24},{HP,3},{CP,-5},{CW,-20},{CR,8},{NW,10},{EP,2},{JAW,34} });
			Put(C, FR, .92, -.10, .52, 10);
			F = Key({ {HX,.22},{HZ,-.10},{HP,-3},{CP,-12},{CW,-30},{CR,10},{NW,16},{JAW,14} });
			Put(F, FR, .60, -.40, .08, -10);
			S.Release = 8.; S.Quake = .2;
		}
		else { Charge(); S.Paw = 0.; A[ER] = 22.; }
		break;
	case Species::Graveyard:
		if (First)
		{
			// Reaches out slowly, almost gently, then snatches.
			A = Key({ {HX,-.06},{HP,5},{CP,8},{CW,-9},{NW,6},{EP,-6},{ER,26},{JAW,10},{CLAW,1} });
			Put(A, FR, .34, .14, .58, 20);
			C = Key({ {HX,.30},{HP,3},{CP,3},{CW,-20},{NW,12},{ER,-10},{JAW,34},{CLAW,-1} });
			Put(C, FR, .94, -.06, .46, 6);
			F = Key({ {HX,-.10},{HP,1},{CP,-3},{CW,14},{NW,-6},{NP,-8},{JAW,8},{CLAW,-1} });
			Put(F, FR, .24, -.18, .22, -14);
			S.Release = 5.;
		}
		else
		{
			A = Key({ {HX,-.20},{HP,8},{CP,15},{NP,14},{EP,-10},{ER,-16},{JAW,40} });
			C = Key({ {HX,.42},{HP,2},{CP,-2},{NP,-6},{EP,6},{JAW,46} });
			F = Key({ {HX,.34},{HZ,-.08},{CP,-8},{NP,-12},{JAW,-6} });
			S.Release = 6.; S.Shake = 1.8;
		}
		break;
	case Species::Wraith:
		if (First)
		{
			A = Key({ {HX,-.16},{HZ,.05},{HP,5},{CP,8},{CW,10},{NW,-6},{ER,24},{JAW,14},{CLAW,1} });
			Put(A, FR, .22, .16, .74); Put(A, FL, -.10, .22, .24);
			C = Key({ {HX,.42},{HZ,-.04},{HP,-14},{CP,-16},{CW,-16},{EP,14},{JAW,40},{CLAW,1} });
			Put(C, FR, .92, -.06, .66); Put(C, FL, .56, .12, .54);
			F = Key({ {HX,.26},{HP,-6},{CP,-10},{CW,-20},{JAW,22},{CLAW,-1} });
			Put(F, FR, .46, -.30, .30); Put(F, FL, .30, .10, .30);
			S.Release = 6.;
		}
		else
		{
			A = Key({ {HX,-.12},{HZ,.14},{HP,7},{CP,14},{EP,-22},{JAW,8},{CLAW,-1} });
			Put(A, FL, .10, -.36, .50); Put(A, FR, .10, -.36, .50);
			C = Key({ {HX,.16},{HZ,.06},{HP,-7},{CP,-15},{EP,14},{JAW,44},{CLAW,1} });
			Put(C, FL, .84, .20, .62); Put(C, FR, .84, .20, .62);
			F = C; F[JAW] = 26.;
			S.Release = 6.;
		}
		break;
	case Species::Toad:
		if (First)
		{
			A = Key({ {HX,-.40},{HZ,-.20},{HP,-6},{EP,-8},{JAW,6} });
			C = Key({ {HX,1.10},{HZ,.36},{HP,8},{EP,12},{JAW,34} });
			F = Key({ {HX,.5},{HZ,-.1},{HP,-5},{JAW,-2} });
		}
		else
		{
			S.Release = LeapTicks + 2; S.Leap = 2.4; S.Quake = .15;
			A = Key({ {HX,-.45},{HZ,-.42},{HP,9},{EP,12} });
			C = Key({ {HZ,.10},{HP,13},{EP,8},{JAW,36} });
			Put(C, FL, .5, .4, .9); Put(C, FR, .5, .4, .9); Put(C, BL, -1.5, .1, .4); Put(C, BR, -1.5, .1, .4);
			F = Key({ {HZ,-.30},{HP,-9},{JAW,0} });
		}
		break;
	case Species::Weaver: case Species::Bark: case Species::Queen: case Species::Moss: case Species::Spinner:
		if (First)
		{
			// The threat display: front legs high, fangs unfolded, dead still.
			A = Key({ {HX,-.18},{HZ,.10},{HP,17},{FANG,1},{ABDOMEN,-12} });
			Put(A, FL, .04, .06, 1.22, 0); Put(A, FR, .10, .02, 1.34, 0);
			C = Key({ {HX,.62},{HZ,-.12},{HP,-7},{FANG,-.9},{ABDOMEN,9} });
			Put(C, FL, .46, -.18, .30, 0); Put(C, FR, .50, -.20, .24, 0);
			F = Key({ {HX,.46},{HZ,-.22},{HP,-11},{FANG,-1.},{ABDOMEN,12} });
			Put(F, FL, .30, -.24, .05, 0); Put(F, FR, .32, -.26, .02, 0);
		}
		else if (Now.Attack == 1)
		{
			A = Key({ {HX,-.10},{HZ,.30},{HP,10},{ABDOMEN,-46},{FANG,.4} });
			C = Key({ {HX,.05},{HZ,.36},{HP,17},{ABDOMEN,-82},{FANG,1} });
			F = Key({ {HZ,.24},{HP,12},{ABDOMEN,-66},{FANG,.5} });
		}
		else
		{
			S.Release = LeapTicks + 2; S.Leap = 1.25; S.Quake = .3 * Heavy;
			A = Key({ {HX,-.22},{HZ,-.52},{HP,7},{FANG,.7},{ABDOMEN,8} });
			C = Key({ {HX,.10},{HZ,.10},{HP,13},{FANG,1.},{ABDOMEN,-22} });
			Put(C, FL, .40, -.05, .95, 0); Put(C, FR, .40, -.05, .95, 0); Put(C, BL, .22, .05, .55, 0); Put(C, BR, .22, .05, .55, 0);
			F = Key({ {HZ,-.42},{HP,-9},{FANG,-1.},{ABDOMEN,12} });
		}
		break;
	default: break;
	}
	// The ghoul's chain hangs from its left wrist, the reaper's scythe from its right.
	const double Side = Kind == Species::Ghoul ? -1. : Kind == Species::Reaper ? 1. : Lead;
	if (Side < 0.) { A = Mirror(A); C = Mirror(C); F = Mirror(F); }
	return S;
}

// ---------------------------------------------------------------- Dying

void Body::Fallen(const Moment& Now, Pose& P)
{
	const double T = Now.Frame / 60.;
	const double Slow = .8 + .55 * Heavy;
	const double Buckle = Smooth(0., .30 * Slow, T);
	const auto Drop = [&](double From, double To) { const double U = Clip((T / Slow - From) / (To - From), 0., 1.); return U * U; };
	// One hard bounce as the weight meets the ground, then nothing holds it up.
	const auto Bounce = [&](double Land) { const double U = T / Slow - Land; return U <= 0. ? 0. : std::exp(-U * 9.) * std::sin(U * 22.); };
	const double Hip = Skeleton[Hips].Rest.Z;
	const double Lie = -(Hip - Girth) / Leg;
	// The nerves go on for a while. Not every time, and never for long.
	const double Nerve = std::pow(std::max(0., Noise(T * 3.1, 41)), 2.) * Smooth(1., 1.4, T) * (1. - Smooth(2.6, 4.2, T));
	const double Jerk = Nerve * std::sin(T * 47.);

	switch (Shape)
	{
	case Plan::Beast: case Plan::Crawler: case Plan::Toad:
	{
		const double Over = Drop(.20, .66);
		const double S = FallSide;
		const bool Belly = Shape == Plan::Toad || Kind == Species::Croc || Kind == Species::Crawler || Kind == Species::Drake;
		const double Roll = Belly ? 9. : Shape == Plan::Crawler ? 62. : 84.;
		P = Pose();
		P[HP] = -15. * Buckle * (1. - Over) + 2. * Over;
		P[HX] = .16 * Buckle;
		P[HZ] = Mix(-.30 * Buckle, Lie, Over) + .10 * std::fabs(Bounce(.66));
		P[HR] = S * (Roll * Over + 9. * Bounce(.66));
		P[HW] = S * 13. * Over;
		P[CP] = -9. * Buckle * (1. - Over); P[CR] = S * (5. * Over); P[CW] = -S * 9. * Over;
		P[NP] = 19. * Buckle * (1. - Over) - (Belly ? 7. : 4.) * Over;
		P[NW] = S * 12. * Over; P[EP] = -12. * Over + 8. * Jerk; P[EW] = S * 9. * Over;
		P[JAW] = 18. * Buckle + 6. * Jerk; P[WING] = -1.7 * Over; P[CLAW] = -.6 * Over;
		for (int L = 0; L < 4; ++L)
		{
			P[dbmotion::At(L, LFREE)] = Smooth(.18, .5, T / Slow);
			P[dbmotion::At(L, LX)] = (L < 2 ? .20 : -.12) * Over + .10 * Jerk * (L & 1 ? 1. : -.6);
			P[dbmotion::At(L, LY)] = Belly ? .34 * Over : -.05 * Over;
			P[dbmotion::At(L, LZ)] = (Belly ? .42 : .20) * Over + .09 * Jerk;
			P[dbmotion::At(L, LPITCH)] = -26. * Over;
		}
		break;
	}
	case Plan::Upright: case Plan::Glider:
	{
		const bool Back = BlowWay.X < .3 && Heavy < .72 && ((Salt >> 11) % 3u) != 0u;
		P = Pose();
		if (Shape == Plan::Glider)
		{
			// The dead air goes out of it. The robe folds up where it stood.
			const double Sag = Smooth(.10, 1.25, T);
			P[HZ] = -.86 * Sag * Sag; P[HP] = 14. * Buckle * (1. - Sag) - 24. * Sag; P[CP] = 22. * Buckle * (1. - Sag) - 52. * Sag;
			P[NP] = 18. * Buckle * (1. - Sag) - 26. * Sag; P[EP] = -20. * Sag; P[ER] = 24. * FallSide * Sag; P[JAW] = 44. * Buckle * (1. - .5 * Sag);
			Put(P, FL, .30 * Buckle, .55 * Buckle - .3 * Sag, .9 * Buckle * (1. - Sag)); Put(P, FR, .30 * Buckle, .55 * Buckle - .3 * Sag, .9 * Buckle * (1. - Sag));
		}
		else if (Back)
		{
			const double Over = Drop(.12, .74);
			P[HP] = 82. * Over + 5. * Bounce(.74); P[HX] = -.30 * Over; P[HZ] = Mix(-.10 * Buckle, Lie, Over) + .07 * std::fabs(Bounce(.74));
			P[CP] = 16. * Buckle * (1. - Over); P[NP] = -20. * Buckle * (1. - Over) + 22. * Over; P[EP] = 14. * Over; P[EW] = 32. * FallSide * Over;
			P[HR] = 7. * FallSide * Over; P[JAW] = 24. * Buckle + 7. * Jerk; P[CLAW] = -.7 * Over;
			Put(P, FL, .44 * Buckle - .34 * Over, .62 * Buckle, .62 * Buckle - .28 * Over + .08 * Jerk);
			Put(P, FR, .36 * Buckle - .30 * Over, .74 * Buckle, .54 * Buckle - .06 * Over - .06 * Jerk);
			for (int L = BL; L <= BR; ++L)
			{
				P[dbmotion::At(L, LFREE)] = Smooth(.22, .55, T / Slow);
				P[dbmotion::At(L, LX)] = .14 * Over * (L == BL ? 1. : .2) + .07 * Jerk; P[dbmotion::At(L, LZ)] = (L == BL ? .30 : .08) * Over;
				P[dbmotion::At(L, LY)] = .14 * Over; P[dbmotion::At(L, LPITCH)] = -24. * Over;
			}
		}
		else
		{
			// To its knees first. Then a moment when it might still get up. Then face down.
			const double Knees = Drop(0., .40), Over = Drop(.62, 1.08);
			P[HZ] = Mix(-.47 * Knees, Lie, Over) + .035 * std::fabs(Bounce(.40)) + .05 * std::fabs(Bounce(1.08));
			P[HX] = Mix(.12 * Knees, .42, Over); P[HP] = Mix(-5. * Knees, -80., Over) - 4. * Bounce(1.08);
			P[CP] = Mix(-21. * Knees, 3., Over) + 5. * Bounce(.40); P[CW] = 9. * FallSide * Knees;
			P[NP] = Mix(-21. * Knees, 13., Over); P[EP] = Mix(-13. * Knees, 16., Over); P[EW] = 42. * FallSide * Over; P[HR] = 8. * FallSide * Over;
			P[JAW] = 20. * Buckle + 6. * Jerk; P[CLAW] = -.7 * Over;
			Put(P, FL, .10 * Knees + .10 * Over, .12 * Knees + .30 * Over, .05 * Knees + .66 * Over + .06 * Jerk);
			Put(P, FR, .06 * Knees - .02 * Over, .12 * Knees + .36 * Over, .02 * Knees + .18 * Over);
			for (int L = BL; L <= BR; ++L)
			{
				P[dbmotion::At(L, LFREE)] = Smooth(.66, 1.0, T / Slow);
				P[dbmotion::At(L, LX)] = -.06 * Over + .05 * Jerk; P[dbmotion::At(L, LY)] = .10 * Over; P[dbmotion::At(L, LZ)] = .06 * Over; P[dbmotion::At(L, LPITCH)] = -46. * Over;
			}
		}
		break;
	}
	case Plan::Spider:
	{
		// Real spiders die folding up: nothing holds the legs open any more.
		const double Flip = Drop(.10, .62), Curl = Smooth(.22, 1.5, T);
		const bool Turns = Heavy < .7;
		P = Pose();
		P[HZ] = Turns ? 1.05 * std::sin(Pi * Clip(T / Slow / .62, 0., 1.)) + Mix(0., -(Hip - Girth * 1.05) / Leg, Flip) + .10 * std::fabs(Bounce(.62))
			: Mix(0., -(Hip - Girth * .8) / Leg, Flip) + .10 * std::fabs(Bounce(.62));
		P[HR] = FallSide * (Turns ? 172. * Flip + 10. * Bounce(.62) : 14. * Flip);
		P[HP] = -9. * Buckle * (1. - Flip); P[HX] = -.12 * Flip;
		P[CURL] = .96 * Curl + .10 * std::fabs(Jerk); P[FANG] = .8 * Buckle * (1. - Curl) + .6 * Jerk; P[ABDOMEN] = 12. * Buckle - 18. * Curl;
		for (int L = 0; L < 4; ++L) P[dbmotion::At(L, LFREE)] = Smooth(.06, .3, T);
		break;
	}
	default: break;
	}
}

// ---------------------------------------------------------------- Choosing the pose

Pose Body::Aim(const Moment& Now, double Dt)
{
	Pose P;
	const bool Undead = Kind >= Species::Spineback && Kind < Species::Reaver;
	const bool Fight = Now.State == MonsterState::Engage;
	const double Rate = Kind == Species::Golem ? .9 : Heavy > .6 ? 1.5 : 2.2;
	// Fear is stillness: Menace asks it to stop breathing while it watches.
	const double Tired = Now.State == MonsterState::Broken ? 2.6 : Fight || Now.State == MonsterState::Recover ? 1.6 : 1.;
	Breath += Dt * Rate * Tired * (1. - .94 * Now.Watch);
	const double In = std::sin(Breath) * (Undead ? .55 : 1.) * (Tired > 2. ? 1.9 : 1.);
	const double Still = 1. - Going;
	P[HZ] += .008 * In; P[CP] += 1.3 * In; P[NP] -= .9 * In; P[JAW] += 2.2 + 1.6 * In;
	P[HY] += .035 * Noise(Age * .35, 1) * Still * (1. - Now.Watch);
	P[HR] += 1.6 * Noise(Age * .35, 1) * Still * (1. - Now.Watch);
	P[WING] += .05 * In + .10 * Noise(Age * .6, 2);
	P[FANG] += .25 * Noise(Age * 2.7, 3); P[ABDOMEN] += 2.5 * In;

	const Vec To = Flat(Now.Hero - Now.Place);
	const double Bearing = Size(To) > 1. ? Wrap(std::atan2(To.Y, To.X) / Degree - Now.Yaw) : 0.;
	double Look = 0., Locked = 0.;
	const double Walkish = Going * (1. - Running), Quick = Going * Running;

	// The gait's own rise, fall and roll.
	const double Turn_ = Phase * 2. * Pi;
	if (Shape == Plan::Beast || Shape == Plan::Crawler)
	{
		P[HZ] += Walkish * (.018 * std::sin(2. * Turn_ + .6) - .03) + Quick * (.075 * std::sin(Turn_ + 1.0) - .06);
		P[HP] += Quick * 6.5 * std::sin(Turn_ + 2.3); P[CP] -= Quick * 8.5 * std::sin(Turn_ + 1.9);
		P[HR] += Walkish * 2.8 * std::sin(Turn_ - .5); P[HW] += Walkish * 4.2 * std::sin(Turn_ + .4); P[CW] -= Walkish * 7. * std::sin(Turn_ + .4);
		P[NP] += Walkish * 2.2 * std::sin(2. * Turn_ + 1.5) + Quick * 7. * std::sin(Turn_ + 2.7) - Quick * 6.;
		P[TAILP] -= Quick * 16.; P[TAILW] += Walkish * 7. * std::sin(Turn_);
		if (Shape == Plan::Crawler)
		{
			// One leg has gone bad. It falls onto that side with every stride.
			const double Fall = std::pow(std::max(0., std::sin(Turn_)), 3.);
			P[HZ] -= Going * .075 * Fall; P[HR] += Lead * Going * 7. * Fall; P[CP] += Going * 6. * Fall; P[ER] += Lead * Going * 9. * Fall;
		}
	}
	else if (Shape == Plan::Upright)
	{
		P[HZ] += Going * (.022 * std::sin(2. * Turn_ + .5) - .035 - .03 * Running) - .05 * Heavy * Going * std::pow(std::fabs(std::sin(Turn_ + .25)), 6.);
		P[HY] -= Walkish * (.05 + .05 * Heavy) * std::sin(Turn_ + .5); P[HR] -= Walkish * (2.2 + 3. * Heavy) * std::sin(Turn_ + .5);
		P[HW] += Going * 6. * std::cos(Turn_); P[CW] -= Going * (11. + 5. * Heavy) * std::cos(Turn_); P[CR] += Going * 3.5 * std::sin(Turn_ + .5);
		P[HP] -= Going * (3. + 9. * Running); P[CP] -= Going * 3.; P[NP] += Going * 5.;
		const double Arm = Going * (.13 + .15 * Running) * std::cos(Turn_ - .35);
		P[dbmotion::At(FL, LX)] -= Arm; P[dbmotion::At(FR, LX)] += Arm;
		P[dbmotion::At(FL, LZ)] += std::fabs(Arm) * .3; P[dbmotion::At(FR, LZ)] += std::fabs(Arm) * .3;
		if (Kind == Species::Reaper || Kind == Species::Wendigo)
		{
			const double Hitch = std::pow(std::max(0., std::sin(Turn_ + .9)), 5.);
			P[HZ] -= Walkish * .045 * Hitch; P[CR] += Walkish * 6. * Hitch; P[ER] -= Walkish * 9. * Hitch;
		}
	}
	else if (Shape == Plan::Glider)
	{
		P[HZ] += .07 + .035 * std::sin(Age * 1.7) + .02 * std::sin(Age * 2.9); P[HY] += .06 * std::sin(Age * 1.1);
		P[HP] -= 9. * Going; P[CP] -= 7. * Going; P[NP] += 12. * Going; P[CW] += 4. * std::sin(Age * 1.3);
		for (int L = FL; L <= FR; ++L)
		{
			P[dbmotion::At(L, LX)] += -.16 * Going + .04 * std::sin(Age * 1.9 + L); P[dbmotion::At(L, LZ)] += .05 * std::sin(Age * 1.5 + L * 1.7) + .06 * Going;
			P[dbmotion::At(L, LY)] += .07 * Going;
		}
	}
	else if (Shape == Plan::Spider)
	{
		P[HZ] += Going * (.022 * std::sin(2. * Turn_) - .06); P[HR] += Going * 2.2 * std::sin(Turn_); P[HW] += Going * 2.4 * std::cos(Turn_);
		P[HP] += Going * 1.4 * std::sin(2. * Turn_ + 1.);
	}

	else if (Shape == Plan::Toad)
	{
		const double U = Fraction(Phase), Sit = std::min(1., U / HopDuty), Up = Clip((U - HopDuty) / (1. - HopDuty), 0., 1.);
		const double Slip = HopStride * HopDuty * .42;
		P[HX] += Going * Slip * (Up > 0. ? Smooth(0., 1., Up) - .5 : .5 - Sit);
		P[HZ] += Going * (1.5 * std::sin(Pi * Up) - .16 * std::sin(Pi * Smooth(.45, 1., Sit)));
		P[HP] += Going * (Up > 0. ? 15. * std::cos(Pi * Up) : 5. * Smooth(.6, 1., Sit) - 7. * (1. - Smooth(0., .3, Sit)));
	}

	// Body weight answers changes of pace and direction before the feet do.
	P[HP] -= Clip(Surge.X * .010, -7., 7.) * (Shape == Plan::Upright ? 1.4 : -.7);
	P[HR] += Clip(TurnRate * .035, -8., 8.) * (.4 + Running);
	P[CW] += Clip(TurnRate * .055, -13., 13.); P[NW] += Clip(TurnRate * .05, -12., 12.); P[TAILW] -= Clip(TurnRate * .10, -24., 24.);

	Stiffness = Shape == Plan::Toad && Going > .3 ? 11. : 4.2 - 1.4 * Heavy;
	switch (Now.State)
	{
	case MonsterState::Rest:
	{
		const double Calm = Now.Watch;
		Look = Now.Stare * Calm + (1. - Calm) * 24. * Noise(Age * .42, 5) * Still;
		Locked = .85 * Calm;
		P[ER] += Now.Tilt * Calm; P[NP] -= (Shape == Plan::Beast ? 7. : 3.) * (1. - Calm) * (.5 + .5 * Noise(Age * .25, 6));
		P[JAW] -= 2. * Calm;
		break;
	}
	case MonsterState::Suspect:
	{
		// A beat of nothing at all. Then it lets you know.
		const double U = Now.Frame / 60., Show = Smooth(.16, .42, U) * (1. - Smooth(.78, 1., U));
		Look = Clip(Bearing, -75., 75.); Locked = 1.;
		const double Shake_ = Show * std::sin(Age * 31.);
		P[JAW] += 30. * Show; P[CLAW] += Show; P[TAILP] += 10. * Show;
		if (Shape == Plan::Beast)
		{
			const bool Cat = Kind == Species::Cat;
			P[HP] += (Cat ? -3. : 5.) * Show; P[HZ] += (Cat ? .10 : -.05) * Show; P[HX] -= .08 * Show; P[CP] += (Cat ? -5. : 6.) * Show; P[NP] += 6. * Show; P[EP] -= 3. * Show;
			P[ER] += 3.5 * Shake_; P[EW] += 3. * Shake_; P[WING] += .9 * Show;
		}
		else if (Shape == Plan::Crawler)
		{
			P[HZ] -= .10 * Show; P[CP] += 13. * Show; P[NP] += 9. * Show; P[ER] += Lead * 34. * Show + 7. * Shake_; P[HX] -= .06 * Show;
		}
		else if (Shape == Plan::Spider)
		{
			P[HP] += 13. * Show; P[HZ] += .10 * Show; P[FANG] += Show;
			for (int L = FL; L <= FR; ++L) { P[dbmotion::At(L, LFREE)] = Show; P[dbmotion::At(L, LZ)] = 1.05 * Show; P[dbmotion::At(L, LX)] = .06 * Show; }
		}
		else if (Shape == Plan::Toad) { P[HZ] += .5 * Show; P[EP] += 8. * Show; }
		else
		{
			P[CP] += 13. * Show; P[HZ] -= .03 * Show; P[NP] += 6. * Show; P[EP] += 7. * Show; P[ER] += (Unruly > 0. ? Lead * 24. * Show : 0.) + 4. * Shake_;
			for (int L = FL; L <= FR; ++L) { P[dbmotion::At(L, LX)] += -.10 * Show; P[dbmotion::At(L, LY)] += .34 * Show; P[dbmotion::At(L, LZ)] += .26 * Show; }
		}
		Stiffness = 6.;
		break;
	}
	case MonsterState::Engage:
	{
		// Head low and level, and never off you, whatever the body does underneath.
		Look = Clip(Bearing, -80., 80.); Locked = 1.;
		const double Crouch = 1. - .55 * Running;
		const double Snarl = std::pow(std::max(0., Noise(Age * 1.3, 7)), 2.);
		P[HZ] -= (Shape == Plan::Upright ? .055 : .085) * Crouch; P[JAW] += 6. + 13. * Snarl; P[CLAW] += .5;
		if (Shape == Plan::Beast || Shape == Plan::Crawler) { P[CP] -= 4. * Crouch; P[NP] -= 5. * Crouch; P[EP] += 3. * Crouch; }
		if (Shape == Plan::Upright)
		{
			P[CP] -= 7.; P[NP] += 3.;
			for (int L = FL; L <= FR; ++L) { P[dbmotion::At(L, LX)] += .10; P[dbmotion::At(L, LY)] += .10; P[dbmotion::At(L, LZ)] += .12; }
		}
		if (Shape == Plan::Glider) for (int L = FL; L <= FR; ++L) { P[dbmotion::At(L, LX)] += .22; P[dbmotion::At(L, LZ)] += .30; }
		if (Kind == Species::Golem || Kind == Species::Boar) P[ER] = 0.;
		Stiffness = Shape == Plan::Toad ? 11. : 5.;
		break;
	}
	case MonsterState::Windup: case MonsterState::Strike: case MonsterState::Recover:
	{
		const Strike S = Choose(Now);
		Look = Clip(Bearing, -60., 60.);
		double Draw = 0., Hit = 0., Through = 0.;
		if (Now.State == MonsterState::Windup)
		{
			const double Left = Now.Windup - Now.Frame;
			const double U = Clip(1. - Left / S.Release, 0., 1.);
			// Quick to coil, then creeping tighter: the pause is what warns you.
			Draw = Out(Now.Frame / (.55 * Now.Windup)) * (1. + .10 * Smooth(.4, 1., double(Now.Frame) / Now.Windup));
			// The spring trails its target by about a tick and a half; let go that much early.
			Hit = S.Leap > .3 ? Smooth(.04, .42, U) : std::pow(Clip(U * (S.Release + 1.5) / S.Release, 0., 1.), S.Rush ? 1.1 : 2.2);
			Draw *= 1. - Hit;
			const double Hold = Draw * Smooth(.45, .8, double(Now.Frame) / Now.Windup);
			P[HY] += .006 * Hold * std::sin(Age * 61.); P[CR] += .7 * Hold * std::sin(Age * 53.); P[ER] += 1.1 * Hold * std::sin(Age * 57.);
			if (Shape == Plan::Beast && (Kind == Species::Cat || Kind == Species::Wolf) && S.Leap > 0.) P[HW] += 4. * Hold * std::sin(Age * 17.);
			if (S.Paw > 0.)
			{
				// Rakes the ground twice before it comes.
				const double Beat = std::sin(Clip((Now.Frame / double(Now.Windup) - .15) / .45, 0., 1.) * 4. * Pi);
				const int Hoof = Lead > 0. ? FR : FL;
				const double W = Draw * Smooth(.12, .2, Now.Frame / double(Now.Windup)) * (1. - Smooth(.55, .65, Now.Frame / double(Now.Windup)));
				P[dbmotion::At(Hoof, LFREE)] += S.Paw * W; P[dbmotion::At(Hoof, LX)] += .34 * Beat * W; P[dbmotion::At(Hoof, LZ)] += (.12 + .12 * std::max(0., Beat)) * W; P[dbmotion::At(Hoof, LPITCH)] -= 24. * W;
			}
			Stiffness = Mix(5.5 - 1.5 * Heavy, 19., Smooth(0., .25, U));
		}
		else if (Now.State == MonsterState::Strike)
		{
			Through = S.Leap > .3 ? Smooth(.30, .80, double(Now.Frame) / Now.Active) : Out((Now.Frame + .5) / Now.Active); Hit = 1. - Through;
			Stiffness = Mix(19., 11., double(Now.Frame) / Now.Active);
			if (S.Quake > 0. && Now.Frame <= 2) Thud = std::max(Thud, S.Quake);
		}
		else
		{
			const double R = double(Now.Frame) / Now.Recovery;
			Through = 1. - Smooth(.14 + .16 * Heavy, .62 + .22 * Heavy, R);
			// What it has caught, it worries.
			const double Worry = S.Shake * Through * (1. - Smooth(.10, .34, R)) * std::sin(Age * 27.);
			P[NW] += 11. * Worry; P[EW] += 9. * Worry; P[NR] += 10. * Worry; P[CW] += 4. * Worry;
			Stiffness = Mix(9., 3.8 - Heavy, Smooth(0., .4, R));
		}
		P.Add(S.Draw, Draw); P.Add(S.Hit, Hit); P.Add(S.Through, Through);
		if (S.Leap > 0. || S.Rush)
		{
			// The leap begins when the actor starts to travel, before contact, and comes down just after.
			const double Flight = LeapTicks + (S.Leap > 0. ? Now.Active * .62 : 0.);
			const double Since = Now.State == MonsterState::Windup ? double(LeapTicks - (Now.Windup - Now.Frame)) : Now.State == MonsterState::Strike ? double(LeapTicks + Now.Frame) : 1e3;
			const double U = Clip(Since / Flight, 0., 1.);
			const double Was = Airborne;
			Airborne = S.Leap > 0. && U > 0. && U < 1. ? Smooth(0., .16, U) * (1. - Smooth(.80, 1., U)) : 0.;
			P[HZ] += S.Leap * 4. * U * (1. - U); P[HP] += S.Leap > .3 ? 15. * (1. - 1.9 * U) * Smooth(0., .1, U) * (U < 1. ? 1. : 0.) : 0.;
			if (S.Leap > .3) for (int L = 0; L < 4; ++L)
			{
				// Hind feet push last; all of them reach for the ground before it arrives.
				const bool Hind = L >= 2;
				double& W = P[dbmotion::At(L, LFREE)];
				W = std::max(W * (1. - Smooth(.78, .98, U)), Airborne);
				if (Hind) P[dbmotion::At(L, LX)] += .75 * Airborne * Smooth(.45, .85, U);
			}
			if (S.Leap > .3 && Was > 0. && Airborne <= 0.) Thud = std::max(Thud, .12 + .5 * Heavy);
		}
		Locked = .35 + .4 * Draw;
		break;
	}
	case MonsterState::Broken:
	{
		const double T = Now.Frame, Down = Smooth(6., 34., T) * (1. - Smooth(112., 144., T)), Reel = Smooth(0., 6., T) * (1. - Smooth(12., 34., T));
		const double Sway = std::sin(Age * 2.1) * Down, Rise = Smooth(112., 126., T) * (1. - Smooth(130., 150., T));
		if (T < 12. && LastState != MonsterState::Broken) Thud = std::max(Thud, .3 * Heavy);
		P[JAW] += 14. * Down + 24. * Reel; P[HY] += .04 * Sway; P[HR] += 5. * Sway; P[EW] += 8. * Noise(Age * 1.1, 9) * Down;
		P[EW] += 13. * Rise * std::sin(Age * 24.); P[ER] += 9. * Rise * std::sin(Age * 24. + 1.);
		if (Shape == Plan::Beast || Shape == Plan::Crawler)
		{
			P[HX] += -.16 * Reel; P[HP] += 12. * Reel - 9. * Down; P[HZ] -= .30 * Down; P[CP] += 9. * Reel - 7. * Down; P[NP] += 16. * Reel - 21. * Down; P[EP] -= 13. * Down; P[WING] -= .7 * Down;
		}
		else if (Shape == Plan::Spider)
		{
			P[HZ] += .15 * Reel - .52 * Down; P[HP] += 15. * Reel - 7. * Down; P[HR] += 8. * Lead * Down; P[FANG] += Reel - .5 * Down;
			for (int L = FL; L <= FR; ++L) { P[dbmotion::At(L, LFREE)] = Reel; P[dbmotion::At(L, LZ)] = .7 * Reel; }
		}
		else if (Shape == Plan::Toad) { P[HP] += 10. * Reel; P[HZ] -= .4 * Down; P[EP] -= 12. * Down; }
		else
		{
			P[HX] += -.18 * Reel; P[HP] += 9. * Reel - 6. * Down; P[HZ] -= (Shape == Plan::Glider ? .30 : .40) * Down; P[CP] += 17. * Reel - 25. * Down; P[NP] += 9. * Reel - 17. * Down; P[EP] -= 12. * Down;
			for (int L = FL; L <= FR; ++L)
			{
				P[dbmotion::At(L, LX)] += .10 * Reel + (L == FR ? .24 : -.02) * Down; P[dbmotion::At(L, LY)] += .40 * Reel - .02 * Down; P[dbmotion::At(L, LZ)] += .34 * Reel + .02 * Down;
			}
		}
		Stiffness = 3.6;
		break;
	}
	case MonsterState::Return:
		Look = 65. * (Noise(Age * .5, 11) > .45 ? (Bearing > 0. ? 1. : -1.) : 0.);
		P[JAW] += 4.;
		break;
	case MonsterState::Dead:
		Fallen(Now, P);
		Stiffness = 9.;
		break;
	}

	if (Now.State != MonsterState::Dead)
	{
		// What is wrong with the dead: they hold still, and then a joint goes the wrong way.
		if (Unruly > 0.)
		{
			const double Fit = Smooth(.55, .75, Noise(Age * 1.15, 13)) * Unruly * (Now.State == MonsterState::Rest && Now.Watch > .5 ? .4 : 1.);
			P[ER] += Fit * 15. * Noise(Age * 19., 14); P[EW] += Fit * 12. * Noise(Age * 23., 15); P[CW] += Fit * 4. * Noise(Age * 17., 16);
			P[dbmotion::At(FL, LZ)] += Limbs.size() && Limbs[0].Arm ? Fit * .07 * Noise(Age * 21., 17) : 0.;
			if (Fight) P[ER] += 15. * Unruly * Smooth(.2, .35, Noise(Age * .55, 18));
		}
		// The neck starts the turn, the skull finishes it.
		P[NW] += Look * .42; P[EW] += Look * .58;
		// Hold the eyes level while the trunk pitches under them.
		const double Pitch = P[HP] + P[CP] + P[NP], Roll = P[HR] + P[CR] + P[NR];
		if (Shape != Plan::Spider)
		{
			P[EP] -= .75 * Locked * Pitch; P[ER] -= .75 * Locked * Roll;
			const double Yaw_ = (P[HW] + P[CW]) * .8 * Locked;
			P[EW] -= Yaw_;
		}
	}
	return P;
}

// ---------------------------------------------------------------- Feet

double Body::Loose(const Limb& L) const
{
	// The back legs of a spider have no pose of their own. They let go with the rest when it dies.
	return L.Slot >= 0 ? Now_[dbmotion::At(L.Slot, LFREE)] : bDead ? Now_[dbmotion::At(0, LFREE)] : Airborne;
}

void Body::Walk(const Moment& Now, double Dt, const std::function<double(double, double)>& Ground)
{
	const double C = std::cos(Now.Yaw * Degree), S = std::sin(Now.Yaw * Degree);
	const auto World = [&](Vec P) { return Now.Place + Vec{ P.X * C - P.Y * S, P.X * S + P.Y * C, P.Z }; };
	const double Speed = Size(Flat(Velocity));
	const double Duty = Shape == Plan::Toad ? HopDuty : Shape == Plan::Spider ? .58 : Shape == Plan::Upright ? Mix(.62, .44, Running) : Mix(.66, .38, Running);
	const double Stride = Leg * (Shape == Plan::Toad ? HopStride : Shape == Plan::Spider ? 1.75 + .7 * Running : Shape == Plan::Upright ? 1.45 + 1.25 * Running : 1.45 + 2.0 * Running);
	const bool Stepping = Speed > Leg * .12 && Now.State != MonsterState::Dead;
	if (Stepping) Phase += Speed * Dt / Stride;
	const double Period = Stepping ? Stride / Speed : 1.;
	int Busy = 0;
	for (const Limb& L : Limbs) if (!L.Arm && L.Step < 1.) ++Busy;

	for (size_t I = 0; I < Limbs.size(); ++I)
	{
		Limb& L = Limbs[I];
		if (L.Arm) continue;
		const double Free = Loose(L);
		Vec Home = Mix(L.Home, L.Even, std::min(1., Going * 1.4)) + Stagger;
		if (Shape == Plan::Glider) { L.Foot = World(Home); L.Lift = 0.; continue; }
		if (Free > .5)
		{
			// Off the ground. It will come down wherever the body has got to by then.
			L.Foot = L.From = World(Home); L.Foot.Z = Ground(L.Foot.X, L.Foot.Y); L.FromYaw = L.Yaw = Now.Yaw; L.Step = 1.; L.Swinging = false; L.Lift = 0.; L.Share = 0.;
			continue;
		}
		if (Stepping)
		{
			// Gallop closes the pairs up.
			const double Leap = L.Fore ? (L.Side < 0. ? .46 : .60) : (L.Side < 0. ? 0. : .13);
			const double Beat = Shape == Plan::Beast || Shape == Plan::Crawler ? Mix(L.Beat, Leap, Running) : L.Beat;
			const double U = Fraction(Phase + Beat);
			if (U < Duty)
			{
				if (L.Swinging) { L.Swinging = false; const double Hit = (Shape == Plan::Upright ? .20 : .10) * Heavy * Heavy; Thud = std::max(Thud, Hit); }
				L.Step = 1.; L.Lift = 0.; L.Share = U / Duty;
				// A foot left too far behind is dragged, not stretched.
				const Vec Off = Flat(L.Foot - World(Home));
				const double Reach = Stride * Duty * .5 + Leg * .35, Far = Size(Off);
				if (Far > Reach) { const Vec P = World(Home) + Off * (Reach / Far); L.Foot.X = P.X; L.Foot.Y = P.Y; }
			}
			else
			{
				if (!L.Swinging) { L.Swinging = true; L.From = L.Foot; L.FromYaw = L.Yaw; }
				const double V = (U - Duty) / (1. - Duty);
				const Vec Land = World(Home) + Flat(Velocity) * (Period * ((1. - V) * (1. - Duty) + Duty * .5));
				const double E = V * V * (3. - 2. * V);
				L.Foot = Mix(L.From, Land, E); L.Yaw = L.FromYaw + Wrap(Now.Yaw - L.FromYaw) * E;
				L.Lift = std::sin(Pi * std::pow(V, .85)) * Leg * (Shape == Plan::Toad ? 1.1 : Shape == Plan::Spider ? .34 : Shape == Plan::Upright ? .13 + .16 * Running : .16 + .20 * Running);
				L.Step = V; L.Share = V;
			}
		}
		else
		{
			if (L.Swinging && L.Step < 1.) { L.From = L.Foot; L.FromYaw = L.Yaw; L.Swinging = false; L.Step = .3; }
			L.Swinging = false;
			const Vec Want = World(Home);
			const double Away = Size(Flat(L.Foot - Want)) + std::fabs(Wrap(Now.Yaw - L.Yaw)) * Leg * .006;
			// Carried off its feet by a lunge, it catches itself in a hurry.
			const bool Rushed = Away > Leg * .45;
			if (L.Step >= 1. && Now.State != MonsterState::Dead && Away > Leg * (Shape == Plan::Spider ? .20 : .16) && Busy < (Limbs.size() > 4 ? 3 : 1) + (Rushed ? 1 : 0))
			{
				L.From = L.Foot; L.FromYaw = L.Yaw; L.Step = 0.; ++Busy;
			}
			if (L.Step < 1.)
			{
				L.Step = std::min(1., L.Step + Dt / ((.19 + .13 * Heavy) * (Size(Flat(Want - L.From)) > Leg * .45 ? .62 : 1.)));
				const double E = Smooth(0., 1., L.Step);
				L.Foot = Mix(L.From, Want, E); L.Yaw = L.FromYaw + Wrap(Now.Yaw - L.FromYaw) * E;
				L.Lift = std::sin(Pi * L.Step) * Leg * .11;
				if (L.Step >= 1.) Thud = std::max(Thud, .10 * Heavy * Heavy);
			}
			else L.Lift = 0.;
			L.Share = .4;
		}
		L.Foot.Z = Ground(L.Foot.X, L.Foot.Y);
	}
}

// ---------------------------------------------------------------- Bones

/** Hangs a limb between its shoulder or hip and wherever its foot or hand must be. */
void Body::Solve(Limb& L, const Moment& Now, const std::function<double(double, double)>& Ground)
{
	const Vec Hang = Skeleton[L.Upper].Rest, Mid = Skeleton[L.Lower].Rest, Tip_ = L.End >= 0 ? Skeleton[L.End].Rest : Mid + L.Sole;
	const Vec Hung = At[L.Upper];
	const Vec Sole = L.End >= 0 ? L.Sole : Vec{};
	const int Up = L.Fore && Breast >= 0 ? Breast : Hips;
	const Spin Carry = Turn[Up];
	Vec Want; Spin Foot;
	const double C = std::cos(-Now.Yaw * Degree), S = std::sin(-Now.Yaw * Degree);
	const auto Local = [&](Vec W) { const Vec D = W - Now.Place; return Vec{ D.X * C - D.Y * S, D.X * S + D.Y * C, D.Z }; };
	const auto Channel_ = [&](int What) { return L.Slot >= 0 ? Now_[dbmotion::At(L.Slot, What)] : 0.; };
	const Vec Offset = Vec{ Channel_(LX), L.Side * Channel_(LY), Channel_(LZ) } * L.Length;
	const Vec Rest = Tip_ + Sole;

	if (L.Arm)
	{
		// Hands are carried by the chest and held a little by habit.
		const Spin Frame = Blend(Carry, Turned(0., Now_[HW] + Now_[CW], 0.), .35);
		Want = Hung + Frame * ((Rest - Hang) + Offset);
		const double Palm = Ground(Now.Place.X, Now.Place.Y) - Now.Place.Z + (Kind == Species::Golem ? 34. : 12.);
		if (Want.Z < Palm) Want.Z = Palm;
		if (L.End >= 0) Want.Z += Guards[Under[L.End]].Raise;
		const Vec Shoulder = Unit(Want - Hung), Was = Unit(Tip_ - Hang);
		Foot = Blend(Frame, Between(Was, Shoulder), .72) * Tip(Channel_(LPITCH));
	}
	else
	{
		const double Free = Clip(Loose(L), 0., 1.);
		// Planted: the foot stays where the world left it.
		Vec Floor = Local(L.Foot); Floor.Z += L.Lift;
		const double Behind = Hung.X - Floor.X, Height = std::max(20., Hung.Z);
		double Bend = 0.;
		if (Shape == Plan::Beast) Bend = std::atan2(-Behind, Height) / Degree * .55 * Going - L.Lift / Leg * (L.Fore ? 210. : 120.);
		else if (Shape == Plan::Upright) Bend = L.Swinging ? -34. * std::sin(Pi * std::min(1., L.Share * 1.35)) * (1. - L.Share) + 13. * L.Share * (1. - L.Share) * 2. : -30. * Going * Smooth(.62, 1., L.Share);
		else if (Shape == Plan::Crawler) Bend = -L.Lift / Leg * 150. - 22. * Going * Smooth(.6, 1., L.Swinging ? 0. : L.Share);
		Vec PlantAt = Floor;
		Spin Plant = Swing(Wrap(L.Yaw - Now.Yaw)) * Tip(Bend);
		if (Shape == Plan::Spider)
		{
			// The shin leans the way the leg points.
			const Vec Was = Unit(Flat(L.Home - Skeleton[L.Coxa].Rest)), Is = Unit(Flat(PlantAt - At[L.Coxa]));
			Plant = Between(Was, Is);
		}
		else if (Shape == Plan::Glider)
		{
			// The robe hangs from the legs and trails after the body.
			Plant = Tip(-24. * Going + 3. * std::sin(Age * 1.6 + L.Side));
			PlantAt = Hung + Plant * (Rest - Hang) + Vec{ 0., 0., 0. };
			PlantAt.Y += 4. * std::sin(Age * 1.3 + L.Side);
			const double Down = Ground(Now.Place.X, Now.Place.Y) - Now.Place.Z;
			if (PlantAt.Z < Down) PlantAt.Z = Down;
		}
		// Lifted: carried by the body.
		const Spin Air = Carry * Tip(Channel_(LPITCH));
		Vec Carried = Hung + Carry * ((Rest - Hang) + Offset);
		if (Shape == Plan::Spider)
		{
			const double Curl = Clip(Now_[CURL], 0., 1.2);
			// Folded in over the belly, knees together.
			const Vec Root = Skeleton[Hips].Rest;
			const Vec Fold = Root + Vec{ (Hang.X - Root.X) * 1.5, L.Side * Leg * .16, -Leg * (.62 + .10 * Noise(double(L.Beat * 40.), 31)) };
			const Vec Folded = At[Hips] + Carry * (Fold - Root);
			Carried = Mix(Carried, Folded, Curl);
		}
		const double FloorHere = Ground(Now.Place.X, Now.Place.Y) - Now.Place.Z + 2.;
		if (Carried.Z < FloorHere) Carried.Z = FloorHere;
		const double W = Smooth(0., 1., Free);
		Want = Mix(PlantAt, Carried, W);
		const int Last_ = L.End >= 0 ? L.End : L.Lower;
		if (Under[Last_] > 0) Want.Z += Guards[Under[Last_]].Raise;
		Foot = Blend(Plant, Air, W);
		if (Shape == Plan::Spider && Now_[CURL] > 0.) Foot = Blend(Foot, Carry * Lean(L.Side * 78.), Clip(Now_[CURL], 0., 1.) * W);
	}

	const Vec Ankle = Want - Foot * Sole;
	const double A = Size(Mid - Hang), B = std::max(1., Size(Tip_ - Mid));
	const Vec Line0 = Ankle - Hung;
	const double D = Clip(Size(Line0), std::fabs(A - B) * 1.03 + .5, (A + B) * .996);
	const Vec Line = Unit(Line0, { 0., 0., -1. });
	// Bend toward the side the joint bends in the sculpture.
	const Vec RestLine = Unit(Tip_ - Hang);
	Vec Pole = (Mid - Hang) - RestLine * Dot(Mid - Hang, RestLine);
	const Spin Along_ = Between(Unit(Carry * RestLine), Line) * Carry;
	Pole = Along_ * Pole;
	Pole = Unit(Pole - Line * Dot(Pole, Line), { L.Fore ? -1. : 1., 0., 0. });
	const double Far = (A * A + D * D - B * B) / (2. * D), Off = std::sqrt(std::max(0., A * A - Far * Far));
	Vec Knee = Hung + Line * Far + Pole * Off;
	if (!L.Arm && Shape != Plan::Spider && Now.State != MonsterState::Dead)
	{
		// A folded knee goes out to the side before it goes up past the back.
		const Vec Aside = Unit(Vec{ 0., L.Side, 0. } - Line * (Line.Y * L.Side), Pole);
		for (int I = 1; I <= 8 && Knee.Z > Hung.Z - A * .22; ++I)
		{
			const Vec Splay = Unit(Mix(Pole, Aside + Vec{ 0., 0., -.3 }, I * .1), Pole);
			Knee = Hung + Line * Far + Unit(Splay - Line * Dot(Splay, Line), Pole) * Off;
		}
	}
	const Vec End = Hung + Line * D;
	Turn[L.Upper] = Between(Unit(Along_ * (Mid - Hang)), Unit(Knee - Hung)) * Along_;
	Turn[L.Lower] = Between(Unit(Along_ * (Tip_ - Mid)), Unit(End - Knee)) * Along_;
	if (L.End >= 0) Turn[L.End] = Foot;
}

void Body::Trunk(const Moment& Now, const std::function<double(double, double)>& Ground)
{
	const double C = std::cos(Now.Yaw * Degree), S = std::sin(Now.Yaw * Degree);
	const auto Height = [&](double X, double Y) { return Ground(Now.Place.X + X * C - Y * S, Now.Place.Y + X * S + Y * C) - Now.Place.Z; };
	const bool Long = Shape == Plan::Beast || Shape == Plan::Crawler || Shape == Plan::Spider || Shape == Plan::Toad;
	const double Span = Leg * .75, Front = Height(Span, 0.), Rear = Height(-Span, 0.), Right = Height(0., Span * .6), Left = Height(0., -Span * .6);
	const double Slope = Long ? Clip(std::atan2(Front - Rear, 2. * Span) / Degree, -28., 28.) * .9 : 0.;
	const double Bank = Long ? Clip(std::atan2(Left - Right, 1.2 * Span) / Degree, -20., 20.) * .8 : 0.;
	const Pose& P = Now_;
	const double Down = Now.State == MonsterState::Dead ? Smooth(7. * 60., 8. * 60., Now.Frame) * Leg * 1.1 : 0.;
	const Vec Base = Skeleton[Hips].Rest;
	const double Floor = Long ? (Front + Rear) * .5 : std::min(0., (Front + Rear) * .5);
	Vec Shift{ P[HX] * Leg + Knock[0].X, P[HY] * Leg + Knock[1].X, P[HZ] * Leg + Knock[2].X + Floor - Down };

	const Spin Hip = Turned(Slope + P[HP] + Knock[3].X * .55, P[HW] + Knock[4].X * .35, Bank + P[HR] + Knock[5].X * .6);
	const Spin Chest = Hip * Turned(P[CP] + Knock[3].X * .5, P[CW] + Knock[4].X * .8, P[CR] + Knock[5].X * .35);
	const Spin Half = Blend(Hip, Chest, .5);
	const double Whip = Knock[6].X;
	const Spin Nape = Chest * Turned(P[NP] + Knock[3].X * .5 - Whip * .05, P[NW] + Knock[4].X * .5, P[NR]);
	const Spin Head = Nape * Turned(P[EP] - Whip * .16, P[EW] - Knock[4].X * .5, P[ER] + Knock[4].X * .35);
	const double Gape = Clip(P[JAW] + std::fabs(Whip) * .30, -6., 48.);

	for (Guard& G : Guards) { G.Fix = Spin(); G.Raise = 0.; }
	const auto Yielding = [&](size_t I) { const int G = Under[I]; return G > 0 && Guards[G].How == Yield::Turn ? Guards[G].Fix : Spin(); };
	double Given = 0.;
	for (int Pass = 0; Pass < 6; ++Pass)
	{
		double Short = 0.;
		for (size_t I = 0; I < Skeleton.size(); ++I)
		{
			const Bone& B = Skeleton[I];
			const int Up = B.Parent;
			if (Up < 0) { At[I] = B.Rest; Turn[I] = Spin(); continue; }
			At[I] = At[Up] + Turn[Up] * (B.Rest - Skeleton[Up].Rest);
			const double Side = Ends(B.Name, "_l") ? -1. : 1.;
			switch (Roles[I])
			{
			case Role::Hip: At[I] = Base + Shift; Turn[I] = Hip; break;
			case Role::Spine: Turn[I] = Half; break;
			case Role::Chest: Turn[I] = Chest; break;
			case Role::Neck: Turn[I] = Yielding(I) * Nape; break;
			case Role::Head: Turn[I] = Breast >= 0 ? Yielding(I) * Head : Hip * Turned(P[EP] + P[NP] * .5, Clip(P[EW] + P[NW], -30., 30.), P[ER]); break;
			case Role::Jaw: Turn[I] = Turn[Up] * Tip(-Gape); break;
			case Role::Belly: Turn[I] = Hip * Turned(P[ABDOMEN] - Knock[3].X * .5, -P[HW] - Clip(TurnRate * .04, -9., 9.), 0.); break;
			case Role::Shoulder:
			{
				const int Slot = Side < 0. ? FL : FR;
				const double Raise = Clip(P[dbmotion::At(Slot, LZ)], 0., 1.6);
				Turn[I] = Chest * Lean(-Side * 9. * Raise) * Swing(-Side * 9. * Clip(P[dbmotion::At(Slot, LX)], -.6, 1.));
				break;
			}
			case Role::Fang:
			{
				const double Part_ = P[FANG] * (Kind == Species::Centipede ? 26. : 21.);
				Turn[I] = Turn[Up] * Turned(P[FANG] > 0. ? P[FANG] * 14. : P[FANG] * 7., Side * Part_, 0.);
				break;
			}
			case Role::Feeler: Turn[I] = Turn[Up] * Turned(9. * Noise(Age * 3.1, 20 + int(I)), 10. * Noise(Age * 2.3, 50 + int(I)) + Side * 12. * P[FANG], 0.); break;
			case Role::Finger:
			{
				// Open for a grab, shut on the blow. Fingers never all move together.
				const double Own = P[CLAW] * (P[CLAW] > 0. ? 17. : 34.) + (4. + 9. * Unruly) * Noise(Age * (1.2 + 2.2 * Unruly), 70 + int(I));
				Turn[I] = Turn[Up] * Tip(Own);
				break;
			}
			case Role::WingArm: Turn[I] = Yielding(I) * Chest * Lean(-Side * (P[WING] * 44. - Knock[2].X * .5)) * Swing(-Side * std::min(0., P[WING]) * 20.); break;
			case Role::WingFore: Turn[I] = Turn[Up] * Lean(-Side * P[WING] * 17.); break;
			case Role::WingTip: Turn[I] = Turn[Up] * Lean(-Side * (P[WING] * 13. + 3. * Noise(Age * 1.4, 90))); break;
			case Role::Hip8:
			{
				// The first joint only swings; the rest of the leg does the reaching.
				Limb& L = Limbs[Part[I]];
				const double Cy = std::cos(-Now.Yaw * Degree), Sy = std::sin(-Now.Yaw * Degree);
				const Vec D = L.Foot - Now.Place, Q{ D.X * Cy - D.Y * Sy, D.X * Sy + D.Y * Cy, 0. };
				const Vec Was = Unit(Flat(L.Home - B.Rest)), Is = Unit(Flat(Q - At[I]));
				const double Free = Clip(Loose(L), 0., 1.);
				Turn[I] = Blend(Blend(Hip, Between(Was, Is), .5), Hip, std::max(Free, Clip(P[CURL], 0., 1.)));
				break;
			}
			case Role::Upper:
			{
				Limb& L = Limbs[Part[I]];
				Solve(L, Now, Ground);
				if (!L.Arm && Shape != Plan::Glider && Now.State != MonsterState::Dead)
				{
					const double Free = Loose(L);
					const Vec D = L.Foot - Now.Place;
					const double Cy = std::cos(-Now.Yaw * Degree), Sy = std::sin(-Now.Yaw * Degree);
					const Vec Q{ D.X * Cy - D.Y * Sy, D.X * Sy + D.Y * Cy, D.Z + L.Lift };
					const Vec Ankle = Q - (L.End >= 0 ? Turn[L.End] * L.Sole : Vec{});
					const double Flat_ = Size(Flat(Ankle - At[I])), Full = L.Length * .985;
					const double Most = Ankle.Z + std::sqrt(std::max(0., Full * Full - Flat_ * Flat_));
					Short = std::max(Short, (At[I].Z - Most) * (1. - Clip(Free, 0., 1.)));
				}
				break;
			}
			case Role::Lower: break;
			case Role::End: Turn[I] = Yielding(I) * Turn[I]; break;
			case Role::Trail: Turn[I] = Between(Unit(Turn[Up] * Trailers[Part[I]].Rest), Trailers[Part[I]].Way) * Turn[Up]; break;
			default: Turn[I] = Turn[Up]; break;
			}
		}
		// Sink rather than leave a planted foot hanging.
		const double Give = Clip(Short, 0., Leg * (Now.State == MonsterState::Dead ? .30 : .13));
		bool Again = false;
		if (!Pass && Give >= .3) { Given = Give; Again = true; }
		Shift.Z -= Again ? Given : 0.;
		if (Pass == 5) break;
		// Flesh does not go into the ground: the body rides up on it, a head or a wing is pushed aside.
		const double Deep = Now.State == MonsterState::Dead ? .03 * Leg + Down : .02 * Leg;
		for (Guard& G : Guards)
		{
			double Worst = 0.; Vec Low;
			for (const auto& F : G.Points)
			{
				const Vec Q = At[F.first] + Turn[F.first] * F.second;
				const double Earth = (Front + Rear) * .5 + Q.X * (Front - Rear) / (2. * Span) + Q.Y * (Right - Left) / (1.2 * Span);
				const double In = Earth - Deep - Q.Z;
				if (In > Worst) { Worst = In; Low = Q; }
			}
			if (Worst < 1.) continue;
			Again = true;
			if (G.Pivot < 0) Shift.Z += Worst;
			else if (G.How == Yield::Lift) G.Raise += Worst;
			else
			{
				const Vec Arm = Low - At[G.Pivot];
				const double Long_ = std::max(1., Size(Arm)), Was = std::asin(Clip(Arm.Z / Long_, -1., 1.));
				const double Need = Clip(std::asin(Clip((Arm.Z + Worst) / Long_, -.95, .95)) - Was, 0., .8);
				const Vec Out_ = Unit(Flat(Arm), { 1., 0., 0. });
				const double H = std::sin(Need * .5);
				// About the level axis that lifts this side.
				G.Fix = Spin{ Out_.Y * H, -Out_.X * H, 0., std::cos(Need * .5) } * G.Fix;
			}
		}
		if (!Again) break;
	}
	Muzzle = Skull >= 0 ? At[Skull] + Turn[Skull] * Vec{ Leg * .35, 0., 0. } : At[Hips] + Hip * Vec{ Leg * .9, 0., 0. };
}

/** Tails and chains: each link leans back toward the one before it, late and a little too far. */
void Body::Drag(const Moment& Now, double Dt, const std::function<double(double, double)>& Ground)
{
	const bool Dead = Now.State == MonsterState::Dead;
	const double Limp = Dead ? Smooth(.1, .7, Now.Frame / 60.) : 0.;
	// The chain runs out to its full reach on the blow, then drops.
	double Crack = 0.;
	if (Kind == Species::Ghoul && Now.Attack == 0)
	{
		if (Now.State == MonsterState::Windup) Crack = Smooth(-5., 1., double(Now.Frame - Now.Windup));
		else if (Now.State == MonsterState::Strike) Crack = 1.;
		else if (Now.State == MonsterState::Recover) Crack = 1. - Smooth(0., 9., Now.Frame);
	}
	for (Trailer& T : Trailers)
	{
		const int Up = Skeleton[T.Bone].Parent;
		const Spin Carry = Turn[Up];
		const bool Chained = Kind == Species::Ghoul, Feeler = Skeleton[T.Bone].Name[0] == 't' && Skeleton[T.Bone].Name[1] == 'e';
		double Pitch = 0., Yaw_ = 0.;
		if (Feeler)
		{
			// A mouth made of fingers: they taste the air, spread, and close.
			const Vec Out_ = Unit(Skeleton[T.Bone].Rest - Skeleton[Up].Rest);
			const double Open = Now_[CLAW] * 26. + 9. * Noise(Age * 1.9, 100 + T.Bone);
			Pitch = Out_.Z * Open + 7. * Noise(Age * 2.6, 130 + T.Bone); Yaw_ = Out_.Y * Open * 2.4 + 7. * Noise(Age * 2.2, 160 + T.Bone);
		}
		else if (!Chained)
		{
			const double Tail = 1. / (1. + .30 * T.Order);
			const double Mood = Kind == Species::Cat ? 2.4 : Kind == Species::Stag ? 1.6 : 1.;
			Pitch = Now_[TAILP] * .5 * Tail + 2.2 * Mood * std::sin(Age * 1.3 - T.Order * .55);
			Yaw_ = Now_[TAILW] * .42 * Tail + (2.4 + 2. * Going) * Mood * std::sin(Age * (Kind == Species::Cat ? 2.7 : 1.7) - T.Order * .62) * (1. - .7 * Now.Watch);
		}
		Vec Aim_ = Unit(Carry * (Turned(Pitch, Yaw_, 0.) * Unit(T.Rest)));
		const double Loose = Chained ? 1. : Limp;
		if (Loose > 0.) Aim_ = Unit(Mix(Aim_, Unit(Aim_ + Vec{ 0., 0., -1.1 }), Loose));
		if (Chained && Crack > 0.) Aim_ = Unit(Mix(Aim_, Vec{ 1., 0., -.06 * T.Order + .05 }, Crack), Aim_);
		const double W = 2. * Pi * (Chained ? Mix(T.Stiff, 24. - 2.5 * T.Order, Crack) : T.Stiff) * (1. - .55 * Limp) / 3.2, Damp = Chained ? Mix(.22, .7, Crack) : .42;
		const double Longer = Chained ? 1. + 1.15 * Crack : 1.;
		const Vec Push = Vec{ -Surge.X, -Surge.Y, 0. } * (Chained ? .012 : .004);
		const Vec Pull = (Aim_ - T.Way) * (W * W) - T.Speed * (2. * Damp * W) + Push;
		T.Speed += Pull * Dt;
		T.Way = Unit(T.Way + T.Speed * Dt, Aim_);
		// Nothing hangs through the ground.
		const double Reach = Size(T.Rest) * Longer;
		const Vec Tip_ = At[T.Bone] + T.Way * Reach;
		const double C = std::cos(Now.Yaw * Degree), S = std::sin(Now.Yaw * Degree);
		const double Floor = Ground(Now.Place.X + Tip_.X * C - Tip_.Y * S, Now.Place.Y + Tip_.X * S + Tip_.Y * C) - Now.Place.Z + T.Radius;
		if (Tip_.Z < Floor && Reach > 1.)
		{
			const double Rise = Clip((Floor - At[T.Bone].Z) / Reach, -.98, .98);
			const Vec Level = Unit(Flat(T.Way), Unit(Flat(Aim_), { -1., 0., 0. }));
			T.Way = Level * std::sqrt(1. - Rise * Rise) + Vec{ 0., 0., Rise };
			T.Speed = T.Speed * .7; if (T.Speed.Z < 0.) T.Speed.Z = 0.;
		}
		Turn[T.Bone] = Between(Unit(Carry * T.Rest), T.Way) * Carry;
		for (size_t J = T.Bone + 1; J < Skeleton.size(); ++J) if (Skeleton[J].Parent == T.Bone) At[J] = At[T.Bone] + Turn[T.Bone] * (Skeleton[J].Rest - Skeleton[T.Bone].Rest) * Longer;
	}
}

// ---------------------------------------------------------------- Snakes, centipedes and grubs

void Body::Slither(const Moment& Now, double Dt, const std::function<double(double, double)>& Ground)
{
	const bool Snake = Kind == Species::Rootcoil, Grub = Kind == Species::Grub;
	const double C = std::cos(Now.Yaw * Degree), S = std::sin(Now.Yaw * Degree);
	const Vec Ahead{ C, S, 0. }, Aside{ -S, C, 0. };
	const double Total = Along.back();
	const double Front = Snake ? 0. : CurveRest[0].X;
	const double Speed = Size(Flat(Velocity));
	const bool Dead = Now.State == MonsterState::Dead;
	Travelled += Dead ? 0. : Speed * Dt;
	const double Wide = Snake ? 44. : Grub ? 5. : 26., Wave = Snake ? 330. : Grub ? 120. : 260.;
	Weave = std::sin(Travelled * 2. * Pi / Wave) * Wide * std::min(1., Speed / 90.);
	const Vec Lead_ = Now.Place + Ahead * Front + Aside * Weave;

	// The body goes exactly where the head has been. Backing up draws it along its own track.
	if (Path.size() < 2)
	{
		Path.clear();
		for (double D = 0.; D < Total * 1.6; D += 6.)
			Path.push_back(Lead_ - Ahead * D + Aside * (Snake ? 38. * std::sin(D * 2. * Pi / 290.) * Smooth(0., 120., D) : Grub ? 0. : 15. * std::sin(D * 2. * Pi / 260.) * Smooth(0., 90., D)));
	}
	while (Path.size() > 8 && Dot(Flat(Lead_ - Path[0]), Flat(Path[0] - Path[1])) < 0. && Size(Flat(Lead_ - Path[1])) < 60.) Path.erase(Path.begin());
	if (Size(Flat(Lead_ - Path[0])) > 6.) Path.insert(Path.begin(), Lead_);
	if (Path.size() > size_t(Total * 1.7 / 6.)) Path.pop_back();

	// How far the front is reared, drawn back and thrown out.
	double Rise = Snake ? 18. : CurveRest[0].Z * .25, Out_ = 0., Gape = 3., Open = .1, Spread = 0., Lash = 0., Tight = 4.;
	const double In = std::sin(Age * (Snake ? 1.4 : 2.6)) * (1. - .94 * Now.Watch);
	const double Tall = Snake ? 1. : Grub ? .30 : .80;
	switch (Now.State)
	{
	case MonsterState::Rest: Rise = Mix(Rise, 58. * Tall, Now.Watch) + 2. * In; break;
	case MonsterState::Suspect: { const double U = Now.Frame / 60.; Rise = 104. * Tall; Out_ = -26. * Tall; Gape = 26. * Smooth(.2, .5, U) * (1. - Smooth(.8, 1., U)) + 4.; Open = Gape / 26.; Spread = 1.; break; }
	case MonsterState::Engage: Rise = (82. + 5. * std::sin(Age * 2.1)) * Tall; Out_ = -20. * Tall; Gape = 6.; Open = .3 + .3 * Noise(Age * 3., 8); Lash = 9. * std::sin(Age * 1.9); break;
	case MonsterState::Windup:
	{
		const bool Crush = Now.Attack == (Snake ? 1 : 1);
		const double U = double(Now.Frame) / Now.Windup, Left = Now.Windup - Now.Frame, Go = Clip(1. - Left / 6., 0., 1.);
		const double Coil = Out(U / .6) * (1. + .12 * U);
		Rise = Mix(82., Crush ? 172. : 128., Coil) * Tall; Out_ = -Mix(20., Crush ? 54. : 86., Coil) * Tall;
		Gape = 30. * Smooth(.35, .8, U); Open = Smooth(.3, .8, U); Lash = 1.8 * std::sin(Age * 55.) * Smooth(.4, .7, U);
		Tight = 5.;
		if (Go > 0.) { const double G = Go * Go; Rise = Mix(Rise, (Crush ? 30. : 74.) * Tall, G); Out_ = Mix(Out_, (Crush ? 96. : 128.) * Tall, G); Gape = Mix(Gape, 40., G); Tight = 19.; }
		break;
	}
	case MonsterState::Strike:
	{
		const bool Crush = Now.Attack == 1;
		const double U = double(Now.Frame) / Now.Active;
		Rise = (Crush ? 26. : 66.) * Tall; Out_ = Mix(Crush ? 96. : 128., Crush ? 90. : 112., U) * Tall; Gape = U < .35 ? 42. : 2.; Open = U < .35 ? 1. : -.8; Tight = 17.;
		if (Crush && Now.Frame <= 2) Thud = std::max(Thud, Snake ? .45 : .15);
		break;
	}
	case MonsterState::Recover:
	{
		const double R = double(Now.Frame) / Now.Recovery, Hold = 1. - Smooth(.16, .7, R);
		Rise = Mix(82., 36., Hold) * Tall; Out_ = Mix(-20., 84., Hold) * Tall; Gape = 5.; Open = -.4 * Hold; Lash = 15. * Hold * std::sin(Age * 25.) * (1. - Smooth(.1, .4, R)); Tight = 6.;
		break;
	}
	case MonsterState::Broken:
	{
		const double Down = Smooth(4., 30., Now.Frame) * (1. - Smooth(116., 146., Now.Frame));
		Rise = Mix(96., 10., Down) * Tall; Out_ = Mix(-60., 20., Down) * Tall; Gape = 16.; Lash = 20. * std::sin(Age * 3.1) * Down; Tight = 4.;
		break;
	}
	case MonsterState::Return: Rise = 34. * Tall; break;
	case MonsterState::Dead:
	{
		const double T = Now.Frame / 60.;
		const double Fit = 1. - Smooth(.2, 2.3, T);
		Rise = (90. * (1. - Smooth(.05, .45, T)) + 34. * Fit * std::fabs(std::sin(T * 9.))) * Tall + 2.; Out_ = 26. * Tall * std::sin(T * 7.) * Fit;
		Lash = 62. * Tall * std::sin(T * 11.) * Fit; Gape = 24.; Open = .5; Tight = 9.;
		if (Now.Frame < 40 && Now.Frame > 24) Thud = std::max(Thud, Snake ? .3 : .1);
		break;
	}
	}
	Now_[JAW] = Gape; Now_[FANG] = Open;
	const Vec Goal{ Out_ + Knock[0].X, Lash + Knock[1].X, Rise + Knock[2].X + Knock[3].X * .4 };
	if (Dt <= 0.) HeadNow = Goal;
	const double W = 2. * Pi * Tight;
	HeadSpeed += ((Goal - HeadNow) * (W * W) - HeadSpeed * (2. * .68 * W)) * Dt;
	HeadNow += HeadSpeed * Dt;

	// Lay the curve down along the track.
	const double Limp = Dead ? Smooth(.3, 1.4, Now.Frame / 60.) : 0.;
	const double Writhe = Dead ? (1. - Smooth(.3, 2.6, Now.Frame / 60.)) : 0.;
	size_t Seg = 0; double Done = 0.;
	const size_t N = Along.size();
	std::vector<Vec>& Q = Curve;
	const double Gain = Knock[4].X * .25;
	for (size_t I = 0; I < N; ++I)
	{
		while (Seg + 2 < Path.size())
		{
			const double D = Size(Flat(Path[Seg + 1] - Path[Seg]));
			if (Done + D >= Along[I]) break;
			Done += D; ++Seg;
		}
		const Vec A = Path[Seg], B = Path[Seg + 1];
		const double D = std::max(1e-3, Size(Flat(B - A)));
		Vec P = Mix(A, B, (Along[I] - Done) / D);
		const Vec Way = Unit(Flat(B - A)), Side_{ -Way.Y, Way.X, 0. };
		const double T = Along[I] / Total;
		P += Side_ * (Writhe * (Snake ? 60. : Grub ? 9. : 42.) * std::sin(T * 11. - Age * 12.) * Smooth(0., .15, T) + Gain * std::sin(T * 6.) * (1. - T)
			+ (Dead ? 0. : (Snake ? 3. : 1.5) * std::sin(Age * .9 - T * 9.) * (1. - Now.Watch)));
		const double Radius = Snake ? (16. + 12. * Smooth(0., .22, T)) * (1. - .92 * Smooth(.58, 1., T)) : Mix(CurveRest[I].Z, Grub ? CurveRest[I].Z : 40., Grub ? 0. : 1. - Limp * .4) * (Snake ? 1. : 1. - .45 * Limp);
		double Z = Ground(P.X, P.Y) + Radius;
		if (Grub) Z += 6. * std::max(0., std::sin(T * 9. - Travelled * .10)) * std::min(1., Speed / 60.) * 1.6;
		if (Writhe > 0.) Z += Writhe * 26. * Tall * std::max(0., std::sin(T * 14. - Age * 15.));
		const Vec Rel = P - Now.Place;
		Q[I] = { Rel.X * C + Rel.Y * S, -Rel.X * S + Rel.Y * C, Z - Now.Place.Z };
	}
	// Then lift the front off it, keeping every joint the length it was made.
	size_t K = 1;
	const double Hold = (Snake ? 270. : Grub ? 45. : 150.) * (Snake ? 1. : Total / (Grub ? 100. : 430.));
	while (K + 2 < N && Along[K] < Hold) ++K;
	const Vec Root = Q[K], Head = Vec{ Front, 0., Q[0].Z } + Vec{ 0., Weave * (Snake ? 1. : .5), 0. } + HeadNow;
	for (size_t I = 0; I < K; ++I)
	{
		// An S held ready: the neck goes back over itself before it goes forward.
		const double U = 1. - Along[I] / Along[K], E = Smooth(0., 1., U);
		Q[I] = Mix(Q[I], Vec{ Mix(Root.X, Head.X, U) + 34. * Tall * std::sin(U * Pi) * (HeadNow.X < 0. ? 1. : .1), Mix(Root.Y, Head.Y, U), Mix(Root.Z, Head.Z, E) }, 1.);
	}
	for (int Turn_ = 0; Turn_ < 6; ++Turn_)
	{
		Q[0] = Head;
		for (size_t I = 1; I < K; ++I) Q[I] = Q[I - 1] + Unit(Q[I] - Q[I - 1]) * (Along[I] - Along[I - 1]);
		Q[K] = Root;
		for (size_t I = K; I-- > 0;) Q[I] = Q[I + 1] + Unit(Q[I] - Q[I + 1]) * (Along[I + 1] - Along[I]);
	}

	const auto Sample = [&](const std::vector<Vec>& L, double D, Vec& P, Vec& Way)
	{
		size_t I = 0;
		while (I + 2 < N && Along[I + 1] <= D + 1e-6) ++I;
		const double T = Clip((D - Along[I]) / (Along[I + 1] - Along[I]), 0., 1.);
		P = Mix(L[I], L[I + 1], T);
		const Vec Here = Unit(L[I + 1] - L[I]), Before = I ? Unit(L[I] - L[I - 1]) : Here;
		Way = Unit(Mix(Before, Here, .5 + .5 * T)) * -1.; // toward the head
	};
	const Vec Hero = Vec{ (Now.Hero.X - Now.Place.X) * C + (Now.Hero.Y - Now.Place.Y) * S, -(Now.Hero.X - Now.Place.X) * S + (Now.Hero.Y - Now.Place.Y) * C, Now.Hero.Z - Now.Place.Z + 120. };
	const bool Eyes = Now.State != MonsterState::Dead && Now.State != MonsterState::Broken && (Now.State != MonsterState::Rest || Now.Watch > .3);
	const auto Clear = [&](size_t I)
	{
		const double Floor = Ground(Now.Place.X + At[I].X * C - At[I].Y * S, Now.Place.Y + At[I].X * S + At[I].Y * C) - Now.Place.Z - 4.;
		double Low = 1e9;
		for (const auto& F : Guards[Under[I]].Points) Low = std::min(Low, At[I].Z + (Turn[I] * F.second).Z);
		if (Low < Floor) At[I].Z += Floor - Low;
	};
	for (size_t I = 0; I < Skeleton.size(); ++I)
	{
		const Bone& B = Skeleton[I];
		const int Up = B.Parent;
		if (Up < 0) { At[I] = B.Rest; Turn[I] = Spin(); continue; }
		At[I] = At[Up] + Turn[Up] * (B.Rest - Skeleton[Up].Rest);
		const double Side = Ends(B.Name, "_l") ? -1. : 1.;
		switch (Roles[I])
		{
		case Role::Link:
		{
			Vec P0, W0, P1, W1;
			Sample(CurveRest, BoneAlong[I], P0, W0); Sample(Curve, BoneAlong[I], P1, W1);
			const double T = BoneAlong[I] / Total;
			// It dies belly up, a wave of slackness running down it.
			const double Roll = Dead ? FallSide * 150. * Smooth(.4 + .5 * T, 1.3 + .7 * T, Now.Frame / 60.) * (Snake ? 1. : .9) : 0.;
			Turn[I] = Facing(W1, Roll) * Facing(W0, 0.).Back();
			At[I] = P1 + (B.Rest - P0);
			Clear(I);
			break;
		}
		case Role::LinkHead:
		{
			Vec P0, W0, P1, W1;
			Sample(CurveRest, 0., P0, W0); Sample(Curve, 0., P1, W1);
			const Vec Look = Unit(Hero - P1);
			const Vec Level = Unit(Mix(W1, Vec{ 1., 0., -.1 }, Dead ? .2 : .75));
			Vec Way = Eyes ? Unit(Mix(Level, Look.X > -.2 ? Look : Level, .65)) : Level;
			const double Roll = Now.Tilt * Now.Watch + Knock[4].X * .4 + (Dead ? FallSide * 100. * Limp : 0.) + (Now.State == MonsterState::Recover ? Lash : 0.);
			Turn[I] = Facing(Way, Roll) * Tip(Gape * .22) * Facing(Snake ? W0 : Vec{ 1., 0., 0. }, 0.).Back();
			At[I] = P1 + (B.Rest - P0);
			Clear(I);
			Muzzle = P1 + Way * (Snake ? 34. : 40.);
			break;
		}
		case Role::Jaw: Turn[I] = Turn[Up] * Tip(-Gape * .9); break;
		case Role::Fang: Turn[I] = Turn[Up] * Swing(Side * Open * 28.); break;
		case Role::Feeler: Turn[I] = Turn[Up] * Turned(16. * Noise(Age * 1.7, 20 + int(I)), 18. * Noise(Age * 1.3, 50 + int(I)), 0.); break;
		case Role::LegRoot: case Role::LegMid:
		{
			// Seventeen pairs, and the wave never quite stops.
			const int Row = std::atoi(B.Name.c_str() + 3);
			const double Raised = Clip((At[Up].Z - (Ground(Now.Place.X, Now.Place.Y) - Now.Place.Z) - 58.) / 45., 0., 1.);
			const double Beat = Travelled * 2. * Pi / 74. + Row * .62 + (Side < 0. ? Pi : 0.);
			const double Go = std::min(1., Speed / 60.) * (1. - Raised), Idle = Raised + .15;
			if (Roles[I] == Role::LegRoot)
				Turn[I] = Turn[Up] * Swing(Side * (15. * std::sin(Beat) * Go + 11. * Idle * std::sin(Age * 6.5 + Row * .8) * (1. - .8 * Now.Watch) * (1. - Limp)))
					* Lean(-Side * (17. * std::max(0., std::cos(Beat)) * Go + 12. * Raised * Spread - 58. * Limp - 16. * Writhe * std::sin(Age * 23. + Row)));
			else Turn[I] = Turn[Up] * Lean(Side * (30. * Raised + 34. * Limp) * .5);
			break;
		}
		default: Turn[I] = Turn[Up]; break;
		}
	}
	if (Skull < 0) Muzzle = Curve[0] + Vec{ 16., 0., 0. };
}

// ---------------------------------------------------------------- One frame

void Body::Advance(const Moment& Now, double Seconds, const std::function<double(double, double)>& Ground)
{
	if (!Ready()) return;
	const Vec Step = Now.Place - Last;
	if (bFresh || Size(Step) > 450. || (bDead && Now.State != MonsterState::Dead))
	{
		bFresh = false; Seconds = 0.;
		Velocity = Surge = Stagger = Vec{};
		TurnRate = Going = Running = Airborne = 0.;
		Last = Now.Place; LastYaw = Now.Yaw; LastState = Now.State;
		Path.clear(); HeadSpeed = Vec{}; Thud = 0.;
		Knock = {};
		for (Trailer& T : Trailers) { T.Way = Unit(T.Rest); T.Speed = Vec{}; }
		const double C = std::cos(Now.Yaw * Degree), S = std::sin(Now.Yaw * Degree);
		for (Limb& L : Limbs)
		{
			L.Foot = L.From = Now.Place + Vec{ L.Home.X * C - L.Home.Y * S, L.Home.X * S + L.Home.Y * C, 0. };
			L.Foot.Z = Ground(L.Foot.X, L.Foot.Y);
			L.Yaw = L.FromYaw = Now.Yaw; L.Step = 1.; L.Lift = 0.; L.Swinging = false;
		}
		Now_ = Shape == Plan::Coil ? AimCoil(Now) : Aim(Now, 0.);
		for (int I = 0; I < ChannelCount; ++I) Flow[I] = { Now_[I], 0. };
	}
	bDead = Now.State == MonsterState::Dead;
	if (Now.Held)
	{
		// The world stops on the blow. Only the hit itself still trembles.
		Shiver = Shiver > 0. ? -1. : 1.;
		Seconds = 0.;
	}
	else Shiver = 0.;
	Age += Seconds;

	if (Seconds > 0.)
	{
		const Vec Raw = Flat(Now.Place - Last) * (1. / Seconds);
		const double Blend_ = 1. - std::exp(-Seconds * 14.);
		const Vec Before = Velocity;
		Velocity = Mix(Velocity, Raw, Blend_);
		const double C = std::cos(-Now.Yaw * Degree), S = std::sin(-Now.Yaw * Degree);
		const Vec D = (Velocity - Before) * (1. / Seconds);
		Surge = Mix(Surge, Vec{ D.X * C - D.Y * S, D.X * S + D.Y * C, 0. }, 1. - std::exp(-Seconds * 9.));
		TurnRate = Mix(TurnRate, Wrap(Now.Yaw - LastYaw) / Seconds, 1. - std::exp(-Seconds * 8.));
		const double Speed = Size(Flat(Velocity));
		Going = Mix(Going, Smooth(.06, .55, Speed / Leg), 1. - std::exp(-Seconds * 9.));
		Running = Shape == Plan::Toad ? 0. : Mix(Running, Smooth(1.9, 4.6, Speed / 100. / std::sqrt(Leg / 100.)), 1. - std::exp(-Seconds * 7.));
	}
	if (Now.State != MonsterState::Strike && Now.State != MonsterState::Windup) Airborne = 0.;
	// The second blow of a series comes from the other hand.
	if (Now.State == MonsterState::Windup && LastState != MonsterState::Windup) Lead = LastState == MonsterState::Strike ? -Lead : Noise(Age * 3.7, 77) > 0. ? 1. : -1.;

	const Vec Place = Now.Place, Prior = Last;
	const double PriorYaw = LastYaw;
	Pose Goal = Shape == Plan::Chain ? Pose() : Shape == Plan::Coil ? AimCoil(Now) : Aim(Now, Seconds);
	const int Steps = std::max(1, int(std::ceil(std::min(Seconds, .12) * 120.)));
	const double Dt = std::min(Seconds, .12) / Steps;
	for (int K = 0; K < Steps; ++K)
	{
		Moment Part_ = Now;
		const double U = double(K + 1) / Steps;
		Part_.Place = Mix(Prior, Place, U);
		Part_.Yaw = PriorYaw + Wrap(Now.Yaw - PriorYaw) * U;
		const double Loose = 2. * Pi * (3.6 - 1.5 * Heavy);
		for (int I = 0; I < 7; ++I)
		{
			const double W = I == 6 ? Loose * 1.5 : Loose;
			Knock[I].V += (-Knock[I].X * W * W - Knock[I].V * 2. * (.34 + .22 * Heavy) * W) * Dt;
			Knock[I].X += Knock[I].V * Dt;
		}
		Stagger = Stagger * std::exp(-Dt * 2.6);
		if (Shape == Plan::Chain) { Slither(Part_, Dt, Ground); continue; }
		// The stiffest of these springs would run away at one step per tick.
		for (int Fine = 0; Fine < 3; ++Fine) for (int I = 0; I < ChannelCount; ++I)
		{
			// The further from the hips, the later it arrives and the more it overshoots.
			const bool Far = (I >= EP && I <= JAW) || I == CLAW || I == WING || I >= LIMB;
			const double W = 2. * Pi * Stiffness * (Far ? .88 : 1.), Z = Far ? .66 : .78;
			Flow[I].V += ((Goal[I] - Flow[I].X) * W * W - Flow[I].V * 2. * Z * W) * (Dt / 3.);
			Flow[I].X += Flow[I].V * (Dt / 3.);
			Now_[I] = Flow[I].X;
		}
		if (Shape == Plan::Coil) { TailLag = Mix(TailLag, Clip(TurnRate, -80., 80.), 1. - std::exp(-Dt * 2.)); if (K + 1 == Steps) PoseCoil(Part_); continue; }
		Walk(Part_, Dt, Ground);
		if (Trailers.size() || K + 1 == Steps) { Trunk(Part_, Ground); Drag(Part_, Dt, Ground); }
	}
	if (Shiver != 0.)
	{
		const Vec Jolt = (Size(BlowWay) > .1 ? BlowWay : Vec{ 1., 0., 0. }) * (Shiver * (1.6 - .8 * Heavy));
		for (size_t I = 0; I < At.size(); ++I) At[I] += Jolt;
	}
	if (Now.State == MonsterState::Dead && LastState == MonsterState::Dead && Now.Frame / 60. > .5 * (.8 + .55 * Heavy) && LastThud == 0.) { Thud = std::max(Thud, .15 + .6 * Heavy); LastThud = 1.; }
	if (Now.State != MonsterState::Dead) LastThud = 0.;
	Last = Now.Place; LastYaw = Now.Yaw; LastState = Now.State;
}

#include "Creatures/DragonMotion.inl"
}
