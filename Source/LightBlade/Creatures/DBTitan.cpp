// What the three great ones throw: violet fire, black lightning, and water and dust where they come down.
// Every spark is worked out from the clock, so nothing is stored and nothing can be left behind.
#include "Creatures/DBMonster.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "DBAssets.h"
#include "Encounters/DBGameMode.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Player/DBHero.h"
#include "ProceduralMeshComponent.h"
#include "World/DBWorld.h"

using namespace dblade;

namespace DBTitanSparks
{
	float Dice(int32 A, int32 B) { return FMath::Frac(FMath::Abs(FMath::Sin(A * 12.9898f + B * 78.233f)) * 43758.5453f); }
	float Spread(int32 A, int32 B) { return Dice(A, B) * 2.f - 1.f; }

	// Soft discs and ribbons that face the lens, added to one mesh.
	struct FSparks
	{
		FVector Eye, Origin;
		TArray<FVector> Points;
		TArray<FColor> Colours;
		TArray<int32> Faces;
		static FColor Paint(const FLinearColor& C, float Alpha)
		{
			auto Byte = [](float V) { return uint8(FMath::RoundToInt(255.f * FMath::Clamp(V, 0.f, 1.f))); };
			return FColor(Byte(C.R), Byte(C.G), Byte(C.B), Byte(Alpha));
		}
		void Disc(const FVector& P, double Radius, const FLinearColor& C, float Alpha, double Tall = 1.)
		{
			if (Alpha < .01f || Radius < .5) return;
			const FVector View = (Eye - P).GetSafeNormal();
			const FVector Right = (FVector::UpVector ^ View).GetSafeNormal(), Up = View ^ Right;
			constexpr int32 Rim = 9;
			const int32 First = Points.Num();
			Points.Add(P - Origin);
			Colours.Add(Paint(C, Alpha));
			for (int32 I = 0; I < Rim; ++I)
			{
				const double A = I * UE_DOUBLE_TWO_PI / Rim;
				Points.Add(P - Origin + Right * (Radius * FMath::Cos(A)) + Up * (Radius * Tall * FMath::Sin(A)));
				Colours.Add(Paint(C, 0.f));
				Faces.Append({ First, First + 1 + I, First + 1 + (I + 1) % Rim });
			}
		}
		// Bright along the middle, nothing at the edges.
		void Ribbon(const TArray<FVector>& Line, double Width, const FLinearColor& C, float Alpha)
		{
			if (Alpha < .01f) return;
			const int32 First = Points.Num();
			for (int32 I = 0; I < Line.Num(); ++I)
			{
				const FVector Way = Line[FMath::Min(I + 1, Line.Num() - 1)] - Line[FMath::Max(I - 1, 0)];
				const FVector Side = (Way ^ (Eye - Line[I])).GetSafeNormal() * (Width * (1. - .55 * I / Line.Num()));
				Points.Append({ Line[I] - Side - Origin, Line[I] - Origin, Line[I] + Side - Origin });
				Colours.Append({ Paint(C, 0.f), Paint(C, Alpha), Paint(C, 0.f) });
				if (!I) continue;
				const int32 A = First + (I - 1) * 3;
				Faces.Append({ A, A + 1, A + 3, A + 3, A + 1, A + 4, A + 1, A + 2, A + 4, A + 4, A + 2, A + 5 });
			}
		}
		void Bolt(const FVector& From, const FVector& To, double Ragged, double Width, int32 Salt, float Alpha, const FLinearColor& Halo, const FLinearColor& Heart)
		{
			constexpr int32 Steps = 15;
			const FVector Run = To - From, Way = Run.GetSafeNormal(), Side = (Way ^ FVector(.13, .21, .97)).GetSafeNormal(), Lift = Way ^ Side;
			TArray<FVector> Line;
			double S = 0., L = 0.;
			for (int32 I = 0; I <= Steps; ++I)
			{
				const double T = double(I) / Steps, Free = FMath::Sqrt(FMath::Max(0., FMath::Sin(UE_DOUBLE_PI * T)));
				S = .45 * S + Spread(Salt, I * 2) * Ragged;
				L = .45 * L + Spread(Salt, I * 2 + 1) * Ragged;
				Line.Add(From + Run * T + (Side * S + Lift * L) * Free);
			}
			Ribbon(Line, Width * 6.5, Halo, .30f * Alpha);
			Ribbon(Line, Width * 2.3, Halo, .85f * Alpha);
			Ribbon(Line, Width, Heart, Alpha);
			if (Width < 3.) return;
			for (int32 K = 0; K < 4; ++K)
			{
				const FVector Fork = Line[3 + K * 3];
				const FVector End = Fork + Way * (Run.Size() * (.10 + .14 * Dice(Salt, 90 + K))) + (Side * Spread(Salt, 70 + K) + Lift * Spread(Salt, 80 + K)) * (Ragged * 4.5);
				Bolt(Fork, End, Ragged * .5, Width * .42, Salt * 7 + K, .7f * Alpha, Halo, Heart);
			}
		}
	};
	const FLinearColor Violet(.50f, .12f, 1.f), Magenta(1.f, .10f, .62f), Pale(.96f, .80f, 1.f), Spray(.34f, .44f, .50f), Dust(.17f, .16f, .15f), Coal(1.f, .26f, .04f);
}

