#pragma once

// The night march across Blackthorn Moor: who walks where. Plain C++ without Unreal types, so the same code can be
// drawn outside the game. Metres from the stop "Blackthorn Moor", x along the road, y to its right.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace DBMarch
{
	enum Kind { Wolf, Spider, Boar, Bull, Ghoul, Skulker, Axeman, Wendigo, KindCount };
	struct FGait { const char* Name; double Stride, Girth; };	// metres walked in one turn of the walk, room it takes
	constexpr FGait Gaits[KindCount] = {
		{ "march_wolf", 1.687, 1.1 }, { "march_spider", 2.34, 1.4 }, { "march_boar", 1.634, 1.5 }, { "march_bull", .902, 1.9 },
		{ "march_ghoul", 1.716, 1.2 }, { "march_skulker", 1.23, 1.1 }, { "march_axeman", 1.119, 1.1 }, { "march_wendigo", 2.457, 1.6 } };

	constexpr double Pace = 1.35;		// metres a second, everyone alike
	// Down the long slope, through the hollow beside the road and away behind the traveller.
	struct FKnot { double X, Y, Half; };
	constexpr FKnot Way[] = { { 216., 56., 45. }, { 180., 51., 41. }, { 145., 44., 35. }, { 108., 36., 27. }, { 74., 27., 19. }, { 44., 19.5, 11.5 }, { 14., 17.5, 9.5 }, { -22., 26., 12. }, { -58., 48., 19. }, { -80., 62., 22. } };
	constexpr int Knots = int(sizeof(Way) / sizeof(Way[0]));

	struct FSpot { double X, Y, DX, DY, Half; };
	inline double Smooth(double A, double B, double X) { const double T = std::clamp((X - A) / (B - A), 0., 1.); return T * T * (3. - 2. * T); }
	inline double Reach()
	{
		double L = 0.;
		for (int I = 1; I < Knots; ++I) L += std::hypot(Way[I].X - Way[I - 1].X, Way[I].Y - Way[I - 1].Y);
		return L;
	}
	/** The middle of the host after Run metres, with its heading. Rounded at the knots. */
	inline FSpot Along(double Run)
	{
		auto Plain = [](double R)
		{
			int I = 1;
			for (; I < Knots - 1; ++I)
			{
				const double L = std::hypot(Way[I].X - Way[I - 1].X, Way[I].Y - Way[I - 1].Y);
				if (R <= L) break;
				R -= L;
			}
			const double L = std::hypot(Way[I].X - Way[I - 1].X, Way[I].Y - Way[I - 1].Y), T = R / L;
			return FKnot{ Way[I - 1].X + (Way[I].X - Way[I - 1].X) * T, Way[I - 1].Y + (Way[I].Y - Way[I - 1].Y) * T, Way[I - 1].Half + (Way[I].Half - Way[I - 1].Half) * T };
		};
		FKnot Mean{ 0., 0., 0. };
		for (int K = -2; K <= 2; ++K) { const FKnot At = Plain(Run + 5. * K); Mean.X += At.X * .2; Mean.Y += At.Y * .2; Mean.Half += At.Half * .2; }
		const FKnot A = Plain(Run - 12.), B = Plain(Run + 12.);
		const double L = std::hypot(B.X - A.X, B.Y - A.Y);
		return { Mean.X, Mean.Y, (B.X - A.X) / L, (B.Y - A.Y) / L, Mean.Half };
	}

	struct FMarcher { int Who; double Start, Lane, Size, Turn, Sway; };
	struct FStone { double X, Y, R; };
	struct FPlace { double X, Y, Yaw, Cycle, Fade; };

	/** Loose ranks: nobody on anybody's heels, the tall ones in the middle, the wolves ahead on the wings. */
	inline std::vector<FMarcher> Muster(int Count = 190)
	{
		std::vector<FMarcher> Out;
		uint64_t State = 0x9E3779B97F4A7C15ull;
		auto Dice = [&State] { State ^= State << 13; State ^= State >> 7; State ^= State << 17; return double(State >> 11) / 9007199254740992.; };
		const double Long = Reach();
		// Of every sixteen. The bulls and the antlered ones are few, and seen from far.
		constexpr int Mix[16] = { Wolf, Axeman, Ghoul, Wolf, Spider, Skulker, Axeman, Boar, Wolf, Ghoul, Bull, Skulker, Spider, Axeman, Wolf, Skulker };
		for (int I = 0, Tall = 0; int(Out.size()) < Count && I < Count * 60; ++I)
		{
			FMarcher M;
			const int N = int(Out.size());
			M.Who = N % 15 == 6 ? int(Wendigo) : Mix[(N * 5 + Tall) % 16];
			M.Start = Long * Dice();
			M.Lane = (2. * Dice() - 1.) * (M.Who == Wendigo ? .55 : M.Who == Wolf ? 1. : .9);
			if (M.Who == Wolf && std::abs(M.Lane) < .35) M.Lane += M.Lane < 0. ? -.4 : .4;
			M.Size = (M.Who == Wendigo ? .92 : .88) + .26 * Dice();
			M.Turn = Dice();
			M.Sway = 6.283 * Dice();
			bool Room = true;
			for (const FMarcher& O : Out)
			{
				double Lag = std::abs(O.Start - M.Start);
				Lag = std::min(Lag, Long - Lag);
				const double Apart = std::hypot(Lag, (O.Lane - M.Lane) * 15.);
				if (Apart < 1.1 * (Gaits[O.Who].Girth + Gaits[M.Who].Girth) + .6) { Room = false; break; }
				if (O.Who == Wendigo && M.Who == Wendigo && Lag < 15.) { Room = false; break; }
			}
			if (!Room) continue;
			if (M.Who == Wendigo) ++Tall;
			Out.push_back(M);
		}
		return Out;
	}

	/** Where a marcher is after Walked metres, stepping round trunks and rocks. */
	inline FPlace Where(const FMarcher& M, double Walked, const std::vector<FStone>& Stones)
	{
		const double Long = Reach();
		double Run = std::fmod(M.Start + Walked, Long);
		auto Point = [&](double R, double& X, double& Y)
		{
			const FSpot S = Along(R);
			double Side = M.Lane * S.Half + 1.3 * std::sin(R * .11 + M.Sway) + .7 * std::sin(R * .031 + 2. * M.Sway);
			for (const FStone& Rock : Stones)
			{
				const double AX = Rock.X - S.X, AY = Rock.Y - S.Y, Ahead = AX * S.DX + AY * S.DY;
				if (std::abs(Ahead) > 9.) continue;
				const double Off = Side - (AY * S.DX - AX * S.DY), Need = Rock.R + Gaits[M.Who].Girth;
				if (std::abs(Off) < Need) Side += (Off < 0. ? -1. : 1.) * (Need - std::abs(Off)) * (1. - Smooth(1.5, 9., std::abs(Ahead)));
			}
			X = S.X - S.DY * Side;
			Y = S.Y + S.DX * Side;
			// The road and its fences are left alone.
			Y = std::max(Y, 7.6 + .8 * std::sin(M.Sway));
		};
		FPlace P;
		double BX, BY;
		Point(Run, P.X, P.Y);
		Point(Run + .8, BX, BY);
		P.Yaw = std::atan2(BY - P.Y, BX - P.X) * 57.29577951308232;
		P.Cycle = std::fmod(M.Turn + (M.Start + Walked) / (Gaits[M.Who].Stride * M.Size), 1.);
		P.Fade = Smooth(0., 16., Run) * (1. - Smooth(Long - 18., Long - 2., Run));
		return P;
	}
}
