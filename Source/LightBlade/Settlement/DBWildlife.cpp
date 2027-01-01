// Each animal has one collision-free mesh. Build poses in centimetres with
// +X toward the nose, then place the whole animal on the sampled landscape.
#include "World/DBWorld.h"
#include "World/DBFrontierLayout.h"
#include "Settlement/DBTrailSurvey.h"
#include "Settlement/DBAnimalRig.h"
#include "Components/PoseableMeshComponent.h"
#include "DBAssets.h"
#include "Creatures/DBMonster.h"
#include "Encounters/DBGameMode.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ProceduralMeshComponent.h"

namespace DBPasture
{
	enum class EBreed : uint8 { Hind, Stag, Hare, Sheep, Ram, Squirrel, Coyote, Fox };

	// Keep positions rather than actors so a rest or a change of watch can
	// replace the enemy roster without leaving a herd bound to the old one.
	enum class EAlarm : uint8 { Player, Cart, Monster };
	struct FNoise
	{
		FVector Location;
		EAlarm Source;
	};

	struct FAnimal
	{
		EBreed Breed=EBreed::Hind;
		FVector Home=FVector::ZeroVector,Position=FVector::ZeroVector,Goal=FVector::ZeroVector;
		FVector Along=FVector::ForwardVector,Across=FVector::RightVector;
		double HalfLength=0.,HalfWidth=0.;
		const DBFrontier::FCartway* Lane=nullptr;
		double HomeAlong=0.,HomeAcross=0.;
		float Scale=1.f,Shade=1.f,Yaw=0.f,Speed=0.f,Phase=0.f,Age=0.f;
		float Wait=0.f,Alert=0.f,Lower=0.f,PoseTime=0.f,Look=0.f;
		float Reaction=0.f;
		double EscapeStart=0.;
		int32 Band=INDEX_NONE;
		// A roaming animal sleeps as a dead one until its band is placed.
		bool Dead=false;
		int32 Hits=0,Blow=0;
		float Gone=0.f,Topple=1.f;
		TWeakObjectPtr<UMeshComponent> Body;
		// The sculpted model. Livestock, and any animal whose model has not
		// been imported, keep the simple procedural body.
		TSharedPtr<FDBAnimalRig> Rig;
		const TCHAR* Model() const
		{
			return Livestock() ? nullptr : Breed==EBreed::Stag ? TEXT("stag") : Hare() ? TEXT("hare") : Squirrel() ? TEXT("squirrel") :
				Fox() ? TEXT("fox") : Coyote() ? TEXT("coyote") : TEXT("hind");
		}
		void PoseRig(const ADBWorld& Land,double Limp)
		{
			DBAnimalPose::FState S;
			S.Age=Age;S.Phase=Phase;S.Lower=Lower;S.Look=Look;S.Limp=Limp;
			S.Move=FMath::SmoothStep(0.,Squirrel()?88.:Hare()?70.:54.,double(Speed));
			S.Run=Hare() ? FMath::SmoothStep(110.,230.,double(Speed)) : Squirrel() ? FMath::SmoothStep(108.,230.,double(Speed)) : FMath::SmoothStep(108.,340.,double(Speed));
			const FQuat Heading=FRotator(0.,Yaw,0.).Quaternion();
			Rig->Pose(S,[&](double X,double Y)
			{
				const FVector At=Position+Heading.RotateVector(FVector(X,Y,0.)*Scale);
				return (Land.Elevation(At.X,At.Y)-Position.Z)/Scale;
			});
		}
		bool Livestock() const {return Breed==EBreed::Sheep || Breed==EBreed::Ram;}
		bool Hare() const {return Breed==EBreed::Hare;}
		bool Squirrel() const {return Breed==EBreed::Squirrel;}
		// The fox shares the coyote's build and gait in its own coat.
		bool Fox() const {return Breed==EBreed::Fox;}
		bool Coyote() const {return Breed==EBreed::Coyote || Fox();}
		int32 Toughness() const {return Breed==EBreed::Stag ? 3 : Small() || Fox() ? 1 : 2;}
		int32 Bounty() const {return Breed==EBreed::Stag ? 4 : Small() ? 1 : Fox() ? 2 : 3;}
		const TCHAR* Name() const
		{
			return Breed==EBreed::Stag ? TEXT("Stag") : Hare() ? TEXT("Hare") : Squirrel() ? TEXT("Squirrel") :
				Fox() ? TEXT("Fox") : Coyote() ? TEXT("Coyote") : TEXT("Deer");
		}
		// Chest height and half the width of the flank, in world centimetres.
		double Chest() const {return Scale*(Squirrel()?11. : Hare()?20. : Coyote()?47. : 88.);}
		double Flank() const {return Scale*(Squirrel()?4.5 : Hare()?9. : Coyote()?12. : 18.);}
		bool Small() const {return Hare() || Squirrel();}
		// Use the same shoulder as the blade scatter. Foragers emerge into
		// short grass beside a wheel rut, within their own home territory.
		void SeekVerge(double U,double& W) const
		{
			if(!Lane) return;
			const double Station=HomeAlong+U;
			if(Lane->Fade(Station)<.98) return;
			const double Centre=Lane->Centre(Station);
			const double Side=HomeAcross>Centre ? 1. : -1.;
			const double Offset=Side*Lane->Width(Station)*(142.+16.*FMath::Sin(Phase+Station*.01));
			const double Candidate=Centre+Offset-HomeAcross;
			if(FMath::Abs(Candidate)<HalfWidth) W=Candidate;
		}
		double Notice() const {return Squirrel()?440. : Coyote()?1490. : Livestock()?290. : Hare()?855. : 1450.;}
		double VisibleRange() const {return Squirrel()?2400. : Coyote()?6300. : Hare()?4050. : 9000.;}
	};

	// Family members share a feeding patch, not a fixed formation. Their
	// own pauses, candidate footpaths and short head turns stay independent.
	struct FBand
	{
		int32 Start=0,End=0;
		FVector Patch=FVector::ZeroVector;
		FNoise Alarm{FVector::ZeroVector,EAlarm::Player};
		float ChangeIn=0.f,QuietIn=0.f;
		FRandomStream Dice;
		// Roaming bands follow the hero across the country, a few at a time.
		bool Roams=false,Wood=false,Awake=false;
		float Rest=0.f;

		// A wounded or killed animal scatters the rest of its family.
		void Scatter(TArray<FAnimal>& Herd,const FVector& From)
		{
			Alarm={From,EAlarm::Player};
			QuietIn=Dice.FRandRange(4.f,6.f);
			for(int32 I=Start;I<End;++I)
			{
				FAnimal& A=Herd[I];
				if(A.Dead) continue;
				A.EscapeStart=0.;
				A.Reaction=Dice.FRandRange(.02f,.22f);
				A.Goal=A.Position;
				A.Wait=A.Reaction;
			}
		}

		void Advance(TArray<FAnimal>& Herd,const FVector& Player,float DT,double Approach,
			TConstArrayView<FNoise> Sounds,bool Trace)
		{
			const FAnimal& Lead=Herd[Start];
			if (FVector::DistSquared2D(Player,Lead.Home)>FMath::Square(Lead.VisibleRange()+Lead.HalfLength+Lead.HalfWidth)) return;
			QuietIn=FMath::Max(0.f,QuietIn-DT);
			ChangeIn-=DT;
			if (ChangeIn<=0.f)
			{
				const double Direction=((Patch-Lead.Home)|Lead.Along)>0. ? -1. : 1.;
				Patch=Lead.Home+Lead.Along*(Direction*Lead.HalfLength*Dice.FRandRange(.35f,.72f))
					+Lead.Across*(Lead.HalfWidth*Dice.FRandRange(-.62f,.62f));
				ChangeIn=Dice.FRandRange(14.f,24.f);
			}
			if (QuietIn>0.f || (Roams && !Awake)) return;
			// Startle the nearest animal first. The rest lift their heads
			// and bolt in a ripple, even when only one crossed the threshold.
			double Nearest=FMath::Square(Lead.Notice()*Approach);
			int32 Sentinel=INDEX_NONE;
			for (int32 I=Start;I<End;++I)
			{
				if (Herd[I].Dead) continue;
				const double D=FVector::DistSquared2D(Player,Herd[I].Position);
				if (D<Nearest) {Sentinel=I;Nearest=D;}
			}
			FNoise Trigger{Player,EAlarm::Player};
			// Direct player approach takes priority. The creak of a cart
			// reaches a shorter distance than a hunting party in the grass.
			if (Sentinel==INDEX_NONE)
			{
				Nearest=DBL_MAX;
				for(const auto& Sound:Sounds)
				{
					const double Radius=FMath::Min(Lead.Notice(),Sound.Source==EAlarm::Cart ? 735. : 1260.);
					if (FVector::DistSquared2D(Sound.Location,Lead.Home)>FMath::Square(Radius+Lead.HalfLength+Lead.HalfWidth))
						continue;
					for(int32 I=Start;I<End;++I)
					{
						if(Herd[I].Dead) continue;
						const double D=FVector::DistSquared2D(Sound.Location,Herd[I].Position);
						if(D<Nearest && D<FMath::Square(Radius)) {Nearest=D; Sentinel=I; Trigger=Sound;}
					}
				}
				if(Sentinel==INDEX_NONE) return;
			}
			Alarm=Trigger;
			QuietIn=Dice.FRandRange(6.f,8.f);
			for (int32 I=Start;I<End;++I)
			{
				FAnimal& A=Herd[I];
				A.EscapeStart=0.;
				A.Reaction=I==Sentinel ? .09f : Dice.FRandRange(.17f,.46f);
				A.Goal=A.Position;
				A.Wait=A.Reaction;
			}
			if (Trace) UE_LOG(LogTemp,Display,TEXT("Wildlife flight band=%d size=%d distance=%.1fm source=%s"),
				Lead.Band,End-Start,FMath::Sqrt(Nearest)*.01,Alarm.Source==EAlarm::Cart ? TEXT("cart") :
				Alarm.Source==EAlarm::Monster ? TEXT("monster") : TEXT("player"));
		}
	};

	// Keep vertex colours in linear space for the two pasture materials.
	static FColor Tone(FColor C,double Value)
	{
		auto Channel=[Value](uint8 V){return uint8(FMath::Clamp(V*Value,0.,255.));};
		return FColor(Channel(C.R),Channel(C.G),Channel(C.B));
	}

	struct FHide
	{
		TArray<FVector> V,N;
		TArray<int32> Index;
		TArray<FColor> Dye;
		bool bFirst=false;

