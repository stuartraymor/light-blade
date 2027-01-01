// Build: g++ -std=c++20 -Wall -Wextra Tests/combat_tests.cpp Source/LightBlade/Core/CombatCore.cpp -o combat_tests
#include "../Source/LightBlade/Core/CombatCore.h"
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <vector>
using namespace dblade;

static int Failures = 0;
#define CHECK(X) do { if (!(X)) { std::printf("FAILED line %d: %s\n", __LINE__, #X); ++Failures; } } while (0)

static HeroEvents Run(Hero& H, int N) { HeroEvents L; for (int I = 0; I < N; ++I) { auto E = H.Tick(); if (E.DefenceResolved) L = E; } return L; }

static void Timing()
{
	Hero H; H.Press(Action::Light); H.Tick();
	CHECK(H.Current == Move::Light1);
	int Active = 0; for (int I = 1; I < 100; ++I) if (H.Tick().ActiveStarted) { Active = I; break; }
	CHECK(Active == 9);
	// A press during startup waits in the buffer only 12 frames; Light 1 chains from recovery frame 6 (frame 19).
	Hero B; B.Press(Action::Light); B.Tick(); Run(B, 8); B.Press(Action::Light);
	Run(B, 10); CHECK(B.BufferedAction()==Action::Light);
	B.Tick(); CHECK(B.BufferedAction()==Action::None);
	CHECK(B.Current == Move::Light2);
	Hero C; C.Press(Action::Light); C.Tick(); C.Press(Action::Light); Run(C, 25);
	CHECK(C.Current == Move::Light1); // expired
	CHECK(C.BufferedAction()==Action::None);
	Hero D; D.Press(Action::Light); D.Press(Action::Ward); D.Tick(); CHECK(D.State == HeroState::Warding);
	Hero E; E.Press(Action::Ward); E.Press(Action::Light); E.Tick(); CHECK(E.State == HeroState::Warding);
}

static void ExhaustionRecovery()
{
	Hero H;
	H.Stamina=1.f;
	H.Focus=50.f;
	H.Press(Action::Light);
	CHECK(H.Tick().MoveStarted && H.Current==Move::Light1 && H.Stamina==0.f);

	const int Chain=GetMove(Move::Light1).ChainFrame();
	Run(H,Chain-2);
	H.Stamina+=60.f;
	CHECK(H.Stamina>0.f && !H.CanPay(Action::Light) && !H.CanPay(Action::Crescent));
	for(Action Next : {Action::Light,Action::Crescent})
	{
		Hero Winded=H;
		Winded.Press(Next);
		Run(Winded,2);
		CHECK(Winded.Frame==Chain && Winded.AttackLockFraction()==0.f);
		CHECK(Winded.Current==Move::Light1 && !Winded.CanPay(Next));

		// Clearing exhaustion restores affordability without skipping recovery.
		Hero Restored=H;
		Restored.ClearExhaustion();
		CHECK(Restored.CanPay(Next) && Restored.Stamina==60.f && Restored.Focus==50.f);
		Restored.Press(Next);
		CHECK(!Restored.Tick().MoveStarted && Restored.Current==Move::Light1);
		CHECK(Restored.Frame==Chain-1 && Restored.AttackLockFraction()>0.f);
		CHECK(Restored.Tick().MoveStarted);
		CHECK(Restored.Current==(Next==Action::Light ? Move::Light2 : Move::Crescent));
	}
}

