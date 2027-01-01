#include "Creatures/DBMonster.h"
#include "DBAssets.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace
{
	// Each joint carries one painted section, with an extra material for eyes or iron.
	struct FGraveMesh
	{
		TArray<FVector> V,N;
		TArray<int32> Faces;
		TArray<FColor> Shade;
		TArray<FVector2D> UV;
		FRandomStream Grain{737};

		template<class Fn> void Sheet(int W,int H,FColor Dye,Fn Sample)
		{
			const int Start=V.Num();
			for(int J=0;J<=H;++J) for(int I=0;I<=W;++I)
			{
				const double U=double(I)/W,T=double(J)/H;
				const int Id=V.Add(Sample(U,T));
				UV.Emplace(U,T);
				const FVector& P=V[Id];
				const double Stain=.5+.5*sin(.27*P.X+.33*P.Z+sin(P.Y*.45)*1.3);
				const double K=Grain.FRandRange(.72f,1.14f)+.18*Stain;
				Shade.Emplace(uint8(K*Dye.R),uint8(K*Dye.G*(1.-.12*Stain)),uint8(K*Dye.B*(1.-.17*Stain)),255);
				if(I==W || J==H) continue;
				const int Next=Id+W+1;
				Faces.Append({Id,Next,Id+1,Id+1,Next,Next+1});
			}
			for(int J=0;J<=H;++J) for(int I=0;I<=W;++I)
			{
				const int A=Start+J*(W+1)+I;
				const FVector Across=V[I<W ? A+1 : A]-V[I>0 ? A-1 : A];
				const FVector Up=V[J<H ? A+W+1 : A]-V[J>0 ? A-W-1 : A];
				N.Add((Across^Up).GetSafeNormal());
			}
		}
		void Oval(FVector P,FVector Size,FColor Dye,int Sides=12)
		{
			Sheet(Sides,Sides/2,Dye,[&](double U,double T){
				const double A=UE_TWO_PI*U,B=(T-.5)*3.136;
				return P+Size*FVector(cos(A)*cos(B),sin(A)*cos(B),sin(B));
			});
		}
		void Rod(FVector P,FVector Q,double R,double End,FColor Dye)
		{
			FVector X,Y;
			(Q-P).GetSafeNormal().FindBestAxisVectors(X,Y);
			if(((X^Y)|(Q-P))<0.) Y=-Y;
			Sheet(8,4,Dye,[&](double U,double T){
				const double A=UE_TWO_PI*U,Size=FMath::Lerp(R,End,T)*(1.-.22*sin(T*PI));
				return P+(Q-P)*T+(X*cos(A)+Y*sin(A))*Size;
			});
		}
		void Finish(UProceduralMeshComponent* Mesh,int Slot=0,const TCHAR* Path=TEXT("Trial/M_MeadowPaint"))
		{
			Mesh->CreateMeshSection(Slot,V,Faces,N,UV,Shade,TArray<FProcMeshTangent>(),false);
			Mesh->SetMaterial(Slot,DBAssets::Find<UMaterialInterface>(Path));
		}
	};
}