void ADBMonster::BuildTitan()
{
	if (TitanFx || !Rig) return;
	TitanFx = NewObject<UProceduralMeshComponent>(this);
	TitanFx->SetupAttachment(RootComponent);
	TitanFx->SetUsingAbsoluteLocation(true);
	TitanFx->SetUsingAbsoluteRotation(true);
	TitanFx->SetCastShadow(false);
	TitanFx->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TitanFx->SetCanEverAffectNavigation(false);
	TitanFx->RegisterComponent();
	TitanGlow = NewObject<UPointLightComponent>(this);
	TitanGlow->SetupAttachment(RootComponent);
	TitanGlow->SetIntensityUnits(ELightUnits::Lumens);
	TitanGlow->SetIntensity(0.f);
	TitanGlow->SetAttenuationRadius(2300.f);
	TitanGlow->SetSourceRadius(40.f);
	TitanGlow->SetCastShadows(false);
	TitanGlow->RegisterComponent();
}

void ADBMonster::AnimateTitan(float DeltaSeconds, const FVector& HeroLocation)
{
	using namespace DBTitanSparks;
	if (!TitanFx) return;
	const AttackData& Blow = Rules.Attack();
	const bool Winding = Rules.State == MonsterState::Windup, Striking = Rules.State == MonsterState::Strike;
	const bool Breathes = Rules.Kind == Species::Dragon && Rules.AttackIndex == 4, Bolts = Blow.Shot && !Breathes;
	const bool Slams = (Rules.Kind == Species::Dragon && Rules.AttackIndex == 3) || (Rules.Kind == Species::Stormwing && (Rules.AttackIndex == 2 || Rules.AttackIndex == 4)) ||
		(Rules.Kind == Species::HornedDemon && Rules.AttackIndex == 2);
	const FVector Here = GetActorLocation();
	const FVector Mouth = GetActorTransform().TransformPosition(FVector(Living.Muzzle.X, Living.Muzzle.Y, Living.Muzzle.Z));
	// The demon calls it between his raised hands, the dragon spits it.
	const FVector Source = Rules.Kind == Species::Stormwing ? Here + Aim * 70. + FVector(0., 0., 250.) : Mouth;

	// Each event starts its own clock, and only the first active moment starts it.
	const float Step = Freeze > 0 ? 0.f : DeltaSeconds;
	TitanBreath += Step; TitanBolt += Step; TitanSplash += Step;
	if (Striking && !bTitanStruck)
	{
		const FVector Reach = (HeroLocation - Here) * FVector(1., 1., 0.);
		const double Along = FMath::Clamp(Reach | Aim, 200., Blow.MaxRange * 100.);
		TitanMark = Here + Aim * Along;
		TitanMark.Z = Terrain ? Terrain->Elevation(TitanMark.X, TitanMark.Y) + 8. : Here.Z;
		if (Breathes) TitanBreath = 0.f;
		if (Bolts) TitanBolt = 0.f;
		if (Slams) { TitanSplash = 0.f; TitanSpot = Here + Aim * (Rules.Kind == Species::Dragon ? 330. : 110.); }
	}
	bTitanStruck = Striking;
	const bool Roaring = Rules.State == MonsterState::Suspect;
	if (Roaring && !bTitanRoared && Rules.Kind == Species::Dragon) { TitanSplash = 0.f; TitanSpot = Here; }
	bTitanRoared = Roaring;

	constexpr float BreathPour = .50f, PuffLife = .62f, BoltLife = .42f, SplashLife = 1.25f;
	const bool Breath = TitanBreath < BreathPour + PuffLife, Bolt = TitanBolt < BoltLife, Splash = TitanSplash < SplashLife;
	const float Charge = Winding && (Breathes || Bolts) ? float(Rules.Frame) / Rules.WindupFrames() : 0.f;
	const float Fury = Alive() ? .16f * Rules.Rage() : 0.f;

	float Power = 0.f;
	FLinearColor Tone = Violet;
	FVector Lamp = Source;
	if (Charge > 0.f) Power = 260.f * Charge * Charge;
	if (Breath)
	{
		Lamp = Mouth + Aim * (900. * FMath::Min(1.f, TitanBreath / .4f));
		Power = 1500.f * FMath::SmoothStep(0.f, .08f, TitanBreath) * (1.f - FMath::SmoothStep(BreathPour, BreathPour + PuffLife, TitanBreath)) * (.85f + .15f * FMath::Sin(Clock * 47.f));
	}
	if (Bolt)
	{
		Lamp = FMath::Lerp(Source, TitanMark, .6) + FVector(0., 0., 60.);
		Power = 3600.f * FMath::Square(1.f - TitanBolt / BoltLife) * (.6f + .4f * Dice(int32(TitanBolt * 30.f), 3));
		Tone = FLinearColor(.86f, .36f, 1.f);
	}
	if (Power <= 0.f && Fury > 0.f)
	{
		// The cracks in the hide burn through as it loses its temper.
		Power = 300.f * Fury * (.8f + .2f * FMath::Sin(Clock * 5.1f));
		Tone = Rules.Kind == Species::HornedDemon ? FLinearColor(1.f, .16f, .05f) : Coal;
		Lamp = Here + GetActorForwardVector() * 130. + FVector(0., 0., 190.);
	}
	TitanGlow->SetWorldLocation(Lamp);
	TitanGlow->SetLightColor(Tone);
	TitanGlow->SetIntensity(Power);

	const auto* Player = GetWorld()->GetFirstPlayerController();
	if (!(Breath || Bolt || Splash || Charge > 0.f) || !Player || !Player->PlayerCameraManager)
	{
		if (TitanFx->IsVisible()) TitanFx->SetVisibility(false);
		return;
	}
	FSparks Sparks;
	Sparks.Eye = Player->PlayerCameraManager->GetCameraLocation();
	Sparks.Origin = Here;
	if (Charge > 0.f)
	{
		// Light is drawn in from all round before it is let go.
		Sparks.Disc(Source, 16. + 46. * Charge, Violet, .55f * Charge);
		Sparks.Disc(Source, 7. + 17. * Charge, Pale, .9f * Charge);
		for (int32 I = 0; I < 26; ++I)
		{
			const float T = FMath::Frac(Clock * 1.5f + Dice(I, 1));
			const FVector Out = FVector(Spread(I, 2), Spread(I, 3), Spread(I, 4)).GetSafeNormal() * ((1.f - T) * (130. + 90. * Dice(I, 5)));
			Sparks.Disc(Source + Out, 3.5 + 3. * Dice(I, 6), I % 3 ? Violet : Magenta, Charge * T);
		}
		if (Bolts && Charge > .35f)
			for (int32 K = 0; K < 3; ++K)
			{
				const int32 Salt = int32(Clock * 17.f) * 5 + K;
				const FVector Out(Spread(Salt, 1), Spread(Salt, 2), Spread(Salt, 3));
				Sparks.Bolt(Source, Source + Out.GetSafeNormal() * (70. + 110. * Dice(Salt, 4)), 13., 1.5, Salt, .8f * Charge, Magenta, Pale);
			}
	}
	if (Breath)
	{
		constexpr int32 Puffs = 130;
		const FVector Side(-Aim.Y, Aim.X, 0.);
		const double Length = Blow.MaxRange * 100.;
		const FVector Goal = Here + Aim * Length + FVector(0., 0., 60.);
		const FVector Way = (Goal - Mouth).GetSafeNormal(), Over = Way ^ Side;
		for (int32 I = 0; I < Puffs; ++I)
		{
			const float Age = TitanBreath - BreathPour * (I + Dice(I, 1)) / Puffs, T = Age / PuffLife;
			if (T <= 0.f || T >= 1.f) continue;
			const double Gone = Length * (1.35 * T - .35 * T * T), Wide = 12. + .105 * Gone;
			const FVector P = Mouth + Way * Gone + Side * (Spread(I, 2) * Wide * (1. + .35 * FMath::Sin(Age * 15. + I))) + Over * (Spread(I, 3) * Wide * .8) + FVector(0., 0., 60. * T * T);
			const float Fade = FMath::SmoothStep(0.f, .07f, T) * (1.f - FMath::SmoothStep(.55f, 1.f, T));
			const FLinearColor Heat = FMath::Lerp(FMath::Lerp(Pale, Violet, FMath::Clamp(T * 3.2f, 0.f, 1.f)), FLinearColor(.20f, .02f, .38f), FMath::Clamp(T * 1.7f - .7f, 0.f, 1.f));
			Sparks.Disc(P, (15. + 105. * T) * (.7 + .6 * Dice(I, 4)), Heat, .62f * Fade, .82);
			if (I % 3 == 0) Sparks.Disc(P + Side * (Spread(I, 7) * Wide * .7) + FVector(0., 0., 40. * T), 3.2, I % 2 ? Magenta : Pale, Fade);
		}
	}
	if (Bolt)
	{
		// A new path twenty times a second. Between two of them it goes dark for an instant.
		const int32 Salt = int32(TitanBolt * 20.f) * 31 + int32(uint32(Seed) % 97u);
		const float Fade = (1.f - TitanBolt / BoltLife) * (.55f + .45f * Dice(Salt, 1));
		const double Far = FVector::Dist(Source, TitanMark);
		Sparks.Bolt(Source, TitanMark, 20. + .035 * Far, 7., Salt, Fade, Violet, Pale);
		Sparks.Bolt(Source + FVector(0., 0., 18.), TitanMark + FVector(Spread(Salt, 5) * 90., Spread(Salt, 6) * 90., 0.), 26. + .05 * Far, 3.6, Salt + 11, .8f * Fade, Magenta, Pale);
		Sparks.Disc(TitanMark + FVector(0., 0., 20.), 150., Violet, .55f * Fade);
		Sparks.Disc(TitanMark + FVector(0., 0., 20.), 50., Pale, Fade);
		for (int32 K = 0; K < 5; ++K)
		{
			const double A = K * 1.2566 + Dice(Salt, 20 + K);
			Sparks.Bolt(TitanMark, TitanMark + FVector(FMath::Cos(A), FMath::Sin(A), .12) * (110. + 110. * Dice(Salt, 30 + K)), 14., 1.7, Salt + 40 + K, .9f * Fade, Magenta, Pale);
		}
	}
	if (Splash)
	{
		const bool Wet = Rules.Kind == Species::Dragon;
		const float T = TitanSplash;
		for (int32 I = 0; I < 90; ++I)
		{
			const double Turn = I * 2.39996, Speed = (Wet ? 250. : 210.) * (.45 + .8 * Dice(I, 1)), Rise = (Wet ? 560. : 170.) * (.35 + .8 * Dice(I, 2));
			const FVector Out(FMath::Cos(Turn), FMath::Sin(Turn), 0.);
			const double Up = Rise * T - 490. * T * T * (Wet ? 1. : .3);
			if (Up < -10.) continue;
			const float Fade = (1.f - FMath::SmoothStep(.35f * SplashLife, SplashLife, T)) * FMath::SmoothStep(0.f, .05f, T);
			Sparks.Disc(TitanSpot + Out * (60. + Speed * T) + FVector(0., 0., 14. + Up), Wet ? 9. + 38. * T : 24. + 80. * T, Wet ? Spray : Dust, (Wet ? .42f : .26f) * Fade, Wet ? 1.5 : .8);
			if (!Wet && I % 3 == 0) Sparks.Disc(TitanSpot + Out * (40. + Speed * 1.5 * T) + FVector(0., 0., 10. + Up * 1.4), 3., Coal, Fade);
		}
	}
	if (Sparks.Faces.IsEmpty()) { TitanFx->SetVisibility(false); return; }
	TitanFx->SetWorldLocation(Here);
	TitanFx->CreateMeshSection(0, Sparks.Points, Sparks.Faces, {}, {}, Sparks.Colours, {}, false);
	TitanFx->SetMaterial(0, DBAssets::Find<UMaterialInterface>(TEXT("World/M_Hearthlight")));
	TitanFx->SetVisibility(true);
}
