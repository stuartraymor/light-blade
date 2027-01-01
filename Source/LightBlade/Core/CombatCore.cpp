#include "CombatCore.h"

#include <algorithm>
#include <cmath>

namespace dblade
{
static const MoveData Moves[static_cast<int>(Move::Count)] = {
	//  name             start act rec  def chain  dmg pos stam focus range stop
	{ "",                 0,  0,  0,   0,  0,    0,  0,  0,   0,  0.0f, 0 },
	{ "Light 1",          9,  4, 16,   3,  6,   14, 10,  8,   3,  2.8f, 3 },
	{ "Light 2",          8,  4, 17,   3,  6,   15, 10,  8,   3,  2.8f, 3 },
	{ "Light 3",         11,  5, 22,   6, 12,   22, 18, 10,   5,  3.0f, 3 },
	{ "Heavy",           18,  6, 28,  10, 16,   34, 30, 18,   6,  3.0f, 7 },
	{ "Charged heavy",   36,  6, 32,  14, 20,   52, 50, 26,   8,  3.2f, 7 },
	{ "Palm strike",      6,  3, 12,   2,  4,    6, 16,  5,   2,  1.9f, 3 },
	{ "Low kick",         8,  3, 15,   3,  5,    8, 22,  6,   2,  2.1f, 3 },
	// The wave flies on its own, so the body recovers 6 frames after release.
	{ "Crescent",        14,  6, 22,   6, 10,   30, 20,  0, -25, 12.0f, 3 },
	{ "Light Lance",     20, 30, 24,   8, 14,   48, 12,  0, -50, 14.0f, 3 },
	{ "Finisher",        12,  8, 30,  -1, -1,   90,  0,  0,  10,  3.2f, 10 },
	{ "Mend",             8,  1, 10,   2,  4,    0,  0,  0, -25,  0.0f, 0 },
	{ "Dawn Surge",      40, 60, 20,   0, 14,    0,  0,  0, -75,  0.0f, 0 },
};

const MoveData& GetMove(Move Id) { return Moves[static_cast<int>(Id)]; }

uint64_t Rng::Next()
{
	State += 0x9E3779B97F4A7C15ull;
	uint64_t Z = State;
	Z = (Z ^ (Z >> 30)) * 0xBF58476D1CE4E5B9ull;
	Z = (Z ^ (Z >> 27)) * 0x94D049BB133111EBull;
	return Z ^ (Z >> 31);
}

float Rng::Unit() { return static_cast<float>(Next() >> 40) / 16777216.f; }

// ---------------------------------------------------------------- Hero

static int KindOf(Move M)
{
	switch (M)
	{
	case Move::Palm: case Move::Kick: return 1;
	case Move::Crescent: case Move::LightLance: return 2;
	default: return 0;
	}
}

void Hero::Press(Action A)
{
	if (State == HeroState::Dead) return;
	const bool Together = Buffered != Action::None && BufferAge <= 2;
	if (Together && Buffered < A) return;
	Buffered = A;
	BufferAge = 0;
}

Move Hero::Resolve(Action A) const
{
	switch (A)
	{
	case Action::Light: return ChainStep == 1 ? Move::Light2 : ChainStep == 2 ? Move::Light3 : Move::Light1;
	case Action::Heavy: return Move::Heavy;
	case Action::Kick: return Move::Kick;
	case Action::Palm: return Move::Palm;
	case Action::Crescent: return Move::Crescent;
	case Action::LightLance: return Move::LightLance;
	case Action::Finisher: return Move::Finisher;
	case Action::Mend: return Move::Mend;
	case Action::DawnSurge: return Move::DawnSurge;
	default: return Move::None;
	}
}

static constexpr int WardChainFrame = 10;
static constexpr int DodgeChainFrame = 18;
static constexpr int FlinchDuration = 20;

float Hero::AttackLockFraction() const
{
	// The eight attack slots share a lockout. A released manual ward
	// accepts a chain immediately, unlike an automatic block.
	int Unlock;
	switch (State)
	{
	case HeroState::Attacking: Unlock = GetMove(Current).ChainFrame(); break;
	case HeroState::Warding: Unlock = WardIsAutomatic || WardHeld ? WardChainFrame : 0; break;
	case HeroState::Dodging: Unlock = DodgeChainFrame; break;
	case HeroState::Flinching: Unlock = FlinchDuration; break;
	default: return 0.f;
	}
	return Unlock > Frame ? float(Unlock - Frame) / Unlock : 0.f;
}

bool Hero::Legal(Action A) const
{
	const bool Defending = A == Action::Ward || A == Action::Dodge;
	switch (State)
	{
	case HeroState::Ready: return A != Action::Finisher || TargetBroken;
	case HeroState::Attacking:
	{
		const MoveData& M = GetMove(Current);
		if (Current == Move::DawnSurge && Defending) return true;
		const int Recovery = Frame - M.Startup - M.Active;
		if (Recovery < 0 || M.ChainFrom < 0) return false;
		if (Defending) return Recovery >= M.DefendFrom;
		return Frame >= M.ChainFrame() && (A != Action::Finisher || TargetBroken);
	}
	case HeroState::Warding:
		if (WardIsAutomatic) return A == Action::Ward || Frame >= WardChainFrame;
		return Frame >= WardChainFrame || !WardHeld;
	case HeroState::Dodging: return Frame >= DodgeChainFrame && A != Action::Dodge;
	case HeroState::Flinching: return Frame >= 6 && A == Action::Dodge;
	default: return false;
	}
}

bool Hero::CanPay(Action A) const
{
	if (A == Action::Dodge) return Stamina >= 1;
	if (WindedFrames > 0) return false;
	if (A == Action::Ward) return Stamina > 0;
	const MoveData& M = GetMove(Resolve(A));
	return Focus + std::min(0.f, M.Focus) >= 0 && (M.Stamina <= 0 || Stamina > 0);
}

void Hero::Spend(float Amount)
{
	if (Amount <= 0) return;
	Stamina -= Amount;
	StaminaPause = 30;
	if (Stamina <= 0) { Stamina = 0; WindedFrames = TicksPerSecond; }
}

void Hero::StartMove(Move M)
{
	const MoveData& Data = GetMove(M);
	State = HeroState::Attacking;
	Current = M;
	Frame = 0;
	MendFrames = 0; // any attack ends a running Mend
	Spend(Data.Stamina);
	if (Data.Focus < 0) Focus += Data.Focus;

	CounterMove = CounterFrames > 0 && Data.Damage > 0;
	if (CounterMove) { Frame = std::min(4, Data.Startup - 1); CounterFrames = 0; }

	if (M == Move::Light1) ChainStep = 1;
	else if (M == Move::Light2) ChainStep = 2;
	else ChainStep = 0;
	SinceLight = 0;

	if (Data.Damage > 0)
	{
		const int Kind = KindOf(M);
		SameMove = M == LastMove ? SameMove + 1 : 1;
		if (SameMove >= 3) Weave = 0;
		else if (LastKind >= 0 && Kind != LastKind) Weave = std::min(3, Weave + 1);
		LastKind = Kind;
		LastMove = M;
	}
}

void Hero::Start(Action A)
{
	if (A == Action::Ward)
	{
		State = HeroState::Warding; Current = Move::None; Frame = 0; WardIsAutomatic = false; BlockIn = -1;
	}
	else if (A == Action::Dodge)
	{
		State = HeroState::Dodging; Current = Move::None; Frame = 0; BlockIn = -1;
		Spend(22);
	}
	else StartMove(Resolve(A));
}

void Hero::NotifyGlint(int FramesToContact, bool Wardable, float Angle)
{
	const float Cost = 12.f * std::pow(1.5f, static_cast<float>(RecentAutoBlocks));
	if (AutoBlock && Engaged && Wardable && std::fabs(Angle) <= 60.f && Stamina >= std::max(15.f, Cost))
		BlockIn = std::max(0, FramesToContact - 8);
}

void Hero::Receive(const IncomingAttack& Attack)
{
	if (State == HeroState::Dead) return;
	Pending = true;
	PendingFrames = 0;
	PendingAttack = Attack;
}

void Hero::PerfectWardReward()
{
	Focus = std::min(100.f, Focus + 15.f);
	CounterFrames = 24;
}

void Hero::RestoreMagic(float Fraction)
{
	if (Health>=MaxHealth || Health<=0) return;
	Health=std::min(MaxHealth,Health+MaxHealth*Fraction);
	if (!HealCredited && HealingPractice<12) ++HealingPractice;
	HealCredited=true;
}

bool Hero::CastShield()
{
	if (Health<=0 || State==HeroState::Dead || ShieldCooldown>0 || Focus<ShieldCost) return false;
	Focus-=ShieldCost;
	WardCredited=false;
	WardCastRank=WardRank();
	ShieldPoints=ShieldCapacity();
	ShieldFrames=ShieldDuration;
	ShieldCooldown=ShieldRecovery;
	ShieldImpact=0;
	return true;
}

void Hero::ApplyPending(HeroEvents& Out)
{
	// Beams and grabs go through a held ward and an automatic block, but not through a perfect ward.
	Defence Result = Defence::None;
	if (State == HeroState::Dodging && Frame <= 16) Result = Defence::Dodged;
	else if (State == HeroState::Warding && !WardIsAutomatic && Frame <= PerfectWindow()) Result = Defence::PerfectWard;
	else if (State == HeroState::Warding && PendingAttack.Wardable) Result = WardIsAutomatic ? Defence::AutoBlock : Defence::HeldWard;
	else if (PendingFrames < 3) return; // late defence: a press in the next frames still counts
	else Result = Defence::Hit;

	Pending = false;
	float Taken = PendingAttack.Damage;
	switch (Result)
	{
	case Defence::Dodged: Taken = 0; break;
	case Defence::PerfectWard: Taken = 0; PerfectWardReward(); break;
	case Defence::HeldWard: Taken *= 0.2f; Spend((PendingAttack.Damage - Taken) * 0.5f); break;
	case Defence::AutoBlock:
		Taken *= 0.3f;
		Spend(12.f * std::pow(1.5f, static_cast<float>(RecentAutoBlocks)) + (PendingAttack.Damage - Taken) * 0.5f);
		RecentAutoBlocks = std::min(3, RecentAutoBlocks + 1);
		SinceAutoBlock = 0;
		Frame = 0; // the block is held for 8 more frames after contact
		break;
	default: break;
	}

	// Resolve dodges and guards first. A perfect defence preserves the barrier.
	if (ShieldFrames>0 && Taken>0)
	{
		const float Absorbed=std::min(ShieldPoints,Taken);
		Taken-=Absorbed;
		ShieldPoints-=Absorbed;
		if (!WardCredited && Absorbed>0 && WardPractice<12) ++WardPractice;
		WardCredited=true;
		ShieldImpact=18;
		if (ShieldPoints<=0) ShieldFrames=0;
	}
	Health -= Taken;
	Out.DefenceResolved = true;
	Out.Result = Result;
	Out.DamageTaken = Taken;
	if (Health <= 0)
	{
		Health = 0; State = HeroState::Dead; Current = Move::None; Frame = 0; ClearBuffer(); Out.Died = true;
	}
	else if (Result == Defence::Hit && Taken>0)
	{
		if (PendingAttack.Webs) SnaredFrames=SnareDuration;
		const bool Casting = Current == Move::DawnSurge;
		const bool HardHit = Taken > MaxHealth * 0.1f;
		if (!Casting || HardHit)
		{
			if (Casting) Focus = std::min(100.f, Focus + 37.5f);
			State = HeroState::Flinching; Current = Move::None; Frame = 0; ClearBuffer(); ChainStep = 0; BlockIn = -1;
		}
	}
}

HeroEvents Hero::Tick()
{
	HeroEvents Out;
	if (State == HeroState::Dead) { ++Frame; return Out; }
	if (ShieldFrames>0 && --ShieldFrames==0) ShieldPoints=0;
	if (ShieldCooldown>0) --ShieldCooldown;
	if (ShieldImpact>0) --ShieldImpact;
	if (SnaredFrames>0) --SnaredFrames;
	++Frame;

	if (CounterFrames > 0) --CounterFrames;
	if (WindedFrames > 0) --WindedFrames;
	if (StaminaPause > 0) --StaminaPause;
	else if (!(State == HeroState::Warding && WardHeld)) Stamina = std::min(100.f, Stamina + 30.f / TicksPerSecond);
	if (Focus < 25.f) Focus = std::min(25.f, Focus + 2.f / TicksPerSecond);
	if (++SinceAutoBlock > 180) RecentAutoBlocks = 0;
	if (State != HeroState::Attacking && ++SinceLight > 40) { ChainStep = 0; Weave = 0; LastKind = -1; }
	if (MendFrames > 0) { --MendFrames; RestoreMagic((.15f+.05f*(HealCastRank-1))/120.f); }

	switch (State)
	{
	case HeroState::Attacking:
	{
		const MoveData& M = GetMove(Current);
		if (Frame == M.Startup)
		{
			Out.ActiveStarted = true;
			if (Current == Move::Mend || Current == Move::DawnSurge)
			{
				HealCredited=false;
				HealCastRank=HealRank();
			}
			if (Current == Move::Mend) MendFrames = 120;
		}
		if (Current == Move::DawnSurge && Frame > M.Startup && Frame <= M.Startup + M.Active)
			RestoreMagic((.60f+.10f*(HealCastRank-1))/M.Active);
		if (Frame >= M.Length()) { State = HeroState::Ready; Current = Move::None; Frame = 0; }
		break;
	}
	case HeroState::Warding:
		if (WardIsAutomatic) { if (Frame >= 14) { State = HeroState::Ready; Frame = 0; } }
		else
		{
			if (Frame > WardChainFrame && WardHeld) Spend(12.f / TicksPerSecond);
			if ((Frame >= WardChainFrame && !WardHeld) || Stamina <= 0) { State = HeroState::Ready; Frame = 0; }
		}
		break;
	case HeroState::Dodging: if (Frame >= 28) { State = HeroState::Ready; Frame = 0; } break;
	case HeroState::Flinching: if (Frame >= FlinchDuration) { State = HeroState::Ready; Frame = 0; } break;
	default: break;
	}

	const HeroState Before = State;
	const Move BeforeMove = Current;
	const int BeforeFrame = Frame;
	bool Started = false;

	if (Buffered != Action::None)
	{
		if (Legal(Buffered) && CanPay(Buffered)) { Start(Buffered); ClearBuffer(); Started = true; }
		else if (++BufferAge > 12) ClearBuffer();
	}

	if (!Started && BlockIn >= 0)
	{
		if (BlockIn > 0) --BlockIn;
		else if (Legal(Action::Ward) && State != HeroState::Warding && State != HeroState::Dodging && Current != Move::DawnSurge && Current != Move::LightLance)
		{
			State = HeroState::Warding; Current = Move::None; Frame = 0; WardIsAutomatic = true; BlockIn = -1; Started = true;
		}
	}

	// Automatic attacks have the lowest priority and never begin when a block is about to be needed.
	// An automatic swing must not spend the player's Mend for them. Manual
	// attacks and defence still resolve above, including deliberate cancels.
	if (!Started && Buffered == Action::None && MendFrames == 0 && AutoLight && Engaged && TargetInReach && BlockIn < 0
		&& Legal(Action::Light) && CanPay(Action::Light) && Stamina >= 20)
	{
		Start(Action::Light); Started = true;
	}

	if (Started || State != Before || Current != BeforeMove || Frame != BeforeFrame)
	{
		Out.MoveStarted = Started && State == HeroState::Attacking;
		Out.DefenceStarted = Started && State != HeroState::Attacking;
	}

	if (Pending) { ApplyPending(Out); ++PendingFrames; }
	// Resolve interruptions first. Frozen ticks never call Tick, so contact
	// cannot advance while the weapon is stopped by an impact.
	if (State != HeroState::Attacking) Out.ActiveStarted = false;
	else if (Current != Move::LightLance && Current != Move::Crescent)
	{
		const MoveData& M = GetMove(Current);
		Out.MeleeActive = M.Damage > 0 && Frame >= M.Startup && Frame < M.Startup + M.Active;
	}
	return Out;
}

float Hero::OutgoingDamage()
{
	const MoveData& M = GetMove(Current);
	float Damage = M.Damage * BladeAttack / 100.f * (1.f + 0.1f * Weave);
	if (CounterMove) Damage *= 1.5f;
	return Damage;
}

void Hero::LandedHit() { Focus = std::min(100.f, Focus + std::max(0.f, GetMove(Current).Focus)); }

void Hero::Reset()
{
	Hero Fresh;
	Fresh.MaxHealth = MaxHealth; Fresh.Health = Health; Fresh.Stamina = Stamina; Fresh.Focus = Focus;
	Fresh.BladeAttack = BladeAttack; Fresh.Held = Held;
	Fresh.HealingPractice=HealingPractice; Fresh.WardPractice=WardPractice;
	Fresh.AutoLight = AutoLight; Fresh.AutoBlock = AutoBlock; Fresh.AssistedWard = AssistedWard;
	*this = Fresh;
}

// ---------------------------------------------------------------- Monsters

static const AttackData RootcoilAttacks[] = {
	{ "Strike", 32, 8, 40, 22, true,  1.5f, 5.5f, 3.5f, false },
	{ "Crush",  46, 6, 48, 24, false, 0.0f, 2.8f, 0.8f, false },
};
static const AttackData WeaverAttacks[] = {
	{ "Fang jab", 28, 5, 38, 8,  true,  0.0f, 3.2f, 1.0f, false },
	{ "Web line", 34, 6, 30, 6,  true,  5.0f, 12.f, 0.0f, true  },
	{ "Leap",     48, 14, 60, 13, false, 3.0f, 9.0f, 7.0f, false },
};
static const AttackData RushAttacks[] = {
	{ "Gore", 34, 9, 43, 17, true, 0.f, 3.4f, 1.1f, false },
	{ "Charge", 52, 17, 64, 25, false, 2.4f, 8.f, 6.f, false },
};
static const AttackData PounceAttacks[] = {
	{ "Rake", 25, 6, 29, 12, true, 0.f, 3.2f, 1.f, false },
	{ "Pounce", 41, 12, 43, 19, true, 2.1f, 7.5f, 5.6f, false },
};
static const AttackData DrakeAttacks[] = {
	{ "Wing sweep", 44, 12, 52, 21, false, 0.f, 4.f, 1.f, false },
	{ "Dive", 39, 17, 60, 19, true, 3.f, 9.f, 7.f, false },
};
static const AttackData SlamAttacks[] = {
	{ "Hammer fist", 37, 7, 52, 20, true, 0.f, 4.1f, 1.5f, false },
	{ "Ground slam", 58, 9, 79, 29, false, 0.f, 4.9f, 1.4f, false },
};
static const AttackData SnapAttacks[] = {
	{ "Clamp", 29, 7, 38, 14, true, 0.f, 3.6f, 1.8f, false },
	{ "Snap", 36, 12, 46, 18, true, 2.6f, 6.5f, 4.5f, false },
};
static const AttackData HopAttacks[] = {
	{ "Headbutt", 30, 7, 48, 9, true, 0.f, 3.f, 1.f, false },
	{ "Spring", 44, 14, 55, 14, false, 2.f, 6.f, 4.f, false },
};
static const AttackData KnightAttacks[] = {
	{ "Iron cleave", 39, 9, 39, 24, true, 0.f, 3.4f, 1.1f, false },
	{ "Falling blade", 54, 10, 54, 35, false, 0.f, 5.0f, 2.9f, false },
};
static const AttackData SorcererAttacks[] = {
	{ "Thorn lance", 42, 12, 46, 18, true, 0.f, 8.5f, 0.f, false },
	{ "Briar snare", 57, 15, 51, 24, false, 0.f, 6.2f, 0.f, true },
};
static const AttackData ClawAttacks[] = {
	{ "Hook", 31, 7, 41, 16, true, 0.f, 3.8f, 1.1f, false },
	{ "Antler rush", 48, 13, 57, 24, false, 2.f, 7.f, 5.f, false },
};
static const AttackData SpinebackAttacks[] = {
    { "Bone rake", 30, 8, 36, 15, true, 0.f, 3.9f, 1.3f, false },
    { "Grave lunge", 48, 13, 55, 24, false, 2.3f, 7.8f, 5.2f, false },
};
static const AttackData ReaperAttacks[] = {
    { "Hooking cut", 38, 10, 44, 19, true, 0.f, 4.1f, 1.4f, false },
    { "Harvest sweep", 58, 14, 67, 32, false, 1.8f, 6.8f, 3.8f, false },
};
static const AttackData WraithAttacks[] = {
    { "Withering touch", 33, 7, 40, 17, true, 0.f, 4.5f, 1.9f, false },
    { "Veil shard", 48, 7, 52, 18, true, 3.5f, 13.f, 0.f, true },
};
static const AttackData GhoulAttacks[] = {
    { "Chain lash", 41, 9, 46, 18, true, 0.f, 5.1f, 1.3f, false },
    { "Burden charge", 57, 14, 63, 26, false, 2.2f, 7.7f, 4.9f, false },
};
static const AttackData GraveyardAttacks[] = {
    { "Grave grasp", 36, 8, 39, 15, true, 0.f, 4.f, 1.6f, false },
    { "Jaw snap", 45, 10, 53, 22, false, 0.f, 4.3f, 2.4f, false },
};
// People. White blows can be warded, and many are followed by another at once.
static const AttackData ReaverAttacks[] = {
	{ "Slash", 30, 8, 32, 14, true, 0.f, 3.4f, 1.2f, false, 1, .55f },
	{ "Backhand", 25, 8, 40, 13, true, 0.f, 3.5f, 1.3f, false, 2, .35f },
	{ "Hewing blow", 50, 10, 56, 24, false, 0.f, 4.6f, 2.6f, false },
};
static const AttackData CutthroatAttacks[] = {
	{ "Quick cut", 26, 6, 26, 11, true, 0.f, 3.1f, 1.3f, false, 1, .70f },
	{ "Second cut", 24, 6, 34, 11, true, 0.f, 3.2f, 1.3f, false, 2, .25f },
	{ "Leaping cut", 44, 11, 50, 21, false, 1.8f, 6.5f, 4.5f, false },
};
static const AttackData AxemanAttacks[] = {
	{ "Chop", 40, 9, 48, 20, true, 0.f, 3.9f, 1.4f, false, 1, .35f },
	{ "Splitting blow", 56, 10, 68, 32, false, 0.f, 4.6f, 2.4f, false },
};
static const AttackData ArcherAttacks[] = {
	{ "Arrow", 48, 8, 50, 15, true, 3.5f, 17.f, 0.f, false, -1, 0.f, true },
	{ "Barbed arrow", 62, 8, 60, 23, false, 4.5f, 17.f, 0.f, false, -1, 0.f, true },
	{ "Kick", 28, 7, 42, 9, true, 0.f, 2.8f, .8f, false, -1, 0.f, false, true },
};
static const AttackData ShieldmanAttacks[] = {
	{ "Mace swing", 34, 8, 40, 14, true, 0.f, 3.3f, 1.2f, false, 1, .20f },
	{ "Shield rush", 46, 12, 60, 18, false, 1.2f, 5.5f, 4.f, false },
};
static const AttackData CaptainAttacks[] = {
	{ "Long cut", 36, 9, 32, 17, true, 0.f, 3.9f, 1.6f, false, 1, .60f },
	{ "Rising cut", 30, 9, 38, 15, true, 0.f, 3.9f, 1.5f, false, 3, .50f },
	{ "Great sweep", 42, 9, 48, 19, true, 1.8f, 5.6f, 2.8f, false },
	{ "Falling blade", 52, 11, 64, 30, false, 0.f, 5.4f, 3.2f, false },
};
static const AttackData GuardAttacks[] = {
	{ "Halberd chop", 36, 8, 40, 20, true, 0.f, 4.8f, 1.6f, false, 1, .30f },
	{ "Halberd sweep", 50, 11, 58, 28, false, 0.f, 4.9f, 1.2f, false },
};
// The titans. Their reach is long and their blows are heavy, so every red one has a slow wind-up.
static const AttackData DragonAttacks[] = {
	{ "Raking claw", 38, 9, 38, 9, true, 0.f, 5.6f, 0.f, false, 1, .50f },
	{ "Second claw", 28, 9, 46, 9, true, 0.f, 5.8f, 0.f, false },
	{ "Snapping jaws", 48, 10, 58, 15, false, 0.f, 6.6f, 0.f, false },
	{ "Crushing fall", 60, 12, 72, 18, false, 0.f, 6.f, 0.f, false },
	{ "Violet breath", 72, 30, 74, 16, false, 3.f, 17.f, 0.f, false, -1, 0.f, true },
	{ "Black lightning", 54, 12, 54, 12, true, 4.f, 19.f, 0.f, false, 4, .35f, true, false, .66f },
};
static const AttackData StormwingAttacks[] = {
	{ "Raking claws", 31, 8, 32, 9, true, 0.f, 4.5f, 1.7f, false, 1, .55f },
	{ "Backhand claws", 26, 8, 42, 9, true, 0.f, 4.7f, 1.8f, false, 2, .20f },
	{ "Wing storm", 52, 13, 56, 13, false, 0.f, 5.6f, 1.2f, false },
	{ "Ruin lightning", 56, 12, 50, 12, true, 4.5f, 19.f, 0.f, false, -1, 0.f, true },
	{ "Falling talons", 58, 13, 66, 17, false, 4.f, 12.f, 9.f, false },
	{ "Chained lightning", 42, 12, 44, 10, true, 3.f, 19.f, 0.f, false, 3, .65f, true, false, .66f },
};
static const AttackData HornedDemonAttacks[] = {
	{ "Claw swipe", 30, 8, 30, 8, true, 0.f, 4.1f, 1.6f, false, 1, .60f },
	{ "Return swipe", 25, 8, 38, 8, true, 0.f, 4.2f, 1.6f, false, 2, .28f },
	{ "Hammering fists", 52, 10, 62, 15, false, 0.f, 4.8f, 1.9f, false },
	{ "Horned charge", 54, 14, 64, 14, false, 3.5f, 10.5f, 7.f, false },
	{ "Savage bite", 36, 8, 42, 11, true, 0.f, 3.9f, 1.7f, false, 0, .50f, false, false, .66f },
};
static const SpeciesData AllSpecies[] = {
	{ "Rootcoil Serpent", 160, 0.18f, 60, 2.6f, 9.f,  4.2f, 0.31f, RootcoilAttacks, 2 },
	{ "Gloomweaver",      335, 0.10f, 90, 3.4f, 16.f, 4.6f, 0.50f, WeaverAttacks, 3 },
	{ "Ironhide Boar", 225, 0.19f, 72, 3.3f, 11, 3.4f, 0.46f, RushAttacks, 2 },
	{ "Ghoul Wolf", 180, 0.1f, 52, 4.6f, 15, 3.8f, 0.51f, PounceAttacks, 2 },
	{ "Grave Drake", 325, 0.17f, 90, 3.7f, 16, 5, 0.46f, DrakeAttacks, 2 },
	{ "Rootstone Golem", 420, 0.27f, 100, 2.2f, 13, 3, 0.39f, SlamAttacks, 2 },
	{ "Shellback Crawler", 240, 0.22f, 73, 2.5f, 11, 3, 0.41f, SnapAttacks, 2 },
	{ "Bog Crocodile", 260, 0.2f, 70, 2.6f, 12, 3.5f, 0.48f, SnapAttacks, 2 },
	{ "Elder Hornbeast", 335, 0.15f, 86, 3.9f, 14, 4, 0.47f, RushAttacks, 2 },
	{ "Rootwalker", 295, 0.21f, 86, 2.45f, 13, 3, 0.45f, SlamAttacks, 2 },
	{ "Thornback Cat", 210, 0.11f, 62, 4.5f, 13, 4, 0.5f, PounceAttacks, 2 },
	{ "Wart Toad", 155, 0.06f, 42, 2.3f, 10, 3.8f, 0.56f, HopAttacks, 2 },
	{ "Antlered Wendigo", 355, 0.18f, 91, 3.9f, 16, 3.5f, 0.43f, ClawAttacks, 2 },
	{ "Bark Spider", 220, 0.13f, 62, 3.6f, 12, 3.6f, 0.51f, WeaverAttacks, 3 },
	{ "Centipede", 190, 0.15f, 54, 3.3f, 12, 3.5f, 0.51f, SnapAttacks, 2 },
	{ "Egg Grub", 118, 0.03f, 34, 2, 8, 2, 0.62f, HopAttacks, 2 },
	{ "Gloomweaver Queen", 450, 0.15f, 98, 3.4f, 16, 4, 0.46f, WeaverAttacks, 3 },
	{ "Moss Spiderling", 135, 0.07f, 48, 3.9f, 12, 4, 0.52f, WeaverAttacks, 3 },
	{ "Spotted Webspinner", 245, 0.12f, 69, 3.3f, 14, 4.6f, 0.49f, WeaverAttacks, 3 },
	{ "Corrupted Knight", 355, .29f, 100, 3.5f, 13, 2.7f, .54f, KnightAttacks, 2 },
	{ "Dark Forest Sorcerer", 275, .11f, 74, 2.8f, 15, 5.6f, .43f, SorcererAttacks, 2 },
	{ "Spineback Corpse Crawler", 290, .14f, 74, 3.8f, 14, 3.f, .48f, SpinebackAttacks, 2 },
	{ "Scythe Revenant", 320, .21f, 84, 3.2f, 14, 3.3f, .50f, ReaperAttacks, 2 },
	{ "Veiled Ruin Wraith", 242, .09f, 65, 3.f, 15, 5.3f, .43f, WraithAttacks, 2 },
	{ "Chained Pale Ghoul", 314, .18f, 87, 3.3f, 14, 3.6f, .46f, GhoulAttacks, 2 },
	{ "Graveyard Revenant", 252, .12f, 71, 3.6f, 13, 2.9f, .51f, GraveyardAttacks, 2 },
	{ "Bandit Swordsman", 205, .10f, 66, 3.6f, 14, 3.1f, .56f, ReaverAttacks, 3, .28f },
	{ "Masked Cutthroat", 175, .06f, 54, 4.4f, 14, 3.4f, .55f, CutthroatAttacks, 3, .18f },
	{ "Bandit Axeman", 245, .10f, 76, 3.2f, 13, 3.3f, .56f, AxemanAttacks, 2, .12f },
	{ "Bandit Archer", 150, .05f, 44, 3.5f, 19, 11.f, .62f, ArcherAttacks, 3 },
	{ "Shield Bearer", 230, .18f, 84, 3.0f, 13, 2.9f, .34f, ShieldmanAttacks, 2, .42f },
	{ "Horned Captain", 410, .22f, 112, 3.7f, 16, 3.4f, .50f, CaptainAttacks, 4, .30f },
	{ "Fort Guard", 330, .28f, 96, 3.1f, 14, 3.8f, .48f, GuardAttacks, 2, .22f },
	{ "Drowned Dragon", 1090, .17f, 250, 1.3f, 26, 3.8f, .66f, DragonAttacks, 6 },
	{ "Stormwing Demon", 940, .15f, 215, 3.9f, 24, 3.9f, .60f, StormwingAttacks, 6 },
	{ "Horned Demon", 800, .16f, 190, 4.1f, 22, 3.5f, .60f, HornedDemonAttacks, 5 },
};
static_assert(sizeof(AllSpecies)/sizeof(AllSpecies[0]) == static_cast<unsigned>(Species::Count));

const SpeciesData& GetSpecies(Species S) { return AllSpecies[static_cast<int>(S)]; }

void Monster::Init(Species S, int InLevel, int HeroLevel, bool Night, uint64_t Seed)
{
	*this = Monster();
	Kind = S;
	Level = InLevel;
	Random = Rng(Seed);
	const float X = static_cast<float>(Level - 1);
	MaxHealth = Health = std::round(Data().Health * (1 + 0.061f * X) * (1 + 0.0045f * X));
	const float Gap = static_cast<float>(Level - HeroLevel);
	Speed = std::min(1.35f, std::clamp(1.f + 0.02f * Gap, 0.9f, 1.12f) * (Night ? 1.15f : 1.f));
	const float Pause = 2.4f / std::max(0.4f, 1.f + 0.04f * Gap) * (Night ? 0.85f : 1.f);
	PauseBase = static_cast<int>(std::max(1.2f, Pause) * TicksPerSecond);
	PauseLeft = 40;
	Plan();
}

void Monster::Plan()
{
	// Attacks a ward can stop come up more often than the ones that must be dodged.
	const auto Weight = [this](int I) { const AttackData& A = Data().Attacks[I]; return A.Close || !Ready(A) ? 0.f : A.Wardable ? 3.f : IsTitan(Kind) ? 2.f : 1.f; };
	float Total = 0;
	for (int I = 0; I < Data().AttackCount; ++I) Total += Weight(I);
	float Pick = Random.Unit() * Total;
	PlannedAttack = 0;
	while (PlannedAttack < Data().AttackCount - 1 && Weight(PlannedAttack + 1) > 0 && (Pick -= Weight(PlannedAttack)) >= 0) ++PlannedAttack;
	PlanFrames = 0;
}

float Monster::WantedRange() const
{
	const float Usual = Data().PreferredRange;
	if (State != MonsterState::Engage || PauseLeft > TicksPerSecond / 2) return Usual;
	const AttackData& Next = Data().Attacks[PlannedAttack];
	// Stand a little inside both limits, because steering settles slightly off its mark.
	const float Near = Next.MinRange > 0 ? Next.MinRange + .4f : 0.f;
	return std::clamp(Usual, Near, std::max(Near, Next.MaxRange - .4f));
}

int Monster::WindupFrames() const
{
	const int Floor = Attack().Wardable ? 24 : 40;
	return std::max(Floor, static_cast<int>(Attack().Windup / Speed));
}

float Monster::AttackDamage() const { return Attack().Damage * (1.f + 0.065f * (Level - 1)); }

void Monster::SendHome() { if (InFight()) { HasToken = false; Go(MonsterState::Return); } }

bool Monster::FollowUp(float Distance)
{
	const AttackData& Now = Attack();
	if (Now.Next < 0) return false;
	const AttackData& Then = Data().Attacks[Now.Next];
	// Nobody swings on at a hero who has already rolled away.
	if (!Ready(Then) || Distance > Then.MaxRange + .6f || Random.Unit() >= Now.NextChance + .15f * Rage()) return false;
	AttackIndex = Now.Next;
	return true;
}

MonsterEvents Monster::Tick(float Distance, bool HeroNoticeable, bool TokenFree)
{
	MonsterEvents Out;
	if (State == MonsterState::Dead) { ++Frame; return Out; }
	++Frame;
	++SinceWarned;
	if (ParryFrames > 0) --ParryFrames;
	if (++PostureQuiet > 180 && State != MonsterState::Broken) Posture = std::max(0.f, Posture - 0.5f);

	if (State == MonsterState::Rest) Fury = Rage();
	else if (Rage() > Fury && (State == MonsterState::Engage || (State == MonsterState::Recover && Frame > 20)))
	{
		// It throws its head back and roars. That second is free to whoever dares to use it.
		Fury = Rage();
		HasToken = false;
		PauseLeft = 30;
		Go(MonsterState::Suspect);
		SinceWarned = 0;
		Out.Warned = Out.Enraged = true;
		return Out;
	}

	switch (State)
	{
	case MonsterState::Rest:
		if (HeroNoticeable) { Go(MonsterState::Suspect); SinceWarned = 0; Out.Warned = true; }
		break;
	case MonsterState::Suspect:
		if (Frame >= 60) Go(MonsterState::Engage);
		break;
	case MonsterState::Engage:
	{
		if (PauseLeft > 0) { --PauseLeft; break; }
		if (!TokenFree || SinceWarned < 2 * TicksPerSecond) break;
		// Wait a moment for the planned attack to come into reach. If the hero keeps
		// away from it, use anything that does reach, so nobody can stall a creature.
		const AttackData& Planned = Data().Attacks[PlannedAttack];
		int Near = 0;
		while (Near < Data().AttackCount && !(Data().Attacks[Near].Close && Distance <= Data().Attacks[Near].MaxRange)) ++Near;
		if (Near < Data().AttackCount) AttackIndex = Near;
		else if (Distance >= Planned.MinRange && Distance <= Planned.MaxRange) AttackIndex = PlannedAttack;
		else
		{
			if (++PlanFrames < 3 * TicksPerSecond / 2) break;
			int Choices[8]; int Count = 0;
			for (int I = 0; I < Data().AttackCount; ++I)
				if (Ready(Data().Attacks[I]) && Distance >= Data().Attacks[I].MinRange && Distance <= Data().Attacks[I].MaxRange) Choices[Count++] = I;
			if (Count == 0) break;
			AttackIndex = Choices[static_cast<int>(Random.Unit() * Count)];
		}
		HasToken = true;
		Out.AttackStarted = true;
		Go(MonsterState::Windup);
		break;
	}
	case MonsterState::Windup:
		if (WindupFrames() - Frame == 18) Out.Glint = true;
		if (Frame >= WindupFrames()) { Go(MonsterState::Strike); Out.Contact = true; }
		break;
	case MonsterState::Strike:
		if (Frame >= Attack().Active)
		{
			Out.StrikeEnded = true;
			// The next blow of a series has its own wind-up and glint, and keeps the token.
			if (FollowUp(Distance)) { Go(MonsterState::Windup); Out.AttackStarted = true; }
			else { Go(MonsterState::Recover); HasToken = false; }
		}
		break;
	case MonsterState::Recover:
		if (Frame >= Attack().Recovery)
		{
			Go(MonsterState::Engage);
			PauseLeft = static_cast<int>(PauseBase * (0.8f + 0.4f * Random.Unit()) * (1.f - .26f * Rage())) - Attack().Recovery;
			Plan();
		}
		break;
	case MonsterState::Broken:
		if (Frame >= 150) { Posture = 0; PauseLeft = 30; Go(MonsterState::Engage); }
		break;
	case MonsterState::Return:
		Health = std::min(MaxHealth, Health + MaxHealth / 300.f);
		break;
	default: break;
	}
	return Out;
}

float Monster::TakeHit(float Damage, float PostureDamage)
{
	if (State == MonsterState::Dead) return 0;
	if (Damage > 0 && Data().Parry > 0 && State == MonsterState::Engage && Random.Unit() < Data().Parry)
	{
		// Steel on steel. Little gets through, but the shock wears the guard
		// down faster, and the answer comes quickly.
		ParryFrames = ParryDuration;
		PauseLeft = std::min(PauseLeft, 14);
		Damage *= .35f;
		PostureDamage *= 1.6f;
	}
	const float Dealt = Damage * (1.f - (State == MonsterState::Broken ? 0.f : Data().Armour)) * (Open() ? 1.f : Data().Guarded);
	Health -= Dealt;
	PostureQuiet = 0;
	if (Health <= 0) { Health = 0; HasToken = false; Go(MonsterState::Dead); return Dealt; }
	if (State == MonsterState::Rest || (State == MonsterState::Suspect && !IsTitan(Kind)) || State == MonsterState::Return)
	{
		SinceWarned = 0;
		Go(MonsterState::Engage);
	}
	if (State != MonsterState::Broken)
	{
		Posture += PostureDamage * (Open() ? 1.f : Data().Guarded);
		if (Posture >= Data().PostureMax) { HasToken = false; Go(MonsterState::Broken); }
	}
	return Dealt;
}

// ---------------------------------------------------------------- Levels

LevelBand BandFor(int HeroLevel, bool First, int Depth, bool Night, int RegionMin, int RegionMax)
{
	const int Low = HeroLevel - (First ? 2 : 4) + Depth + (Night ? 1 : 0);
	const int High = HeroLevel + (First ? 0 : 2) + Depth + (Night ? 2 : 0);
	return { std::clamp(Low, RegionMin, RegionMax), std::clamp(High, RegionMin, RegionMax) };
}

int RollLevel(LevelBand Band, Rng& Random)
{
	const float T = (Random.Unit() + Random.Unit()) * 0.5f;
	return static_cast<int>(std::lround(Band.Low + (Band.High - Band.Low) * T));
}

int ExperienceToNext(int Level)
{
	const double X = Level - 1;
	return static_cast<int>(std::lround(150.0 * (1 + 0.06 * X) * (1 + 2 * X / 88.0) / 10.0)) * 10;
}

float ExperienceBase(Species S)
{
	const float Weaver = GetSpecies(Species::Weaver).Health, Serpent = GetSpecies(Species::Rootcoil).Health;
	return 18.f + 8.f * (GetSpecies(S).Health - Serpent) / (Weaver - Serpent);
}

float ExperienceForKill(float Base, int MonsterLevel, int HeroLevel, bool Night)
{
	const float Gap = std::clamp(1.f + 0.1f * (MonsterLevel - HeroLevel), 0.25f, 1.5f);
	return Base * (1 + 0.06f * (MonsterLevel - 1)) * Gap * (Night ? 1.2f : 1.f);
}
}
