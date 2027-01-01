#include "Creatures/DBMonster.h"

#include "DBAssets.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

namespace
{
	// Centimetres in the hero's reference pose. +Y points out of the visor.
	enum EPlateFinish { Iron, Edge, Mail, Blight, Velvet, KnightBrow, FinishCount };
	struct FPlateBatch
	{
		TArray<FVector> P,N;
		TArray<FVector2D> UV;
		TArray<FProcMeshTangent> Tangents;
		TArray<int32> T;
		void Vertex(FVector Point,FVector Normal,FVector AlongU,FVector2D Tex,bool Flip)
		{
			P.Add(Point);
			N.Add(Normal);
			UV.Add(Tex);
			Tangents.Emplace((AlongU-Normal*(Normal|AlongU)).GetSafeNormal(),Flip);
		}
		void Face(FVector A,FVector B,FVector C,FVector D,FVector Out)
		{
			FVector Normal=FVector::CrossProduct(B-A,D-A).GetSafeNormal();
			if ((Normal|Out)<0) { Swap(B,D); Normal=-Normal; }
			if (Normal.IsNearlyZero()) return;
			const int I=P.Num();
			const FVector AlongU=(B-A).GetSafeNormal();
			const double W=(B-A).Size()*.025,H=(D-A).Size()*.025;
			Vertex(A,Normal,AlongU,FVector2D(0,0),false);
			Vertex(B,Normal,AlongU,FVector2D(W,0),false);
			if (C.Equals(B) || C.Equals(D))
			{
				Vertex(D,Normal,AlongU,FVector2D(0,H),false);
				T.Append({I,I+2,I+1});
				return;
			}
			Vertex(C,Normal,AlongU,FVector2D(W,H),false);
			Vertex(D,Normal,AlongU,FVector2D(0,H),false);
			T.Append({I,I+2,I+1,I,I+3,I+2});
		}
	};