static void SpecialtyTiming()
{
	// Check the radial overlay against the exact tick an attack starts.
	for (Action Guard : {Action::Dodge,Action::Ward})
	{
		Hero H; H.WardHeld=true; H.Press(Guard); H.Tick();
		const int Frames=Guard==Action::Dodge?18:10;
		CHECK(H.AttackLockFraction()==1.f);
		Run(H,Frames-2);
		Hero Released=H;
		Released.WardHeld=false;
		CHECK((Released.AttackLockFraction()==0.f)==(Guard==Action::Ward));
		H.Press(Action::Light);
		CHECK(!H.Tick().MoveStarted && H.AttackLockFraction()>0.f);
		Hero Uninterrupted=H;
		Uninterrupted.ClearBuffer(); Uninterrupted.Tick();
		CHECK(Uninterrupted.AttackLockFraction()==0.f);
		CHECK(H.Tick().MoveStarted && H.Current==Move::Light1);
	}
	{
		Hero H; H.Receive({10,false,0});
		CHECK(Run(H,4).Result==Defence::Hit);
		CHECK(H.State==HeroState::Flinching && H.AttackLockFraction()>0.f);
		Run(H,19-H.Frame);
		CHECK(H.AttackLockFraction()>0.f);
		H.Tick();
		CHECK(H.State==HeroState::Ready && H.AttackLockFraction()==0.f);
	}
	for (Action A : {Action::Light,Action::Heavy,Action::Kick,Action::Palm,
		Action::Crescent,Action::LightLance,Action::Mend,Action::DawnSurge,Action::Finisher})
	{
		Hero H;
		H.Focus=100;
		H.TargetBroken=true;
		const Move Id=H.Resolve(A);
		const auto& Data=GetMove(Id);
		CHECK(H.CanPay(A) && H.AttackLockFraction()==0.f);
		H.Press(A);
		CHECK(H.Tick().MoveStarted && H.Current==Id);
		CHECK(H.Focus==100+std::min(Data.Focus,0.f));
		CHECK(H.AttackLockFraction()==1.f);
		int Activations=0, Contacts=0;
		for(int Frame=1;Frame<Data.ChainFrame();++Frame)
		{
			auto E=H.Tick();
			if(E.MeleeActive)
			{
				CHECK(Frame>=Data.Startup && Frame<Data.Startup+Data.Active);
				++Contacts;
			}
			if(E.ActiveStarted) { ++Activations; CHECK(Frame==Data.Startup); }
			CHECK(H.AttackLockFraction()>0.f);
		}
		CHECK(Activations==1);
		const bool Melee=Data.Damage>0 && Id!=Move::Crescent && Id!=Move::LightLance;
		CHECK(Contacts==(Melee ? Data.Active : 0));
		Hero Uninterrupted=H;
		Uninterrupted.Tick();
		CHECK(Uninterrupted.AttackLockFraction()==0.f);
		H.Press(Action::Light);
		CHECK(H.Tick().MoveStarted);
		CHECK(H.Current==(A==Action::Light ? Move::Light2 : Move::Light1));
		if(Data.Focus<0)
		{
			Hero Poor;
			Poor.Focus=-Data.Focus-1;
			CHECK(!Poor.CanPay(A));
		}
	}
}

static void InterruptedRelease()
{
	for (Action A : {Action::Light, Action::Heavy, Action::Kick, Action::Palm,
		Action::Crescent, Action::LightLance})
	{
		Hero H;
		H.Focus=100;
		H.Press(A);
		CHECK(H.Tick().MoveStarted);
		// Hit resolution waits three frames for a late defence. Make the
		// impact land precisely when the blade or projectile would release.
		Run(H,GetMove(H.Current).Startup-4);
		H.Receive({18.f,true,0.f});
		const auto E=Run(H,4);
		CHECK(E.Result==Defence::Hit && H.State==HeroState::Flinching);
		CHECK(!E.ActiveStarted && !E.MeleeActive);
	}
}

