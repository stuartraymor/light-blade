// The dragon of the flooded cathedral. Included by MonsterMotion.cpp.
// It is rooted where its neck leaves the water: eleven links rise to the skull, nineteen lie behind in
// loops, and four arms hang from the breast. Every bone keeps its length, so only turns are needed.
// The pose channels are read differently here:
//   HX sinks the whole body (centimetres / 100), HP leans the lower neck back, CP the upper neck, EP the skull,
//   HW, CW and EW turn the same three to the right, HR and ER roll, and for each arm (upper left, upper right,
//   lower left, lower right) LX brings it forward, LZ lifts it, LY closes the elbow and LPITCH bends the wrist, in degrees.

void Body::BuildCoil()
{
	const int Count = int(Skeleton.size());
	Neck.clear(); Tail_.clear();
	for (auto& Arm : Arms) for (int& B : Arm) B = -1;
	std::vector<std::pair<int, int>> Links;
	for (int I = 0; I < Count; ++I) if (Starts(Skeleton[I].Name, "spine_")) Links.push_back({ std::atoi(Skeleton[I].Name.c_str() + 6), I });
	std::sort(Links.begin(), Links.end());
	Skull = Find("head"); Hips = Find("root");
	const int Base = 11;
	for (int K = int(Links.size()) - 1; K >= 0; --K) if (Links[K].first < Base) Neck.push_back(Links[K].second);
	for (const auto& L : Links) if (L.first >= Base) Tail_.push_back(L.second);
	if (Skull < 0 || Hips < 0 || Neck.size() < 6 || Tail_.size() < 6) { Skeleton.clear(); return; }
	const char* Rows[2] = { "hi", "lo" };
	const char* Sides[2] = { "_l", "_r" };
	for (int R = 0; R < 2; ++R) for (int S = 0; S < 2; ++S)
	{
		const std::string End = std::string("_") + Rows[R] + Sides[S];
		int* Arm = Arms[R * 2 + S];
		Arm[0] = Find(("upperarm" + End).c_str()); Arm[1] = Find(("lowerarm" + End).c_str());
		Arm[2] = Find(("hand" + End).c_str()); Arm[3] = Find(("finger0" + End).c_str());
	}
	Moves[Hips] = true;
	Leg = 100.; Girth = 60.;
	Guards.assign(1, Guard());
	Under.assign(Count, -1);
}

