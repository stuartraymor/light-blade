#include "Creatures/DBMonster.h"
#include "DBAssets.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace
{
	// Model in the hero's reference frame (centimetres, +Y forward). A separate
	// bone attachment for each assembly keeps the crown, gorget and belt aligned.
	struct FThornSurface
	{
		TArray<FVector> P,N;
		TArray<FVector2D> UV;
		TArray<int32> Tri;

		template<class Sample> void Grid(int32 Width,int32 Height,Sample Point)
		{
			const int32 Base=P.Num();
			for(int32 Row=0;Row<=Height;++Row) for(int32 Col=0;Col<=Width;++Col)
			{
				const double U=double(Col)/Width,V=double(Row)/Height;
				const FVector Here=Point(U,V);
				const FVector A=Point(FMath::Min(U+.001,1.),V)-Point(FMath::Max(U-.001,0.),V);
				const FVector B=Point(U,FMath::Min(V+.001,1.))-Point(U,FMath::Max(V-.001,0.));
				P.Add(Here);
				N.Add(FVector::CrossProduct(A,B).GetSafeNormal());
				UV.Add(FVector2D(U,V));
				if(Col==Width || Row==Height) continue;
				const int32 I=Base+Row*(Width+1)+Col,J=I+Width+1;
				Tri.Append({I,J,I+1,I+1,J,J+1});
			}
		}

		void Thorn(FVector Start,FVector Bend,FVector Tip,double Radius)
		{
			const FVector Axis=(Tip-Start).GetSafeNormal();
			const FVector SeedAxis=FMath::Abs(Axis.Y)<.85 ? FVector::RightVector : FVector::ForwardVector;
			const FVector L=FVector::CrossProduct(SeedAxis,Axis).GetSafeNormal();
			const FVector R=FVector::CrossProduct(Axis,L);
			Grid(7,6,[&](double U,double V)
			{
				const FVector Centre=Start*((1.-V)*(1.-V))+Bend*(2.*V*(1.-V))+Tip*(V*V);
				const double Angle=2.*PI*U;
				return Centre+(L*FMath::Cos(Angle)+R*FMath::Sin(Angle))*(Radius*(1.-V*.995));
			});
		}

		void Gem(FVector Centre,FVector Scale)
		{
			Grid(8,4,[&](double U,double V)
			{
				const double Angle=2.*PI*U;
				const double R=1.-.998*FMath::Abs(2.*V-1.);
				return Centre+Scale*FVector(R*FMath::Cos(Angle),R*FMath::Sin(Angle),2.*V-1.);
			});
		}

		void Band(FVector Centre,double XRadius,double YRadius,double Height,double Flare=0.)
		{
			Grid(32,2,[&](double U,double V)
			{
				const double A=2.*PI*U;
				return Centre+FVector((XRadius+Flare*V)*FMath::Cos(A),(YRadius+Flare*V)*FMath::Sin(A),Height*V);
			});
		}
	};
}