static void Defences()
{
	{
		Hero H; H.Focus=24;
		CHECK(!H.CastShield() && H.Focus==24);
		H.Focus=100;
		CHECK(H.CastShield() && H.Focus==75 && H.ShieldPoints==40);
		CHECK(!H.CastShield() && H.Focus==75);
		H.Receive({16,false,0});
		auto E=Run(H,4);
		CHECK(E.DefenceResolved && E.DamageTaken==0 && H.ShieldPoints==24);
		CHECK(H.Health==100 && H.State==HeroState::Ready && H.ShieldImpact==18);
		H.Receive({31,false,0});
		E=Run(H,4);
		CHECK(E.DamageTaken==7 && H.Health==93 && H.ShieldPoints==0 && H.ShieldFrames==0);
		CHECK(!H.CastShield());
		Run(H,H.ShieldCooldown);
		CHECK(H.CastShield());
		Run(H,Hero::ShieldDuration);
		CHECK(H.ShieldFrames==0 && H.ShieldPoints==0 && !H.CastShield());
	}
	{
		Hero H; H.MaxHealth=150; CHECK(H.CastShield());
		H.Press(Action::Ward); H.Tick(); H.Receive({42,true,0});
		CHECK(H.Tick().Result==Defence::PerfectWard && std::fabs(H.ShieldPoints-60.f)<.01f);
	}
	{ Hero H; H.Press(Action::Ward); H.Tick(); Run(H, 3); H.Receive({22, true, 0}); auto E = H.Tick(); CHECK(E.Result == Defence::PerfectWard && H.Health == 100 && H.CounterReady()); }
	{ Hero H; H.WardHeld = true; H.Press(Action::Ward); H.Tick(); Run(H, 20); H.Receive({20, true, 0}); auto E = H.Tick(); CHECK(E.Result == Defence::HeldWard && std::fabs(H.Health - 96) < .01f); }
	{ Hero H; H.WardHeld = true; H.Press(Action::Ward); H.Tick(); Run(H, 20); H.Receive({20, false, 0}); auto E = Run(H, 5); CHECK(E.Result == Defence::Hit); }
	{ Hero H; H.Press(Action::Dodge); H.Tick(); H.Receive({20, false, 0}); CHECK(H.Tick().Result == Defence::Dodged); }
	{ Hero H; H.Receive({20, true, 0}); Run(H, 2); H.Press(Action::Ward); auto E = Run(H, 2); CHECK(E.Result == Defence::PerfectWard); } // late defence
	{ Hero H; H.Receive({200, true, 0}); auto E = Run(H, 5); CHECK(E.Died && H.State == HeroState::Dead); }
	{ Hero H; H.Engaged = true; H.NotifyGlint(18, true, 10); Run(H, 18); H.Receive({20, true, 10}); auto E = H.Tick(); CHECK(E.Result == Defence::AutoBlock && std::fabs(H.Health - 94) < .01f); }
	{ Hero H; H.Engaged = true; H.NotifyGlint(18, false, 0); Run(H, 18); H.Receive({20, false, 0}); CHECK(Run(H, 5).Result == Defence::Hit); }
}