	struct FArmour
	{
		FPlateBatch Batch[FinishCount];
		// A closed tapered elliptical shell around a bone. The scallops are
		// cut into the lower rim and the flutes rise toward the central ridge.
		void Shell(int Material,FVector A,FVector B,double X,double Y,double Tip,
			double Flute=0.,double Scallop=0.,int Count=16)
		{
			const FVector Axis=(B-A).GetSafeNormal();
			if (Axis.IsNearlyZero()) return;
			const FVector Guide=FMath::Abs(Axis.Y)>.94 ? FVector::UpVector : FVector::RightVector;
			const FVector Side=FVector::CrossProduct(Guide,Axis).GetSafeNormal();
			const FVector Front=FVector::CrossProduct(Axis,Side);
			// Bevel only the substantial plates. Preserve the crisp hexagonal
			// ribs of the trim, visor slits and luminous fractures.
			const double Length=(B-A).Size();
			const bool Rolled=Material==Iron && Count>=12 && Length>=4. && FMath::Min(X,Y)>=5.;
			const int Segments=Rolled && X>=10. && Flute>0. ? Count*2 : Count;
			const int Rows=Rolled?4:1;
			const double Roll=FMath::Min(.56,Length*.079);
			const double Inset=Roll/Length;
			const double Height[]={0.,Inset,.5,1.-Inset,1.};
			const double Radius=FMath::Min(X,Y);
			const double Crown=FMath::Min(.37,Radius*.032);
			auto& Part=Batch[Material];
			struct FRim
			{
				FVector Radial;
				double Drop,Distance;
			};
			TArray<FRim,TInlineAllocator<49>> Rim;
			Rim.Reserve(Segments+1);
			for(int J=0;J<=Segments;++J)
			{
				// The last point duplicates the back seam with a separate U.
				const double Angle=PI+2.*PI*(J%Segments)/Segments;
				const double C=FMath::Cos(Angle);
				const double Scale=1.+Flute*(.25+.5*FMath::Cos(.5*Count*Angle));
				const FVector Radial=Scale*(Side*(X*FMath::Sin(Angle))+Front*(Y*C));
				const double Distance=J?Rim.Last().Distance+(Radial-Rim.Last().Radial).Size():0.;
				Rim.Add(FRim{Radial,Scallop*FMath::Pow(FMath::Abs(C),6.),Distance});
			}
			const auto Point=[&](int J,int Row)
			{
				const double H=Rolled?Height[Row]:double(Row);
				const double Lip=Rolled ? (Row==0 || Row==Rows ? -Roll : Row==2 ? Crown : 0.) : 0.;
				const double Scale=FMath::Lerp(1.,Tip,H)+Lip/Radius;
				return A+Axis*(Length*H-Rim[J].Drop*(1.-H))+Rim[J].Radial*Scale;
			};
			if(Count==6)
			{
				for(int J=0;J<Segments;++J)
					Part.Face(Point(J,0),Point(J+1,0),Point(J+1,1),Point(J,1),Rim[J].Radial);
			}
			else
			{
				const int Stride=Segments+1;
				// Use whole tiles around the circumference so repeat-sampled
				// scratches and roughness meet at the seam even on a taper.
				const double Girth=Rim.Last().Distance;
				const int Tiles=FMath::Max(1,FMath::RoundToInt(Girth*(1.+Tip)*.5/40.));
				const double UScale=Tiles/Girth;
				for(int Row=0;Row<=Rows;++Row)
				{
					const double H=Rolled?Height[Row]:double(Row);
					for(int J=0;J<=Segments;++J)
					{
						const int Prev=J?J-1:Segments-1,Next=J<Segments?J+1:1;
						const FVector Around=Point(Next,Row)-Point(Prev,Row);
						const FVector Along=Point(J,FMath::Min(Rows,Row+1))-Point(J,FMath::Max(0,Row-1));
						const FVector Normal=FVector::CrossProduct(Along,Around).GetSafeNormal();
						const int I=Part.P.Num();
						Part.Vertex(Point(J,Row),Normal,Around,
							FVector2D(Rim[J].Distance*UScale,H*Length*.025),true);
						if(J<Segments && Row<Rows)
							Part.T.Append({I,I+1,I+Stride,I+1,I+Stride+1,I+Stride});
					}
				}
			}
			// Separate planar UVs and a hard boundary for each end cap.
			for(int End=0;End<2;++End)
			{
				const FVector Centre=End?B:A,Normal=End?Axis:-Axis;
				const int Hub=Part.P.Num();
				Part.Vertex(Centre,Normal,Side,FVector2D(.5,.5),!End);
				for(int J=0;J<Segments;++J)
				{
					const FVector Q=Point(J,End*Rows);
					const FVector Offset=Q-Centre;
					Part.Vertex(Q,Normal,Side,FVector2D(.5+(Offset|Side)*.025,.5+(Offset|Front)*.025),!End);
					const int I=Hub+1+J,Next=Hub+1+(J+1)%Segments;
					if(End) Part.T.Append({Hub,I,Next});
					else Part.T.Append({Hub,Next,I});
				}
			}
		}
		void Line(int Material,FVector A,FVector B,double Width,double Taper=1.)
		{
			Shell(Material,A,B,Width,Width,Taper,0,0,6);
		}
		void Rift(FVector A,FVector B,FVector C,FVector D,double W)
		{
			Line(Blight,A,B,W,.85); Line(Blight,B,C,W*.9,.72); Line(Blight,C,D,W*.75,.08);
			Line(Blight,B,B+FVector(2,0,-3),W*.65,.08);
		}
		// A rebated steel socket and a ridged, recurved horn. Sweep the
		// section on the curve's tangent so the outer elbow stays continuous.
		void Horn(double S)
		{
			using V=FVector;
			const V Base(S*10.,3,170),Elbow(S*33.,1.,174),Bend(S*17.,-4.,185),Tip(S*19.,-9.,201.+S);
			Shell(Iron,Base-V(3*S,0,0),Base+V(5*S,0,1),6.1,6.82,.91,.08,0.,12);
			Shell(Edge,Base+V(3*S,0,.6),Base+V(4*S,0,.8),6.12,6.75,.95,.03,0.,12);
			V Prev[12],PreviousCentre=Base;
			for(int K=0;K<=18;++K)
			{
				const double T=K/18.,U=1.-T;
				const V Centre=Base*(U*U*U)+Elbow*(3.*T*U*U)+Bend*(3.*T*T*U)+Tip*(T*T*T);
				const V Tangent=((Elbow-Base)*(U*U)+(Bend-Elbow)*(2.*T*U)+(Tip-Bend)*(T*T)).GetSafeNormal();
				const V Across=V::CrossProduct(V::RightVector,Tangent).GetSafeNormal();
				const V Front=V::CrossProduct(Tangent,Across);
				const double Radius=.06+5.63*U*(K%2?.95:1.06);
				V Ring[12];
				for(int J=0;J<12;++J)
				{
					const double A=J*PI/6.+T*.35;
					Ring[J]=Centre+Radius*(Across*FMath::Sin(A)+Front*(.87*FMath::Cos(A)));
				}
				for(int J=0;K>0 && J<12;++J)
				{
					const int Next=(J+1)%12;
					Batch[J==0 || K==4?Edge:Iron].Face(Prev[J],Prev[Next],Ring[Next],Ring[J],Prev[J]-PreviousCentre);
				}
				for(int J=0;J<12;++J) Prev[J]=Ring[J];
				PreviousCentre=Centre;
			}
		}
	};
}

