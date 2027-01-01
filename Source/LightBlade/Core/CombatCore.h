// Light Blade combat rules. Plain C++ with no Unreal types, so the rules can be tested without the engine.
// One tick is one frame at 60 per second. Distances are in metres.
#pragma once

#include <cstdint>

namespace dblade
{
constexpr int TicksPerSecond = 60;

enum class Move : uint8_t
{
	None, Light1, Light2, Light3, Heavy, ChargedHeavy, Palm, Kick, Crescent, LightLance, Finisher, Mend, DawnSurge, Count
};

enum class Action : uint8_t
{
	// Highest priority first. When two presses land close together the earlier entry is kept.
	None, Ward, Dodge, Finisher, DawnSurge, LightLance, Crescent, Mend, Heavy, Light, Kick, Palm
};

enum class HeroState : uint8_t { Ready, Attacking, Warding, Dodging, Flinching, Dead };
enum class Weapon : uint8_t { Sword, Fists, Staff };
enum class Defence : uint8_t { None, Hit, HeldWard, AutoBlock, PerfectWard, Dodged };

struct MoveData
{
	const char* Name;
	int Startup, Active, Recovery;
	int DefendFrom, ChainFrom; // recovery frames; -1 means never
	float Damage, Posture, Stamina, Focus, Range;
	int Hitstop;

	int Length() const { return Startup + Active + Recovery; }
	// First frame that accepts another attack. Finishers must play out.
	int ChainFrame() const { return ChainFrom < 0 ? Length() : Startup + Active + ChainFrom; }
};

const MoveData& GetMove(Move Id);

struct Rng
{
	uint64_t State;
	explicit Rng(uint64_t Seed = 1) : State(Seed) {}
	uint64_t Next();
	float Unit();
};

struct IncomingAttack
{
	float Damage = 0;
	bool Wardable = true;       // white glint; false is the red-orange ring
	float AngleFromFacing = 0;  // degrees
	bool Webs = false;          // an undefended hit also slows the hero
};

/** What the hero did on one tick, for the presentation layer to act on. */
struct HeroEvents
{
	bool MoveStarted = false;
	bool ActiveStarted = false; // launch once, on the release frame
	bool MeleeActive = false;   // sample contact throughout the swing
	bool DefenceStarted = false;
	bool DefenceResolved = false;
	Defence Result = Defence::None;
	float DamageTaken = 0;
	bool Died = false;
};

struct Hero
{
	float MaxHealth = 100, Health = 100, Stamina = 100, Focus = 25, Posture = 0;
	float BladeAttack = 100;
	static constexpr int ShieldDuration=8*TicksPerSecond, ShieldRecovery=15*TicksPerSecond;
	static constexpr float ShieldCost=25.f;
	int ShieldFrames=0, ShieldImpact=0, ShieldCooldown=0;
	float ShieldPoints=0;
	static constexpr int SnareDuration=5*TicksPerSecond/4;
	int SnaredFrames=0;
	/** Webs and snares halve ordinary movement. Dodging is never slowed, so there is always a way out. */
	float MoveScale() const { return SnaredFrames>0 ? .5f : 1.f; }
	// One point per useful cast, even when it heals or absorbs many times.
	int HealingPractice=0, WardPractice=0;
	bool HealCredited=false, WardCredited=false;
	int HealCastRank=1, WardCastRank=1;
	static int MagicRank(int Uses) { return Uses>=12 ? 3 : Uses>=4 ? 2 : 1; }
	int HealRank() const { return MagicRank(HealingPractice); }
	int WardRank() const { return MagicRank(WardPractice); }
	float ShieldCapacity() const { return MaxHealth*(.4f+.1f*(WardCastRank-1)); }
	void RestoreMagic(float Fraction);
	bool CastShield();
	Weapon Held = Weapon::Sword;
	bool AutoLight = true, AutoBlock = true, AssistedWard = false;

	HeroState State = HeroState::Ready;
	Move Current = Move::None;
	int Frame = 0;          // frames since the current state or move began
	bool WardHeld = false;  // the ward input is down
	bool Engaged = false;   // a target is clicked and has not been cancelled
	bool TargetInReach = false;
	bool TargetBroken = false;
	int MendRemaining() const { return MendFrames; }
	bool CounterReady() const { return CounterFrames > 0; }

	void Press(Action A);
	Move Resolve(Action A) const;
	bool CanPay(Action A) const;
	void ClearExhaustion() { WindedFrames = 0; }
	float AttackLockFraction() const;
	Action BufferedAction() const { return Buffered; }
	void ClearBuffer() { Buffered = Action::None; }
	HeroEvents Tick();

	/** Called when a white or red glint first aims at the hero, with the frames left until contact. */
	void NotifyGlint(int FramesToContact, bool Wardable, float AngleFromFacing);
	/** Called on the contact frame. The result arrives through HeroEvents, up to three frames later. */
	void Receive(const IncomingAttack& Attack);
	/** True while a blow has landed but is not yet resolved. A fight must not end before it is. */
	bool BlowPending() const { return Pending; }

	/** Damage the current move deals, with blade, counter and weave bonuses. Call once for each active phase. */
	float OutgoingDamage();
	void LandedHit();
	void PerfectWardReward();
	void Reset();

	static float MaxHealthAtLevel(int Level) { return 100.f + 6.f * (Level - 1); }
	static float BladeAttackAt(int Tier, int Edge) { return 100.f + 60.f * (Tier - 1) + 11.f * Edge; }

private:
	Action Buffered = Action::None;
	int BufferAge = 0;
	int StaminaPause = 0, WindedFrames = 0, CounterFrames = 0, PostureQuiet = 0;
	int BlockIn = -1;              // frames until an automatic block should begin
	bool WardIsAutomatic = false;
	int RecentAutoBlocks = 0, SinceAutoBlock = 1000;
	int ChainStep = 0, SinceLight = 1000;
	int MendFrames = 0;
	int Weave = 0, LastKind = -1, SameMove = 0;
	Move LastMove = Move::None;
	bool CounterMove = false;
	bool Pending = false;
	int PendingFrames = 0;
	IncomingAttack PendingAttack;