		void Begin(bool Initial)
		{
			bFirst=Initial;
			V.Reset();N.Reset();Index.Reset();Dye.Reset();
		}
		void Grid(int Base,int Sides,int Bands)
		{
			if (!bFirst) return;
			for (int J=0;J<Bands;++J) for (int I=0;I<Sides;++I)
			{
				const int L=Base+J*Sides+I,R=Base+J*Sides+(I+1)%Sides;
				Index.Append({L,L+Sides,R,R,L+Sides,R+Sides});
			}
		}
		void Oval(FVector P,FVector R,FColor C,FQuat Turn=FQuat::Identity,int Steps=10,bool Wool=false)
		{
			const int Base=V.Num(), Bands=Steps*2/3;
			for (int J=0;J<=Bands;++J)
			{
				const double Lat=(double(J)/Bands-.5)*UE_PI;
				const double Z=FMath::Sin(Lat),Width=FMath::Cos(Lat);
				for (int I=0;I<Steps;++I)
				{
					const double A=UE_TWO_PI*(I+.5*(J%2))/Steps;
					const FVector Unit(Width*FMath::Cos(A),Width*FMath::Sin(A),Z);
					const double Curl=Wool ? .035*Width*FMath::Sin(I*45.17+J*74.3) : 0.;
					V.Add(P+Turn.RotateVector(Unit*R*(1.+Curl)));
					N.Add(Turn.RotateVector((Unit/R).GetSafeNormal()));
					Dye.Add(Tone(C,.84+.16*Z+Curl*3.7));
				}
			}
			Grid(Base,Steps,Bands);
		}
		void Limb(FVector A,FVector B,double R0,double R1,FColor C,int Steps=8)
		{
			const FVector Axis=(B-A).GetSafeNormal();
			FVector X,Y;
			Axis.FindBestAxisVectors(X,Y);
			Y=FVector::CrossProduct(Axis,X);
			const int Base=V.Num();
			for (int J=0;J<2;++J) for (int I=0;I<Steps;++I)
			{
				const double A0=I*UE_TWO_PI/Steps;
				const FVector Radial=X*FMath::Cos(A0)+Y*FMath::Sin(A0);
				V.Add((J==0 ? A : B)+Radial*(J==0 ? R0 : R1));
				N.Add((Radial+Axis*((R0-R1)/FMath::Max(1.,(B-A).Size()))).GetSafeNormal());
				Dye.Add(Tone(C,.86+.14*Radial.Z));
			}
			Grid(Base,Steps,1);
		}
		// Elliptic sections follow the shoulders, barrel, tucked belly and rump.
		void Torso(double Z,double Length,double Width,double Height,FColor Coat,FColor Belly,double Feed=-1.)
		{
			const bool Hare=Feed>=0.;
			const double Outline[][4]={
				{-1.,0.,0.,.12},{-.93,.63,.61,.09},{-.75,.97,.92,.05},
				{-.56,.93,.85,.11},{-.38,.79,.77,.17},{-.21,.81,.82,.10},
				{.02,.94,.96,.01},{.21,1.,1.05,-.035},{.39,1.,1.09,-.035},
				{.57,.97,1.10,.02},{.72,.9,1.03,.08},{.84,.76,.86,.13},
				{.97,.43,.49,.13},{1.,0.,0.,.18}};
			const int Base=V.Num();
			constexpr int Sides=20;
			for (const auto& Ring:Outline) for (int J=0;J<Sides;++J)
			{
				const double A=J*UE_TWO_PI/Sides;
				const double Y=FMath::Cos(A),H=FMath::Sin(A);
				const double X=Ring[0];
				const double Grain=FMath::Sin(X*57.+J*31.97);
				const double Fur=1.+Grain*.029;
				const double Arch=Hare ? (.14-.32*X-.26*Feed*(1.+X)) : 0.;
				const double Barrel=Hare ? 1.-.21*X : 1.;
				V.Emplace(X*Length,Y*Width*Ring[1]*Fur*Barrel,Z+Height*(H*Ring[2]*Fur*Barrel+Ring[3]+Arch));
				N.Add(FVector(X*FMath::Pow(FMath::Abs(X),5.)+.1*Grain,Y,H*.81).GetSafeNormal());
				// The dark guard hairs spread farther down across the shoulders.
				const double Saddle=FMath::SmoothStep(.25,.98,H+.13*Grain+.12*X);
				const double Milk=FMath::SmoothStep(.48,.91,-H+.08*Grain);
				const double Shade=(.95+.145*Grain)*(1.-Saddle*(Hare ? .34 : .65));
				const auto Channel=[&](double C,double B){return uint8(FMath::Lerp(C*Shade,B,Milk));};
				Dye.Emplace(Channel(Coat.R,Belly.R),Channel(Coat.G,Belly.G),Channel(Coat.B,Belly.B));
			}
			Grid(Base,Sides,UE_ARRAY_COUNT(Outline)-1);
		}

		// A single folded pinna, with a recessed inner face and dark rim.
		void Pinna(FVector Root,FVector Tip,FVector Forward,double Width,FColor Edge,FColor Inside,bool BlackTip)
		{
			const int Base=V.Num();
			const FVector Up=(Tip-Root).GetSafeNormal();
			const FVector Side=(Up^Forward).GetSafeNormal();
			const FVector Front=Side^Up;
			for(int J=0;J<=7;++J) for(int K=0;K<10;++K)
			{
				const double U=J/7.,Angle=K*UE_TWO_PI/10.;
				const double X=FMath::Cos(Angle),Y=FMath::Sin(Angle);
				const double W=Width*(BlackTip ? 4.*U*(1.-U) : (1.-U)*(.89+1.51*U));
				V.Add(FMath::Lerp(Root,Tip,U)+Side*(Y*W)+Front*((X*.48-.55*FMath::Max(0.,X*X*X))*W));
				N.Add((Front*X+Side*(.47*Y)+Up*(U-.36)).GetSafeNormal());
				Dye.Add(BlackTip && J>=6 ? FColor(18,12,9) : X>.29 && J<7 ? Inside : Edge);
			}
			Grid(Base,10,7);
		}

