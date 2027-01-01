#pragma once

// The gait of the sculpted animals, as plain geometry. Centimetres at the
// animal's own scale, +X toward the nose, +Y to its right, +Z up. A bone's
// turn is measured from the sculpted stance, so no bone axis matters here.
#include "CoreMinimal.h"

namespace DBAnimalPose
{
	enum class EKind : uint8 { Deer, Dog, Hare, Squirrel };

	struct FBones
	{
		TArray<FName> Name;
		TArray<int32> Parent;	// Parents come before their children.
		TArray<FVector> Rest;	// Where each bone starts in the sculpted stance.
		TArray<FQuat> Turn;
		FVector Shift=FVector::ZeroVector;	// Moves the hips, and all above them.
		int32 Find(const TCHAR* Bone) const { return Name.IndexOfByKey(FName(Bone)); }
	};

	struct FState
	{
		EKind Kind=EKind::Deer;
		double Age=0.,Phase=0.,Move=0.,Run=0.,Lower=0.,Look=0.,Limp=0.;
	};

	/** Middle of the sole in the sculpted stance, on the right side. */
	inline FVector Sole(EKind Kind,bool Forward)
	{
		switch(Kind)
		{
		case EKind::Deer: return Forward ? FVector(31.5,9.,5.) : FVector(-42.5,9.2,5.);
		case EKind::Dog: return Forward ? FVector(22.2,5.5,2.5) : FVector(-26.5,5.7,2.5);
		case EKind::Hare: return Forward ? FVector(11.2,3.,1.2) : FVector(-1.,5.6,1.4);
		default: return Forward ? FVector(7.6,2.4,.8) : FVector(-2.6,3.5,.8);
		}
	}

	inline FQuat Nod(double Pitch,double Yaw=0.,double Roll=0.) { return FRotator(Pitch,Yaw,Roll).Quaternion(); }