void ADBMonster::BuildRevenant()
{
	const bool Veil=Rules.Kind==dblade::Species::Wraith;
	TargetHeight=148;
	for(int I=0;I<6;++I)
	{
		auto* Mesh=NewObject<UProceduralMeshComponent>(this);
		Mesh->SetupAttachment(Pivot);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->RegisterComponent();
		Shroud.Add(Mesh);
	}
	const FColor Bone=Veil ? FColor(104,91,82) : FColor(67,45,31);
	const FColor Face=Veil ? FColor(180,162,145) : FColor(126,98,67);
	const FColor Cloth=Veil ? FColor(9,10,15) : FColor(46,34,19);
	const FColor Pit(1,1,1), Hide(21,11,8), Brass(94,54,19), Tooth(182,146,103);
	FGraveMesh Body,Light,Hem;
	Body.Rod({0,0,101},{-3,0,173},14,18,Veil ? Cloth : Hide);
	Body.Oval({0,0,153},{14,27,34},Veil ? Cloth : Hide);
	if(Veil)
	{
		Body.Sheet(84,28,Cloth,[&](double U,double T){
			const double A=U*UE_TWO_PI,D=sin(A*13.+T*5.)*1.7+sin(31*T+sin(A)*3.+2.*cos(A))*.94;
			return FVector((19.+D+4.*T)*cos(A),(21.+T*15.+D)*sin(A),108.+60.*T);
		});
		for(int J=0;J<46;++J)
		{
			const double A=(J-23)*.065;
			Body.Oval({27*cos(A),26*sin(A),118.-14.*cos(A)+2.*sin(3.*A)},{1.7,1.5,1.2},Brass,8);
		}
		for(int J=0;J<14;++J)
			Body.Oval({27.+J*.76,3.*sin(.3*J),104.-J*2.55},{1.2,J%2 ? 1.7 : .81,1.9},Brass,8);
		Body.Rod({38,0,69},{43,0,53},1.2,1.2,Brass);
		Body.Rod({42,0,57},{42,5,57},1.5,1.5,Brass);
	}
	Body.Oval({0,0,104},{14,24,15},Bone);
	Body.Rod({0,0,171},{24,0,197},15,10,Bone);
	if(!Veil)
	{
		Body.Rod({19,0,164},{14,0,129},4,1.8,Bone);
		for(int I=0;I<7;++I)
			Body.Sheet(9,34,Bone,[&](double U,double T){
				const double A=UE_TWO_PI*U,B=(T-.5)*6.,R=2.1+cos(B)*.34;
				return FVector((20-I*.79+R*cos(A))*cos(B),(35-I*1.55+R*cos(A))*sin(B),
					165-I*5.85-5.5*cos(B)+R*sin(A));
			});
	}
	// A hollow screaming mask inside a projecting hood.
	const FColor OrbitalShade=Veil?FColor(34,29,31):FColor(38,19,12);
	const FColor Lip=Veil?FColor(74,48,52):FColor(83,41,28);
	Body.Sheet(40,26,Face,[&](double U,double T){
		const double A=U*UE_TWO_PI,H=(T-.5)*3.136,W=cos(H);
		const double Seam=W*sin(A)+.028*sin(13.*H);
		const double R=1.+W*(.025*cos(A*8.+3.*H)+.013*sin(15.*H-A*5.))-.053*exp(-480.*Seam*Seam);
		return FVector(25.+15.*W*cos(A)*R,14.9*W*sin(A)*R*(1.+.16*sin(H)),197.+19.*sin(H)*R);
	});
	Body.Oval({30,0,181},{8.2,10,11},Face,20);
	Body.Oval({37,0,182},{3.7,7.4,9.6},Pit,20);
	Body.Oval({37,0,174},{3.9,7.8,3.24},Bone,18);
	Body.Oval({38,0,178},{2.25,5.24,2.7},Lip,16);
	for(int I=-4;I<=4;++I)
	{
		const double Y=I*1.62,X=41.-.15*I*I;
		const double Chip=sin(8.31*I);
		Body.Oval({X-.6,Y,190.-.18*I*I},{1.41,1.06,1.68},Lip,8);
		if(Veil || I!=-2)
			Body.Rod({X,Y,190.-.18*I*I},{X+.23,Y+.21*Chip,186.7-.17*I*I+Chip},.96,Veil?.51:.22,Tooth);
		Body.Rod({X-1.5,Y,174.+.17*I*I},{X-1,Y-.19*Chip,177.6+.15*I*I+.64*Chip},.86,.29,Tooth);
	}
	for(double S:{-1.,1.})
	{
		Body.Oval({35,10*S,193},{4,4,3.9},Face);
		Body.Oval({37,6.9*S,200},{3.6,6.1,4.97},OrbitalShade,22);
		Body.Oval({38,6.9*S,200},{3.25,5.1,3.75},Pit,18);
		// The orbital rim recedes around the temple and thickens over the brow.
		Body.Sheet(8,28,Bone,[&](double U,double T){
			const double A=U*UE_TWO_PI,H=T*UE_TWO_PI*S;
			const double R=.91+.37*sin(H);
			return FVector(39.64-2.52*cos(H)+R*cos(A),S*(6.85+(5.68+R*sin(A))*cos(H)),
				200.+(4.35+R*sin(A))*sin(H)+.64*cos(H));
		});
		Body.Rod({41,2*S,202},{37,12*S,205},1.31,1.92,Face);
		Body.Rod({39,3*S,204},{32,8*S,211},1.4,.19,Bone);
		Body.Rod({35,13*S,194},{40,5*S,192},1.74,.98,Face);
		Body.Rod({38,10*S,191},{34,10*S,177},1.32,1.76,Bone);
		Body.Rod({34,10*S,177},{38,4*S,173},1.76,1.27,Face);
		Body.Rod({40,1*S,198},{42,3*S,192},1.12,.6,Face);
		Body.Rod({39,10*S,193},{37,6*S,176},1.8,1.1,Face);
		Body.Rod({40,8*S,196},{37,10*S,181},.8,.06,Hide);
		Body.Oval({39.8,1.25*S,193.8},{1.7,1.25,2.9},Pit);
		Body.Oval({40.33,6.6*S,200},{1.04,2.7,2.28},OrbitalShade);
		Light.Oval({41.27,6.6*S,200},{.41,1.08,.93},Veil?FColor(107,123,132):FColor(132,98,53));
		Light.Oval({41.6,6.6*S-.25,200.31},{.24,.39,.36},Tooth,8);
		for(int K=0;K<3;++K)
			Body.Rod({39.-K,6*S+K*S,197},{37.-K,7*S+K*S,189.-K*2},.38,.08,Hide);
	}
	const auto HoodFold=[](double U,double T){
		const double A=(U-.5)*4.58,F=cos(A),Fold=sin(A*11.+T*3.)*(.8+T*2.);
		return FVector(47.-54.*T+4.*F+1.73*sin(5.*A+T*8.),(17.+14.*T+Fold)*sin(A),
			193.-22.*T+(24.+Fold)*F-17.*T*T+.71*cos(17.*A-T*8.));
	};
	Body.Sheet(72,24,Cloth,HoodFold);
	for(int I=0;I<48;++I)
		Body.Rod(HoodFold(I/48.,0.),HoodFold((I+1)/48.,0.),.62,.62,Veil?FColor(24,24,31):FColor(74,57,32));
	for(double S:{-1.,1.})
		Body.Sheet(42,28,Cloth,[&](double U,double T){
			const double R=1.-T,F=sin(29.*U+R*2.);
			return FVector(46.-42.*U+2.*F-3.*R,S*(15.+U*14.+R*6.+F*2.),
				201.-R*48.-R*R*(9.*sin(22.*U)+7.*cos(53.*U)+6.*sin(84.*U)));
		});
	// Shoulder cape with a torn scalloped border and thorn growths.
	Body.Sheet(112,14,Cloth,[&](double U,double T){
		const double A=U*UE_TWO_PI,R=1.-T,L=sin(A*15.+R)*2.+cos(A*7.);
		const double Shred=R*R*R*R*(9.+8.*sin(A*29.)+6.*sin(A*41.)+4.*cos(A*49.));
		return FVector(13.*T+(37.-16.*T+L)*cos(A),(51.-32.*T+L)*sin(A),
			166.+29.*T+5.*sin(T*PI)-Shred-14.*R*cos(A));
	});
	for(double S:{1.,-1.})
	{
		for(int J=0;J<10;++J)
		{
			const FVector P(31.-J*3.1,(17.+J*2.7)*S,181.-J*1.9);
			Body.Rod(P,P+FVector(-4,2*S,-9.-7.*sin(J*3.8)),1.5,.05,Cloth);
			if(!Veil)
			{
				const FVector Root(-10.,S*(9.+J*3.6),179.-J);
				const FVector Fork=Root+FVector(-9.,S*5.,14.-J);
				Body.Rod(Root,Fork,3.1,1.45,Hide);
				Body.Rod(Fork,Fork+FVector(-5.,S*5.,9.+6.*sin(J*2.)),1.6,.12,Bone);
			}
		}
		// Elongated arms with paired forearm bones and individually curled digits.
		FGraveMesh Arm;
		const FVector Elbow(-3,26*S,-43),Wrist(34,34*S,-81),Palm(39,34*S,-88);
		Arm.Rod(FVector::ZeroVector,Elbow,11,7,Veil ? Cloth : Bone);
		Arm.Oval(Elbow,{7,7,8},Bone);
		for(double D:{-1.,1.}) Arm.Rod(Elbow+FVector(0,D*3,0),Wrist+FVector(0,D*2,0),4.3,3.,Bone);
		if(Veil)
		{
			Arm.Rod(Elbow,Elbow+(Wrist-Elbow)*.69,9,15,Cloth);
			for(int K=0;K<12;++K)
			{
				const FVector P=Elbow+(Wrist-Elbow)*.66+FVector(10.*cos(K*.524),13.*sin(K*.524),10.*cos(K*.524));
				Arm.Rod(P,P+FVector(3,0,-14.-8.*sin(K*5.)),3,.09,Cloth);
			}
		}
		Arm.Rod(Wrist,Palm,4.,7.,Bone);
		Arm.Oval(Palm,{6,8,6},Bone);
		for(int J=-2;J<=2;++J)
		{
			const bool Grip=S<0 && !Veil;
			const FVector Knuckle=Palm+FVector(J==-2 ? -4. : 3.,J*3.2*S,-2.);
			const FVector Link=Knuckle+FVector(Grip ? 2. : 7.,S*J*(Grip ? .2 : 2.7),-10.+J*J);
			const FVector Nail=Link+FVector(Grip ? -9. : -3.,-.5*S*J,Grip ? 1. : -9.);
			Arm.Rod(Knuckle,Link,2.1,1.48,Bone);
			Arm.Oval(Link,{1.8,1.8,1.8},Bone,8);
			Arm.Rod(Link,Nail,1.72,1.07,Bone);
			Arm.Rod(Nail,Nail+FVector(-6,0,Grip ? 5. : -3.),1.25,.05,Hide);
		}
		auto* Limb=Shroud[S>0 ? 1 : 2].Get();
		if(!Veil && S<0)
		{
			const FVector Grip=Palm+FVector(0,0,-6),Axis=FVector(.54,-.83,.21).GetSafeNormal();
			const FVector Socket=Grip+Axis*82.;
			Arm.Rod(Grip-Axis*44.,Socket+Axis*7.,4,5.2,Hide);
			for(int J=-4;J<=16;++J)
				if(J<3 || J>8) Arm.Rod(Grip+Axis*(5.*J),Grip+Axis*(5.*J+3.),5.5,5.6,J%4 ? Bone : Brass);
			FGraveMesh Iron;
			Iron.Sheet(12,36,Tooth,[&](double U,double T){
				const double A=-UE_TWO_PI*U,B=1.88*T-.28;
				const double R=63.+(1.-T*T)*10.*cos(A);
				return Socket+Axis*(R*cos(B)-60.)-FVector::UpVector*(R*sin(B))
					+FVector(-Axis.Y,Axis.X,0)*sin(A)*(1.-T)*3.5;
			});
			Iron.Finish(Limb,1,TEXT("Trial/Wardrobe/M_Dawn_steel2"));
		}
		Arm.Finish(Limb);
		FGraveMesh Leg;
		const FVector Knee(20,S*18,-45),Ankle(-8,S*21,-96);
		Leg.Rod(FVector::ZeroVector,Knee,9,6,Bone);
		Leg.Oval(Knee,{8,7,8},Bone);
		Leg.Rod(Knee,Ankle,6,4,Bone);
		Leg.Rod(Knee+FVector(-3,4*S,0),Ankle,3,2,Hide);
		Leg.Oval(Ankle,{6,6,5},Bone);
		for(int K=-2;K<=2;++K) Leg.Rod(Ankle,Ankle+FVector(24.-K*K,4.*K,-7),3.1,1.2,Bone);
		Leg.Finish(Shroud[S>0 ? 3 : 4]);
	}
	Hem.Sheet(132,18,Cloth,[&](double U,double T){
		const double A=U*UE_TWO_PI,R=1.-T,F=sin(15.*A+R)+.56*cos(23.*A);
		const double Fray=R*R*R*R*(11.*sin(A*43)+9.*cos(A*31)+10.*sin(A*13));
		return FVector((19.+R*(Veil ? 40. : 9.)+4.*F)*cos(A)-13.*R*R,
			(23.+R*(Veil ? 42. : 13.)+5.*F)*sin(A),116.-R*(Veil ? 103. : 41.)+Fray);
	});
	HemRest=Hem.V;
	Hem.Finish(Shroud[5]);
	for(int J=0;J<40;++J)
	{
		const double A=UE_TWO_PI*J/40.;
		Body.Oval({22*cos(A),26*sin(A),114.+3.*sin(2.*A)},{2.6,2.6,2.1},Brass,8);
	}
	Body.Finish(Shroud[0]);
	Light.Finish(Shroud[0],1,Veil ? TEXT("Trial/Wardrobe/M_Star") : TEXT("Trial/Wardrobe/M_Ember"));
}