		void WoodlandPose(const FAnimal& A,const ADBWorld& Land)
		{
			const bool Small=A.Squirrel(),Fox=A.Fox();
			const double T=A.Age,Phase=A.Phase;
			const double Move=FMath::SmoothStep(0.,Small?88.:73.,double(A.Speed));
			const double Sprint=FMath::SmoothStep(108.,Small?230.:373.,double(A.Speed));
			const double Rest=1.-Move;
			const double Spring=Move*FMath::Square(FMath::Max(0.,FMath::Sin(Phase)))*(Small?5.3:4.3*Sprint);
			const double Lift=Spring+Move*FMath::Sin(2.*Phase)*(Small?.31:1.13)+Rest*FMath::Sin(T*3.8)*.38;
			const FColor Coat=Tone(Small?FColor(136,44,12):Fox?FColor(142,58,18):FColor(105,69,36),A.Shade);
			const FColor Cream=Small?FColor(204,141,71):Fox?FColor(198,178,150):FColor(181,144,94);
			const FColor Saddle=Small?Tone(Coat,.68):Fox?Tone(Coat,.62):FColor(41,31,24);
			const FColor Coal(6,5,4);
			const double Z=(Small?11.:47.)+Lift;
			const double Hip=Small?7.:25.;
			const double Across=Small?3.9:8.;
			const FQuat Heading=FRotator(0,A.Yaw,0).Quaternion();
			auto Terrain=[&](double X,double Y)
			{
				const FVector At=A.Position+Heading.RotateVector(FVector(X,Y,0)*A.Scale);
				return (Land.Elevation(At.X,At.Y)-A.Position.Z)/A.Scale;
			};
			// The squirrel rocks back on its haunches and brings both
			// forepaws to the chest. The coyote stays low and narrow.
			const double Sit=Small?Rest:0.;
			const FVector Haunch(-Hip,0,Z);
			const FVector Shoulder(Hip-Sit*8.,0,Z+Sit*12.);
			if (Small)
			{
				const FVector Centre=(Haunch+Shoulder)*.5;
				const FQuat Turn=(Shoulder-Haunch).Rotation().Quaternion();
				Oval(Centre,FVector(12.8,5.5,6.3),Coat,Turn,14);
				Oval(Centre+Turn.RotateVector(FVector(1.7,0,-3.4)),FVector(8.4,4.5,3.56),Cream,Turn);
			}
			else
			{
				Torso(Z,38.,12.6,16.4,Coat,Cream);
			}
			for (int End:{-1,1}) for (int Sign:{-1,1})
			{
				const bool Fore=End>0;
				const double Y=Across*Sign;
				const double Step=Small ? Phase+End*.63+Sign*.09 :
					Phase+(Sign<0?UE_PI:0.)+(Fore?0.:UE_PI)+Sprint*Sign*End*.92;
				const double Swing=-Move*FMath::Cos(Step)*(Small?6.:15.+Sprint*11.);
				const double FootX=Hip*End+Swing+(Small?2.:0.);
				const double Floor=Terrain(FootX,Y)+(Small?1.31:2.77);
				const double Raise=Move*FMath::Max(0.,FMath::Sin(Step))*(Small?4.:6.+6.*Sprint);
				const FVector Top=(Fore?Shoulder:Haunch)+FVector(0,Y,-1.);
				FVector Paw(FootX,Y,Floor+Raise+Spring*.66);
				if (Small && Fore)
					Paw=FMath::Lerp(Paw,FVector(6.7,Sign*1.7,Z+9.1+.55*FMath::Sin(T*13.)),Sit);
				const double R=Small?(Fore?1.86:3.95):(Fore?4.4:6.4);
				const FVector Knee=FMath::Lerp(Top,Paw,.43)+FVector((Fore?-1.:1.)*R*1.12,0,Raise*.17);
				const FVector Hock=FMath::Lerp(Top,Paw,.74)+FVector((Fore?.04:-1.)*R,0,Raise*.19);
				const double Bone=Small?.95:1.94;
				Oval(Top,FVector(1.31*R,R,R*1.75),Coat,FQuat::Identity,8);
				Limb(Top,Knee,R,R*.62,Coat,7);
				Limb(Knee,Hock,R*.65,Bone,Tone(Coat,.92),7);
				// A fox wears dark stockings below the hock.
				const FColor Stocking=Fox?FColor(30,21,16):Tone(Coat,1.24);
				Oval(Hock,FVector(Bone*1.14),Fox?Stocking:Coat,FQuat::Identity,6);
				Limb(Hock,Paw,Bone,Bone*.81,Stocking,7);
				Oval(Paw+FVector(Bone*.61,0,0),FVector(2.03,1.29,1.36)*Bone,
					Small?Tone(Coat,.67):Fox?FColor(24,17,13):Tone(Cream,.78),FQuat::Identity,8);
			}
			// Continuous tapered brush along a cubic spine. Speed unfolds
			// the squirrel's plume and lifts the coyote's dark-tipped tail.
			const FVector Dock=Haunch+FVector(Small?-2.:-6.,0,Small?2.:4.);
			const double Flick=FMath::Sin(T*3.4)*Rest+FMath::Sin(Phase)*Move;
			const FVector Bend1=Dock+(Small?FVector(-14.,1.,6.):FVector(-16.,1.,1.));
			const FVector Bend2=Dock+(Small?FVector(-16.-Move*8.,Flick*4.,32.-Move*17.):
				FVector(-21.-Sprint*11.,Flick*3.,-22.+Sprint*15.));
			const FVector EndPoint=Dock+(Small?FVector(-1.-Move*31.,Flick*6.,23.-Move*16.+3.*FMath::Sin(T*2.7)):
				FVector(-31.-Sprint*13.,Flick*6.,-33.+Sprint*21.));
			const int Start=V.Num();
			for (int J=0;J<=14;++J)
			{
				const double U=J/14.,W=1.-U;
				const FVector P=Dock*(W*W*W)+Bend1*(3.*W*W*U)+Bend2*(3.*W*U*U)+EndPoint*(U*U*U);
				const FVector Dir=((Bend1-Dock)*W*W+(Bend2-Bend1)*(2.*W*U)+(EndPoint-Bend2)*U*U).GetSafeNormal();
				const FVector Up=FVector::CrossProduct(Dir,FVector::RightVector).GetSafeNormal();
				const FVector Side=FVector::CrossProduct(Dir,Up);
				const double Width=.13+(Small?5.6:Fox?9.2:6.4)*FMath::Pow(FMath::Max(0.,FMath::Sin(U*UE_PI)),.7)+(Small?1.:2.8)*W;
				for (int I=0;I<10;++I)
				{
					const double Angle=UE_TWO_PI*(I+.3*(J%2))/10.;
					const FVector Out=Up*FMath::Cos(Angle)+Side*FMath::Sin(Angle);
					const double Ruff=FMath::Sin(73.*I+17.*J);
					V.Add(P+Out*(Width*(1.+Ruff*.10)));N.Add(Out);
					const FColor Hue=Small ? (J>12?Cream:Coat) : Fox ? (J>10?Cream:Coat) : (J>10?Coal:Out.Z>.2?Saddle:Coat);
					Dye.Add(Tone(Hue,.91+.14*Ruff));
				}
			}
			Grid(Start,10,14);
			const double Sniff=Small?0.:A.Lower*(.83+.16*FMath::Sin(T*3.1));
			const double Look=A.Look+Rest*FMath::Sin(T*1.7)*9.;
			const FVector Poll=Shoulder+(Small?FVector(5.,0,4.+.6*FMath::Sin(T*8.)):
				FVector(16.+Sniff*3.,0,13.-Sniff*31.-Sprint*7.));
			const double R=Small?4.65:9.1;
			if(Small)
			{
				Limb(Shoulder,Poll,R*1.56,R*.83,Coat,12);
				Oval(FMath::Lerp(Shoulder,Poll,.49)+FVector(0,0,-R*.53),FVector(1.11,.86,.91)*R,Cream);
			}
			else
			{
				const FVector Neck=Poll-Shoulder;
				const FQuat Tilt=Neck.Rotation().Quaternion();
				const int Base=V.Num();
				for(int J=0;J<=6;++J) for(int K=0;K<14;++K)
				{
					const double U=J/6.,Angle=K*UE_TWO_PI/14.;
					const double Y=FMath::Cos(Angle),H=FMath::Sin(Angle);
					const double Ruff=R*(1.43-.71*U+.065*FMath::Sin(K*23.+J*12.6));
					V.Add(Shoulder+Neck*U+Tilt.RotateVector(FVector(0,Y*Ruff,H*Ruff*1.21)));
					N.Add(Tilt.RotateVector(FVector(.33,Y,H).GetSafeNormal()));
					Dye.Add(H<-.58 ? Cream : Tone(Coat,.93-.49*H));
				}
				Grid(Base,14,6);
			}
			const FQuat Face=FRotator(-6.-Sniff*51.+FMath::Sin(T*4.7)*3.,Look,2.*FMath::Sin(T)).Quaternion();
			auto HeadPoint=[&](double X,double Y,double H){return Poll+Face.RotateVector(FVector(X,Y,H)*R);};
			const double Nose=Small?1.15:2.16;
			Oval(Poll,FVector(1.14,.95,1.)*R,Coat,Face,12);
			Limb(HeadPoint(.41,0,-.12),HeadPoint(Nose,0,-.51),R*.68,R*.34,Coat,10);
			Oval(HeadPoint(Nose*.8,0,-.70),FVector(.51*Nose,.43,.25)*R,Cream,Face);
			Oval(HeadPoint(Nose+.07,0,-.43),FVector(.24,.34,.24)*R,Coal,Face,8);
			for (int Sign:{-1,1})
			{
				const double S=Sign;
				Oval(HeadPoint(.33,S*.71,-.3),FVector(.65,.27,Small ? .4 : .26)*R,Tone(Cream,Small ? 1. : .75),Face,8);
				Oval(HeadPoint(.61,S*.74,.13),FVector(.32,.19,.22)*R,Small?Cream:Saddle,Face,8);
				Oval(HeadPoint(.68,S*.81,.14),FVector(.21,.16,.19)*R,Small?Coal:FColor(176,87,11),Face,8);
				Oval(HeadPoint(.76,S*.9,.15),FVector(.12,.081,.14)*R,Coal,Face,6);
				Oval(HeadPoint(.79,S*.979,.20),FVector(.046)*R,FColor(249,217,168),Face,6);
				const FVector EarBase=HeadPoint(-.26,S*.56,.58);
				const FVector Apex=HeadPoint(-.46-Sprint*.47,S*(.91+.13*FMath::Sin(T*5.+S)),Small?1.58:1.98);
				if(Small)
				{
					Limb(EarBase,Apex,R*.43,R*.04,Saddle,8);
					Limb(EarBase+Face.RotateVector(FVector(.27*R,0,0)),Apex,R*.23,R*.01,FColor(104,52,33),6);
				}
				else Pinna(EarBase,Apex,Face.RotateVector(FVector(1.,S*.28,0)),R*.48,Saddle,FColor(127,74,48),false);
			}
		}

		// Cross sections from tail to brisket. Independent dorsal and belly
		// lines keep the woolly flanks broad and the deer's waist tucked.
		void Mantle(const FAnimal& A,double Back,FColor Coat,FColor Cream)
		{
			const bool Wool=A.Livestock(),Buck=A.Breed==EBreed::Stag;
			struct FSection {double X,Width,Top,Bottom;};
			static constexpr FSection Fleece[]={
				{-51,0,6,6},{-49,11,18,-10},{-46,16,23,-17},{-41,21,26,-23},
				{-36,23,27,-24},{-31,24,26,-24},{-25,23,25,-23},{-19,24,25,-22},
				{-13,25,25,-23},{-7,25,25,-25},{-1,26,26,-26},{5,26,26,-26},
				{11,25,27,-26},{17,24,28,-25},{23,23,29,-25},{29,23,30,-24},
				{35,21,30,-22},{40,18,28,-17},{44,14,24,-11},{47,9,18,-4},{49,0,7,7}};
			static constexpr FSection Hide[]={
				{-59,0,3,3},{-56,11,17,-11},{-49,17,25,-16},{-40,20,29,-20},
				{-31,19,28,-18},{-22,16,27,-15},{-12,16,26,-18},{-2,18,26,-22},
				{10,19,27,-26},{22,19,29,-28},{33,17,31,-27},{41,16,30,-24},
				{49,14,26,-17},{56,9,18,-9},{59,0,4,4}};
			const FSection* Sections=Wool ? Fleece : Hide;
			const int Count=Wool ? UE_ARRAY_COUNT(Fleece) : UE_ARRAY_COUNT(Hide);
			const int Base=V.Num(),Sides=Wool ? 28 : 18;
			for(int J=0;J<Count;++J)
			{
				const FSection& Ring=Sections[J];
				const bool End=J==0 || J==Count-1;
				const FSection& Before=Sections[FMath::Max(0,J-1)];
				const FSection& After=Sections[FMath::Min(Count-1,J+1)];
				for(int K=0;K<Sides;++K)
				{
					const double Angle=UE_TWO_PI*(K+.38*(J%2))/Sides;
					const double Y=FMath::Cos(Angle),H=FMath::Sin(Angle);
					const double Lock=End ? 0. : FMath::Sin(K*49.3+J*17.7+A.Shade*42.);
					const double Loft=Wool ? 1.+.14*H*H+.053*Lock : 1.+.012*Lock;
					const double Upper=(Ring.Top+Ring.Bottom)*.5;
					const double Depth=(Ring.Top-Ring.Bottom)*.5;
					const double Lateral=Ring.Width*Y*Loft*(Buck ? 1.11 : 1.);
					V.Emplace(Ring.X,Lateral,Back+Upper+Depth*H*(Wool ? 1.+.13*Y*Y+.055*Lock : 1.));
					const double Axial=((Before.Width-After.Width)*Y*Y+
						(H>0 ? Before.Top-After.Top : After.Bottom-Before.Bottom)*H*H)/(After.X-Before.X);
					N.Add(FVector(Axial+(Wool ? Lock*.33 : 0.),Y,H*.82).GetSafeNormal());
					if(Wool)
						Dye.Add(Tone(Coat,.77+.19*H+.14*Lock-.08*FMath::Abs(Y*H)));
					else
					{
						const bool Bib=H<-.67 || (J<3 && H<.29);
						const double Dorsal=H>.93 ? .59 : H>.73 ? .84 : 1.;
						Dye.Add(Bib ? Tone(Cream,.73+.09*Lock) :
							Tone(Coat,Dorsal*(.91-.16*H+.082*Lock)*(J>10 && Buck ? .66 : 1.)));
					}
				}
			}
			Grid(Base,Sides,Count-1);
		}