	int PerfectWindow() const { return AssistedWard ? 10 : 6; }
	bool Legal(Action A) const;
	void Start(Action A);
	void StartMove(Move M);
	void Spend(float Amount);
	void ApplyPending(HeroEvents& Out);
};

// Persistent IDs. Append new species just before Count so older saves retain their creatures.
enum class Species : uint8_t { Rootcoil, Weaver, Boar, Wolf, Drake, Golem, Crawler, Croc, Stag, Walker, Cat, Toad, Wendigo, Bark, Centipede, Grub, Queen, Moss, Spinner, Knight, Sorcerer, Spineback, Reaper, Wraith, Ghoul, Graveyard,
	Reaver, Cutthroat, Axeman, Archer, Shieldman, Captain, Guard,
	Dragon, Stormwing, HornedDemon, Count };
/** The people among the enemies: bandits, their captain and the armoured guards. */
constexpr bool IsOutlaw(Species S) { return S >= Species::Reaver && S <= Species::Guard; }
/** The three great ones, each alone in a place of its own. They grow wilder as they are wounded. */
constexpr bool IsTitan(Species S) { return S >= Species::Dragon && S <= Species::HornedDemon; }
enum class MonsterState : uint8_t { Rest, Suspect, Engage, Windup, Strike, Recover, Broken, Return, Dead };

struct AttackData
{
	const char* Name;
	int Windup, Active, Recovery;
	float Damage;
	bool Wardable;
	float MinRange, MaxRange;
	float Lunge;  // metres travelled during the active frames
	bool Webs;
	int Next = -1;         // the blow that can follow this one without a pause
	float NextChance = 0;
	bool Shot = false;     // an arrow: the attacker stays where it stands
	bool Close = false;    // only used when the hero comes this near, never planned
	float Below = 1.f;     // kept back until no more than this share of its health is left
};

struct SpeciesData
{
	const char* Name;
	float Health, Armour, PostureMax, MoveSpeed, NoticeRange;
	float PreferredRange;
	float Guarded; // share of damage taken while it is not open after an attack
	const AttackData* Attacks;
	int AttackCount;
	float Parry = 0;  // chance to turn a blow aside while on guard
};

const SpeciesData& GetSpecies(Species S);

struct MonsterEvents
{
	bool Warned = false;   // the sound cue that must come before any attack
	bool AttackStarted = false;
	bool Glint = false;
	bool Contact = false;  // first active frame: test reach and hit the hero
	bool StrikeEnded = false;
	bool Enraged = false;  // a titan has just been driven to its next pitch of fury
};

struct Monster
{
	Species Kind = Species::Rootcoil;
	int Level = 1;
	float MaxHealth = 1, Health = 1, Posture = 0, Speed = 1;
	MonsterState State = MonsterState::Rest;
	int Frame = 0;
	int AttackIndex = 0;
	int PlannedAttack = 0;  // chosen early, so the creature can walk to the right distance for it
	bool HasToken = false;
	static constexpr int ParryDuration = 26;
	int ParryFrames = 0;    // counts down after a blow was turned aside, for the pose and the sound

	void Init(Species S, int InLevel, int HeroLevel, bool Night, uint64_t Seed);
	const SpeciesData& Data() const { return GetSpecies(Kind); }
	const AttackData& Attack() const { return Data().Attacks[AttackIndex]; }
	int WindupFrames() const;
	/** How far a titan has been driven: 0 whole, 1 below two thirds of its health, 2 below a third. */
	int Rage() const { return !IsTitan(Kind) || Health > MaxHealth * .66f ? 0 : Health > MaxHealth * .33f ? 1 : 2; }
	bool Open() const { return State == MonsterState::Strike || State == MonsterState::Recover || State == MonsterState::Broken; }
	int FramesToContact() const { return State == MonsterState::Windup ? WindupFrames() - Frame : -1; }
	float AttackDamage() const;
	/** Where the creature wants to stand: its usual distance while it rests, then inside the reach of its planned attack. */
	float WantedRange() const;

	/** TokenFree says whether the fight still has an attack token to hand out. */
	MonsterEvents Tick(float Distance, bool HeroNoticeable, bool TokenFree);
	/** Returns the damage dealt after armour. */
	float TakeHit(float Damage, float PostureDamage);
	void SendHome();
	bool InFight() const { return State != MonsterState::Rest && State != MonsterState::Dead && State != MonsterState::Return; }

private:
	Rng Random{1};
	int PauseLeft = 0, PauseBase = 144, PostureQuiet = 0, SinceWarned = 0;
	int PlanFrames = 0;
	int Fury = 0;           // the pitch of rage it has already roared at
	bool Ready(const AttackData& A) const { return Health <= MaxHealth * A.Below; }
	bool FollowUp(float Distance);
	void Go(MonsterState S) { State = S; Frame = 0; }
	void Plan();
};

struct LevelBand { int Low, High; };
LevelBand BandFor(int HeroLevel, bool FirstVisit, int DepthShift, bool Night, int RegionMin, int RegionMax);
int RollLevel(LevelBand Band, Rng& Random);
int ExperienceToNext(int Level);
/** Tougher creatures teach more. The two original monsters keep their old values, 18 and 26. */
float ExperienceBase(Species S);
float ExperienceForKill(float Base, int MonsterLevel, int HeroLevel, bool Night);
}