void ADBMonster::DressKnight(USkeletalMeshComponent* Human)
{
	if (!Human || !Human->GetSkeletalMeshAsset()) return;
	const auto& Ref=Human->GetSkeletalMeshAsset()->GetRefSkeleton();
	TArray<FTransform> Bind;
	for (int I=0;I<Ref.GetNum();++I)
	{
		const int Parent=Ref.GetParentIndex(I);
		const auto& Local=Ref.GetRefBonePose()[I];
		Bind.Add(Parent<0 ? Local : Local*Bind[Parent]);
	}
	auto Finish=[](const TCHAR* Part)
	{
		return DBAssets::Find<UMaterialInterface>(FString(TEXT("Trial/Wardrobe/M_"))+Part);
	};
	UMaterialInterface* Materials[FinishCount]={Finish(TEXT("BlackenedSteel")),Finish(TEXT("Dawn_steel2")),
		Finish(TEXT("Dawn_dark")),Finish(TEXT("Blight")),Finish(TEXT("Tide_white"))};
	if (!Materials[Iron]) Materials[Iron]=DBAssets::Material(TEXT("iron"));
	if (!Materials[Blight]) Materials[Blight]=Finish(TEXT("Ember"));
	FArmour Kit;
	auto Fit=[&](FName Bone)
	{
		const int Index=Ref.FindBoneIndex(Bone);
		if (Index==INDEX_NONE) { Kit=FArmour(); return; }
		auto* Plate=NewObject<UProceduralMeshComponent>(this);
		Plate->SetupAttachment(Human,Bone);
		Plate->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Plate->SetGenerateOverlapEvents(false);
		Plate->SetCanEverAffectNavigation(false);
		Plate->SetCullDistance(8500.f);
		Plate->RegisterComponent();
		int Section=0;
		for (int I=0;I<FinishCount;++I)
		{
			auto& M=Kit.Batch[I];
			if (!M.P.Num()) continue;
			for (auto& V:M.P) V=Bind[Index].InverseTransformPosition(V);
			for (auto& N:M.N) N=Bind[Index].InverseTransformVectorNoScale(N);
			for (auto& T:M.Tangents) T.TangentX=Bind[Index].InverseTransformVectorNoScale(T.TangentX);
			Plate->CreateMeshSection(Section,M.P,M.T,M.N,M.UV,TArray<FColor>(),M.Tangents,false);
			Plate->SetMaterial(Section++,Materials[I]);
		}
		Kit=FArmour();
	};
	using V=FVector;
	// The court duellist keeps the skinned head and eyes under the open helm.
	// Hide hair protruding through the nape. The skin section also includes hands under the gauntlets.
	// Keep the sealed helmet for packs and any rig missing these sections.
	const int32 Skin=Human->GetMaterialIndex(TEXT("skin"));
	const int32 Eyes=Human->GetMaterialIndex(TEXT("eyes"));
	const int32 Brows=Human->GetMaterialIndex(TEXT("brows"));
	const bool Open=HordeSite==INDEX_NONE && Skin!=INDEX_NONE && Eyes!=INDEX_NONE &&
		Brows!=INDEX_NONE;
	UE_LOG(LogTemp,Display,TEXT("Knight helmet %s site %d"),Open ? TEXT("open") : TEXT("closed"),HordeSite);
	if (Open)
	{
		const auto* Mesh=Human->GetSkeletalMeshAsset();
		for(int32 Slot=0;Slot<Mesh->GetMaterials().Num();++Slot)
			if(Slot!=Skin && Slot!=Eyes)
				Human->ShowMaterialSection(Slot,Slot,false,0);
		if (auto* FaceFinish=Finish(TEXT("KnightFace")))
			Human->SetMaterial(Skin,FaceFinish);
		Materials[KnightBrow]=DBAssets::Material(TEXT("brows"));
		if (!Materials[KnightBrow]) Materials[KnightBrow]=Materials[Mail];
		Human->SetVisibility(true,false);

		// Drop the central ridge toward the nose, leaving the temples open.
		Kit.Shell(Iron,V(0,4,170.6),V(0,3.5,177.6),11.7,14.6,.86,.06,.32);
		Kit.Shell(Iron,V(0,3.5,175.2),V(0,2,183),11.1,14.9,.29,.065);
		Kit.Line(Edge,V(0,19.9,168.4),V(0,16.6,177.4),1.06,.76);
		Kit.Line(Edge,V(0,16.6,177.4),V(0,5.2,183),.91,.41);
		for(int S:{-1,1})
		{
			const V Peak(0,20.1,167.85),Temple(8.2*S,15.2,170.2),Ear(11.3*S,6,169);
			const V Cheek(7.1*S,12.6,163.7),Tip(7.9*S,10.5,154.2),Nape(10.6*S,-4,155.1);
			Kit.Batch[Iron].Face(Peak,Temple,V(8.6*S,11,176.6),V(0,16.7,177.5),V(S,1,0));
			Kit.Batch[Iron].Face(Temple,Ear,V(10*S,3,176),V(8.6*S,11,176.6),V(S,1,0));
			Kit.Batch[Iron].Face(Temple,Cheek,Tip,Ear,V(S,1,0));
			Kit.Batch[Iron].Face(Ear,Tip,Nape,V(9.8*S,-5,171),V(S,0,0));
			Kit.Line(Edge,Peak,Temple,.47,1.12);
			Kit.Line(Edge,Temple,Cheek,.58,.86);
			Kit.Line(Edge,Cheek,Tip,.48,.2);
			Kit.Line(Edge,Tip,Nape,.34,1.32);
			Kit.Rift(Temple,V(10.1*S,11.8,172.8),V(9.8*S,10.3,174),V(10.6*S,6,176),.31);

			// A low inner brow and slightly unequal arches give the duellist a scowl.
			const V Inner(.84*S,15.84,167.24+.05*S),Rise(2.24*S,16.22,167.53+.10*S);
			const V Arch(3.9*S,15.63,169.05+.16*S),Tail(5.64*S,13.96,167.59);
			V Previous=Inner;
			double Width=.38;
			for(int K=1;K<=9;++K)
			{
				const double T=K/9.,U=1.-T;
				const V Next=Inner*(U*U*U)+Rise*(3.*T*U*U)+Arch*(3.*U*T*T)+Tail*(T*T*T);
				const double Radius=.055+.325*U+.77*T*U;
				Kit.Line(KnightBrow,Previous,Next,Width,Radius/Width);
				Previous=Next;
				Width=Radius;
			}

			// Follow the imported cornea. Break up the luminous iris with
			// radial striations between the dark pupil and limbal ring.
			auto Iris=[S](int J,double Radius)
			{
				const double A=2.*PI*J/20.;
				return V(2.9375*S+Radius*FMath::Cos(A),
					13.0385+FMath::Sqrt(1.411*1.411-Radius*Radius),165.8755+Radius*FMath::Sin(A));
			};
			for(int J=0;J<20;++J)
			{
				const double A=J%2 ? .49 : .415,B=J%2 ? .415 : .49;
				const V P=Iris(J,.30),Q=Iris(J+1,.30);
				const V U=Iris(J,.15),W=Iris(J+1,.15);
				Kit.Batch[KnightBrow].Face(Iris(J,0.),W,U,U,V(0,1,0));
				Kit.Batch[KnightBrow].Face(U,P,Q,W,V(0,1,0));
				Kit.Batch[Blight].Face(P,Iris(J,A),Iris(J+1,B),Q,V(0,1,0));
				Kit.Batch[KnightBrow].Face(Iris(J,A),Iris(J,.61),Iris(J+1,.61),Iris(J+1,B),V(0,1,0));
			}
			const V Catchlight(2.9375*S-.15,14.42,166.03);
			Kit.Line(Blight,Catchlight,Catchlight+V(0,.045,0),.056,.7);
		}
	}
	else
	{
		// Split sallet. Leave the black lining visible between brow and bevor.
		Kit.Shell(Mail,V(0,4,150),V(0,4,173),10,10.5,1.);
		Kit.Shell(Iron,V(0,4,153),V(0,4,162),8.4,11.2,1.21,.11,3.);
		Kit.Shell(Iron,V(0,4,166),V(0,3,175),11.9,14.3,.82,.07,1.3);
		Kit.Shell(Iron,V(0,3,174),V(0,2,181),10,11.7,.33,.07);
		Kit.Line(Edge,V(0,16,153),V(0,19,166),1.45,.78);
		Kit.Line(Edge,V(0,19,166),V(0,7,181),1.26,.68);
		for (int S:{-1,1})
		{
			Kit.Horn(S);
			Kit.Line(Blight,V(S*1.45,17.34,163.33),V(S*8.1,14.5,165.25),1.02,.31);
			Kit.Line(Edge,V(S*11,9,166),V(S*8,12,152),.65,.13);
			Kit.Line(Edge,V(0,18.8,165),V(S*11,10,168.3),.85);
			Kit.Shell(Iron,V(S*9.2,6,153),V(S*9.8,5,167),2.8,6.6,1.25,.06,3);
			// Lapped brow plates and a peaked nasal guard shade the eye slit.
			Kit.Batch[Iron].Face(V(0,20,165),V(10*S,13,168),V(11*S,9,173),V(0,18,172),V(S,1,0));
			Kit.Batch[Edge].Face(V(0,20,165),V(5*S,17,168),V(0,16,177),V(0,16,177),V(S,1,0));
			Kit.Batch[Iron].Face(V(7*S,15,162),V(12*S,11,165),V(12*S,6,155),V(7*S,12,149),V(S,1,0));
			Kit.Line(Edge,V(7*S,15,162),V(7*S,12,149),.61,.25);
			Kit.Line(Mail,V(10*S,1,161),V(14*S,-9,146),2.55,.09);
			for (int K=0;K<3;++K)
				Kit.Line(Mail,V(S*2,17.5,155.5+K*2.),V(S*5,16,157+K*2.),.52,.75);
		}
		Kit.Rift(V(2,19,167),V(5,16.7,171),V(4,15.5,173),V(7,10,176),.54);
	}
	// Swept horsehair crest with uneven hooked tips.
	const int Tufts=Open?10:4;
	for (int Strand=-Tufts;Strand<=Tufts;++Strand)
	{
		const double K=Strand*4./Tufts;
		const int M=Strand%3?Mail:Velvet;
		V A(K*.77,2,179),B(K*.95,-6,199-FMath::Abs(K)),C(K*1.6,-21,191+K*.75);
		V End(K*2.5,-37-K,170+K*2);
		if(Open)
		{
			// A taller, side-swept crest remains visible from the front.
			B+=V(7,1,8);
			C+=V(13,-2,1);
			End+=V(14,4,-10);
		}
		V Previous=A;
		for(int J=1;J<=8;++J)
		{
			const double T=J*.125,U=1.-T;
			const V P=A*(U*U*U)+B*(3.*T*U*U)+C*(3.*T*T*U)+End*(T*T*T)
				+V(1.1*sin(K+T*8.)*T,0,2.1*sin(K*2.5+T*9.)*T);
			const double W=(Open?3.16:2.12)*U+.05;
			Kit.Batch[M].Face(Previous+V(W+.27,0,0),P+V(W,0,0),P-V(W,0,0),Previous-V(W+.27,0,0),V(0,-1,1));
			Kit.Batch[M].Face(Previous+V(W+.27,0,0),P+V(W,0,0),P-V(W,0,0),Previous-V(W+.27,0,0),V(0,1,-1));
			Previous=P;
		}
	}
	Fit(TEXT("head"));

	if(Open) Kit.Shell(Mail,V(0,0,140),V(0,1,154),9.4,9.5,.85);
	else Kit.Shell(Mail,V(0,0,140),V(0,4,162),10.4,10.5,.92);
	Fit(TEXT("neck_01"));
	Kit.Shell(Mail,V(0,0,107),V(0,1,149),16,13,1.22);
	Kit.Shell(Iron,V(0,1,115),V(0,1,139),17.7,15.6,1.31,.074,6.,24);
	Kit.Shell(Iron,V(0,1,138),V(0,0,148),23.6,20.6,.72,.07,3.,24);
	Kit.Shell(Edge,V(0,0,146),V(0,0,148),17.5,15,1.04,.05,1.5);
	Kit.Shell(Iron,V(0,0,147),V(0,1,154),14,12,1.16,.065,3.);
	Kit.Line(Edge,V(0,17,111),V(0,23,137),.88,1.4);
	for (int S:{-1,1})
	{
		Kit.Line(Edge,V(0,22.8,135),V(S*16,14.5,144),1.25,.52);
		Kit.Line(Iron,V(0,17,143),V(S*15,8,151),2.5,.78);
		Kit.Rift(V(0,22,133),V(S*6,21,137),V(S*9,20.8,135),V(S*16,16,140),.78);
		Kit.Rift(V(S*6,21,137),V(S*8,19,129),V(S*5,19,125),V(S*8,16,118),.57);
		Kit.Line(Edge,V(0,20.2,122),V(S*16,12,131),.62,.48);
		Kit.Line(Edge,V(0,19.1,117),V(S*14.5,11,124),.53,.45);
		Kit.Batch[Iron].Face(V(0,24,140),V(S*18,15,146),V(S*15,13,151),V(0,20,145),V(S,1,1));
		Kit.Line(Edge,V(0,24,140),V(S*18,15,146),.88,.54);
		Kit.Shell(Mail,V(S*12,15.8,136),V(S*12,15.8,144),3.4,2.9,.52,.1,3);
		Kit.Rift(V(S*10,18,140),V(S*12,19,138),V(S*11,19,136),V(S*15,16,134),.54);
	}
	Kit.Shell(Blight,V(0,22,130),V(0,22,136),2.35,1.35,.1,0,3,6);
	// Torn velvet mantle fans behind the greaves, leaving the sword arm free.
	for (int K=0;K<15;++K)
	{
		auto Fold=[](int J,int T)
		{
			const double U=(J-7.5)/7.5;
			const double Drop=T==2 ? 100.+12.*FMath::Sin(J*3.7)+4.*J/15. : T*45.;
			return V(U*(21.+T*7.)+T*T*3.,-13.-T*13.+(J%2?3.:-2.)+5.*U*U,146.-Drop);
		};
		for (int T=0;T<2;++T)
			Kit.Batch[Velvet].Face(Fold(K,T),Fold(K+1,T),Fold(K+1,T+1),Fold(K,T+1),V(0,-1,0));
	}
	Fit(TEXT("spine_03"));

	for (int K=0;K<3;++K)
	{
		const double H=100.+K*6.;
		Kit.Shell(Iron,V(0,0,H),V(0,0,H+7),18.4,15.2,.96,.06,2.8);
		Kit.Shell(Edge,V(0,0,H),V(0,0,H+.85),18.65,15.45,1.,.06,2.8);
	}
	Fit(TEXT("spine_01"));
	Kit.Shell(Mail,V(0,0,83),V(0,0,104),22,16,.84);
	Kit.Shell(Iron,V(0,0,93),V(0,0,101),21,17,.96,.07,1.6);
	Kit.Line(Edge,V(0,17,94),V(0,17,102),4.2,.87);
	Kit.Line(Blight,V(0,21,96),V(0,21,100),1.8,.4);
	Fit(TEXT("pelvis"));

	for (int S:{-1,1})
	{
		auto Limb=[S](const TCHAR* L,const TCHAR* R){return FName(S>0?L:R);};
		const V Shoulder(18.81*S,2,142),Elbow(35.53*S,2,122.65),Hand(48.82*S,20.68,110.);
		const V Hip(10.9*S,0,95),Knee(15.1*S,3,52.5),Ankle(19.64*S,2,9);
		Kit.Shell(Mail,Elbow,Shoulder,8.3,8.3,1.34);
		const V D=(Shoulder-Elbow).GetSafeNormal();
		for (int K=0;K<4;++K)
		{
			const V A=Elbow+D*(3.+K*4.6);
			const double W=10.5+K*1.6;
			Kit.Shell(Iron,A,A+D*6.2,W,W,.88,.11,2.);
			Kit.Shell(Edge,A,A+D*.86,W+.22,W+.22,1.,.11,2.);
		}
		const V Dome=Shoulder+V(S*5,0,-1);
		Kit.Shell(Iron,Dome,Dome+V(-3*S,0,14),18,17,.51,.12,4.);
		Kit.Shell(Edge,Dome,Dome+V(0,0,1.3),18.4,17.4,.95,.10,4.);
		// Overlapping raised shoulder wings frame the neck as the arms move.
		const V Peak=Dome+V(7*S,-3,21);
		Kit.Batch[Iron].Face(Dome+V(-10*S,12,6),Dome+V(13*S,11,7),Peak,Dome+V(-7*S,0,15),V(0,1,1));
		Kit.Batch[Iron].Face(Dome+V(13*S,11,7),Dome+V(18*S,-4,2),Dome+V(12*S,-12,7),Peak,V(S,0,1));
		Kit.Line(Edge,Dome+V(-7*S,0,15),Peak,.92,.64);
		Kit.Line(Edge,Peak,Dome+V(13*S,11,7),.76,.46);
		Kit.Rift(Dome+V(-2*S,15.5,7),Dome+V(1*S,10,10),Dome+V(6*S,7,11),Peak,.64);
		Kit.Line(Iron,Dome+V(-5*S,0,10),Dome+V(-2*S,-7,24),6,.05);
		Kit.Line(Iron,Dome+V(9*S,0,5),Dome+V(20*S,-4,16),4.4,.04);
		Kit.Rift(Dome+V(-8*S,13,5),Dome+V(-2*S,15.5,7),Dome+V(3*S,16,3),Dome+V(10*S,13,1),.65);
		for (int K=0;K<4;++K)
		{
			const V Base=Dome+V((K*4.-5)*S,5.*K-10.,11.-K);
			Kit.Line(Iron,Base,Base+V((5.+K)*S,-6,10.+K%2*4.),3.,.1);
		}
		Kit.Rift(Dome+V(3*S,16,3),Dome+V(6*S,14,7),Dome+V(3*S,12,9),Dome+V(8*S,8,12),.49);
		Fit(Limb(TEXT("upperarm_l"),TEXT("upperarm_r")));

		const V F=(Elbow-Hand).GetSafeNormal();
		Kit.Shell(Mail,Hand,Elbow+F*4.,6,6,1.5);
		Kit.Shell(Iron,Hand+F*1.,Elbow+F*2.,6.8,7,1.48,.13,1.);
		Kit.Shell(Edge,Hand,Hand+F*2.,7.5,7.5,1.);
		Kit.Shell(Edge,Elbow,Elbow+F*3.,10.5,10.5,.93);
		Fit(Limb(TEXT("lowerarm_l"),TEXT("lowerarm_r")));
		const V Palm=V(S*5,9,-5).GetSafeNormal();
		Kit.Shell(Mail,Hand-Palm*2.,Hand+Palm*14.,6.,5.,.91);
		for (int K=0;K<3;++K)
			Kit.Shell(Iron,Hand+Palm*(1.+K*4.),Hand+Palm*(5.5+K*4.),6.6,5.8,.91,.08);
		for (int Finger=0;Finger<4;++Finger)
		{
			const V Tip=Hand+Palm*13.+V((Finger-1.5)*2.35*S,0,0);
			Kit.Line(Edge,Tip,Tip+Palm*2.3,1.76,1.31);
			Kit.Line(Iron,Tip+Palm*2.,Tip+Palm*3.-V(0,0,3),1.35,.7);
		}
		Fit(Limb(TEXT("hand_l"),TEXT("hand_r")));

		const V Thigh=(Hip-Knee).GetSafeNormal();
		Kit.Shell(Mail,Knee,Hip,8.4,8.6,1.25);
		Kit.Shell(Iron,Knee+Thigh*5.,Hip,9.,9.3,1.19,.06,3.);
		for (int K=0;K<3;++K)
		{
			const V A=Hip-Thigh*(22.-K*7.)+V(S*2,0,0);
			Kit.Shell(Iron,A,A+Thigh*9.,12.,14.,.95,.09,5.);
			Kit.Shell(Edge,A,A+Thigh*1.,12.3,14.3,.98,.09,5.);
		}
		Fit(Limb(TEXT("thigh_l"),TEXT("thigh_r")));
		Kit.Shell(Iron,Ankle,Knee,6.6,7.5,1.25,.12,2.);
		Kit.Shell(Iron,Knee-V(0,0,8),Knee+V(0,0,8),10,11,.94,.12,3.);
		Kit.Line(Edge,Ankle+V(0,8,0),Knee+V(0,10,-5),.82,1.5);
		Kit.Rift(Knee+V(-5,10,3),Knee+V(0,12,1),Knee+V(1,11,-4),Knee+V(5,9,-8),.55);
		Fit(Limb(TEXT("calf_l"),TEXT("calf_r")));
		Kit.Shell(Mail,Ankle+V(0,5,-8.9),Ankle+V(0,5,2),7.4,14,1.);
		Kit.Shell(Iron,Ankle+V(0,6,-6),Ankle+V(0,1,6),7.8,15,.79,.08);
		Fit(Limb(TEXT("foot_l"),TEXT("foot_r")));
	}
}