		// A continuous bridge from poll to nose avoids a seam across the
		// face at grazing angles. Keep the eyes in recessed dark sockets.
		void DeerHead(FVector Poll,FQuat Head,double R,FColor Coat,double Chew)
		{
			auto At=[&](double X,double Y,double Z){return Poll+Head.RotateVector(FVector(X,Y,Z)*R);};
			constexpr double Skull[][4]={
				{-1.07,.02,.06,.03},{-.88,.64,.72,-.56},{-.53,.87,.97,-.88},
				{-.11,.95,1.02,-1.04},{.24,.93,.93,-1.12},{.55,.86,.81,-1.12},
				{.82,.75,.64,-1.05},{1.12,.62,.47,-.96},{1.52,.51,.31,-.90},
				{1.93,.48,.14,-.89},{2.21,.50,.05,-.89},{2.44,.45,-.05,-.83},{2.63,.08,-.31,-.57}};
			const int Base=V.Num();
			constexpr int Sides=16;
			for(int J=0;J<int(UE_ARRAY_COUNT(Skull));++J)
			{
				const auto& Ring=Skull[J];
				const auto& L=Skull[FMath::Max(0,J-1)];
				const auto& H=Skull[FMath::Min(int(UE_ARRAY_COUNT(Skull))-1,J+1)];
				for(int K=0;K<Sides;++K)
				{
					const double Angle=UE_TWO_PI*K/Sides;
					const double Y=FMath::Cos(Angle),Z=FMath::Sin(Angle);
					const double Slope=((L[1]-H[1])*Y*Y+(Z>0.?L[2]-H[2]:H[3]-L[3])*Z*Z)/(H[0]-L[0]);
					V.Add(At(Ring[0],Ring[1]*Y,FMath::Lerp(Ring[3],Ring[2],.5+.5*Z)));
					N.Add(Head.RotateVector(FVector(Slope,Y,Z).GetSafeNormal()));
					const FColor Hue=J>=10 && Z<.36 ? FColor(137,108,78) :
						Z<-.73 ? FColor(149,119,86) : Tone(Coat,Z>.15 ? .51 : .86);
					Dye.Add(Tone(Hue,.94+.06*FMath::Sin(J*41.3+K*17.)));
				}
			}
			Grid(Base,Sides,UE_ARRAY_COUNT(Skull)-1);
			Oval(At(1.91,0,-.89+.035*Chew),FVector(.64,.38,.19)*R,FColor(148,124,91),Head,10);
			Oval(At(2.47,0,-.30),FVector(.28,.44,.26)*R,FColor(12,10,9),Head,12);
			for(int Sign:{-1,1})
			{
				const double S=Sign;
				const FQuat Facing=Head*FRotator(0,-S*18.,0).Quaternion();
				Oval(At(.51,S*.80,.20),FVector(.34,.08,.19)*R,Tone(Coat,.27),Facing,10);
				Oval(At(.54,S*.86,.19),FVector(.205,.077,.127)*R,FColor(7,4,3),Facing,10);
				Oval(At(.56,S*.926,.236),FVector(.043,.016,.022)*R,FColor(151,171,186),Facing,6);
				Oval(At(.46,S*.785,.39),FVector(.33,.077,.094)*R,Tone(Coat,1.38),Facing,9);
				Limb(At(.70,S*.815,.12),At(1.04,S*.654,-.06),.64,.13,Tone(Coat,.22),6);
				Oval(At(2.57,S*.354,-.29),FVector(.126,.048,.079)*R,FColor(2,1,1),Facing,7);
				Limb(At(1.78,S*.34,-.78),At(2.49,S*.325,-.746),.13,.42,FColor(22,16,13),6);
			}
		}

		void Pose(const FAnimal& A,const ADBWorld& Land)
		{
			if (A.Squirrel() || A.Coyote()) {WoodlandPose(A,Land);return;}
			const bool Sheep=A.Livestock(),Bunny=A.Hare();
			const double Time=A.Age,Phase=A.Phase;
			const double Walk=FMath::Clamp(A.Speed/(Bunny ? 70. : 54.),0.,1.);
			const double Run=Sheep ? 0. : FMath::SmoothStep(105.,315.,double(A.Speed));
			const double Graze=A.Lower;
			const double Spring=Bunny ? Walk*FMath::Square(FMath::Max(0.,FMath::Sin(Phase)))*13. : 0.;
			const double Bob=FMath::Sin(Time*2.6)*.58+Walk*FMath::Sin(2.*Phase)*1.14+Spring;
			const FColor Cream(206,174,124),Ink(5,4,4),Hoof(14,10,8);
			const FColor Coat=Tone(Bunny ? FColor(91,58,32) : Sheep ? FColor(166,143,112) :
				A.Breed==EBreed::Stag ? FColor(78,42,21) : FColor(119,65,31),A.Shade);
			const FColor Face=Sheep ? (A.Breed==EBreed::Ram ? FColor(36,24,17) : FColor(58,39,27)) : Coat;
			const FColor Socks=Sheep ? Face : Tone(Coat,.60);
			const double Back=(Bunny ? 22. : Sheep ? 61. : 87.)+Bob;
			const double Half=Bunny ? 24. : Sheep ? 50. : 59.;
			const double Hip=Bunny ? 13. : Sheep ? 29. : 37.;
			const double Side=Bunny ? 6.3 : Sheep ? 13. : 12.4;
			if (Bunny) Torso(Back,Half,11.,12.,Coat,Tone(Cream,.71),Graze);
			else Mantle(A,Back,Coat,Cream);
			const FQuat Heading=FRotator(0,A.Yaw,0).Quaternion();
			auto GroundZ=[&](double X,double Y)
			{
				const FVector At=A.Position+Heading.RotateVector(FVector(X,Y,0)*A.Scale);
				return (Land.Elevation(At.X,At.Y)-A.Position.Z)/A.Scale;
			};
			for (int End:{-1,1}) for (int Sign:{-1,1})
			{
				const bool Front=End>0;
				const double Y=Side*Sign;
				// Transition from four staggered footfalls to diagonal pairs.
				const double Step=Bunny ? Phase+(Front ? .41 : -.41) :
					Phase+(Sign<0 ? UE_PI : 0.)+(Front ? 0. : UE_PI*(.52+.48*Run));
				const double Swing=-FMath::Cos(Step)*(Bunny ? 8. : Sheep ? 14. : 20.+12.*Run)*Walk;
				const double Lift=FMath::Max(0.,FMath::Sin(Step))*Walk*(Bunny ? 6. : 10.+9.*Run);
				const double ToeX=Hip*End+Swing+(Bunny ? 3. : Front ? 2. : -2.);
				const double ToeZ=GroundZ(ToeX,Y)+Lift+Spring*.69;
				const FVector Joint(Hip*End,Y,Back-3.+(Bunny ? (Front ? -5.*Graze : 3.) : 0.));
				const FVector Foot(ToeX,Y,ToeZ+(Bunny ? 2. : 3.7));
				const double Thigh=Bunny ? (Front ? 4. : 8.1) : (Front ? 8.6 : 10.2);
				const FVector Knee=FMath::Lerp(Joint,Foot,.39)+FVector(Front ? -Thigh*.78 : Thigh*1.19,0,Lift*.28);
				const FVector Hock=FMath::Lerp(Joint,Foot,.69)+FVector(Front ? Thigh*.16 : -Thigh*.98,0,Lift*.24);
				const double Ankle=Bunny ? 1.52 : Sheep ? 3.26 : 2.28;
				Oval(Joint,FVector(Thigh*1.38,Thigh,Thigh*1.92),Coat,FQuat::Identity,12,Sheep);
				Limb(Joint,Knee,Thigh,Thigh*.63,Coat);
				Oval(Knee,FVector(Thigh*.66),Sheep ? Coat : Tone(Coat,.84),FQuat::Identity,8);
				Limb(Knee,Hock,Thigh*.64,Ankle*1.29,Socks);
				Oval(Hock,FVector(Ankle*1.33),Socks,FQuat::Identity,8);
				Limb(Hock,Foot,Ankle*1.14,Ankle*.85,Socks);
				if (Bunny)
					Oval(Foot+FVector(1,0,0),FVector(Front ? 4. : 6.5,2.55,2.1),Cream,FQuat::Identity,8);
				else
					for (double Split:{-1.47,1.47})
						Oval(Foot+FVector(1.4,Split,0),FVector(4.87,1.8,3.74),Hoof,FRotator(-12,Split*3.,0).Quaternion(),8);
			}
			const double Tail=FMath::Sin(Time*5.9)*FMath::Pow(.5+.5*FMath::Sin(Time*2.18),4.)*5.;
			const FVector Dock(-Half+2.,0,Back+4.);
			if (Bunny) Oval(Dock+FVector(-3,Tail*.26,1),FVector(5.7,4.8,5.9),Cream);
			else
			{
				Oval(Dock+FVector(1,0,-3),FVector(5.,10.,14.),Sheep ? Coat : Cream);
				const FVector Tip=Dock+FVector(-9,Tail,-15.+Run*27.);
				Limb(Dock,Tip,6.,2.,Sheep ? Cream : Tone(Coat,.71));
				Oval(Tip,FVector(2.5),Cream,FQuat::Identity,8);
			}
			const double Turn=A.Look+FMath::Sin(Time*1.25)*4.2;
			// Lift the muzzle on uphill ground. Limit the neck bend so
			// sudden changes in grade do not snap the head backwards.
			const double Forage=GroundZ(Bunny ? 26. : Sheep ? 64. : 84.,0.);
			const double Grade=FMath::Clamp(Forage*(Bunny ? 5. : Sheep ? 2.3 : 1.72),-9.,24.);
			const double NeckPitch=(Bunny ? 38. : 56.)-((Bunny ? 101. : 125.)-Grade)*Graze+FMath::Sin(Time*2.73)*1.8-Run*22.;
			const FQuat NeckRot=FRotator(NeckPitch,Turn,0).Quaternion();
			const FVector Withers(Hip+(Sheep ? 8. : 2.),0,Back+(Bunny ? 2. : Sheep ? 8. : 7.));
			const double Reach=Bunny ? 12.5 : Sheep ? 39. : 58.;
			const FVector Poll=Withers+NeckRot.RotateVector(FVector(Reach,0,0));
			const double R=Bunny ? 7.8 : Sheep ? 11. : 10.5;
			if (Bunny)
			{
				const FVector Scruff=Withers+FVector(-2.,0,-6.*Graze);
				Oval((Scruff+Poll)*.5,FVector((Poll-Scruff).Size()*.55+4.,6.3,7.3),
					Tone(Face,.81),(Poll-Scruff).Rotation().Quaternion(),10);
			}
			else
			{
				// The ruff falls towards the brisket. The lighter throat patch
				// and the ram's wool stop short of the jaw.
				const bool Buck=A.Breed==EBreed::Stag;
				const int Base=V.Num();
				for(int J=0;J<=7;++J) for(int K=0;K<14;++K)
				{
					const double U=J/7.,W=1.-U;
					const double Angle=UE_TWO_PI*(K+.25*(J%2))/14.;
					const double Y=FMath::Cos(Angle),H=FMath::Sin(Angle);
					const double Fur=FMath::Sin(17.6*K+43.5*J);
					const double Ruff=R*(.73+W*(Sheep ? 1.0 : Buck ? .93 : .63)+Fur*(Sheep ? .083 : .034));
					const double Drop=H<0. ? (Buck ? .68 : .34)*W : .17*W;
					const double Tuck=Sheep && J==0 ? .62 : 1.;
					const FVector Offset(U*Reach-(Sheep ? 7.*W : 0.),Y*Ruff*Tuck,H*Ruff*(1.+Drop)*Tuck);
					V.Add(Withers+NeckRot.RotateVector(Offset));
					N.Add(NeckRot.RotateVector(FVector(.18+.11*Fur,Y,H).GetSafeNormal()));
					const FColor Hair=Sheep ? (J<6 ? Coat : Face) : H<-.58 && J>=4 ? Cream :
						Buck ? Tone(Coat,.40+.25*U) : Coat;
					Dye.Add(Tone(Hair,.84+.13*H+Fur*(Sheep ? .13 : .07)));
				}
				Grid(Base,14,7);
			}
			const double Chew=Graze*FMath::Sin(Time*11.);
			const FQuat Head=FRotator(-9.-Graze*52.+Chew+Run*4.,Turn,2.4*FMath::Sin(Time)).Quaternion();
			auto At=[&](double X,double Y,double Z){return Poll+Head.RotateVector(FVector(X,Y,Z)*R);};
			auto Shape=[&](FVector P,FVector Extent,FColor Colour,int Slices=10)
			{
				Oval(P,Extent*R,Colour,Head,Slices);
			};
			const bool Deer=!Sheep && !Bunny;
			const double Nose=Bunny ? 1.21 : 2.26;
			if (Deer) DeerHead(Poll,Head,R,Face,Chew);
			else
			{
				Shape(Poll,FVector(1.26,.96,Bunny ? 1.12 : .99),Face,14);
				if(Sheep) Oval(At(-.15,0,.68),FVector(.88,.95,.55)*R,Coat,Head,11,true);
				const FVector Snout=At(Nose,0,-.59);
				if(Bunny) Limb(At(.24,0,-.12),Snout,R*.81,R*.53,Face,12);
				else
				{
					const FVector Bridge=At(Nose*.58,0,-.16);
					Limb(At(.24,0,-.12),Bridge,R*.84,R*.62,Face,12);
					Limb(FMath::Lerp(Bridge,Snout,-.22),Snout,R*.66,R*.47,Tone(Face,.85),12);
				}
				Shape(At(Nose*.79,0,-.92+Chew*.046),FVector(Nose*.32,.50,.30),Bunny ? Cream : Tone(Face,1.26));
				Shape(Snout,FVector(.57,.61,.49),Sheep ? Tone(Face,.63) : Cream);
				Shape(At(Nose+.39,0,-.41),FVector(.28,.48,.29),Bunny ? FColor(60,31,21) : Tone(Face,.52));
			}
			for (int Sign:{-1,1})
			{
				const double S=Sign;
				if (!Deer)
				{
					const FVector Eye=At(.55,S*.85,.18);
					Shape(Eye,FVector(Bunny ? .32 : .39,.11,.24),Tone(Face,1.72));
					Shape(At(.58,S*.92,.19),FVector(.215,.105,.169),Ink);
					Shape(At(.644,S*1.018,.25),FVector(.045,.024,.042),FColor(240,226,190),6);
					if(!Bunny)
					{
						Shape(At(Nose+.56,S*.303,-.42),FVector(.072,.113,.09),Ink,6);
						Shape(At(.85,S*.714,-.27),FVector(.35,.107,.14),Tone(Face,.63),7);
					}
				}
				const double Flick=FMath::Pow(.5+.5*FMath::Sin(Time*3.7+S),12.)*19.;
				const FQuat Ear=Head*FRotator(Bunny ? 14.+Run*47. : 33.,S*13.,S*((Sheep ? 78. : Bunny ? 12. : 37.)+Flick)).Quaternion();
				const double Long=Bunny ? 1.18 : Sheep ? .87 : 1.06;
				const FVector Pin=At(-.36,S*.51,.74)+Ear.RotateVector(FVector(0,0,R*Long*.79));
				if (Deer)
				{
					const FVector Tip=At(-1.31,S*(2.12+.013*Flick),1.59-.021*Flick);
					Pinna(At(-.46,S*.59,.49),Tip,Head.RotateVector(FVector(1.,S*.31,0)),R*.53,
						Tone(Face,.46),FColor(113,83,57),true);
				}
				else if (Bunny)
				{
					const FVector Base=At(-.36,S*.51,.64);
					const FVector Tip=Pin+Ear.RotateVector(FVector(0,0,R*Long*1.15));
					Pinna(Base,Tip,Ear.RotateVector(FVector::ForwardVector),.41*R,Tone(Face,.73),FColor(135,71,48),true);
				}
				else
				{
					const int Base=V.Num();
					for(int J=0;J<=6;++J) for(int K=0;K<12;++K)
					{
						const double U=J/6.,Angle=K*UE_TWO_PI/12.;
						const double X=FMath::Cos(Angle),Y=FMath::Sin(Angle);
						const double Width=4.*U*(1.-U);
						const FVector Leaf((.21*X-.24*FMath::Max(0.,X*X*X))*Width-.26*U*U,
							Y*.47*Width,(2.*U-1.)*Long);
						V.Add(Pin+Ear.RotateVector(Leaf*R));
						N.Add(Ear.RotateVector(FVector(X,Y*.51,U-.46).GetSafeNormal()));
						Dye.Add(X>.47 && J>0 && J<6 ? FColor(86,41,32) : Tone(Face,.69));
					}
					Grid(Base,12,6);
				}
				if (A.Breed==EBreed::Stag)
				{
					// Curved beams, brow tines and forked crowns in the head frame.
					const FVector Beam[]={At(-.2,S*.53,.83),At(-.64,S*1.27,1.97),At(-1.,S*1.93,2.9),
						At(-.5,S*2.29,3.93),At(.56,S*2.56,4.48),At(1.33,S*2.34,5.15)};
					const FColor Horn(108,81,48);
					for (int K=0;K<5;++K)
					{
						Limb(Beam[K],Beam[K+1],2.59-.44*K,2.14-.49*K,Tone(Horn,.79+K*.15));
						if (K>0 && K<4)
							Limb(Beam[K],Beam[K]+Head.RotateVector(FVector(14.-K*4,S*2.,12+K*2.)),1.56,.12,Tone(Horn,1.35));
					}
				}
				if (A.Breed==EBreed::Ram)
				{
					FVector Last=At(-.34,S*.56,.8);
					for (int K=0;K<14;++K)
					{
						const double T=K*.365;
						const double Size=1.-K*.029;
						const FVector Next=At(-.43-Size*FMath::Sin(T),S*(.91+.047*K),.24+Size*FMath::Cos(T));
						Limb(Last,Next,4.2-K*.28,3.94-K*.28,FColor(114,82,45));
						Last=Next;
					}
				}
			}
		}
	};
}