static void Healing()
{
	Hero H; H.Health = 30; H.Focus = 100; H.Press(Action::DawnSurge); Run(H, 125);
	CHECK(std::fabs(H.Health - 90) < .01f && H.Focus == 25);
	{
		Hero Student;
		for(int I=0;I<14;++I)
		{
			Student.Reset();
			Student.Health=10; Student.Focus=100;
			const int Rank=I<4?1:I<12?2:3;
			CHECK(Student.HealRank()==Rank && Student.WardRank()==Rank);
			Student.Press(Action::Mend); Run(Student,145);
			CHECK(std::fabs(Student.Health-(20+5*Rank))<.1f);
			CHECK(Student.HealingPractice==std::min(I+1,12) && Student.WardPractice==std::min(I,12));
			CHECK(Student.CastShield());
			CHECK(std::fabs(Student.ShieldPoints-(30+10*Rank))<.01f);
			for(int J=0;J<2;++J){ Student.Receive({6,false,0}); Run(Student,4); }
			CHECK(Student.WardPractice==std::min(I+1,12));
		}
		Hero Full; Full.Press(Action::Mend); Run(Full,150);
		CHECK(Full.HealingPractice==0);
	}
	Hero M; M.Health = 30; M.Focus = 25; M.Press(Action::Mend); Run(M, 140); CHECK(std::fabs(M.Health - 45) < .1f);
	// An engaged hero can heal without the default auto-light cancelling it.
	Hero Near; Near.Health=30; Near.Focus=25; Near.Engaged=Near.TargetInReach=Near.AutoLight=true;
	Near.Press(Action::Mend);
	Run(Near,1+GetMove(Move::Mend).Startup);
	CHECK(Near.MendRemaining()==120);
	Run(Near,119);
	CHECK(Near.MendRemaining()==1 && Near.State==HeroState::Ready);
	Near.Tick();
	CHECK(std::fabs(Near.Health-45)<.01f && Near.Current==Move::Light1);
	Hero Manual; Manual.Health=30; Manual.Focus=25; Manual.Press(Action::Mend);
	Run(Manual,30);
	CHECK(Manual.MendRemaining()>0);
	Manual.Press(Action::Heavy); Manual.Tick();
	CHECK(Manual.Current==Move::Heavy && Manual.MendRemaining()==0);
	// A shield can cover an ongoing heal and survive the return to swordplay.
	// Repeated shield input must not pay twice or restart either timer.
	Hero Protected; Protected.Health=30; Protected.Focus=100;
	Protected.Press(Action::Mend); Run(Protected,30);
	const int Remaining=Protected.MendRemaining();
	CHECK(Remaining>0 && Protected.CastShield());
	CHECK(!Protected.CastShield() && Protected.Focus==50);
	CHECK(Protected.MendRemaining()==Remaining);
	Protected.Receive({6,false,0}); Run(Protected,4);
	CHECK(Protected.Health>30 && Protected.MendRemaining()==Remaining-4);
	CHECK(Protected.ShieldPoints>0 && Protected.ShieldPoints<Protected.ShieldCapacity());
	CHECK(Protected.HealingPractice==1 && Protected.WardPractice==1);
	Protected.Press(Action::Light); Protected.Tick();
	CHECK(Protected.Current==Move::Light1 && Protected.MendRemaining()==0);
	CHECK(Protected.ShieldFrames==Hero::ShieldDuration-5);
	CHECK(Protected.ShieldCooldown==Hero::ShieldRecovery-5);
	Hero P; P.Focus = 10; P.Press(Action::Crescent); P.Tick(); CHECK(P.State == HeroState::Ready);
}

static void Levels()
{
	auto F = BandFor(5, true, 0, false, 1, 30); CHECK(F.Low == 3 && F.High == 5);
	auto R = BandFor(12, false, 0, false, 1, 30); CHECK(R.Low == 8 && R.High == 14);
	auto N = BandFor(12, false, 2, true, 1, 30); CHECK(N.Low == 11 && N.High == 18);
	CHECK(ExperienceToNext(1) == 150 && ExperienceToNext(5) == 200 && ExperienceToNext(45) == 1090);
	Monster A; A.Init(Species::Rootcoil, 5, 5, false, 1); CHECK(std::fabs(A.MaxHealth - 203) <= 1);
}

static void AttackTokens()
{
	Monster A, B;
	A.Init(Species::Rootcoil, 5, 5, false, 11);
	B.Init(Species::Rootcoil, 5, 5, false, 22);
	A.State = B.State = MonsterState::Engage;
	int Starts = 0, Peak = 0;
	for (int T = 0; T < 600; ++T)
	{
		int Tokens = 1 - (A.HasToken ? 1 : 0) - (B.HasToken ? 1 : 0);
		for (Monster* M : { &A, &B })
		{
			const MonsterEvents E = M->Tick(4.f, true, Tokens > 0);
			if (E.AttackStarted) { ++Starts; Tokens = std::max(0, Tokens - 1); }
		}
		Peak = std::max(Peak, (A.HasToken ? 1 : 0) + (B.HasToken ? 1 : 0));
	}
	CHECK(Peak <= 1);
	CHECK(Starts >= 2);
}

