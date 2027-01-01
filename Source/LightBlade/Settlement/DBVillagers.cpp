#include "DBAssets.h"
#include "Player/DBAnimInstance.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace
{
	// Model hats, mantles and tools against the base human in centimetres.
	// Bake the reference transform out before parenting each piece to its joint.
	struct FMarketGarment
	{
		TArray<FVector> P,N;
		TArray<int32> Faces;
		TArray<FColor> Paint;
		template<typename Fn> void Panel(int W,int H,FColor Dye,Fn Point)
		{
			for(int Y=0;Y<=H;++Y) for(int X=0;X<=W;++X)
			{
				const double A=X*UE_TWO_PI/W,T=double(Y)/H;
				const int I=P.Add(Point(A,T));
				const FVector D=Point(A+.001,T)-Point(A-.001,T);
				const FVector E=Point(A,T+.001)-Point(A,T-.001);
				N.Add((D^E).GetSafeNormal());
				const double K=.86+.14*sin(23.*X+62.*Y);
				Paint.Emplace(uint8(Dye.R*K),uint8(Dye.G*K),uint8(Dye.B*K),255);
				if(X==W || Y==H) continue;
				const int J=I+W+1;
				Faces.Append({I,J,I+1,J,J+1,I+1});
			}
		}
		void Oval(FVector At,FVector Radius,FColor Dye)
		{
			Panel(14,8,Dye,[&](double A,double T){
				const double B=(T-.5)*3.138;
				return At+FVector(cos(A)*cos(B),sin(A)*cos(B),sin(B))*Radius;
			});
		}
		void Band(FVector At,double Width,double Depth,double Height,FColor Dye)
		{
			Panel(32,3,Dye,[&](double A,double T){
				return At+FVector(Width*cos(A),Depth*sin(A),Height*T);
			});
		}
		void Cord(FVector A,FVector B,FVector End,double Radius,FColor Dye)
		{
			const FVector Axis=(End-A).GetSafeNormal();
			FVector X,Y;
			Axis.FindBestAxisVectors(X,Y);
			Y=Axis^X;
			Panel(5,7,Dye,[&](double H,double T)
			{
				const double U=1.-T;
				return A*(U*U)+B*(2.*U*T)+End*(T*T)+(X*cos(H)+Y*sin(H))*(Radius*(1.-.95*T*T));
			});
		}
		void Wear(USkinnedMeshComponent* Body,FName Bone,UDBAnimInstance* Driver=nullptr,int32 FabricEnd=0,double Pin=0.,double Length=1.,
			UMaterialInterface* Woven=nullptr)
		{
			if(P.IsEmpty()) return;
			const auto& Ref=Body->GetSkinnedAsset()->GetRefSkeleton();
			const int I=Ref.FindBoneIndex(Bone);
			if(I==INDEX_NONE) return;
			FTransform Bind=Ref.GetRefBonePose()[I];
			for(int Parent=Ref.GetParentIndex(I);Parent!=INDEX_NONE;Parent=Ref.GetParentIndex(Parent))
				Bind=Bind*Ref.GetRefBonePose()[Parent];
			FResidentPanel* Fabric=nullptr;
			if(Driver && FabricEnd>0)
			{
				Fabric=&Driver->Resident.Panels.AddDefaulted_GetRef();
				Fabric->InverseBind=Bind.GetRotation().Inverse();
				Fabric->Motion.Reserve(FabricEnd);
				for(int Index=0;Index<FabricEnd;++Index)
				{
					const FVector& Q=P[Index];
					const double Depth=FMath::Clamp((Pin-Q.Z)/Length,0.,1.);
					// Store pin weight, phase lag and outward direction. Adjacent
					// panels and edging use the same field so seams stay together.
					Fabric->Motion.Emplace(Depth*(.26+.74*Depth),Depth*3.8+Q.X*.093+Q.Y*.044,FMath::Clamp((Q.Y-2.)*.15,-1.,1.));
				}
			}
			TArray<FVector2D> UV;
			TArray<FProcMeshTangent> Tangents;
			if(Woven)
			{
				UV.Reserve(P.Num());
				Tangents.Reserve(P.Num());
				for(int32 K=0;K<P.Num();++K)
				{
					const FVector& Q=P[K];
					UV.Emplace((Q.X+.56*Q.Y)/48.,(Q.Z-.33*Q.Y)/48.);
					const FVector Along=FVector::VectorPlaneProject(FVector(1.,.56,0.),N[K]).GetSafeNormal();
					Tangents.Emplace(Bind.InverseTransformVectorNoScale(Along),false);
				}
			}
			for(auto& Pos:P) Pos=Bind.InverseTransformPosition(Pos);
			for(auto& Normal:N) Normal=Bind.InverseTransformVectorNoScale(Normal);
			auto* Mesh=NewObject<UProceduralMeshComponent>(Body->GetOwner());
			Mesh->ComponentTags.Add(TEXT("Attire"));
			Mesh->SetupAttachment(Body,Bone);
			Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Mesh->SetCullDistance(4800);
			Mesh->CreateMeshSection(0,P,Faces,N,UV,Paint,Tangents,false);
			Mesh->SetMaterial(0,Woven ? Woven : DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_MeadowPaint")));
			Mesh->RegisterComponent();
			if(Fabric)
			{
				Fabric->Mesh=Mesh;
				Fabric->Rest=MoveTemp(P);
				Fabric->Normals=MoveTemp(N);
				Fabric->Surface=Fabric->Normals;
				Fabric->Deformed=Fabric->Rest;
			}
			P.Reset(); N.Reset(); Faces.Reset(); Paint.Reset();
		}
	};
}

// Cut the clerk's wool cap and baker's linen coif to the different
// hairlines of the two Close rigs. They share only the turned seam.
void DressSquareCap(USkeletalMeshComponent* Outfit,bool Clerk)
{
	auto* Wool=DBAssets::Find<UMaterialInterface>(TEXT("Trial/Wardrobe/M_TravellerWool"));
	if(!Wool) return;
	FMarketGarment Hat;
	const FColor Crown=Clerk ? FColor(18,27,38) : FColor(133,111,79);
	const FColor Binding=Clerk ? FColor(39,24,14) : FColor(168,146,113);
	const auto Cloth=[Clerk](double A,double T)
	{
		const double Side=cos(A),Front=sin(A);
		const double Eye=Clerk ? 165.7 : 151.5;
		const double Fold=.63*sin(7.*A-2.4*T)+.26*cos(12.*A+3.5*T);
		const double Gather=sin(UE_PI*T);
		const double Tuck=Clerk ? 1.92 : 1.04;
		// Shape the crown over the hair mass, keeping the loose side
		// of the cap and the rear knot of the coif behind the eyes.
		const double Round=sqrt(FMath::Max(.0001,1.-T*T));
		const double R=Round*(11.28+Gather*(Tuck+Fold));
		const double FrontEdge=3.96-(Clerk ? .82 : 2.86)*FMath::Square(1.-Front);
		return FVector(Side*R+(Clerk ? 3.8 : -.83)*T*T,
			(Clerk ? 3.7 : 2.45)+(R+Round*2.61)*Front-(Clerk ? 1.7 : 3.1)*T*T,
			Eye+(1.-T)*(FrontEdge+.62*Side)+T*15.57+.37*Fold*Gather);
	};
	Hat.Panel(44,16,Crown,Cloth);
	Hat.Panel(44,5,Binding,[&](double A,double T)
	{
		const FVector P=Cloth(A,T*.18);
		return P+FVector(cos(A),sin(A),0.)*(.22+.48*sin(UE_PI*T));
	});
	if(Clerk)
	{
		// A single brass pin holds up the folded brim.
		Hat.Oval(Cloth(.79,.11)+FVector(.48,.48,0.),{.86,.86,.91},FColor(135,84,33));
	}
	else
	{
		// The ties disappear behind the ears and fall over the nape.
		for(double S : {-1.,1.})
		{
			Hat.Cord({S*1.5,-10.5,146.},{S*5.,-14.7,143.},{S*3.1,-12.6,135.8+S},1.45,Crown);
			Hat.Cord({S*.7,-10.8,145.7},{S*4.5,-13.1,147.6},{S*8.9,-5.5,150.6},1.37,Binding);
		}
	}
	Hat.Wear(Outfit,TEXT("head"),nullptr,0,0.,1.,Wool);
}

// The Stablehand close outfit already carries a russet cap, with an
// exposed space under the brim. Fit a folded coif around the temples and
// pull it down at the nape, keeping the eyes clear throughout the nod.
void DressShepherdLayers(USkeletalMeshComponent* Outfit,UDBAnimInstance* Driver)
{
	auto* Wool=DBAssets::Find<UMaterialInterface>(TEXT("Trial/Wardrobe/M_TravellerWool"));
	if(!Wool || !Driver) return;
	FMarketGarment Cap;
	const auto Coif=[](double A,double T)
	{
		const double Side=cos(A),Front=sin(A);
		const double Fold=.44*sin(8.*A+T*4.)+.56*sin(T*12.+Side*1.9);
		const double Tuck=.83*sin(UE_PI*T);
		const double Drop=FMath::Square(1.-Front);
		return FVector((9.26+3.98*T+Tuck+.38*Fold)*Side,
			3.55+(12.8+1.66*T+Tuck+.48*Fold)*Front,
			169.97-2.64*Drop*(1.-T)+T*(5.74+1.22*Side)+.69*Side+.43*Fold);
	};
	Cap.Panel(40,9,FColor(115,88,55),Coif);
	Cap.Panel(40,3,FColor(154,130,91),[&](double A,double T)
	{
		return Coif(A,.025+.144*T)+FVector(cos(A),sin(A),0.)*(.22+.28*sin(UE_PI*T));
	});
	Cap.Wear(Outfit,TEXT("head"),nullptr,0,0.,1.,Wool);

	// The shoulder wrap overlaps the existing shirt collar. The crossed
	// wool gathers meet above the leather apron. Only the lower free edge
	// yields to the wind and the shoulder's change of direction.
	FMarketGarment Wrap;
	const auto Shawl=[](double A,double T)
	{
		const double Side=cos(A),Front=sin(A);
		const double Fall=1.-T;
		const double Shoulder=FMath::Square(Side);
		const double Fold=.69*sin(7.*A+2.4*T)+.47*sin(12.*A-3.2*T);
		const double Drape=FMath::Square(FMath::Max(0.,Front));
		const double Edge=1.18*sin(UE_PI*T);
		return FVector((13.2+11.2*Fall+Fold+Edge)*Side,
			2.35+(15.6+2.7*Fall+Edge+.77*Fold)*Front,
			154.7-3.1*Front-Fall*(17.7-4.*Shoulder+4.7*Drape)+1.8*Side+.58*Fold);
	};
	Wrap.Panel(44,10,FColor(67,60,39),Shawl);
	Wrap.Panel(44,2,FColor(116,88,47),[&](double A,double T)
	{
		return Shawl(A,.075*T)+FVector(.17*cos(A),.17*sin(A),-.1);
	});
	Wrap.Panel(44,7,FColor(79,74,50),[&](double A,double T)
	{
		const double Cross=.63+.13*cos(A)+.08*sin(2.*A);
		const FVector P=Shawl(A,Cross+(.99-Cross)*T);
		return P+FVector(cos(A),sin(A),.22)*(.38+1.37*sin(UE_PI*T));
	});
	Wrap.Wear(Outfit,TEXT("spine_03"),Driver,Wrap.P.Num(),145.,24.);
}

void AnimateResidentFabric(FResidentMotion& Motion,float DeltaSeconds,float Range)
{
	if(Range>2850.f || Motion.Panels.IsEmpty()) return;
	Motion.ClothLook=FMath::FInterpTo(Motion.ClothLook,Motion.Look,DeltaSeconds,3.2f);
	Motion.ClothTime+=DeltaSeconds;
	const float Interval=Range<1150.f?1.f/30.f:1.f/14.f;
	if(Motion.ClothTime<Interval) return;
	Motion.ClothTime=FMath::Fmod(Motion.ClothTime,Interval);
	const double T=Motion.Time;
	const double Gust=.78+.28*sin(T*.96)+.14*sin(T*1.76+.65);
	const double Swing=sin(T*1.73)+.41*sin(T*2.57+.68);
	const double Lag=FMath::Clamp((Motion.Look-Motion.ClothLook)*.16f,-5.f,5.f);
	const double WeightLag=Motion.Weight;
	const bool Leather=Motion.Trade==0;
	const double Drift=(Leather?2.35:4.3)*Swing-2.8*WeightLag;
	const double Lift=Motion.Work*(Leather?4.5:1.7);
	const double ShoulderTurn=FMath::Clamp((Motion.Look-Motion.ShoulderLook)*.13f,-3.f,3.f);
	for(auto& Sheet:Motion.Panels)
	{
		auto* Mesh=Sheet.Mesh.Get();
		if(!Mesh) continue;
		const bool Cape=Mesh->GetAttachSocketName()==TEXT("spine_03");
		const double ShoulderLift=Cape?ShoulderTurn:0.;
		for(int I=0;I<Sheet.Motion.Num();++I)
		{
			const FVector& M=Sheet.Motion[I];
			if(M.X==0.) continue;
			const double Phase=3.43*T-M.Y;
			const double Wave=sin(Phase)+(Leather?.10:.32)*sin(6.8*T-2.43*M.Y);
			const double Billow=Gust*(3.1+(Leather?1.32:2.25)*Wave)+Lift;
			const double Flutter=Cape?FMath::Max(-Billow,ShoulderLift*sin(M.Y-2.*M.X)):0.;
			const FVector Delta(Drift+1.82*Wave+Lag*M.Z,M.Z*(Billow+Flutter),.39*Billow+1.33*Wave+Flutter);
			Sheet.Deformed[I]=Sheet.Rest[I]+Sheet.InverseBind.RotateVector(Delta*M.X);
			const FVector Ripple(.24*cos(Phase),.062*Wave,.046*Billow);
			Sheet.Surface[I]=(Sheet.Normals[I]+Sheet.InverseBind.RotateVector(Ripple*M.X)).GetSafeNormal();
		}
		Mesh->UpdateMeshSection(0,Sheet.Deformed,Sheet.Surface,TArray<FVector2D>(),TArray<FColor>(),TArray<FProcMeshTangent>());
	}
}

// Working aprons and embroidered sashes stay pinned at the waist. The bottom
// corners trail behind each other as the breeze passes across the fabric.
void DressWorkingCloth(USkinnedMeshComponent* Costume,UDBAnimInstance* Anim,int Role)
{
	const bool Smith=Role==0,Mage=Role==9;
	if(Smith)
	{
		// The smith GLB paints skin, soot, irises and greying hair directly
		// into COLOR_0. Keep the atlas fallback for imports without vertex paint.
		const auto* Asset=Costume->GetSkinnedAsset();
		if(Asset)
		{
			const bool Painted=Asset->GetHasVertexColors();
			const auto& Slots=Asset->GetMaterials();
			for(int I=0;I<Slots.Num();++I)
			{
				const FName Part=Slots[I].MaterialSlotName;
				// Hammer and buckle have UVs. The skin uses untextured vertex
				// color, with .48 roughness here against .47 in the source.
				if(!Painted && Part!=TEXT("lb_steel")) continue;
				const TCHAR* Path=Part==TEXT("lb_steel")?TEXT("Trial/Wardrobe/M_Dawn_steel2"):
					Part==TEXT("lb_face")?TEXT("Trial/M_Painted_egg"):
					Part==TEXT("lb_strand")?TEXT("Trial/M_Painted_hair"):
					Part==TEXT("lb_eye")?TEXT("Trial/M_Painted_wet"):nullptr;
				if(!Path) continue;
				auto* Surface=DBAssets::Find<UMaterialInterface>(Path);
				if(!Surface && Part==TEXT("lb_face"))
					Surface=DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_Painted_hide"));
				if(Surface) Costume->SetMaterial(I,Surface);
			}
		}
	}
	const FColor Dye=Smith?FColor(72,33,16):Mage?FColor(19,35,86):FColor(86,32,18);
	const FColor Trim=Smith?FColor(130,75,33):FColor(182,124,44);
	const double Pin=Smith?104.:94.,Length=Smith?55.:Mage?54.:46.;
	FMarketGarment G;
	const auto Tail=[&](double A,double T)
	{
		const double U=.5-A/UE_TWO_PI,D=1.-T;
		const double X=Smith?U*(35.+7.*D):U*13.+11.+5.*D;
		const double Y=(Smith?20.:19.)+D*(Smith?9.:13.)+D*sin(19.*U+3.*D)*1.34-U*U*(Smith?24.:12.);
		return FVector(X,Y,Pin-D*(Length-12.*U*U)+D*1.2*sin(11.*U));
	};
	G.Panel(25,16,Dye,Tail);
	G.Panel(25,2,Trim,[&](double A,double T){return Tail(A,.04*T)+FVector(0,.16,0);});
	G.Panel(25,2,Trim,[&](double A,double T){return Tail(A,.08+.017*T)+FVector(0,.16,0);});
	if(Smith)
	{
		// The binding shares the apron deformation, even at the corners.
		for(double Side:{0.,.961})
			G.Panel(2,16,Trim,[&](double A,double T){return Tail(UE_TWO_PI*Side+.039*A,T)+FVector(0,.17,0);});
		// Dark leather patch pocket with a turned lip and copper rivets.
		auto Pocket=[&](double A,double T)
		{
			const double X=A/UE_TWO_PI-.5;
			return Tail((.53+.41*X)*UE_TWO_PI,.57+.28*T+.13*X*X*(1.-T))
				+FVector(0,.52+.86*sin(PI*T)*(1.-4.*X*X),0);
		};
		G.Panel(14,8,FColor(46,24,15),Pocket);
		G.Panel(14,2,Trim,[&](double A,double T){return Pocket(A,.91+.09*T)+FVector(0,.24,0);});
		for(double U:{.06,.94}) G.Oval(Pocket(U*UE_TWO_PI,.94)+FVector(0,.35,0),{.47,.29,.47},FColor(151,91,42));
	}
	G.Wear(Costume,TEXT("pelvis"),Anim,G.P.Num(),Pin,Length);
}

// Fine locks break up the larger hair clumps. The comb, eardrops and strands
// share one painted section, including the two pinpoint highlights on the eyes.
void DressCastHair(UPoseableMeshComponent* Body,const FString& Style)
{
	const bool Tide=Style==TEXT("Tide"),Rowan=Style==TEXT("Rowan");
	const FColor Dark=Tide?FColor(12,31,70):Rowan?FColor(42,14,6):FColor(94,100,121);
	const FColor Pale=Tide?FColor(43,93,156):Rowan?FColor(103,42,16):FColor(188,190,213);
	const FColor JewelryGold(193,115,45),Gem=Tide?FColor(33,172,208):Rowan?FColor(129,60,14):FColor(76,42,142);
	FMarketGarment G;
	for(double S:{-1.,1.})
	{
		for(int K=0;K<13;++K)
		{
			const double T=K/12.,X=S*(.8+7.*T),D=sin(12.7*T+S);
			const FColor Tint=K%3==0?Pale:Dark;
			G.Cord({X*.46,-2.+D,167.7-.85*T},{X*1.71,-18.+T*4.6,165.3-3.2*T+D},
				{X*.57,-12.2+1.2*T,144.7+3.6*T+D},.16+.054*D,Tint);
			if(K%2==0)
				G.Cord({X*.51,6.8,165.4},{X+.5*S,16.9-3.5*T,160.9+D},
					{S*(2.6+4.1*T),10.8-2.7*T,152.7+1.45*D},.115,Tint);
		}
		for(int K=0;K<7;++K)
		{
			const double T=K/6.;
			G.Cord({S*(7.1+T),5.+3.*T,157.},{S*(11.4-1.9*T),6.8+T,149.8},
				{S*(7.6+T),10.7+1.4*T,136.5+6.5*sin(9.7*T)+(Tide?4.:0.)},.17,K%2?Dark:Pale);
		}
		// A pair of swept metal leaves meets above the gathered hair.
		for(int K=0;K<3;++K)
		{
			G.Cord({0,-13.4,146.8},{S*4.,-14.7,145.3+K*1.8},
				{S*(7.7-K),-10.9,148.7+K*2.4},.49,JewelryGold);
		}
		G.Oval({S*7.53,6.4,147.3},{.54,.58,.58},JewelryGold);
		G.Cord({S*7.53,6.4,147.3},{S*7.75,6.5,146.},{S*7.93,6.7,144.9},.15,JewelryGold);
		G.Oval({S*7.93,6.7,144.7},{.48,.48,.88},Gem);
		G.Oval({S*3.57,8.96,150.69},{.15,.17,.15},FColor(218,214,206));
	}
	G.Oval({0,-13.38,146.85},{1.82,.71,1.75},JewelryGold);
	G.Oval({0,-14.,146.85},{1.31,.49,1.36},Gem);
	G.Oval({-.38,-14.4,147.29},{.31,.18,.31},Pale);
	G.Wear(Body,TEXT("head"));
}

void DressMarketResident(USkeletalMeshComponent* Body,int Role,int Variant)
{
	auto* Driver=Cast<UDBAnimInstance>(Body->GetAnimInstance());
	const FColor Wool[]={FColor(72,15,9),FColor(24,50,38),FColor(23,35,59),
		FColor(102,53,15),FColor(69,29,41),FColor(68,55,38)};
	const FColor Dye=Wool[Variant%6],Brass(167,98,31),Hide(42,19,9),Linen(159,133,91),Steel(64,73,82);
	const bool Guard=Role==3, Apron=Role==2 || Role==5, Cap=Role==1 || Role==4 || Guard;
	const auto& Slots=Body->GetSkeletalMeshAsset()->GetMaterials();
	for(int I=0;I<Slots.Num();++I)
	{
		const FString Part=Slots[I].MaterialSlotName.ToString();
		FString Style;
		if(Part.StartsWith(TEXT("hair_")))
		{
			if(Cap) Body->ShowMaterialSection(I,I,false,0);
			// Retain the cutout hair card materials. Opaque dyes turn the fine
			// ends into visible rectangles, particularly against a dark sky.
		}
		if(Part==TEXT("jerkin")) Style=Guard ? TEXT("Dawn_steel2") : Apron ? TEXT("Dawn_tan") : TEXT("Dawn_brown");
		if(Part==TEXT("shirt")) Style=Variant%3 ? TEXT("Dawn_white") : TEXT("Tide_navy");
		if(Part==TEXT("skirt")) Style=Apron ? TEXT("Dawn_brown") : TEXT("Dawn_dark");
		if(!Style.IsEmpty()) Body->SetMaterial(I,DBAssets::Find<UMaterialInterface>(TEXT("Trial/Wardrobe/M_")+Style));
	}
	FMarketGarment G;
	const FColor Locks=Role==6?FColor(70,59,45):Variant%3?FColor(19,11,7):FColor(41,21,10);
	// The base eye spheres are 13.8 mm in radius. Inset the iris centre
	// slightly towards the nose, with a dark limbal ring and small catchlight.
	const FColor Iris=Variant%3==0?FColor(39,55,47):Variant%3==1?FColor(57,29,14):FColor(32,48,62);
	for(double S:{-1.,1.})
	{
		const double X=S*2.89;
		G.Oval({X,14.25,165.83},{.61,.21,.61},FColor(9,8,7));
		G.Oval({X,14.31,165.83},{.52,.18,.52},Iris);
		G.Oval({X,14.42,165.83},{.25,.11,.26},FColor(3,3,3));
		G.Oval({X-.13,14.52,166.02},{.085,.055,.083},FColor(189,194,202));
		G.Cord({S*1.35,14.16,167.85},{S*3.3,14.63,168.68},{S*5.37,12.73,167.85},.36,Locks);
		G.Cord({S*1.77,14.04,165.75},{S*2.92,14.68,166.82},{S*4.18,13.96,165.98},.105,Locks);
	}
	if(Cap)
	{
		// Leave a tapered fringe of hair at the temple, ear and nape.
		for(int I=0;I<26;++I)
		{
			const double A=2.83+I*.149;
			const FVector Top(8.6*cos(A),4.5+10.*sin(A),170.);
			const FVector Tip(7.9*cos(A+.1),4.+9.4*sin(A+.1),159.+3.*sin(A)+1.25*cos(6.1*A));
			G.Cord(Top,Top+FVector(1.3*cos(A),1.74*sin(A),-7),Tip,1.05,Locks);
		}
		G.Panel(44,14,Guard ? Steel : Dye,[&](double A,double T){
			const double R=sqrt(FMath::Max(.0001,1.-.9999*T*T))*(1.+(Guard ? 0. : (.28+.046*cos(A*9.+T*2.))*sin(T*PI)));
			return FVector(R*10.7*cos(A)+(Guard ? 0 : 4)*T,4.5+R*12.2*sin(A),169.+(Guard?11.4:9.8)*T);
		});
		G.Band({0,4.5,168.9},11,12.6,2.7,Guard ? Steel : Hide);
		G.Band({0,4.5,169.},11.1,12.7,.42,Brass);
		for(int K=-3;K<=3;++K) G.Oval({10.9*sin(K*.43),4.5+12.7*cos(K*.43),170.6},{.42,.41,.42},Brass);
		if(Guard)
		{
			// Raised central ridge and flared nape guard on the watch helmet.
			G.Panel(6,22,Steel,[&](double A,double T){
				const double H=PI*T;
				return FVector(1.13*cos(A),4.5+(12.3+.68*sin(A))*cos(H),169.+(11.5+.82*sin(A))*sin(H));
			});
			G.Panel(32,6,Steel,[&](double A,double T){
				const double H=PI+A*.5;
				return FVector((12.1-T)*cos(H),4.5+(14.-T)*sin(H),163.+7.*T+3.*cos(2.*H)*(1.-T));
			});
			G.Band({0,4.5,171.6},10.71,12.27,.41,Hide);
		}
		if(Role==4) G.Oval({0,4.5,170.},{17.,18.,.82},Hide);
	}
	if(Role==4 || Role==6 || Guard)
	{
		const FColor Hair=Role==6 ? FColor(83,72,62) : FColor(25,13,8);
		G.Panel(38,10,Hair,[&](double A,double T){
			const double U=A*.5,R=.35+.65*T;
			return FVector(8.2*cos(U)*R,5.+sin(U)*(10.+.45*sin(U*21.)),(Role==6 ? 142. : 150.)+
				(Role==6 ? 20. : 12.)*T+2.*cos(U*2.)+sin(19.*U)*.65);
		});
		for(int I=0;I<20;++I)
		{
			const double U=(I+.5)*PI/20.;
			const double Z=(Role==6?142.:150.)+2.*cos(2.*U)+1.56*sin(17.*U);
			G.Cord({8.1*cos(U),5.+9.94*sin(U),161.},{7.7*cos(U),5.+11.8*sin(U),Z+4.},
				{3.35*cos(U),5.+9.76*sin(U),Z-1.36},.73,I%4?Locks:Hair);
		}
		for(double S:{-1.,1.}) G.Cord({S*.4,15.7,161.},{S*3.2,16.7,161.7},{5.4*S,14.4,158.},.97,Hair);
	}
	G.Wear(Body,TEXT("head"));
	// Layered travelling cape with a bound edge and a brass fastening.
	const auto Mantle=[Guard](double A,double T){
		const double R=1.-T,L=(sin(A*13.+T*1.5)+.54*cos(7.*A+T*4.))*R;
		const double CapeBack=FMath::Max(0.,-sin(A));
		const double Shoulder=FMath::Square(cos(A))*sin(PI*.75*R);
		return FVector((10.+16.*R+L+4.9*Shoulder)*cos(A),3.+(11.+9.*R+L+CapeBack*4.*R+4.1*Shoulder)*sin(A),
			153.-R*(20.-6.*sin(A)+CapeBack*(Guard?28.:16.))+2.*cos(A+T)+1.3*sin(T*13.)+.72*L);
	};
	G.Panel(56,13,Dye,Mantle);
	G.Panel(56,2,Guard?Brass:Apron?Linen:Hide,[&](double A,double T){
		return Mantle(A,T*.058)+FVector(.17*cos(A),.17*sin(A),-.15);
	});
	G.Panel(56,2,Guard?Hide:Brass,[&](double A,double T){
		return Mantle(A,.087+.019*T)+FVector(.26*cos(A),.26*sin(A),-.09);
	});
	// Two rolled folds of wool resting over the upper cape.
	for(int K=0;K<2;++K)
		G.Panel(42,6,K?Dye:Hide,[&](double A,double T){
			const double H=PI*T,R=14.9-K*2.6+1.75*sin(H)+.48*sin(A*5.+T);
			return FVector(R*cos(A),3.+(R+1.9)*sin(A),146.+K*3.7+5.1*T-2.1*sin(A)+.93*cos(A*2.+K));
		});
	const int CapeEnd=G.P.Num();
	G.Band({0,3,151},11.3,12.4,2.6,Apron ? Linen : Hide);
	G.Oval({6,19,143},{2.4,1.2,2.4},Brass);
	G.Oval({6,20,143},{1.25,.6,1.25},Dye);
	for(int K=0;K<4;++K) G.Oval({0,17.4,132.-5.*K},{.8,.74,.8},Brass);
	G.Wear(Body,TEXT("spine_03"),Driver,CapeEnd,151.,28.);
	if(Apron || Role==6)
	{
		G.Panel(48,16,Dye,[&](double A,double T){
			const double R=1.-T,L=R*(sin(17*A)+1.2*sin(11*A));
			return FVector((20.+14.*R+L)*cos(A),3.+(15.+11.*R+L)*sin(A),104.-R*81.+L);
		});
		G.Panel(26,14,Linen,[&](double A,double T){
			const double U=A*.31+.6,R=1.-T;
			return FVector((21.+13.*R)*cos(U),4.+(16.+12.*R)*sin(U)+.68*sin(A*6.),105.-R*61.+cos(A));
		});
	}
	const int SkirtEnd=G.P.Num();
	G.Band({0,3,103},20.8,17.4,5.,Hide);
	G.Oval({0,20.4,105.3},{3.3,1.,2.4},Brass);
	G.Oval({0,21.,105.3},{2.3,.8,1.45},Hide);
	G.Oval({-16.,14.,99.},{6.,3.9,7.6},Hide);
	G.Oval({-16.,17.,101.},{5.9,1.3,3.1},Dye);
	G.Oval({-16.,18.4,100.},{.81,.54,.81},Brass);
	if(Role==5 || Role==7)
		for(int K=0;K<3;++K)
		{
			const double X=6.+K*4.,Y=21.-K*1.46;
			G.Oval({X,Y,98.},{2.3,2.3,3.8},K==0 ? FColor(9,77,99) : K==1 ? FColor(94,24,56) : FColor(59,97,36));
			G.Band({X,Y,101.},1.3,1.3,2.2,Brass);
		}
	G.Wear(Body,TEXT("pelvis"),Driver,SkirtEnd,101.,66.);
}
