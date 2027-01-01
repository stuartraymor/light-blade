#include "Player/HeroWeight.h"

#include <algorithm>
#include <cmath>

namespace dbweight
{
using dblade::HeroState;
using dblade::Move;

namespace
{
	constexpr double Pi = 3.14159265358979, Degree = Pi / 180.;
	double Clip(double X, double A, double B) { return X < A ? A : X > B ? B : X; }
	double Smooth(double A, double B, double X) { const double T = Clip((X - A) / (B - A), 0., 1.); return T * T * (3. - 2. * T); }
	double Mix(double A, double B, double T) { return A + (B - A) * T; }
	double Out(double T) { T = 1. - Clip(T, 0., 1.); return 1. - T * T * T; }
	double Dot(Vec A, Vec B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
	double Size(Vec A) { return std::sqrt(Dot(A, A)); }
	Vec Unit(Vec A, Vec Else) { const double S = Size(A); return S > 1e-6 ? A * (1. / S) : Else; }
	Vec Cross(Vec A, Vec B) { return { A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X }; }
	Spin About(Vec Axis, double Angle) { const double S = std::sin(Angle * Degree * .5); return { Axis.X * S, Axis.Y * S, Axis.Z * S, std::cos(Angle * Degree * .5) }; }
	/** Nose up, turned right, right side down. */
	Spin Turned(double Pitch, double Yaw, double Roll) { return About({ 0., 0., 1. }, Yaw) * About({ 0., -1., 0. }, Pitch) * About({ -1., 0., 0. }, Roll); }
	Spin Between(Vec A, Vec B)
	{
		const double D = Dot(A, B);
		if (D < -.9999) return About({ 0., 0., 1. }, 180.);
		const Vec C = Cross(A, B);
		const double N = std::sqrt(Dot(C, C) + (1. + D) * (1. + D));
		return { C.X / N, C.Y / N, C.Z / N, (1. + D) / N };
	}
	Spin Part(const Spin& Q, double T)
	{
		const double S = Q.W < 0. ? -1. : 1., W = 1. + (std::fabs(Q.W) - 1.) * T;
		const double N = std::sqrt((Q.X * Q.X + Q.Y * Q.Y + Q.Z * Q.Z) * T * T + W * W);
		return { Q.X * S * T / N, Q.Y * S * T / N, Q.Z * S * T / N, W / N };
	}
	double Wrap(double A) { A = std::fmod(A, 360.); return A > 180. ? A - 360. : A < -180. ? A + 360. : A; }

	// The frames of the authored clips: fully drawn back, blade on the target, end of the cut, back on guard.
	struct Marks { double Drawn, Crossing, Spent, Guard; };
	bool Find(Move M, Marks& Out_)
	{
		switch (M)
		{
		case Move::Light1: Out_ = { 8., 12.25, 18., 32. }; return true;
		case Move::Light2: Out_ = { 6.6, 10., 17., 31. }; return true;
		case Move::Light3: Out_ = { 10., 14., 24., 39. }; return true;
		case Move::Heavy: case Move::ChargedHeavy: case Move::Finisher: Out_ = { 16., 21., 32., 52. }; return true;
		case Move::Palm: Out_ = { 5., 8.4, 11., 21. }; return true;
		case Move::Kick: Out_ = { 7., 10.4, 15., 26. }; return true;
		case Move::Crescent: Out_ = { 11., 15.5, 26., 42. }; return true;
		default: return false;
		}
	}
}
double SwingClock(Move M, double Frame)
{
	Marks K;
	if (!Find(M, K)) return -1.;
	const auto& Data = dblade::GetMove(M);
	const double Hit = Data.Startup, Length = Data.Length();
	if (Frame <= Hit)
	{
		// Draw back at once, hang there, then everything goes in the last few frames.
		const double Snap = Clip(Hit * .42, 3., 6.), Coil = Hit - Snap;
		// A light cut is snatched back; a heavy one has to be hauled.
		const double Haul = Hit > 12. ? Smooth(-.12, .92, Frame / Coil) : Mix(Out(Frame / (Coil * .8)), Smooth(0., .8, Frame / Coil), .5);
		if (Frame < Coil) return K.Drawn * (.95 * Haul + .05 * Frame / Coil) * (Frame > 0. ? 1. : 0.);
		const double U = (Frame - Coil) / Snap;
		return Mix(K.Drawn, K.Crossing, std::pow(U, 1.8));
	}
	// The cut runs on past the target and is slow to come back from.
	const double Run = Data.Active + 2., Rest = M == Move::Heavy || M == Move::ChargedHeavy || M == Move::Finisher ? .34 : .20;
	if (Frame < Hit + Run) { const double U = (Frame - Hit) / Run; return Mix(K.Crossing, K.Spent, 1. - (1. - U) * (1. - U)); }
	const double From = Hit + Run + Rest * (Length - Hit - Run);
	return Mix(K.Spent, K.Guard, Smooth(From, Length, Frame) * .96 + .04 * Clip((Frame - Hit - Run) / (Length - Hit - Run), 0., 1.));
}

bool HeroWeight::Swing(Move M, Pose& Coil, Pose& Hit, Pose& Through)
{
	//          forward side up   hip pitch yaw roll  chest pitch yaw roll  head
	double Scale = 1.;
	switch (M)
	{
	case Move::Light1: // from the right shoulder down to the left
		Coil = { -4., 1.5, -2., 2., 5., 1., 3., 8., 3., 0., 0. };
		Hit = { 8., -1., -5., -4., -9., 0., -6., -2., -3., 0., 0. };
		Through = { 9., -2., -7., -5., -7., -2., -8., -10., -5., 0., 0. };
		break;
	case Move::Light2: // back across from the left
		Coil = { -2., -1.5, -3., 1., -5., -1., 1., -7., -3., 0., 0. };
		Hit = { 8., 1., -4., -3., 9., 0., -3., 2., 2., 0., 0. };
		Through = { 9., 2., -4., -3., 7., 1., -3., 11., 4., 0., 0. };
		break;
	case Move::Light3: // overhead, both hands
		Coil = { -5., 0., 3., 4., 2., 0., 8., 3., 0., 0., 0. };
		Hit = { 9., 0., -4., -4., -2., 0., -7., -2., 0., 0., 0. };
		Through = { 9., 0., -5., -4., -1., 0., -8., -3., 0., 0., 0. };
		break;
	case Move::Finisher: Scale = 1.25; [[fallthrough]];
	case Move::Heavy: case Move::ChargedHeavy: // the whole body unwinds, hips first
		Coil = { -8., 3., -7., 3., 9., 3., 2., 12., 4., 0., 0. };
		Hit = { 11., -1., -8., -5., -13., -1., -6., -3., -3., 0., 0. };
		Through = { 14., -4., -6., -4., -10., -4., -5., -14., -6., 0., 0. };
		if (M == Move::ChargedHeavy) Scale = 1.15;
		break;
	case Move::Palm: // left hand from the hip
		Coil = { -3., -1., -2., 0., -4., 0., 1., -5., 0., 0., 0. };
		Hit = { 9., 1., -5., -4., 8., 0., -5., 5., 0., 0., 0. };
		Through = { 9., 1., -5., -4., 6., 0., -5., 8., 1., 0., 0. };
		break;
	case Move::Kick:
		Coil = { -3., -1., 0., 2., 3., 0., -2., -3., 0., 0., 0. };
		Hit = { 6., -2., -1., 5., -6., -2., 6., 5., -2., 0., 0. };
		Through = { 6., -2., -2., 4., -5., -2., 4., 4., -2., 0., 0. };
		break;
	case Move::Crescent: // rising, from the left hip
		Coil = { -4., -2., -7., -3., -6., -2., -4., -8., -4., 0., 0. };
		Hit = { 8., 1., 2., 2., 9., 1., 3., 3., 2., 0., 0. };
		Through = { 7., 2., 3., 4., 7., 2., 7., 10., 4., 0., 0. };
		break;
	case Move::LightLance: // the recoil of letting it go
		Coil = { -4., 0., -4., 2., 3., 0., 2., 4., 0., 0., 0. };
		Hit = { -7., 0., -5., 3., 0., 0., 7., 3., 0., 0., 0. };
		Through = { 2., 0., -3., -1., 0., 0., -2., 0., 0., 0., 0. };
		break;
	default: return false;
	}
	for (Pose* P : { &Coil, &Hit, &Through }) for (double& X : *P) X *= Scale;
	return true;
}

void HeroWeight::Struck(Vec Away, double Force)
{
	const double C = std::cos(-Yaw * Degree), S = std::sin(-Yaw * Degree);
	const Vec D = Unit(Vec{ Away.X * C - Away.Y * S, Away.X * S + Away.Y * C, 0. }, { -1., 0., 0. });
	Force = Clip(Force, .1, 1.5);
	Push = D;
	Knock[FWD].V += D.X * 420. * Force; Knock[SIDE].V += D.Y * 420. * Force; Knock[UP].V -= 120. * Force;
	// The chest is thrown away from the blow and the head goes after it.
	const double Twist = D.Y >= 0. ? 1. : -1.;
	Knock[HIPP].V -= D.X * 110. * Force; Knock[HIPR].V += D.Y * 140. * Force;
	Knock[CHESTP].V -= D.X * 620. * Force; Knock[CHESTR].V += D.Y * 560. * Force; Knock[CHESTY].V += Twist * 330. * Force;
	Knock[HEADP].V -= D.X * 560. * Force; Knock[HEADY].V -= Twist * 330. * Force;
	Effort = std::min(1., Effort + .35 * Force);
}

HeroLean HeroWeight::Advance(const HeroMoment& Now, double Seconds)
{
	const double Far = Size(Now.Place - Last);
	if (bFresh || Far > 400.)
	{
		bFresh = false; Seconds = 0.; Last = Now.Place; LastYaw = Now.Yaw; Velocity = Push = Vec{}; YawRate = 0.;
		Flow = {}; Knock = {};
	}
	Yaw = Now.Yaw;
	Seconds = std::min(Seconds, .12);
	const bool Whole = Now.State != HeroState::Dodging && Now.State != HeroState::Dead;
	if (Now.Held) { Shiver = Shiver > 0. ? -1. : 1.; Seconds = 0.; } else Shiver = 0.;

	Vec Gain;
	if (Seconds > 0.)
	{
		const Vec Raw = Vec{ Now.Place.X - Last.X, Now.Place.Y - Last.Y, 0. } * (1. / Seconds), Before = Velocity;
		Velocity = Velocity + (Raw - Velocity) * (1. - std::exp(-Seconds * 9.));
		YawRate = Mix(YawRate, Wrap(Now.Yaw - LastYaw) / Seconds, 1. - std::exp(-Seconds * 7.));
		const Vec D = (Velocity - Before) * (1. / Seconds);
		const double C = std::cos(-Now.Yaw * Degree), S = std::sin(-Now.Yaw * Degree);
		Gain = { D.X * C - D.Y * S, D.X * S + D.Y * C, 0. };
		Last = Now.Place; LastYaw = Now.Yaw;
	}
	const double Speed = Size(Velocity);
	const double Work = Now.State == HeroState::Attacking ? .9 : Now.State == HeroState::Dodging ? .8 : Smooth(420., 640., Speed) * .8 + (1. - Now.Stamina) * .9;
	Effort = Mix(Effort, Clip(Work, 0., 1.), 1. - std::exp(-Seconds * (Work > Effort ? .55 : .22)));
	Age += Seconds; Breath += Seconds * (.24 + .62 * Effort);

	Pose Goal{};
	double Rate = 5.;
	Pose Coil{}, Hit{}, Through{};
	if (Now.State == HeroState::Attacking && Swing(Now.Move, Coil, Hit, Through))
	{
		const auto& Data = dblade::GetMove(Now.Move);
		const double Snap = Clip(Data.Startup * .42, 3., 6.), F = Now.Frame, End = Data.Startup + Data.Active, Length = Data.Length();
		// The hips let go two frames before the blade does.
		const double Go = Smooth(Data.Startup - Snap - 1.5, Data.Startup - .5, F), Draw = Out(F / std::max(2., Data.Startup - Snap)) * (1. - Go);
		const double Past = Smooth(Data.Startup, End, F), Back = Smooth(End + .25 * Data.Recovery, Length, F);
		for (int I = 0; I < Count; ++I) Goal[I] = Coil[I] * Draw + Mix(Hit[I], Through[I], Past) * Go * (1. - Back);
		Rate = F < Data.Startup - Snap ? 6. : F < End ? 13. : 4.;
	}
	else if (Now.State == HeroState::Warding)
	{
		Goal[FWD] = -3.; Goal[UP] = -5.; Goal[HIPP] = -2.; Goal[CHESTP] = -5.; Rate = 9.;
	}
	else if (Now.State == HeroState::Ready)
	{
		// Weight thrown into a start, a stop and a turn.
		Goal[HIPP] -= Clip(Gain.X * .0065, -5., 6.); Goal[CHESTP] -= Clip(Gain.X * .0045, -5., 5.) + 2.5 * Smooth(420., 640., Speed);
		const double Bank = Clip(YawRate * Speed * .000055, -9., 9.);
		Goal[HIPR] += Bank * .7; Goal[CHESTR] += Bank * .4 + Clip(Gain.Y * .003, -4., 4.); Goal[SIDE] += Bank * .35;
		Goal[HEADY] += Clip(YawRate * .05, -14., 14.); Goal[CHESTY] += Clip(YawRate * .02, -6., 6.);
		if (Speed < 40.) { Goal[SIDE] += 1.1 * std::sin(Age * .71); Goal[HIPR] += .8 * std::sin(Age * .71); Goal[CHESTY] += .9 * std::sin(Age * .43); }
		else if (Speed > 300.) Goal[UP] -= 1.5;
	}
	if (Whole)
	{
		// Hurt, it shows in the back before anything else.
		const double Hurt = 1. - Smooth(.12, .42, Now.Health);
		Goal[CHESTP] -= 6. * Hurt * (Now.State == HeroState::Ready ? 1. : .3); Goal[UP] -= 2.5 * Hurt; Goal[HEADP] += 3. * Hurt;
	}

	for (int K = 0; K < std::max(1, int(std::ceil(Seconds * 300.))) && Seconds > 0.; ++K)
	{
		const double Dt = Seconds / std::max(1, int(std::ceil(Seconds * 300.)));
		for (int I = 0; I < Count; ++I)
		{
			// The chest arrives after the hips, the head after the chest.
			const double W = 2. * Pi * Rate * (I < CHESTP ? 1. : .8), Z = I < CHESTP ? .80 : .68;
			Flow[I].V += ((Goal[I] - Flow[I].X) * W * W - Flow[I].V * 2. * Z * W) * Dt; Flow[I].X += Flow[I].V * Dt;
			const double Q = 2. * Pi * (I >= HEADP ? 3.6 : 2.7);
			Knock[I].V += (-Knock[I].X * Q * Q - Knock[I].V * 2. * .42 * Q) * Dt; Knock[I].X += Knock[I].V * Dt;
		}
	}

	HeroLean L;
	// A roll and a fall belong to the clip alone. Let go over a few frames, not at once.
	Share = Clip(Share + (Whole ? 1. : -1.) * Seconds / .09, 0., 1.);
	L.Active = Share > .001;
	if (!L.Active) return L;
	const auto At = [&](int I) { return Flow[I].X + Knock[I].X; };
	const double In = std::sin(Breath * 2. * Pi), Deep = .5 + 2.4 * Effort;
	const double Jar = Shiver * (Now.State == HeroState::Attacking ? .8 : 1.2);
	L.Shift = { Clip(At(FWD), -24., 24.) + Push.X * Jar, Clip(At(SIDE), -20., 20.) + Push.Y * Jar, Clip(At(UP) - .5 * Effort * In, -24., 5.) };
	L.Hips = Turned(Clip(At(HIPP), -16., 16.), Clip(At(HIPY), -22., 22.), Clip(At(HIPR), -14., 14.));
	L.Chest = Turned(Clip(At(CHESTP) + In * Deep, -32., 28.), Clip(At(CHESTY) + Jar * .7, -30., 30.), Clip(At(CHESTR), -24., 24.));
	// The eyes stay on the enemy while the body turns under them.
	const double Level = Now.State == HeroState::Attacking || Now.State == HeroState::Warding ? .8 : .45;
	const double Pitch = -(At(HIPP) + At(CHESTP) + In * Deep) * Level + At(HEADP), Turn = -(Flow[HIPY].X + Flow[CHESTY].X) * Level + At(HEADY), Roll = -(At(HIPR) + At(CHESTR)) * Level;
	L.Neck = Turned(Clip(Pitch, -34., 34.) * .4, Clip(Turn, -34., 34.) * .4, Clip(Roll, -24., 24.) * .4);
	L.Head = Turned(Clip(Pitch, -34., 34.) * .6, Clip(Turn, -34., 34.) * .6, Clip(Roll, -24., 24.) * .6);
	L.Shoulders = (.5 + .5 * In) * (.6 + 3.4 * Effort) * Share;
	if (Share < 1.)
	{
		L.Shift = L.Shift * Share;
		for (Spin* Q : { &L.Hips, &L.Chest, &L.Neck, &L.Head }) *Q = Part(*Q, Share);
	}
	return L;
}

void Carry(const HeroLean& L, std::array<HeroBone, HeroJointCount>& B)
{
	if (!L.Active) return;
	const auto Was = B;
	const auto Hang = [&](int Child, int Parent, const Spin& Up, const Spin& Own)
	{
		B[Child].At = B[Parent].At + Up * (Was[Child].At - Was[Parent].At);
		B[Child].Turn = Own * Was[Child].Turn;
	};
	B[Pelvis].At += L.Shift;
	B[Pelvis].Turn = L.Hips * Was[Pelvis].Turn;
	const Spin Low = L.Hips * Part(L.Chest, .34), Mid = L.Hips * Part(L.Chest, .67), High = L.Hips * L.Chest;
	Hang(SpineLow, Pelvis, L.Hips, Low); Hang(SpineMid, SpineLow, Low, Mid); Hang(SpineHigh, SpineMid, Mid, High);
	const Spin Neck = High * L.Neck;
	Hang(NeckBone, SpineHigh, High, Neck); Hang(HeadBone, NeckBone, Neck, Neck * L.Head);
	Hang(CollarL, SpineHigh, High, High * About({ 1., 0., 0. }, L.Shoulders)); Hang(CollarR, SpineHigh, High, High * About({ -1., 0., 0. }, L.Shoulders));

	for (int Side = 0; Side < 2; ++Side)
	{
		const int T = Side ? ThighR : ThighL, C = T + 1, F = T + 2;
		Hang(T, Pelvis, L.Hips, L.Hips);
		// The foot has not moved. Bend the knee the way the clip bends it, until the leg reaches.
		const double A = Size(Was[C].At - Was[T].At), G = Size(Was[F].At - Was[C].At);
		const Vec Line0 = Was[F].At - B[T].At, OldLine = Unit(Was[F].At - Was[T].At, { 0., 0., -1. });
		const double D = Clip(Size(Line0), std::fabs(A - G) + .5, (A + G) * .9985);
		const Vec Line = Unit(Line0, { 0., 0., -1. });
		const Spin Lean_ = Between(OldLine, Line);
		Vec Pole = Lean_ * (Was[C].At - Was[T].At); Pole = Pole - Line * Dot(Pole, Line);
		// A knee nearly straight in the clip has no side of its own; it goes forward, over the toes.
		const Vec Ahead = Vec{ 1., 0., 0. } - Line * Line.X;
		Pole = Unit(Pole + Ahead * Clip(3. - Size(Pole), 0., 3.), Ahead);
		const double Along = (A * A + D * D - G * G) / (2. * D), Aside = std::sqrt(std::max(0., A * A - Along * Along));
		const Vec Knee = B[T].At + Line * Along + Pole * Aside, Ankle = B[T].At + Line * D;
		B[T].Turn = Between(Unit(Was[C].At - Was[T].At, Line), Unit(Knee - B[T].At, Line)) * Was[T].Turn;
		B[C].At = Knee;
		B[C].Turn = Between(Unit(Was[F].At - Was[C].At, Line), Unit(Ankle - Knee, Line)) * Was[C].Turn;
		B[F].At = Ankle;
	}
}
}