/** Every attack in the table must really be seen, using the same steering as ADBMonster::Step against a hero who stands still. */
static void EveryAttackIsUsed()
{
	for (int K = 0; K < int(Species::Count); ++K)
	{
		int Seen[8] = {}, Total = 0;
		for (int Seed = 1; Seed <= 20; ++Seed)
		{
			Monster M; M.Init(Species(K), 5, 5, false, Seed);
			float D = 9;
			for (int T = 0; T < 60 * 60; ++T)
			{
				if (M.Tick(D, true, true).AttackStarted) { ++Seen[M.AttackIndex]; ++Total; }
				const float Step = M.Data().MoveSpeed * M.Speed / 60;
				if (M.State == MonsterState::Engage) D -= std::clamp((D - M.WantedRange()) * 2.f, -1.f, 1.f) * Step;
				if (M.State == MonsterState::Strike && D > 1.3f) D -= std::min(M.Attack().Lunge / M.Attack().Active, D - 1.3f);
			}
		}
		for (int A = 0; A < GetSpecies(Species(K)).AttackCount; ++A)
			CHECK(GetSpecies(Species(K)).Attacks[A].Close || GetSpecies(Species(K)).Attacks[A].Below < 1 || Seen[A] * (IsTitan(Species(K)) ? 22 : 10) >= Total);
	}
}

/** The great ones roar twice on the way down, and the roar cannot be broken off. Some blows wait for their anger. */
static void TitansGrowAngry()
{
	for (int K = int(Species::Dragon); K <= int(Species::HornedDemon); ++K)
	{
		int Roars = 0, Late = 0, LateWhole = 0, Started[3] = {};
		for (int Seed = 1; Seed <= 12; ++Seed) for (int Pitch = 0; Pitch < 3; ++Pitch)
		{
			Monster M; M.Init(Species(K), 5, 5, false, Seed);
			for (int T = 0; T < 60 * 60; ++T)
			{
				if (T == 300) M.Health = M.MaxHealth * (Pitch == 0 ? 1.f : Pitch == 1 ? .6f : .3f);
				const auto E = M.Tick(Species(K) == Species::Dragon || (T / 600) % 2 ? 7.f : M.WantedRange(), true, true);
				if (E.Enraged)
				{
					++Roars;
					CHECK(E.Warned && M.State == MonsterState::Suspect);
					M.TakeHit(5, 5);
					CHECK(M.State == MonsterState::Suspect);
				}
				if (E.AttackStarted) { ++Started[Pitch]; if (M.Attack().Below < 1) ++(Pitch ? Late : LateWhole); }
			}
			CHECK(M.Rage() == Pitch);
		}
		CHECK(Roars == 24);
		CHECK(LateWhole == 0 && Late > 0);
		CHECK(Started[2] > Started[1] && Started[1] > Started[0]);
	}
}