	template<class TGround> void Solve(FBones& B,const FState& S,const TGround& Ground)
	{
		using M=FMath;
		const bool Deer=S.Kind==EKind::Deer,Dog=S.Kind==EKind::Dog,Hare=S.Kind==EKind::Hare,Squirrel=S.Kind==EKind::Squirrel;
		const double Live=1.-S.Limp,Rest=(1.-S.Move)*Live,T=S.Age,P=S.Phase;
		const double Size=Deer ? 1. : Dog ? .53 : Hare ? .24 : .13;
		const bool Hops=Hare || Squirrel;
		const double Bound=Hops ? S.Move : S.Run;	// Both hind feet push together.

		const int32 Hips=B.Find(TEXT("hips"));
		const FVector Fore=B.Rest[B.Find(TEXT("fl_upper"))],Aft=B.Rest[B.Find(TEXT("bl_upper"))];
		const double Front=Ground(Fore.X,0.),Back=Ground(Aft.X,0.);
		const double Slope=M::Clamp(M::RadiansToDegrees(M::Atan2(Front-Back,Fore.X-Aft.X)),-24.,24.)*.85*Live;
		const double Sit=Squirrel ? Rest*(1.-.8*S.Lower) : 0.;
		const double Breath=M::Sin(T*2.4)*Live;
		const double Air=Bound*M::Square(M::Max(0.,M::Sin(P)))*(Hare ? 11. : Squirrel ? 5. : Dog ? 5. : 13.);
		// The back gathers as the hind feet swing under, then opens for the leap.
		const double Coil=Bound*M::Cos(P)*(Hops ? 15. : Dog ? 11. : 6.5);
		const double Rock=Bound*M::Sin(P+.9)*(Hops ? 9. : 5.);
		const double Graze=S.Lower*Live;
		B.Shift=FVector(0.,0.,(Front+Back)*.5+Air-S.Run*2.5*Size
			+S.Move*(1.-Bound)*M::Sin(2.*P)*1.2*Size+Breath*.25*Size-Sit*1.4);
		const double HipPitch=Slope+Rock+Coil+Sit*46.;
		const double ChestPitch=Slope+Rock-Coil*.8+Sit*58.-Graze*(Deer ? 17. : Dog ? 10. : Hare ? 7. : 24.);
		const double Sway=S.Move*(1.-Bound)*M::Sin(P)*2.2;

		// A relaxed neck shares its bend between three joints; the head then
		// settles toward the ground, the horizon or whatever it is watching.
		const double Nibble=M::Sin(T*10.)*Graze;
		const double Drop=Deer ? 118. : Dog ? 62. : Hare ? 50. : 34.;
		const double Neck=Slope*.35-Graze*Drop-S.Run*(Deer ? 21. : Dog ? 25. : 12.)-S.Limp*34.
			+S.Move*(1.-S.Run)*M::Sin(2.*P+.6)*(Deer ? 2.6 : 1.8)+Breath*.8+Sit*12.;
		const double Turn=S.Look*Live+Rest*(1.-Graze)*(Squirrel ? 9.*M::Sin(T*2.1) : 5.*M::Sin(T*.7)+3.*M::Sin(T*1.7));
		const double Face=Slope*.3-Graze*(Deer ? 45. : Dog ? 38. : 34.)+Nibble*2.2+S.Run*(Deer ? 5. : 2.)
			-S.Limp*16.+Rest*M::Sin(T*1.3)*1.6-Sit*4.;

		for(int32 I=0;I<B.Name.Num();++I)
		{
			const FString N=B.Name[I].ToString();
			const FQuat Above=B.Parent[I]>=0 ? B.Turn[B.Parent[I]] : FQuat::Identity;
			FQuat& Q=B.Turn[I];
			Q=Above;
			if(N==TEXT("hips")) Q=Nod(HipPitch,-Sway,Sway*.5);
			else if(N==TEXT("spine")) Q=Nod((HipPitch+ChestPitch)*.5,0.,Breath*.4);
			else if(N==TEXT("chest")) Q=Nod(ChestPitch,Sway,-Sway*.5);
			else if(N==TEXT("neck_0")) Q=Nod(M::Lerp(ChestPitch,Neck,.55),Turn*.22);
			else if(N==TEXT("neck_1")) Q=Nod(M::Lerp(ChestPitch,Neck,.92),Turn*.48);
			else if(N==TEXT("neck_2")) Q=Nod(Neck*1.02,Turn*.74);
			else if(N==TEXT("head")) Q=Nod(Face,Turn,Rest*M::Sin(T*.9)*2.4);
			else if(N==TEXT("ear_l") || N==TEXT("ear_r"))
			{
				// Ears fold back in flight. Now and then one turns by itself.
				const double Side=N==TEXT("ear_l") ? -1. : 1.;
				const double Flick=M::Pow(.5+.5*M::Sin(T*1.9+Side*1.3),14.)*M::Sin(T*21.)*9.*Live;
				Q=Above*Nod((Hare ? 52. : 30.)*S.Run+Flick*.6+Graze*(Hare ? 22. : 0.),Side*(Flick+8.*M::Sin(T*.8+Side)*Rest));
			}
			else if(N.StartsWith(TEXT("tail_")))
			{
				const int32 J=N[5]-TEXT('0');
				if(Deer) Q=Nod(Slope-S.Run*98.,M::Sin(T*8.)*M::Pow(.5+.5*M::Sin(T*1.1),6.)*22.*Live*(J+1));
				else if(Dog) Q=Nod(Slope*.6-S.Run*(24.+5.*J)+S.Run*M::Sin(P-J*.7)*9.-Rest*4.*M::Sin(T*1.1-J*.6),
					(Rest*7.+S.Move*6.)*M::Sin((S.Move>.4 ? P : T*1.5)-J*.65)*(.4+.25*J));
				else if(Hare) Q=Nod(Slope+Coil*.5);
				else Q=Nod(S.Move*(26.+J*9.)+S.Move*M::Sin(P-J*.8)*9.-Sit*4.+Rest*M::Sin(T*1.8-J*.5)*(2.+J),
					Rest*M::Pow(.5+.5*M::Sin(T*.9),8.)*M::Sin(T*13.-J*.8)*9.);
			}
		}

		// Walk the chain once so the legs can hang from the finished trunk.
		TArray<FVector> Now;
		Now.SetNum(B.Name.Num());
		for(int32 I=0;I<B.Name.Num();++I)
		{
			const int32 Up=B.Parent[I];
			Now[I]=Up<0 ? B.Rest[I] : Now[Up]+B.Turn[Up].RotateVector(B.Rest[I]-B.Rest[Up]);
			if(I==Hips) Now[I]+=B.Shift;
		}

		static const TCHAR* const Legs[4][3]={
			{TEXT("fl_upper"),TEXT("fl_lower"),TEXT("fl_foot")},{TEXT("fr_upper"),TEXT("fr_lower"),TEXT("fr_foot")},
			{TEXT("bl_upper"),TEXT("bl_lower"),TEXT("bl_foot")},{TEXT("br_upper"),TEXT("br_lower"),TEXT("br_foot")}};
		for(int32 L=0;L<4;++L)
		{
			const bool Forward=L<2;
			const double Side=L%2 ? 1. : -1.;
			const int32 U=B.Find(Legs[L][0]),K=B.Find(Legs[L][1]),F=B.Find(Legs[L][2]);
			const FVector Hang=B.Rest[U],Mid=B.Rest[K],Ankle=B.Rest[F],Toe=Sole(S.Kind,Forward)*FVector(1.,Side,1.);

			// Walk: four even beats. Trot and lope close up into pairs.
			const double Walk=P+(Side<0. ? UE_PI : 0.)+(Forward ? 0. : UE_PI*.52);
			const double Leap=P+(Forward ? .35 : 2.75)+Side*(Hops ? .10 : .30);
			const double Step=M::Lerp(Walk,Leap,Bound>.5 ? 1. : 0.);
			const double Reach=(Hops ? (Forward ? 7.5 : 10.5)*(Hare ? 1. : .56) : (Deer ? 17.+17.*S.Run : 10.+12.*S.Run))*S.Move;
			const double Lift=M::Max(0.,M::Sin(Step))*S.Move;
			FVector Paw=Toe+FVector(-M::Cos(Step)*Reach,0.,Lift*(Deer ? 11.+13.*S.Run : Dog ? 6.+6.*S.Run : Hare ? 5. : 2.6)+Air*.92);
			Paw.Z+=Ground(Paw.X,Paw.Y);
			// Lean into the stance, and fold the foot under as it swings past.
			const double Lean=M::RadiansToDegrees(M::Atan2(-M::Cos(Step)*Reach,Hang.Z))*.75;
			const double Fold=Lift*(Forward ? (Hops ? 34. : 62.) : (Hops ? 30. : 30.))*(1.-.25*S.Run);
			FQuat Cannon=Nod(Forward || !Hops ? Lean-Fold : -Fold*.9);
			if(Forward && Sit>0.)
			{
				// The squirrel holds its supper to its chin.
				const FVector Meal=Now[U]+FVector(3.9,-Side*1.35,-.4+.35*M::Sin(T*13.));
				Paw=M::Lerp(Paw,Meal,Sit);
				Cannon=FQuat::Slerp(Cannon,Nod(62.,-Side*24.),Sit);
			}
			if(S.Limp>0.)
			{
				Paw=M::Lerp(Paw,Now[U]+(Toe-Hang)*.90+FVector((Forward ? -9. : 7.)*Size,0.,0.),S.Limp);
				Cannon=FQuat::Slerp(Cannon,Nod(Forward ? -26. : 12.),S.Limp);
			}
			const FVector Shank=Cannon.RotateVector(Toe-Ankle);
			const double A=(Mid-Hang).Size(),C=(Ankle-Mid).Size();
			FVector Line=Paw-Shank-Now[U];
			const double Far=Line.Size(),D=M::Clamp(Far,M::Abs(A-C)*1.02+.01,(A+C)*.997);
			Line=Line.GetSafeNormal();
			// Bend toward the side the joint already bends in the sculpture.
			const FVector RestLine=(Ankle-Hang).GetSafeNormal();
			FVector Pole=FQuat::FindBetweenNormals(RestLine,Line).RotateVector((Mid-Hang)-RestLine*((Mid-Hang)|RestLine));
			Pole=(Pole-Line*(Pole|Line)).GetSafeNormal();
			const double Along=(A*A+D*D-C*C)/(2.*D);
			const FVector Joint=Now[U]+Line*Along+Pole*M::Sqrt(M::Max(0.,A*A-Along*Along));
			const FVector Hock=Now[U]+Line*D;
			B.Turn[U]=FQuat::FindBetweenNormals((Mid-Hang).GetSafeNormal(),(Joint-Now[U]).GetSafeNormal());
			B.Turn[K]=FQuat::FindBetweenNormals((Ankle-Mid).GetSafeNormal(),(Hock-Joint).GetSafeNormal());
			B.Turn[F]=Cannon;
		}
	}
}