struct FDBWildlife
{
	TArray<DBPasture::FAnimal> Herd;
	TArray<DBPasture::FBand> Bands;
	FRandomStream Random;
	FVector PreviousPlayer=FVector::ZeroVector;
	float ListenIn=0.f,RoamIn=0.f;
	FRandomStream Roam;
	bool Trace=false;
	DBPasture::FHide Scratch;
};

void ADBWorld::UpdateWildlife(float DeltaSeconds)
{
	using namespace DBPasture;
	const auto* Controller=GetWorld()->GetFirstPlayerController();
	const APawn* Hunter=Controller ? Controller->GetPawn() : nullptr;
	if (!Hunter || !bFrontier || Stops.IsEmpty()) return;
	const FVector Player=Hunter->GetActorLocation();
	// Keep grazing areas off roofs, water and tree roots. Fences are
	// handled separately by the inset dimensions of each paddock.
	auto CanStand=[&](const FVector& P,double Radius)
	{
		if (P.Z<580. || FMath::Abs(Elevation(P.X+Radius,P.Y)-P.Z)>Radius*.36 ||
			FMath::Abs(Elevation(P.X,P.Y+Radius)-P.Z)>Radius*.36) return false;
		const FIntPoint Key(FMath::FloorToInt(P.X/1000.),FMath::FloorToInt(P.Y/1000.));
		for (int I=-1;I<=1;++I) for (int J=-1;J<=1;++J)
			if (const auto* Nearby=Trunks.Find(Key+FIntPoint(I,J)))
				for (const auto& Trunk:*Nearby)
					if ((FVector2D(P)-Trunk.Centre).SizeSquared()<FMath::Square(Radius+Trunk.Radius)) return false;
		return true;
	};

	if (!Wildlife)
	{
		Wildlife=MakeShared<FDBWildlife>();
		const bool Test=FParse::Param(FCommandLine::Get(),TEXT("FrontierTest"));
		int32 Seed=Test ? 41239 : int32(FPlatformTime::Cycles());
		FParse::Value(FCommandLine::Get(),TEXT("WildlifeSeed="),Seed);
		Wildlife->Trace=Test || FParse::Param(FCommandLine::Get(),TEXT("WildlifeTrace"));
		Wildlife->PreviousPlayer=Player;
		FRandomStream& Dice=Wildlife->Random;
		Dice.Initialize(Seed);
		if (Wildlife->Trace) UE_LOG(LogTemp,Display,TEXT("Wildlife seed=%d"),Seed);
		auto Group=[&](const TCHAR* Label,double X,double Y,double DX,double DY,int Count,EBreed Kind)
		{
			const auto* Site=Stops.FindByPredicate([&](const FStop& Stop){return Stop.Label==Label;});
			if (!Site) return;
			const FVector Axis=FRotator(0,Site->Yaw,0).Vector();
			const FVector Side(-Axis.Y,Axis.X,0.);
			const FVector Centre=Site->Position+100.*(Axis*X+Side*Y);
			const int32 Start=Wildlife->Herd.Num();
			const bool Wild=Kind!=EBreed::Sheep && Kind!=EBreed::Ram;
			const double Fold=Wild && Count>1 ? Dice.FRandRange(-.42f,.42f) : 0.;
			for (int J=0;J<Count;++J)
			{
				FAnimal A;
				A.Breed=J>0 && Kind==EBreed::Stag ? EBreed::Hind : J>0 && Kind==EBreed::Ram ? EBreed::Sheep : Kind;
				A.Home=Centre;A.Along=Axis;A.Across=Side;
				A.HalfLength=DX*100.;A.HalfWidth=DY*100.;
				if(A.Small())
				{
					for(const auto& Road:DBFrontier::Cartways)
						if(Stops.IsValidIndex(Road.Stop) && &Stops[Road.Stop]==Site) { A.Lane=&Road; break; }
					A.HomeAlong=X*100.;
					A.HomeAcross=Y*100.;
				}
				A.Scale=Dice.FRandRange(.86f,1.09f)*(J==Count-1 && Count>2 ? .74f : 1.f);
				A.Shade=Dice.FRandRange(.71f,1.12f);
				A.Yaw=Site->Yaw+Dice.FRandRange(39.f,151.f)+(J%2 ? 180.f : 0.f);
				A.Phase=Dice.FRandRange(0.f,6.28f);
				A.Age=Dice.FRandRange(0.f,110.f);
				A.Wait=J==0 ? 1.7f : Dice.FRandRange(.35f,6.f);
				A.Lower=J%3 ? 1.f : 0.f;
				if (A.Squirrel() || A.Coyote())
				{
					A.Scale=A.Squirrel()?Dice.FRandRange(.96f,1.17f):Dice.FRandRange(.87f,1.06f);
					A.Wait=Dice.FRandRange(4.8f,6.2f);
					A.Yaw=Site->Yaw+Dice.FRandRange(-132.f,-105.f);
				}
				for (int Attempt=0;Attempt<22;++Attempt)
				{
					const bool Nest=Attempt==0 && J==0 && (A.Squirrel() || A.Coyote());
					// Try a loose cluster first, then the full range on rocky ground.
					const double U=Nest ? 0. : (Wild && Count>1 && Attempt<12 ?
						Fold+Dice.FRandRange(-.5f,.5f) : Dice.FRandRange(-.88f,.88f))*A.HalfLength;
					double W=Nest ? 0. : Dice.FRandRange(-.88f,.88f)*A.HalfWidth;
					if(!Attempt && !J && A.Hare()) A.SeekVerge(U,W);
					FVector P=Centre+Axis*U+Side*W;
					P.Z=Elevation(P.X,P.Y);
					if (!CanStand(P,A.Small()?32.:83.)) continue;
					if (Wildlife->Herd.ContainsByPredicate([&](const FAnimal& B)
					{
						return FVector::DistSquared2D(P,B.Position)<FMath::Square(A.Small() ? 108. : A.Coyote() ? 150. : 252.);
					})) continue;
					if (GetWorld()->LineTraceTestByChannel(P+FVector(0,0,355),P+FVector(0,0,18),ECC_Visibility)) continue;
					A.Position=A.Goal=P;
					Wildlife->Herd.Add(A);
					break;
				}
			}
			if (!Wild || Wildlife->Herd.Num()==Start) return;
			const int32 Id=Wildlife->Bands.Num();
			FBand& Band=Wildlife->Bands.AddDefaulted_GetRef();
			Band.Start=Start;
			Band.End=Wildlife->Herd.Num();
			Band.Patch=Centre+Axis*(DX*100.*Fold);
			Band.ChangeIn=Dice.FRandRange(4.f,10.f);
			Band.Dice.Initialize(int32(Dice.GetUnsignedInt()));
			for (int32 I=Start;I<Band.End;++I) Wildlife->Herd[I].Band=Id;
			if (Wildlife->Trace) UE_LOG(LogTemp,Display,TEXT("Wildlife band=%d site=%s size=%d centre=%.1f,%.1f"),
				Id,Label,Band.End-Start,X,Y);
		};
		// Offsets and half extents are metres in each stop's local frame.
		// Keep the farm herds at least two metres inside their fence lines.
		// Shift away from the trough, cart and feed sacks on the back rail.
		Group(TEXT("Greenvale"),-27,13,9.7,5.75,6,EBreed::Sheep);
		Group(TEXT("Frostmere"),-31,-12,6.8,4.3,5,EBreed::Ram);
		const int32 FamilySize=Dice.RandRange(3,4);
		Group(TEXT("Golden Vale"),31,-10,11,5.8,FamilySize,EBreed::Stag);
		// Reserve the two foreground positions before scattering hares.
		Group(TEXT("Golden Vale"),Dice.FRandRange(5.f,7.5f),2.7,3.6,1.9,1,EBreed::Squirrel);
		Group(TEXT("Golden Vale"),Dice.FRandRange(19.f,25.f),9,8,3.4,1,EBreed::Coyote);
		Group(TEXT("Golden Vale"),12,5.6,4,2.7,2,EBreed::Hare);
		if (Dice.FRand()<.58f) Group(TEXT("Golden Vale"),68,13,11,7,2,EBreed::Hind);
		Group(TEXT("Sunfield Meadows"),18,9.5,8,3.6,2,EBreed::Hare);
		Group(TEXT("Meadow Watchtower"),31,-30,12,6,3,EBreed::Stag);
		Group(TEXT("Greenvale"),14,8,7,3,2,EBreed::Hare);
		Group(TEXT("Blackthorn Moor"),69,-25,9,6,3,EBreed::Hind);
		Group(TEXT("Standing Stones"),39,-22,9,6,2,EBreed::Hare);
		// Solitary red squirrels forage on exposed verges. Coyotes patrol
		// larger patches, with a single pair outside the moor pack arena.
		// Keep the lantern walk clear. A pair grazes on the uphill bank
		// before the checkpoint, while the main Hollowpine fight stays empty.
		Group(TEXT("Lanternwood Trail"),6.8,-3.5,3.1,1.6,1,EBreed::Squirrel);
		Group(TEXT("Lanternwood Trail"),17.5,-6,7.2,2.8,2,Dice.FRand()<.55f ? EBreed::Hind : EBreed::Hare);
		Group(TEXT("Meadow Watchtower"),6.2,1.3,3.5,2.6,1,EBreed::Squirrel);
		Group(TEXT("Blackthorn Moor"),26,-23,12,5,2,EBreed::Coyote);

		// Everything above has a home. These bands turn up wherever the hero
		// goes. Field tests measure the fixed herds unless they ask for both.
		if(!Test || FParse::Param(FCommandLine::Get(),TEXT("RoamTest")))
		{
			auto& Roam=Wildlife->Roam;
			Roam.Initialize(Seed^0x5bd1e995);
			struct FRoamer { EBreed Kind; int32 Count; bool Wood; };
			for(const FRoamer& Family:{
				FRoamer{EBreed::Stag,4,false},FRoamer{EBreed::Hind,3,false},FRoamer{EBreed::Hare,3,false},
				FRoamer{EBreed::Hare,2,false},FRoamer{EBreed::Fox,1,false},FRoamer{EBreed::Coyote,2,false},
				FRoamer{EBreed::Hind,3,true},FRoamer{EBreed::Stag,2,true},FRoamer{EBreed::Squirrel,1,true},
				FRoamer{EBreed::Squirrel,2,true},FRoamer{EBreed::Fox,1,true},FRoamer{EBreed::Hare,2,true}})
			{
				FBand& Band=Wildlife->Bands.AddDefaulted_GetRef();
				Band.Roams=true;
				Band.Wood=Family.Wood;
				Band.Start=Wildlife->Herd.Num();
				Band.Dice.Initialize(int32(Roam.GetUnsignedInt()));
				for(int32 J=0;J<Family.Count;++J)
				{
					FAnimal& A=Wildlife->Herd.AddDefaulted_GetRef();
					A.Breed=J>0 && Family.Kind==EBreed::Stag ? EBreed::Hind : Family.Kind;
					A.Band=Wildlife->Bands.Num()-1;
					A.Dead=true;
					A.Gone=1000.f;
					A.Scale=A.Fox() ? Roam.FRandRange(.64f,.74f) : A.Squirrel() ? Roam.FRandRange(.96f,1.17f) :
						Roam.FRandRange(.88f,1.09f)*(J==Family.Count-1 && J>1 && !A.Small() ? .74f : 1.f);
					A.Shade=Roam.FRandRange(.71f,1.12f);
					A.Phase=Roam.FRandRange(0.f,6.28f);
					A.Age=Roam.FRandRange(0.f,110.f);
				}
				Band.End=Wildlife->Herd.Num();
			}
		}
	}

	const float DT=FMath::Clamp(DeltaSeconds,0.f,.085f);
	// Real displacement also accounts for the player's sprint. Ignore
	// fast travel and camera-only updates when estimating approach speed.
	const double StepCm=FVector::Dist2D(Player,Wildlife->PreviousPlayer);
	const double Speed=DeltaSeconds>0.f && StepCm<200. ? StepCm/DeltaSeconds : 0.;
	Wildlife->PreviousPlayer=Player;
	const double Approach=.66+.23*FMath::SmoothStep(175.,800.,Speed);
	// Only wild bands listen for the cart and the hunt. Farm stock already
	// knows the sound of the road. Sample once for all nearby herds at 5 Hz.
	TArray<FNoise,TInlineAllocator<24>> Sounds;
	Wildlife->ListenIn-=DT;
	if (Wildlife->ListenIn<=0.f || StepCm>200.)
	{
		Wildlife->ListenIn=.2f;
		FVector Cart,Forward;
		if(CaravanPosition(Cart,Forward))
		{
			Sounds.Add({Cart+Forward*260.,EAlarm::Cart});
			Sounds.Add({Cart-Forward*115.,EAlarm::Cart});
		}
		if(const auto* Game=GetWorld()->GetAuthGameMode<ADBGameMode>())
		{
			for(const ADBMonster* Foe:Game->Monsters)
			{
				if(!IsValid(Foe) || Foe->IsHidden() || !Foe->Alive()) continue;
				if(FVector::DistSquared2D(Player,Foe->GetActorLocation())<FMath::Square(10500.))
					Sounds.Add({Foe->GetActorLocation(),EAlarm::Monster});
			}
		}
	}
	RoamWildlife(Player,DT,StepCm>5000.);
	for (FBand& Band:Wildlife->Bands) Band.Advance(Wildlife->Herd,Player,DT,Approach,Sounds,Wildlife->Trace);
	int Created=0;
	for (FAnimal& A:Wildlife->Herd)
	{
		const double DistanceSq=FVector::DistSquared2D(Player,A.Position);
		auto* Body=A.Body.Get();
		const double VisibleRange=A.VisibleRange();
		if (A.Dead) A.Gone+=DT;
		const bool Buried=A.Dead && A.Gone>16.f;
		if (Buried || DistanceSq>FMath::Square(VisibleRange))
		{
			if (Body && Body->IsVisible()) Body->SetVisibility(false);
			// Another animal takes over a fixed pasture after four minutes,
			// but only while nobody is there to see it arrive.
			if (A.Dead && A.Gone>240.f && !Wildlife->Bands[A.Band].Roams && DistanceSq>FMath::Square(VisibleRange+300.))
			{
				A.Dead=false;
				A.Hits=0;
				A.Goal=A.Position;
			}
			continue;
		}
		if (A.Dead)
		{
			if (!Body) continue;
			// Roll onto the flank about the feet, matching the slope there,
			// then sink into the grass. The last pose is kept as it was.
			const float T=FMath::Clamp(A.Gone/.62f,0.f,1.f);
			const double Fall=T*T*(3.-2.*T);
			const FVector Side=FRotator(0.,A.Yaw,0.).RotateVector(FVector::RightVector)*A.Topple;
			const FVector Rest=A.Position+Side*A.Chest();
			const double Bank=FMath::RadiansToDegrees(FMath::Atan2(double(Elevation(Rest.X,Rest.Y))-A.Position.Z,A.Chest()));
			const double Sink=FMath::SmoothStep(12.,16.,double(A.Gone))*(2.2*A.Flank()+8.);
			const FVector Lie=A.Position+FVector(0.,0.,A.Flank()*.86*Fall-Sink);
			const FRotator Roll(0.,A.Yaw,A.Topple*Fall*(86.-Bank));
			if (A.Rig)
			{
				A.Rig->Settle(Lie,Roll);
				if (A.Gone<1.f) A.PoseRig(*this,Fall);
			}
			else Body->SetRelativeLocationAndRotation(Lie,Roll);
			continue;
		}
		const bool First=!Body;
		if (First)
		{
			// Avoid rebuilding every animal on the first frame after travel.
			if (Created>=2) continue;
			++Created;
			static const bool Simple=FParse::Param(FCommandLine::Get(),TEXT("OldAnimals"));
			if (A.Model() && !Simple)
			{
				const auto Kind=A.Squirrel() ? DBAnimalPose::EKind::Squirrel : A.Hare() ? DBAnimalPose::EKind::Hare :
					A.Coyote() ? DBAnimalPose::EKind::Dog : DBAnimalPose::EKind::Deer;
				A.Rig=FDBAnimalRig::Make(RootComponent,A.Model(),Kind,A.Scale,A.Shade,int32(A.Shade*100000.f));
			}
			if (A.Rig) Body=A.Rig->Body.Get();
			else
			{
				Body=NewObject<UProceduralMeshComponent>(this);
				Body->SetupAttachment(RootComponent);
				Body->SetMobility(EComponentMobility::Movable);
				Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Body->SetCanEverAffectNavigation(false);
				Body->SetGenerateOverlapEvents(false);
			}
			A.Body=Body;
#if !UE_BUILD_SHIPPING
			static const FName BreedTags[]={TEXT("Hind"),TEXT("Stag"),TEXT("Hare"),TEXT("Sheep"),
				TEXT("Ram"),TEXT("Squirrel"),TEXT("Coyote"),TEXT("Fox")};
			Body->ComponentTags.Add(BreedTags[static_cast<uint8>(A.Breed)]);
#endif
			if (!A.Rig)
			{
			Body->SetRelativeScale3D(FVector(A.Scale));
			auto* Pelt=DBAssets::Find<UMaterialInterface>(A.Livestock() ? TEXT("World/M_FieldFleece") : TEXT("World/M_FieldFur"));
			Body->SetMaterial(0,Pelt ? Pelt : DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_MeadowPaint")));
			}
			Body->SetCullDistance(float(VisibleRange+150.));
		}
		const bool JustArrived=First || !Body->IsVisible();
		const double Distance=FMath::Sqrt(DistanceSq);
		FBand* Band=A.Band==INDEX_NONE ? nullptr : &Wildlife->Bands[A.Band];
		FRandomStream& Dice=Band ? Band->Dice : Wildlife->Random;
		A.Age+=DT;
		A.PoseTime+=DT;
		A.Wait-=DT;
		A.Alert=FMath::Max(0.f,A.Alert-DT);
		const double Notice=A.Notice();
		const bool Startled=Band ? A.Reaction>0.f && A.Reaction<=DT : Distance<Notice*.68 && A.Alert<=0.f;
		A.Reaction=FMath::Max(0.f,A.Reaction-DT);
		if (Startled)
		{
			A.Alert=A.Squirrel()?1.35f:A.Coyote()?4.8f:Dice.FRandRange(2.5f,4.3f);
			A.Wait=0.f;
		}
		const bool Flee=A.Alert>0.f;
		const bool RoadAlarm=Band && Band->Alarm.Source!=EAlarm::Player;
		const FVector Threat=RoadAlarm ? Band->Alarm.Location : Player;
		const bool Rest=FVector::DistSquared2D(A.Position,A.Goal)<FMath::Square(13.);
		if (Startled || (Rest && A.Wait<=0.f && A.Reaction<=0.f))
		{
			const double Before=Flee ? FVector::Dist2D(A.Position,Threat) : 0.;
			double Best=Flee ? Before+16. : 0.;
			A.Goal=A.Position;
			for (int Try=0;Try<10;++Try)
			{
				double U=Dice.FRandRange(-1.f,1.f)*A.HalfLength;
				double W=Dice.FRandRange(-1.f,1.f)*A.HalfWidth;
				// Short darts and pauses, followed by a break to the outer
				// verge when startled. Coyotes favour a longer retreat.
				if (A.Squirrel())
				{
					if (Flee) W=(Try%2 ? 1. : -1.)*A.HalfWidth*.97;
					else
					{
						U=FMath::Clamp(((A.Position-A.Home)|A.Along)+Dice.FRandRange(-153,153),-A.HalfLength,A.HalfLength);
						W=FMath::Clamp(((A.Position-A.Home)|A.Across)+Dice.FRandRange(-116,116),-A.HalfWidth,A.HalfWidth);
					}
				}
				// Let startled animals choose the safest exit in any direction.
				if(!Flee && Try<4) A.SeekVerge(U,W);
				FVector Dest=A.Home+A.Along*U+A.Across*W;
				Dest.Z=Elevation(Dest.X,Dest.Y);
				const double Travel=FVector::Dist2D(Dest,A.Position);
				if (Travel<(A.Squirrel()?42.:75.) || (!Flee && Travel>680.) || !CanStand(Dest,A.Small()?38.:85.)) continue;
				if (Wildlife->Herd.ContainsByPredicate([&](const FAnimal& B)
				{
					return &A!=&B && FVector::DistSquared2D(Dest,B.Goal)<FMath::Square(A.Small() ? 85. : 170.);
				})) continue;
				// A retreat cannot cross its trigger or take the animal through
				// a bystander watching it flee from a cart or monster.
				if (Flee && ((Dest-A.Position)|(A.Position-Threat))<0.) continue;
				if (Flee && RoadAlarm && FMath::PointDistToSegmentSquared(Player,A.Position,Dest)<FMath::Square(110.)) continue;
				const double Score=Flee ? FVector::Dist2D(Dest,Threat) :
					Band && !A.Squirrel() ? 1./(1.+FVector::Dist2D(Dest,Band->Patch)+Dice.FRandRange(0.f,260.f)) :
					Dice.FRandRange(1.f,100.f);
				if (Score>Best) {A.Goal=Dest;Best=Score;}
			}
			if (Wildlife->Trace && RoadAlarm && Flee && A.Goal!=A.Position)
			{
				A.EscapeStart=Before;
				UE_LOG(LogTemp,Display,TEXT("Wildlife retreat band=%d source=%s from=%.1fcm to=%.1fcm"),
					A.Band,Band->Alarm.Source==EAlarm::Cart ? TEXT("cart") : TEXT("monster"),Before,Best);
			}
			A.Wait=Dice.FRandRange(2.8f,6.f);
		}
		const FVector To=A.Goal-A.Position;
		const double Left=To.Size2D();
		const bool Moving=Left>13.;
		const float WantedYaw=Moving ? float(To.Rotation().Yaw) : A.Yaw;
		A.Yaw=FMath::FixedTurn(A.Yaw,WantedYaw,(A.Squirrel()?590.f:Flee ? 290.f : 103.f)*DT);
		const float MaxSpeed=A.Squirrel() ? (Flee ? 264.f : 116.f) : A.Coyote() ? (Flee ? 496.f : 114.f) :
			A.Livestock() ? (Flee ? 128.f : 38.f) :
			A.Hare() ? (Flee ? 246.f : 89.f) : (Flee ? 423.f : 67.f);
		const bool Facing=FMath::Abs(FMath::FindDeltaAngleDegrees(A.Yaw,WantedYaw))<24.f;
		A.Speed=FMath::FInterpTo(A.Speed,Moving && Facing ? MaxSpeed*A.Scale : 0.f,DT,A.Squirrel()?19.f:9.f);
		const FVector LookAt=A.Reaction>0.f ? Threat : Player;
		const float Aim=(Distance<Notice || A.Reaction>0.f) && !Moving ?
			FMath::Clamp(float(FMath::FindDeltaAngleDegrees(double(A.Yaw),(LookAt-A.Position).Rotation().Yaw)),-43.f,43.f) : 0.f;
		A.Look=FMath::FInterpTo(A.Look,Aim,DT,5.f);
		const bool Eating=!Moving && !Flee && Distance>Notice && A.Wait>.85f && (!A.Coyote() || A.Wait<3.2f);
		A.Lower=FMath::FInterpTo(A.Lower,Eating ? 1.f : 0.f,DT,Eating ? 2.2f : 5.8f);
		if (Moving && Facing && DT>0.f)
		{
			const double Step=FMath::Min(Left,double(A.Speed*DT));
			const FVector Proposed=A.Position+To.GetSafeNormal2D()*Step;
			const FVector P=MoveOnGround(A.Position,Proposed,A.Squirrel()?11.f:A.Hare()?19.f:46.f);
			const FVector Offset=P-A.Home;
			const bool Blocked=FMath::Abs(Offset|A.Along)>A.HalfLength || FMath::Abs(Offset|A.Across)>A.HalfWidth ||
				FVector::DistSquared2D(P,Proposed)>16. ||
				FMath::Abs(P.Z-Elevation(P.X,P.Y))>12. || FMath::Abs(P.Z-A.Position.Z)>Step*.58+2. ||
				Wildlife->Herd.ContainsByPredicate([&](const FAnimal& B)
				{
					return &A!=&B && FVector::DistSquared2D(P,B.Position)<FMath::Square(A.Small()?49.:112.) &&
						FVector::DistSquared2D(P,B.Position)<FVector::DistSquared2D(A.Position,B.Position);
				});
			if (Blocked || (P.Equals(A.Position,.001) && Step>.02))
			{
				A.Goal=A.Position;A.Wait=.65f;
			}
			else
			{
				const double Stride=A.Squirrel()?53. : A.Coyote()?(Flee?156.:68.) : A.Hare()?89. : A.Livestock()?56. : Flee?128.:80.;
				A.Phase=FMath::Fmod(A.Phase+float(UE_TWO_PI*Step/(Stride*A.Scale)),float(UE_TWO_PI));
				A.Position=P;
				if (A.EscapeStart>0. && Flee && RoadAlarm && FVector::DistSquared2D(P,Threat)>=FMath::Square(A.EscapeStart+100.))
				{
					UE_LOG(LogTemp,Display,TEXT("Wildlife escaped band=%d source=%s gained=%.1fcm"),
						A.Band,Band->Alarm.Source==EAlarm::Cart ? TEXT("cart") : TEXT("monster"),FVector::Dist2D(P,Threat)-A.EscapeStart);
					A.EscapeStart=0.;
				}
				if (Left-Step<=13.) A.Wait=A.Squirrel()?Dice.FRandRange(.68f,2.9f):Dice.FRandRange(2.5f,7.5f);
			}
		}
		if (A.Rig)
		{
			// Bones are cheap to turn, so these move every frame when seen.
			A.Rig->Settle(A.Position,FRotator(0,A.Yaw,0));
			if (JustArrived || Body->WasRecentlyRendered(.35f) || A.PoseTime>.34f)
			{
				A.PoseTime=0.f;
				A.PoseRig(*this,0.);
			}
			if (!Body->IsVisible()) Body->SetVisibility(true);
			continue;
		}
		Body->SetRelativeLocationAndRotation(A.Position,FRotator(0,A.Yaw,0));
		const float Interval=!JustArrived && !Body->WasRecentlyRendered(.35f) ? .34f :
			Distance>4900. ? .17f : Distance>2600. ? .091f : Moving ? .033f : .056f;
		if (JustArrived || A.PoseTime>=Interval)
		{
			A.PoseTime=0.f;
			auto& Skin=Wildlife->Scratch;
			Skin.Begin(First);
			Skin.Pose(A,*this);
			if (First)
			{
				// Bind the coat to the first pose. UpdateMeshSection retains UVs
				// when no new array is supplied, even during a sprint or head turn.
				const double Period=A.Small() ? 28. : A.Livestock() ? 66. : 54.;
				TArray<FVector2D> CoatUV;
				CoatUV.Reserve(Skin.V.Num());
				for (const FVector& Point:Skin.V)
					CoatUV.Emplace((Point.X+.32*Point.Y)/Period,
						(.83*Point.Z+.47*Point.Y-.16*Point.X)/Period);
				CastChecked<UProceduralMeshComponent>(Body)->CreateMeshSection(0,Skin.V,Skin.Index,Skin.N,CoatUV,Skin.Dye,TArray<FProcMeshTangent>(),false);
				Body->RegisterComponent();
			}
			else CastChecked<UProceduralMeshComponent>(Body)->UpdateMeshSection(0,Skin.V,Skin.N,TArray<FVector2D>(),Skin.Dye,TArray<FProcMeshTangent>());
			if (!Body->IsVisible()) Body->SetVisibility(true);
		}
	}
}

UPrimitiveComponent* ADBWorld::SurveySubject(const APawn& Observer,const FVector& Eye,const FVector& Forward,
	uint8 Recorded,uint8& OutKind) const
{
	OutKind=0;
	if(!Wildlife) return nullptr;
	const FVector Here=Observer.GetActorLocation();
	const FCollisionQueryParams Trace(NAME_None,true,&Observer);
	UPrimitiveComponent* Subject=nullptr;
	double Best=.982;
	for(const auto& A:Wildlife->Herd)
	{
		if(A.Livestock() || A.Dead || A.Fox()) continue;
		const uint8 Kind=A.Squirrel() ? DBSurvey::Squirrel : A.Hare() ? DBSurvey::Hare :
			A.Coyote() ? DBSurvey::Coyote : DBSurvey::Deer;
		if(Recorded&Kind) continue;
		auto* Body=A.Body.Get();
		if(!Body || !Body->IsVisible() || !Body->IsRegistered()) continue;
		const FVector Centre=Body->Bounds.Origin;
		const double Range=FMath::Min(A.VisibleRange(),DBSurvey::Range);
		if(FVector::DistSquared(Centre,Here)>FMath::Square(Range)) continue;
		const double Alignment=(Centre-Eye).GetSafeNormal()|Forward;
		if(Alignment<=Best) continue;
		// The camera trace ignores the hero. Reject a line through the torso
		// so that an animal behind Kaelen's pack cannot fill in the journal.
		const FVector Ray=Centre-Eye;
		const double T=((Here.X-Eye.X)*Ray.X+(Here.Y-Eye.Y)*Ray.Y)/FMath::Max(1.,Ray.SizeSquared2D());
		if(T>0. && T<1.)
		{
			const FVector At=Eye+Ray*T;
			if(At.Z<Here.Z+178. && At.Z>Here.Z && FVector::DistSquared2D(At,Here)<22.*22.) continue;
		}
		if(TrunkFraction(Eye,Centre)<.999 || GetWorld()->LineTraceTestByChannel(Eye,Centre,ECC_Camera,Trace)) continue;
		// The terrain is sampled directly, as for walking and camera pitch.
		const int Steps=FMath::CeilToInt(FVector::Dist2D(Eye,Centre)/120.);
		bool Clear=true;
		for(int I=1;I<Steps;++I)
		{
			const FVector P=FMath::Lerp(Eye,Centre,double(I)/Steps);
			if(Elevation(P.X,P.Y)>P.Z) { Clear=false; break; }
		}
		if(Clear)
		{
			Subject=Body;
			OutKind=Kind;
			Best=Alignment;
		}
	}
	return Subject;
}

// Twice a second, let go of the bands left far behind and settle others just
// beyond the distance at which that animal is drawn.
void ADBWorld::RoamWildlife(const FVector& Player,float DeltaSeconds,bool Arrived)
{
	using namespace DBPasture;
	auto& Wild=*Wildlife;
	Wild.RoamIn-=DeltaSeconds;
	if(!Arrived && Wild.RoamIn>0.f) return;
	const float Beat=.5f-FMath::Max(Wild.RoamIn,-.5f);
	Wild.RoamIn=.5f;
	auto& Dice=Wild.Roam;
	int32 Awake=0;
	TArray<int32,TInlineAllocator<16>> Ready;
	for(int32 Id=0;Id<Wild.Bands.Num();++Id)
	{
		FBand& Band=Wild.Bands[Id];
		if(!Band.Roams) continue;
		if(Band.Awake)
		{
			double Closest=DBL_MAX;
			bool Living=false,Lying=false;
			for(int32 I=Band.Start;I<Band.End;++I)
			{
				const FAnimal& A=Wild.Herd[I];
				if(A.Dead) { Lying|=A.Gone<=16.f; continue; }
				Living=true;
				Closest=FMath::Min(Closest,FVector::DistSquared2D(Player,A.Position));
			}
			const double Leash=Wild.Herd[Band.Start].VisibleRange()+(Arrived ? 300. : 3600.);
			if(Lying || (Living && Closest<FMath::Square(Leash))) { ++Awake; continue; }
			// A hunted family stays away for a while. One left behind does not.
			Band.Rest=Living ? 0.f : 40.f;
			Band.Awake=false;
			for(int32 I=Band.Start;I<Band.End;++I)
			{
				Wild.Herd[I].Dead=true;
				Wild.Herd[I].Gone=1000.f;
			}
		}
		else Band.Rest-=Beat;
		if(Band.Rest<=0.f) Ready.Add(Id);
	}

	constexpr int32 Most=5;
	auto Clear=[&](const FVector& P,double Radius)
	{
		if(P.Z<620. || RoadWear(P)>40 || InGuildHall(P) || FMath::Abs(Elevation(P.X+Radius,P.Y)-P.Z)>Radius*.4 ||
			FMath::Abs(Elevation(P.X,P.Y+Radius)-P.Z)>Radius*.4) return false;
		if(DBFlooded(*this,P,5.) || !MoveOnGround(P,P,Radius).Equals(P,1.)) return false;
		return !GetWorld()->LineTraceTestByChannel(P+FVector(0,0,355),P+FVector(0,0,18),ECC_Visibility);
	};
	for(int32 Try=0;Try<(Arrived ? 40 : 4) && Awake<Most && !Ready.IsEmpty();++Try)
	{
		const int32 Id=Ready[Dice.RandRange(0,Ready.Num()-1)];
		FBand& Band=Wild.Bands[Id];
		const FAnimal& Lead=Wild.Herd[Band.Start];
		const double View=Lead.VisibleRange();
		const double Range=Arrived ? Dice.FRandRange(.45f,.95f)*View : View+Dice.FRandRange(250.f,2400.f);
		const FVector Axis=FRotator(0.,Dice.FRandRange(0.f,360.f),0.).Vector();
		FVector Home=Player+FRotator(0.,Dice.FRandRange(0.f,360.f),0.).Vector()*Range;
		if(FMath::Max(FMath::Abs(Home.X),FMath::Abs(Home.Y))>395000.) continue;
		Home.Z=Elevation(Home.X,Home.Y);
		if((WoodCover(Home)>85)!=Band.Wood || InTown(Home) || InLamplight(Home) || !Clear(Home,Lead.Small()?35.:85.)) continue;
		bool Settled=false;
		for(const FBox& Farm:FarmClearings) Settled|=Farm.ExpandBy(1200.).IsInsideXY(Home);
		for(const FStop& Stop:Stops) Settled|=FVector::DistSquared2D(Stop.Position,Home)<FMath::Square(2200.);
		if(Settled) continue;
		int32 Placed=0;
		for(int32 I=Band.Start;I<Band.End;++I)
		{
			FAnimal& A=Wild.Herd[I];
			A.Home=Home;
			A.Along=Axis;
			A.Across=FVector(-Axis.Y,Axis.X,0.);
			// Room to run: three seconds of flight before they turn.
			A.HalfLength=A.Squirrel()?420. : A.Hare()?900. : 1900.;
			A.HalfWidth=A.Squirrel()?300. : A.Hare()?700. : 1400.;
			for(int32 Attempt=0;Attempt<8;++Attempt)
			{
				const double Spread=A.Small()?150. : 420.;
				FVector P=Home+Axis*(Dice.FRandRange(-1.f,1.f)*Spread)+A.Across*(Dice.FRandRange(-1.f,1.f)*Spread);
				P.Z=Elevation(P.X,P.Y);
				if(!Clear(P,A.Small()?32.:83.)) continue;
				bool Crowded=false;
				for(int32 K=Band.Start;K<I;++K)
					Crowded|=!Wild.Herd[K].Dead && FVector::DistSquared2D(P,Wild.Herd[K].Position)<FMath::Square(A.Small()?70.:190.);
				if(Crowded) continue;
				A.Position=A.Goal=P;
				A.Yaw=Dice.FRandRange(-180.f,180.f);
				A.Wait=Dice.FRandRange(.6f,5.f);
				A.Alert=A.Reaction=A.Speed=A.Look=A.Gone=0.f;
				A.Lower=Placed%2 ? 1.f : 0.f;
				A.EscapeStart=0.;
				A.Hits=0;
				A.Dead=false;
				++Placed;
				break;
			}
		}
		if(!Placed) continue;
		Band.Awake=true;
		Band.Patch=Home;
		Band.QuietIn=0.f;
		Band.ChangeIn=Dice.FRandRange(4.f,10.f);
		Ready.Remove(Id);
		++Awake;
		if(Wild.Trace)
			UE_LOG(LogTemp,Display,TEXT("RoamPlaced band=%d kind=%s size=%d wood=%d range=%.0f awake=%d arrived=%d"),
				Id,Lead.Name(),Placed,int32(Band.Wood),Range,Awake,int32(Arrived));
		if(!Arrived) break;
	}
}

TArray<FDBQuarry> ADBWorld::StrikeWildlife(TFunctionRef<bool(const FVector&,double)> InBlow,const FVector& From,
	int32 Blow,int32 Power)
{
	TArray<FDBQuarry> Out;
	if(!Wildlife) return Out;
	for(DBPasture::FAnimal& A:Wildlife->Herd)
	{
		// The sheep and rams in the paddocks belong to the farms.
		if(A.Dead || A.Livestock() || A.Blow==Blow) continue;
		const auto* Body=A.Body.Get();
		if(!Body || !Body->IsVisible()) continue;
		const FVector Chest=A.Position+FVector(0.,0.,A.Chest());
		if(!InBlow(Chest,45.+A.Flank())) continue;
		A.Blow=Blow;
		A.Hits+=Power;
		const bool Killed=A.Hits>=A.Toughness();
		if(Killed)
		{
			A.Dead=true;
			A.Gone=A.Speed=0.f;
			// Fall away from the blow.
			const FVector Right=FRotator(0.,A.Yaw,0.).RotateVector(FVector::RightVector);
			A.Topple=((A.Position-From)|Right)>=0. ? 1.f : -1.f;
		}
		if(Wildlife->Bands.IsValidIndex(A.Band)) Wildlife->Bands[A.Band].Scatter(Wildlife->Herd,From);
		Out.Add({A.Name(),Chest,Killed ? A.Bounty() : 0});
		UE_LOG(LogTemp,Display,TEXT("Hunt kind=%s killed=%d gold=%d"),A.Name(),int32(Killed),Killed ? A.Bounty() : 0);
	}
	return Out;
}

TArray<FVector> ADBWorld::Quarry(const FVector& Here,double Range) const
{
	TArray<FVector> Out;
	if(!Wildlife) return Out;
	for(const auto& A:Wildlife->Herd)
	{
		const auto* Body=A.Body.Get();
		if(!A.Dead && !A.Livestock() && Body && Body->IsVisible() &&
			FVector::DistSquared2D(Here,A.Position)<FMath::Square(Range)) Out.Add(A.Position+FVector(0.,0.,A.Chest()));
	}
	return Out;
}