/** The people parry, strike in series with a fair warning before each blow, and shoot from a distance. */
static void OutlawsFightLikePeople()
{
	int Parries = 0, Series = 0, Knives = 0, Shots = 0;
	for (int Seed = 1; Seed <= 40; ++Seed)
	{
		Monster M; M.Init(Species::Captain, 5, 5, false, Seed);
		for (int T = 0; T < 200 && M.State != MonsterState::Engage; ++T) M.Tick(8, true, false);
		const float Before = M.Health;
		const float Dealt = M.TakeHit(20, 5);
		CHECK(std::fabs(Before - Dealt - M.Health) < .01f);
		if (M.ParryFrames > 0) { ++Parries; CHECK(Dealt < 20 * .24f); }
		// Never while it is open after its own blow.
		M.Init(Species::Captain, 5, 5, false, Seed);
		for (int T = 0; T < 2000 && M.State != MonsterState::Recover; ++T) M.Tick(3, true, true);
		CHECK(M.State == MonsterState::Recover);
		M.TakeHit(20, 5);
		CHECK(M.ParryFrames == 0);
		int SinceGlint = 1000, Blows = 0;
		M.Init(Species::Captain, 5, 5, true, Seed);
		for (int T = 0; T < 60 * 30; ++T)
		{
			const bool Striking = M.State == MonsterState::Strike;
			auto E = M.Tick(3, true, true);
			++SinceGlint;
			if (E.Glint) SinceGlint = 0;
			if (E.Contact) { CHECK(SinceGlint == 18); Blows = Striking ? Blows : Blows + 1; }
			if (E.StrikeEnded && E.AttackStarted) { ++Series; CHECK(M.HasToken); }
			CHECK(M.HasToken == (M.State == MonsterState::Windup || M.State == MonsterState::Strike));
		}
		CHECK(Blows > 5);
		M.Init(Species::Archer, 5, 5, false, Seed);
		CHECK(M.WantedRange() > 9);
		for (int T = 0; T < 60 * 20; ++T) if (M.Tick(T < 600 ? 11.f : 2.f, true, true).Contact) ++(M.Attack().Shot ? Shots : Knives);
	}
	CHECK(Parries >= 6 && Parries <= 22);
	CHECK(Series > 60);
	CHECK(Shots > 40 && Knives > 40);
	for (int K = 0; K < int(Species::Reaver); ++K) CHECK(GetSpecies(Species(K)).Parry == 0 && !IsOutlaw(Species(K)));
	for (int K = 0; K < int(Species::Count); ++K) for (int A = 0; A < GetSpecies(Species(K)).AttackCount; ++A)
	{
		// A series must end.
		int Step = A, Count = 0;
		while (Step >= 0 && Count < 9) { Step = GetSpecies(Species(K)).Attacks[Step].Next; ++Count; CHECK(Step < GetSpecies(Species(K)).AttackCount); }
		CHECK(Count < 5);
	}
}

static void WebsSlowOnlyRealHits()
{
	Hero H; H.AutoBlock = false;
	H.Receive({ 5, true, 0, true });
	for (int T = 0; T < 6; ++T) H.Tick();
	CHECK(H.MoveScale() < 1);
	for (int T = 0; T < Hero::SnareDuration; ++T) H.Tick();
	CHECK(H.MoveScale() == 1);
	H.Press(Action::Dodge); H.Tick();
	CHECK(H.State == HeroState::Dodging);
	H.Receive({ 5, true, 0, true });
	for (int T = 0; T < 6; ++T) H.Tick();
	CHECK(H.MoveScale() == 1);
}

static void TougherTeachesMore()
{
	CHECK(std::fabs(ExperienceBase(Species::Rootcoil) - 18) < .01f && std::fabs(ExperienceBase(Species::Weaver) - 26) < .01f);
	CHECK(ExperienceBase(Species::Golem) > ExperienceBase(Species::Moss));
	for (int K = 0; K < int(Species::Count); ++K) CHECK(ExperienceBase(Species(K)) > 10);
}

struct Outcome { bool Won; float Seconds, HealthLeft; };

/** One-dimensional fight. Skill 0 only clicks the enemy; skill 1 also dodges red glints and uses crescents and finishers. */
static Outcome Fight(Species S, int Level, int Skill, uint64_t Seed, bool Night = false)
{
	Hero H; H.MaxHealth = H.Health = Hero::MaxHealthAtLevel(Level); H.BladeAttack = Hero::BladeAttackAt(1, 0); H.Engaged = true;
	Monster M; M.Init(S, Level, Level, Night, Seed);
	float D = 7; int Stop = 0, DodgeIn = -1;
	for (int T = 0; T < 60 * 180; ++T)
	{
		if (Stop > 0) { --Stop; continue; }
		H.TargetInReach = D <= 2.8f; H.TargetBroken = M.State == MonsterState::Broken;
		if (Skill)
		{
			if (DodgeIn >= 0 && DodgeIn-- == 0) H.Press(Action::Dodge);
			if (H.TargetBroken && D < 3) H.Press(Action::Finisher);
			else if (H.Focus >= 50 && H.State == HeroState::Attacking && H.Current == Move::Light2) H.Press(Action::Crescent);
		}
		auto E = H.Tick();
		if (E.Died) return { false, T / 60.f, 0 };
		if (E.Result == Defence::PerfectWard) M.TakeHit(0, 25);
		if (E.ActiveStarted && GetMove(H.Current).Damage > 0 && D <= GetMove(H.Current).Range + .4f) { M.TakeHit(H.OutgoingDamage(), GetMove(H.Current).Posture); H.LandedHit(); Stop = GetMove(H.Current).Hitstop; }
		if (H.State == HeroState::Ready && D > 2.1f) D -= 4.f / 60 * H.MoveScale();
		auto N = M.Tick(D, D < M.Data().NoticeRange, true);
		if (N.Glint) { H.NotifyGlint(18, M.Attack().Wardable, 0); if (Skill && !M.Attack().Wardable) DodgeIn = 14; }
		if (N.Contact && D <= M.Attack().MaxRange + .3f) H.Receive({ M.AttackDamage(), M.Attack().Wardable, 0, M.Attack().Webs });
		if (M.State == MonsterState::Engage && D < M.WantedRange()) D += M.Data().MoveSpeed / 60;
		if (M.State == MonsterState::Dead) return { true, T / 60.f, H.Health / H.MaxHealth };
	}
	return { false, 180, H.Health / H.MaxHealth };
}