void ADBMonster::DressSorcerer(USkeletalMeshComponent* Human)
{
	if (!Human || !Human->GetSkeletalMeshAsset()) return;
	const USkeletalMesh* Mesh=Human->GetSkeletalMeshAsset();
	const FReferenceSkeleton& Skeleton=Mesh->GetRefSkeleton();
	auto Wardrobe=[](const TCHAR* Part)
	{
		return DBAssets::Find<UMaterialInterface>(FString(TEXT("Trial/Wardrobe/M_"))+Part);
	};
	auto* Black=Wardrobe(TEXT("Dawn_dark"));
	auto* Indigo=Wardrobe(TEXT("Tide_white"));
	auto* Steel=Wardrobe(TEXT("Dawn_steel2"));
	auto* Bronze=Wardrobe(TEXT("Dawn_gold"));
	auto* Amethyst=Wardrobe(TEXT("Blight"));
	if(!Amethyst) Amethyst=Wardrobe(TEXT("Star"));
	if(!Black || !Steel || !Indigo || !Bronze) return;
	for(int32 Slot=0;Slot<Mesh->GetMaterials().Num();++Slot)
	{
		const FString Part=Mesh->GetMaterials()[Slot].MaterialSlotName.ToString().ToLower();
		if(Part.Contains(TEXT("hair_"))) Human->ShowMaterialSection(Slot,Slot,false,0);
		else if(Part.Contains(TEXT("bracers")) || Part.Contains(TEXT("belt"))) Human->SetMaterial(Slot,Steel);
		else if(Part.Contains(TEXT("shirt")) || Part.Contains(TEXT("skirt"))) Human->SetMaterial(Slot,Indigo);
		else if(Part.Contains(TEXT("jerkin")) || Part.Contains(TEXT("trousers")) || Part.Contains(TEXT("boots"))) Human->SetMaterial(Slot,Black);
	}

	FThornSurface Hide,Velvet,Mail,Trim,Runes;
	auto Attach=[&](FName Socket)
	{
		const int32 Index=Skeleton.FindBoneIndex(Socket);
		if(Index==INDEX_NONE) return;
		FTransform Bind=Skeleton.GetRefBonePose()[Index];
		for(int32 Parent=Skeleton.GetParentIndex(Index);Parent!=INDEX_NONE;Parent=Skeleton.GetParentIndex(Parent))
			Bind=Bind*Skeleton.GetRefBonePose()[Parent];
		auto* Piece=NewObject<UProceduralMeshComponent>(this);
		Piece->SetupAttachment(Human,Socket);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCullDistance(8500);
		int32 Section=0;
		auto Emit=[&](FThornSurface& S,UMaterialInterface* Finish)
		{
			if(S.P.IsEmpty()) return;
			for(FVector& Point:S.P) Point=Bind.InverseTransformPosition(Point);
			for(FVector& Normal:S.N) Normal=Bind.InverseTransformVectorNoScale(Normal);
			Piece->CreateMeshSection(Section,S.P,S.Tri,S.N,S.UV,TArray<FColor>(),TArray<FProcMeshTangent>(),false);
			Piece->SetMaterial(Section++,Finish);
			S=FThornSurface();
		};
		Emit(Hide,Black); Emit(Velvet,Indigo); Emit(Mail,Steel); Emit(Trim,Bronze); Emit(Runes,Amethyst);
		Piece->RegisterComponent();
	};

	// Blackened coronet, fluted points and swept-back brow tines.
	Hide.Grid(40,12,[](double U,double V)
	{
		const double A=2.*PI*U;
		const double R=FMath::Cos(1.566*V);
		return FVector(8.25*R*FMath::Cos(A),5.3+11.*R*FMath::Sin(A),169.3+8.5*FMath::Sin(1.566*V));
	});
	Mail.Band(FVector(0,5.6,169.6),8.75,11.3,4.8,.8);
	Trim.Band(FVector(0,5.6,169.65),8.91,11.47,.47);
	Trim.Band(FVector(0,5.6,173.65),9.52,12.06,.45);
	for(int32 I=0;I<12;++I)
	{
		const double A=I*PI/6.;
		const FVector Out(FMath::Sin(A),FMath::Cos(A),0);
		const FVector P=FVector(0,5.6,172.)+Out*FVector(9.,11.6,0.);
		const double H=I%3==0 ? 14. : 7.;
		Mail.Thorn(P,P+Out*4.+FVector(0,-1,H*.4),P+Out*2.7+FVector(0,-4,H),2.);
		if(I%3==0) Runes.Gem(P+Out*2.,FVector(.85,.85,1.8));
	}
	Trim.Gem(FVector(0,17.25,171),FVector(2.1,1.1,4.5));
	Runes.Gem(FVector(0,18.35,171),FVector(1.,.5,2.4));
	for(int Side:{-1,1})
	{
		// Split crown with a pale metal inner edge and a darker swept silhouette.
		Mail.Thorn(FVector(4*Side,15.,171.),FVector(7*Side,15.,184.),FVector(8*Side,10.,196.),2.3);
		Trim.Thorn(FVector(4*Side,17.,171.),FVector(7*Side,17.,184.),FVector(8*Side,10.,196.),.76);
		Trim.Thorn(FVector(1*Side,17.,166.),FVector(7*Side,17.2,171.),FVector(10*Side,7.,174.),.71);
		Hide.Thorn(FVector(7.3*Side,6.,172),FVector(12.8*Side,4,181),FVector(10.3*Side,0,190),2.85);
		Mail.Thorn(FVector(7.5*Side,7.,172),FVector(13.*Side,6,178),FVector(15*Side,4,183),1.9);
		Hide.Thorn(FVector(.65*Side,16.4,166.8),FVector(3.2*Side,16.6,168.7),FVector(6*Side,14.3,168.4),.78);
		Runes.Gem(FVector(3.05*Side,15.26,165.85),FVector(1.08,.63,.52));
		Hide.Thorn(FVector(.7*Side,16.75,160.),FVector(4*Side,17,159.7),FVector(5.4*Side,14.7,154.6),1.28);
		for(int32 I=0;I<9;++I)
		{
			const double F=I/8.;
			Hide.Thorn(FVector((.25+6*F)*Side,15.-4*F,156.4+6*F),
				FVector((1.+6*F)*Side,18.-2.6*F,154.),FVector((.3+4.3*F)*Side,15.+F,143.8+9*F+I%3),1.55);
			Hide.Thorn(FVector(6.7*Side,6-1.1*I,170),FVector(9.1*Side,2.-I,159),FVector(10.6*Side,-7.-I,147.+I%4),2.25);
		}
	}
	Attach(TEXT("head"));

	// Layered pauldrons, raised collar and overlapping breastplates.
	Hide.Band(FVector(0,1.,144.),11.8,9.,10.,4.);
	for(int32 Layer=0;Layer<4;++Layer)
	{
		const double H=115.+Layer*7.75;
		auto Plates=[&](double U,double V)
		{
			const double A=(2.*U-1.)*1.39;
			return FVector((17.8+Layer*.85+V*1.7)*FMath::Sin(A),2.+(15.2+2.4*V)*FMath::Cos(A),
				H+8.7*V-7.*FMath::Pow(1.-FMath::Abs(U*2.-1.),3.));
		};
		Mail.Grid(22,3,Plates);
		Trim.Grid(22,1,[&](double U,double V){return Plates(U,.07*V)+FVector(0,.23,0);});
	}
	for(int Side:{-1,1})
	{
		for(int Layer=0;Layer<3;++Layer)
		{
			auto Shoulder=[&](double U,double V)
			{
				const double A=(U-.5)*3.9;
				const double R=1.-.89*V;
				return FVector((20.+2.*Layer+(13.-Layer)*R*FMath::Cos(A))*Side,1.+15.*R*FMath::Sin(A),144.-6.*Layer+8.*V+2.*FMath::Cos(A));
			};
			Mail.Grid(22,5,Shoulder);
			Trim.Grid(22,1,[&](double U,double V){return Shoulder(U,.09*V)+FVector(.26*Side,0,0);});
		}
		for(int K=0;K<5;++K)
		{
			const double Y=K*5.-10.;
			Hide.Thorn(FVector(25*Side,Y,148.),FVector(33*Side,Y,150.),FVector((35.+K%2*4.)*Side,Y-3.,158.+K%3*3.),3.6);
		}
		Trim.Gem(FVector(18*Side,15.,141.),FVector(4,2,5));
		Runes.Gem(FVector(18*Side,17.,141.),FVector(1.4,1.,2.5));
		// Deep embroidered stole over the breastplate, continued onto the skirt.
		auto Stole=[&](double U,double V)
		{
			return FVector(Side*(16.8+6.*(U-.5)-7.*V),17.+2.6*FMath::Sin(PI*V)+.6*FMath::Cos(U*2.*PI),142.-42.*V);
		};
		Velvet.Grid(9,14,Stole);
		Trim.Grid(2,14,[&](double U,double V){return Stole(U*.09,V)+FVector(0,.27,0);});
		for(int K=0;K<6;++K)
			Trim.Gem(Stole(.53,.12+.145*K)+FVector(0,.75,0),FVector(.96,.7,2.1));
		for(int K=0;K<12;++K)
		{
			const double A=K*.24-1.45;
			const FVector Root(Side*(14.+3.*FMath::Sin(A)),13.*FMath::Cos(A),145.);
			Hide.Thorn(Root,Root+FVector(Side*3.,-2.,9.),Root+FVector(Side*5.,-6.,11.+K%3*2),2.37);
		}
	}
	Mail.Gem(FVector(0,20,131),FVector(4,2.2,6));
	Runes.Gem(FVector(0,22,131),FVector(2,1.4,4));
	Attach(TEXT("spine_03"));

	// Open-front pleated skirt with contrasting inner panels and a ragged train.
	auto Skirt=[](double U,double V)
	{
		const double A=.15+U*(2.*PI-.30);
		const double Pleat=(1.3+V*2.8)*FMath::Cos(A*16.);
		return FVector((19.7+V*21.+Pleat)*FMath::Sin(A),1.+(17.3+V*14.+Pleat)*FMath::Cos(A)-V*9.,
			105.-V*(96.+3.*FMath::Sin(A*13.)));
	};
	Velvet.Grid(96,8,Skirt);
	Trim.Grid(96,1,[&](double U,double V){return Skirt(U,.951+V*.012)-FVector(0,0,.35);});
	Hide.Grid(74,10,[](double U,double V)
	{
		const double A=(U-.5)*3.61;
		const double R=2.4*FMath::Cos(A*13.);
		return FVector((25.+V*31.+R)*FMath::Sin(A),-3.-(14.+V*27.+R)*FMath::Cos(A)-V*24.,
			148.-V*(139.+5.*FMath::Sin(18.*A)-13.*FMath::Abs(U-.5)));
	});
	Hide.Band(FVector(0,1.,99.),21.8,19.,10.);
	Trim.Band(FVector(0,1.,107.),22.,19.5,1.);
	Mail.Gem(FVector(0,21,104),FVector(7,3,9));
	Trim.Gem(FVector(0,23,104),FVector(4,2,6));
	Runes.Gem(FVector(0,25,104),FVector(2,1,3));
	Attach(TEXT("pelvis"));

	const FVector Focus(54,34,107);
	Runes.Gem(Focus,FVector(4.,4.,7.));
	for(int32 I=0;I<5;++I)
	{
		const double A=I*2.*PI/5.;
		const FVector Out(FMath::Sin(A),FMath::Cos(A),0);
		Mail.Thorn(Focus-FVector(0,0,7),Focus+Out*11.,Focus+Out*4.+FVector(0,0,6.5),1.45);
	}
	Attach(TEXT("hand_l"));
}