Pose Body::AimCoil(const Moment& Now) const
{
	const auto Arm = [](Pose& P, int Which, double Ahead, double Lift, double Elbow, double Wrist = 0.)
	{
		P[dbmotion::At(Which, LX)] = Ahead; P[dbmotion::At(Which, LZ)] = Lift; P[dbmotion::At(Which, LY)] = Elbow; P[dbmotion::At(Which, LPITCH)] = Wrist;
	};
	const double Slow = std::sin(Age * .9), Sway = std::sin(Age * .55 + .6), Inhale = std::sin(Age * 1.25);
	// Breathing and the slow weaving of a snake that has all the time in the world.
	Pose P = Key({ {HP, 2. + 1.6 * Inhale}, {HW, 5. * Sway}, {CP, -2. + 2.4 * Slow}, {CW, -7. * Sway}, {EP, -1.5 * Slow}, {EW, 3. * std::sin(Age * .8)}, {JAW, -18. + 4. * Inhale}, {HR, 2. * Slow} });
	for (int A = 0; A < 4; ++A)
	{
		const double T = Age * (.8 + .07 * A) + A * 1.9;
		Arm(P, A, 7. * std::sin(T), 5. * std::sin(T * 1.3 + 1.), 6. * std::sin(T * .9), 8. * std::sin(T * 1.1));
	}
	const double T = Now.Frame / 60.;
	switch (Now.State)
	{
	case MonsterState::Rest: case MonsterState::Return:
		// Only the crown, the eyes and the ridges of the back stand out of the water.
		P.Add(Key({ {HX, -2.55 + .10 * Inhale}, {HP, -14}, {CP, -26}, {EP, 34}, {JAW, -16} }), Now.State == MonsterState::Rest ? 1. - .25 * Now.Watch : .7);
		for (int A = 0; A < 4; ++A) Arm(P, A, 10., -36., 30., 20.);
		P[EW] += .6 * Now.Stare; P[ER] += Now.Tilt * .5;
		break;
	case MonsterState::Suspect:
	{
		// It comes up out of the water and roars.
		const double Up = Smooth(0., .45, T), Roar = Smooth(.25, .5, T) * (1. - Smooth(.92, 1.05, T));
		P[HX] = -1.4 * (1. - Up) + .25 * Roar;
		P.Add(Key({ {HP, 12}, {CP, 20}, {EP, 6}, {JAW, 62}, {EW, 5. * std::sin(Age * 31.)} }), Roar);
		for (int A = 0; A < 4; ++A) Arm(P, A, -18. * Roar, (A < 2 ? 34. : 18.) * Roar, 12. * Roar, -24. * Roar);
		break;
	}
	case MonsterState::Engage: break;
	case MonsterState::Windup: case MonsterState::Strike: case MonsterState::Recover:
	{
		Pose A, C, F; double Release = 7.;
		switch (Now.Attack)
		{
		default:
			A = Key({ {HP, 8}, {HW, 15}, {CP, 8}, {CW, 10}, {EP, 2}, {EW, -14}, {JAW, 8}, {HR, -6} });
			Arm(A, 1, -32., 44., 34., -30.); Arm(A, 0, 24., -4., 26.); Arm(A, 3, -10., 8., 20.); Arm(A, 2, 10., 0., 20.);
			C = Key({ {HP, -22}, {HW, -14}, {CP, -12}, {CW, -8}, {EP, 16}, {EW, 10}, {JAW, 30}, {HR, 8} });
			Arm(C, 1, 78., -26., 4., 22.); Arm(C, 0, -22., 16., 30.); Arm(C, 3, 30., -8., 10.); Arm(C, 2, -12., 4., 20.);
			F = Key({ {HP, -25}, {HW, -24}, {CP, -12}, {CW, -12}, {EP, 14}, {EW, 18}, {JAW, 10}, {HR, 11} });
			Arm(F, 1, 104., -50., 16., 36.); Arm(F, 0, -30., 20., 34.); Arm(F, 3, 40., -14., 14.); Arm(F, 2, -16., 6., 20.);
			break;
		case 2:
			A = Key({ {HP, 12}, {CP, 30}, {EP, -14}, {JAW, 26}, {EW, 4.} });
			for (int I = 0; I < 4; ++I) Arm(A, I, -24., 16., 24., -14.);
			C = Key({ {HP, -44}, {CP, -30}, {EP, 50}, {JAW, 50} });
			for (int I = 0; I < 4; ++I) Arm(C, I, 38., -8., 16., 10.);
			F = Key({ {HP, -46}, {CP, -34}, {EP, 44}, {EW, 16. * std::sin(Age * 24.)}, {JAW, -30} });
			for (int I = 0; I < 4; ++I) Arm(F, I, 30., -12., 20., 14.);
			Release = 6.;
			break;
		case 3:
			A = Key({ {HX, .5}, {HP, 16}, {CP, 16}, {EP, 2}, {JAW, 44} });
			for (int I = 0; I < 4; ++I) Arm(A, I, 10., I < 2 ? 66. : 40., 18., -34.);
			C = Key({ {HX, -.2}, {HP, -40}, {CP, -20}, {EP, 42}, {JAW, 40} });
			for (int I = 0; I < 4; ++I) Arm(C, I, 66., I < 2 ? -38. : -24., 2., 30.);
			F = Key({ {HX, -.35}, {HP, -46}, {CP, -22}, {EP, 44}, {JAW, 22} });
			for (int I = 0; I < 4; ++I) Arm(F, I, 62., I < 2 ? -48. : -30., 8., 36.);
			Release = 9.;
			break;
		case 4: case 5:
			A = Key({ {HX, .3}, {HP, 12}, {CP, 26}, {EP, -10}, {JAW, 2} });
			for (int I = 0; I < 4; ++I) Arm(A, I, -30., 22., 30., -20.);
			C = Key({ {HX, .1}, {HP, -16}, {CP, -18}, {EP, 20}, {JAW, 58} });
			for (int I = 0; I < 4; ++I) Arm(C, I, 20., 14., 14., -24.);
			F = C;
			F[EW] = 5. * std::sin(Age * 9.); F[EP] += 1.6 * std::sin(Age * 27.); F[JAW] = 54.;
			Release = 7.;
			break;
		}
		if (Lead < 0. && Now.Attack < 2) { A = Mirror(A); C = Mirror(C); F = Mirror(F); }
		if (Now.State == MonsterState::Windup)
		{
			const double Left = Now.Windup - Now.Frame, Draw = Smooth(0., .55, double(Now.Frame) / std::max(1, Now.Windup));
			if (Left > Release) P.Add(A, Draw * (1. + .05 * std::sin(Age * 21.)));
			else P.Add(C, 1.);
		}
		else if (Now.State == MonsterState::Strike)
		{
			const double U = Smooth(.15, .8, double(Now.Frame) / std::max(1, Now.Active));
			P.Add(C, 1. - U); P.Add(F, U);
		}
		else P.Add(F, 1. - Smooth(.10, .75, double(Now.Frame) / std::max(1, Now.Recovery)));
		break;
	}
	case MonsterState::Broken:
	{
		const double Reel = 1. - Smooth(.1, .5, T), Down = Smooth(.2, .7, T) * (1. - Smooth(1.9, 2.4, T));
		P.Add(Key({ {HP, 14}, {CP, 24}, {EW, 22}, {JAW, 34} }), Reel);
		P.Add(Key({ {HX, -.7}, {HP, -38}, {CP, -26}, {EP, 12}, {ER, 16}, {JAW, 14} }), Down);
		for (int A = 0; A < 4; ++A) Arm(P, A, 24. * Down, -36. * Down, 20. * Down, 30. * Down);
		break;
	}
	case MonsterState::Dead:
	{
		// One last scream, then the neck comes down like a tower and the water takes it.
		const double Cry = Smooth(0., .25, T) * (1. - Smooth(.5, .9, T)), Fall = std::pow(Smooth(.45, 1.5, T), 1.6), Under_ = Smooth(3.6, 7.6, T);
		P.Add(Key({ {HP, 16}, {CP, 26}, {EP, 14}, {JAW, 60} }), Cry);
		P.Add(Key({ {HX, -.6}, {HP, -76}, {HR, 24. * FallSide}, {CP, -14}, {EP, 24}, {ER, 30. * FallSide}, {EW, 16. * FallSide}, {JAW, 10} }), Fall);
		P[HX] -= 2.6 * Under_;
		for (int A = 0; A < 4; ++A) Arm(P, A, 12. * Fall, -42. * Fall + 30. * Cry, 26. * Fall, 30. * Fall);
		break;
	}
	}
	// A blow to the body runs up the neck.
	P[HP] += Knock[3].X * .25; P[CP] += Knock[3].X * .35; P[HW] += Knock[4].X * .25; P[CW] += Knock[4].X * .3; P[HR] += Knock[5].X * .25; P[EP] += Knock[6].X * .2;
	return P;
}