static void Report(const char* Name, Species S, int Skill, int Level, float Lo, float Hi)
{
	std::vector<float> Times; int Wins = 0; float Left = 0; const int N = 200;
	for (int I = 0; I < N; ++I) { auto O = Fight(S, Level, Skill, 1000 + I); if (O.Won) { ++Wins; Times.push_back(O.Seconds); Left += O.HealthLeft; } }
	std::sort(Times.begin(), Times.end());
	const float Median = Times.empty() ? 0 : Times[Times.size() / 2];
	std::printf("%-9s level %d, %-9s: %3d%% won, median %.1f s, %2.0f%% health left\n", Name, Level, Skill ? "skilled" : "clicking", Wins * 100 / N, Median, Wins ? Left / Wins * 100 : 0);
	if (Hi > 0) CHECK(Median >= Lo && Median <= Hi);
}

int main()
{
	EveryAttackIsUsed();
	WebsSlowOnlyRealHits();
	OutlawsFightLikePeople();
	TitansGrowAngry();
	TougherTeachesMore();
	Timing(); ExhaustionRecovery(); SpecialtyTiming(); InterruptedRelease(); Defences(); Healing(); Levels(); AttackTokens();
	// Every playable species can reach an attack at its preferred distance, signal it, and die.
	for (int I=0; I<static_cast<int>(Species::Count); ++I)
	{
		Monster M;
		M.Init(static_cast<Species>(I),5,5,false,42);
		CHECK(M.Data().AttackCount > 0 && M.Data().AttackCount <= (IsTitan(M.Kind) ? 8 : 4));
		bool Contact=false, Glint=false;
		for (int T=0; T<480 && !Contact; ++T)
		{
			auto Event=M.Tick(M.Data().PreferredRange,true,true);
			Glint |= Event.Glint;
			Contact |= Event.Contact;
		}
		CHECK(Glint && Contact);
		CHECK(M.AttackDamage()>0);
		M.TakeHit(100000,100);
		CHECK(M.State==MonsterState::Dead && !M.HasToken);
	}
	// The first visit meets level 3 to 5.
	for (int L : {3, 5}) for (int K : {0, 1})
	{
		Report("Rootcoil", Species::Rootcoil, K, L, 15.f, K == 0 ? 25.f : 0.f);
		Report("Weaver", Species::Weaver, K, L, 25.f, K == 0 ? 40.f : 0.f);
	}
	for (Species S : { Species::Knight, Species::Reaver, Species::Cutthroat, Species::Axeman, Species::Archer, Species::Shieldman, Species::Captain, Species::Guard, Species::Dragon, Species::Stormwing, Species::HornedDemon })
		for (int K : {0, 1}) Report(GetSpecies(S).Name, S, K, 5, 0.f, 0.f);
	std::printf(Failures ? "%d checks failed\n" : "All checks passed\n", Failures);
	return Failures != 0;
}