void ADBMonster::AnimateRevenant(float DeltaSeconds)
{
	using dblade::MonsterState;
	const bool Veil=Rules.Kind==dblade::Species::Wraith;
	const bool Walking=Rules.State==MonsterState::Engage || Rules.State==MonsterState::Return;
	Motion=FMath::FInterpTo(Motion,Walking ? 1.f : 0.f,DeltaSeconds,7.f);
	Stride+=DeltaSeconds*6.8f*Motion;
	const double Beat=sin(Stride)*Motion;
	const double Time=Clock+(Seed&255)*.04;
	const double Lift=Veil ? 12.+5.*sin(Time*2.4) : 2.*FMath::Abs(Beat);
	const double Sag=Rules.State==MonsterState::Broken ? 27. : 0.;
	double Sweep=0.,Reach=0.;
	if(Rules.State==MonsterState::Windup)
	{
		const double T=FMath::SmoothStep(0.,1.,double(Rules.Frame)/FMath::Max(1,Rules.WindupFrames()));
		Sweep=72.*T;
		Reach=FMath::SmoothStep(.68,1.,T);
	}
	else if(Rules.State==MonsterState::Strike)
	{
		Reach=1.;
		Sweep=72.-50.*FMath::SmoothStep(0.,1.,double(Rules.Frame)/FMath::Max(1,Rules.Attack().Active));
	}
	else if(Rules.State==MonsterState::Recover)
	{
		Reach=1.-FMath::SmoothStep(0.,1.,double(Rules.Frame)/FMath::Max(1,Rules.Attack().Recovery));
		Sweep=22.*Reach;
	}
	Pivot->SetRelativeLocation(FVector(17.*Reach,0,Lift-Sag-10.*Fall));
	Pivot->SetRelativeScale3D(FVector(1,1,1.-Fall*.91));
	Glint->SetRelativeLocation(FVector(62,0,184));
	Shroud[0]->SetRelativeRotation(FRotator(1.1*sin(Time*2.),0,1.4*sin(Time*1.4)));
	for(int J=0;J<2;++J)
	{
		const double S=J==0 ? 1. : -1.;
		Shroud[1+J]->SetRelativeLocationAndRotation(FVector(0,S*33.,165.),
			FRotator(4.+S*(Beat*12.+sin(Time*2.)*3.)+Sweep*(J==1 || Veil ? 1. : .34),
				S*(Rear*19.-Reach*51.),S*4.*sin(Time*1.4)));
		Shroud[3+J]->SetRelativeLocationAndRotation(FVector(0,S*16.,104.+FMath::Max(0.,S*Beat)*6.),
			FRotator(S*Beat*(Veil ? 6. : 21.),0,0));
	}
	TArray<FVector> Drape=HemRest;
	for(FVector& P:Drape)
	{
		const double Loose=FMath::Clamp((115.-P.Z)/(Veil ? 105. : 45.),0.,1.);
		P.X+=Loose*(5.*sin(3.*Time+P.Y*.09+P.Z*.05)-Motion*9.-Reach*10.);
		P.Y+=Loose*(4.*sin(2.*Time+P.X*.07)-Reach*8.);
		P.Z+=Loose*3.*cos(Time*4.+P.Y*.08);
	}
	Shroud[5]->UpdateMeshSection(0,Drape,TArray<FVector>(),TArray<FVector2D>(),TArray<FColor>(),TArray<FProcMeshTangent>());
}