void Body::PoseCoil(const Moment&)
{
	const Pose& P = Now_;
	const int Count = int(Skeleton.size());
	std::vector<Spin> Own(Count);
	const int Links = int(Neck.size());
	double Low = 0., High = 0.;
	const auto Share = [&](int K, bool Upper) { const double U = double(K) / (Links - 1); return Upper ? Smooth(.35, .75, U) : 1. - Smooth(.40, .80, U); };
	for (int K = 0; K < Links; ++K) { Low += Share(K, false); High += Share(K, true); }
	for (int K = 0; K < Links; ++K)
	{
		const double A = Share(K, false) / Low, B = Share(K, true) / High, Ripple = 1.1 * std::sin(Age * 1.7 - K * .7);
		Own[Neck[K]] = Turned(P[HP] * A + P[CP] * B, P[HW] * A + P[CW] * B + Ripple, P[HR] * A);
	}
	Own[Skull] = Turned(P[EP], P[EW], P[ER]);
	for (size_t K = 0; K < Tail_.size(); ++K)
	{
		// Loops that slide through the water, never still, and lag behind when it turns.
		const double Wave = std::sin(Age * 1.15 - double(K) * .62), Grow = Smooth(0., 5., double(K));
		Own[Tail_[K]] = Turned(1.5 * Grow * std::sin(Age * .9 - double(K) * .5), 2.6 * Grow * Wave - TailLag * .055 * Grow, 0.);
	}
	for (int A = 0; A < 4; ++A)
	{
		const int* B = Arms[A];
		if (B[0] < 0 || B[1] < 0 || B[2] < 0) continue;
		const double Side = A & 1 ? 1. : -1.;
		const double Ahead = P[dbmotion::At(A, LX)], Lift = P[dbmotion::At(A, LZ)], Elbow = P[dbmotion::At(A, LY)], Wrist = P[dbmotion::At(A, LPITCH)];
		Own[B[0]] = Swing(-Side * Ahead) * Lean(-Side * Lift);
		Own[B[1]] = Swing(-Side * Elbow);
		Own[B[2]] = Tip(-Wrist);
	}
	if (const int Jaw_ = Find("jaw"); Jaw_ >= 0) Own[Jaw_] = Tip(-std::max(-24., P[JAW] * .55));
	for (int I = 0; I < Count; ++I)
	{
		const int Up = Skeleton[I].Parent;
		if (Up < 0) { Turn[I] = Spin(); At[I] = Skeleton[I].Rest; if (I == Hips) At[I].Z += P[HX] * 100.; continue; }
		Turn[I] = Turn[Up] * Own[I];
		At[I] = At[Up] + Turn[Up] * (Skeleton[I].Rest - Skeleton[Up].Rest);
		if (I == Hips) At[I].Z += P[HX] * 100.;
	}
	Muzzle = At[Skull] + Turn[Skull] * Vec{ 62., 0., -14. };
}
