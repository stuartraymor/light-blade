#include "Creatures/DBMonster.h"
#include "DBAssets.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

// Local +X faces prey. All dimensions are in cm, measured in the standing bind pose.
namespace ForestHorror
{
	using V=FVector;
	using C=FColor;
	const C Void(3,2,2), Sinew(46,16,13), Scar(68,38,28), Ivory(160,128,88),
		Marrow(95,73,50), Roots(23,16,12), Mane(8,7,7), Moss(27,33,12), Amber(211,179,108);
	struct FBody
	{
		bool Low,Ghoul,Grave;
		V Hip,Shoulder,Skull;
		V Limb[6][3];
		bool Active(int I) const { return I<2 || (!Grave && (I>=4 || !Ghoul)); }
		explicit FBody(dblade::Species Kind)
			: Low(Kind!=dblade::Species::Wendigo),Ghoul(Kind==dblade::Species::Ghoul),Grave(Kind==dblade::Species::Graveyard)
		{
			Hip=Low?V(-65,0,52):V(-22,0,113);
			Shoulder=Low?V(16,0,113):V(18,0,203);
			if(Grave){ Hip=V(-24,0,4); Shoulder=V(12,0,113); }
			if(Ghoul){ Hip=V(-76,0,83); Shoulder=V(16,0,142); }
			Skull=Shoulder+(Low?V(64,0,2):V(56,0,8));
			if(Grave) Skull=Shoulder+V(34,0,23);
			for(int I=0;I<6;++I)
			{
				const int S=(I%2)?1:-1;
				auto& B=Limb[I];
				if(I<2)
				{
					B[0]=Shoulder+V(0,44*S,-3);
					B[1]=Low?V(-4,112*S,86):V(-2,88*S,140);
					B[2]=Low?V(58,112*S,23):V(40,105*S,73);
					if(Grave){ B[1]=V(-9,100*S,70); B[2]=V(39,91*S,23); }
					if(Ghoul){ B[1]=V(9,102*S,86); B[2]=V(91,95*S,23); }
				}
				else if(I<4)
				{
					B[0]=Shoulder+V(-20,32*S,-34);
					B[1]=B[0]+V(-14,25*S,-25);
					B[2]=B[1]+V(33,-4*S,-21);
				}
				else
				{
					B[0]=Hip+V(0,20*S,0);
					B[1]=Hip+(Low?V(4,58*S,-23):V(26,41*S,-58));
					B[2]=Low?V(-105,52*S,11):V(-40,45*S,13);
					if(Ghoul){ B[1]=V(-46,61*S,44); B[2]=V(-117,49*S,11); }
				}
			}
		}
	};
	struct FSculpt
	{
		TArray<V> P,N;
		TArray<int32> Tri;
		TArray<FVector2D> UV;
		TArray<C> Paint;
		bool bSpineback=false;
		// Closed circumference, shared normals across the meridian. Raised ridges
		// catch moonlight while the valleys retain a dark stain.
		template<typename F> void Rings(C Color,int Sides,int Rows,F Shape)
		{
			const int Start=P.Num();
			// Preserve enamel highlights against the much darker weathered bone.
			// Classify the original pigment before grain changes its brightness.
			const bool Enamel=Color.R>200;
			const bool Bone=Color.R>=120;
			for(int J=0;J<=Rows;++J) for(int I=0;I<Sides;++I)
			{
				const double T=double(J)/Rows,A=2.*PI*I/Sides;
				const V Q=Shape(A,T);
				const double Grain=FMath::Sin(Q.X*1.89+Q.Y*.42+Q.Z*.31)+FMath::Cos(Q.Z*1.37-Q.Y*2.11);
				const double Mottle=FMath::Sin(.43*Q.X-.41*Q.Y+.37*Q.Z);
				const double Pores=FMath::Sin(.75*Q.Z+.13*Q.Y-.55*Q.X+Mottle);
				const double Tone=FMath::Clamp(.73+.16*Grain+.24*Mottle+.14*Pores,.21,1.17);
				P.Add(Q);
				const double Stain=FMath::Max(0.,-Pores*Mottle);
				if(bSpineback && !Enamel)
				{
					// Large stains continue across adjacent pieces in bind space.
					// Rust collects along pitted edges and desiccated ligaments.
					const double Patch=FMath::Sin(Q.X*.145+Q.Y*.19-Q.Z*.12+.48*Mottle)
						*FMath::Cos(Q.Z*.27-Q.X*.11+.35*Pores);
					const double Rot=FMath::Clamp(.24+.61*Patch-.26*Pores,0.,1.);
					const double Base=Bone?.51:Color.R>=60?.36:.51;
					const double Value=Base*Tone*(1.-.68*Rot);
					Paint.Emplace(uint8(Color.R*Value),uint8(Color.G*Value*(.97-.41*Rot-.21*Stain)),
						uint8(Color.B*Value*(.89-.44*Rot-.18*Stain)),255);
				}
				else
				{
					// Grain reaches 1.17 on enamel and copper. Preserve bright
					// highlights instead of wrapping a saturated channel to black.
					auto Channel=[](double X){ return uint8(FMath::Min(255.,X)); };
					Paint.Emplace(Channel(Color.R*Tone),Channel(Color.G*Tone*(1.-Stain*.27)),
						Channel(Color.B*Tone*(1.-Stain*.35)),255);
				}
				UV.Emplace(double(I)/Sides,T);
			}
			for(int J=0;J<=Rows;++J) for(int I=0;I<Sides;++I)
			{
				const int A=Start+J*Sides+I,Next=A+1-(I==Sides-1?Sides:0),Prev=A-1+(I==0?Sides:0);
				const V Along=P[A+(J<Rows?Sides:0)]-P[A-(J?Sides:0)];
				const V Surface=V::CrossProduct(P[Next]-P[Prev],Along).GetSafeNormal();
				// Small chisel marks and longitudinal striations are baked once.
				// Leave the thinner strands and the corneas smooth.
				const double Strength=Sides>=16?.14:Sides>=9?.067:0.;
				const V Q=P[A];
				const V Grain(FMath::Sin(.65*Q.Y+.91*Q.Z),FMath::Sin(.9*Q.X-.71*Q.Z),FMath::Cos(1.7*Q.Y+.77*Q.X));
				N.Add((Surface+V::CrossProduct(Grain,Surface)*Strength).GetSafeNormal());
				if(J<Rows) Tri.Append({A,A+Sides,Next,Next,A+Sides,Next+Sides});
			}
		}
		void Bulb(C Color,V Centre,V Size,int Sides=12,double Tilt=0.)
		{
			const FQuat Rot(V::RightVector,Tilt);
			Rings(Color,Sides,Sides/2,[&](double A,double T)
			{
				const double H=(T-.5)*(PI-.002),W=FMath::Cos(H);
				const double R=1.+.027*FMath::Cos(A*5.+H*3.)+.018*FMath::Sin(H*8.-A*3.);
				return Centre+Rot.RotateVector(Size*V(W*FMath::Cos(A),W*FMath::Sin(A),FMath::Sin(H))*R);
			});
		}
		// Preserve an unbroken patch of reflected colour at a distance. The
		// pitted bone shader's vertex staining makes small irises disappear.
		void Cornea(C Tint,V Centre,V Size,double Tilt=0.)
		{
			const int Start=Paint.Num();
			Bulb(Void,Centre,Size,12,Tilt);
			for(int I=Start;I<Paint.Num();++I)
			{
				const double H=FMath::Clamp((P[I].Z-Centre.Z)/Size.Z,-1.,1.);
				const double Value=.84+.14*H;
				Paint[I]=C(uint8(Tint.R*Value),uint8(Tint.G*Value),uint8(Tint.B*Value));
			}
		}
		// A quadratic path interpolating the centre knot. Parallel transport
		// around bends keeps longitudinal tendons continuous when the path twists.
		void Bend(C Color,V A,V B,V D,double RA,double RB,double RD,int Sides=8,int Rows=6)
		{
			const V Control=2.*B-.5*(A+D);
			const V Axis=(D-A).GetSafeNormal();
			V X,Y;
			Axis.FindBestAxisVectors(X,Y);
			Rings(Color,Sides,Rows,[&](double Angle,double T)
			{
				const double U=1.-T;
				const V Centre=A*(U*U)+Control*(2.*U*T)+D*(T*T);
				const V Dir=((Control-A)*U+(D-Control)*T).GetSafeNormal();
				const V Cross=FQuat::FindBetweenNormals(Axis,Dir).RotateVector(X);
				const V Out=Cross*FMath::Cos(Angle)+V::CrossProduct(Dir,Cross)*FMath::Sin(Angle);
				const double R=FMath::Lerp(RA,RD,T)+4.*U*T*(RB-(RA+RD)*.5);
				return Centre+Out*(FMath::Max(.035,R)*(1.+.062*FMath::Sin(5.*Angle+T*2.)+.036*FMath::Cos(T*13.+Angle*3.)));
			});
		}
		void Fibre(C Color,V A,V B,double R,double End)
		{
			Bend(Color,A,(A+B)*.5,B,R,(R+End)*.5,End,6,2);
		}
		// Flattened tissue between two insertions on one rigid segment.
		// The width follows the bone, independent of the much smaller depth.
		// Widths are the half-widths at the origin, belly and insertion.
		void Fascia(C Pigment,V A,V B,V D,V Across,V Widths,double Depth)
		{
			const V Axis=(D-A).GetSafeNormal();
			const V Wide=V::CrossProduct(V::CrossProduct(Axis,Across),Axis).GetSafeNormal();
			const V Out=V::CrossProduct(Axis,Wide);
			const V Bow=B-(A+D)*.5;
			Rings(Pigment,8,9,[&](double Angle,double Row)
			{
				// Turn the two end rings inward where the tissue meets bone.
				const double T=FMath::Clamp((Row*9.-1.)/7.,0.,1.);
				const double Cap=(Row==0. || Row==1.) ? .001 : 1.;
				const double Arch=4.*T*(1.-T);
				const double Root=FMath::Max(0.,1.-2.*T),Tip=FMath::Max(0.,2.*T-1.);
				const double Width=Widths.Y+(Widths.X-Widths.Y)*Root*Root+(Widths.Z-Widths.Y)*Tip*Tip;
				const double Edge=FMath::Cos(Angle);
				const double Pucker=1.+.14*Arch*FMath::Sin(11.*T+2.3*Edge);
				const double Relief=FMath::Sin(Angle)*(.63+.37*Arch)*(1.12-.47*Edge*Edge);
				return FMath::Lerp(A,D,T)+Bow*Arch+(Wide*(Width*Edge*Pucker)+Out*(Depth*Relief))*Cap;
			});
		}
		void Chain(V A,V Middle,V D,int Links,double Scale=1.)
		{
			const V Control=2.*Middle-(A+D)*.5;
			for(int K=0;K<Links;++K)
			{
				const double T=(K+.5)/Links,U=1.-T;
				const V Centre=A*(U*U)+Control*(2.*U*T)+D*(T*T);
				const V Along=((Control-A)*U+(D-Control)*T).GetSafeNormal();
				V X,Y;
				Along.FindBestAxisVectors(X,Y);
				const V Across=K%2?X:Y;
				const V Normal=V::CrossProduct(Across,Along);
				Rings(C(38,31,25),6,14,[&](double Angle,double H)
				{
					const double A1=2.*PI*H;
					const V Border=Across*FMath::Cos(A1)+Along*FMath::Sin(A1);
					return Centre+Scale*(Across*(2.4*FMath::Cos(A1))+Along*(4.48*FMath::Sin(A1))
						+1.07*(Border*FMath::Cos(Angle)-Normal*FMath::Sin(Angle)));
				});
			}
		}
		void Bake(UProceduralMeshComponent* Part,V Origin,int Slot=0)
		{
			for(V& Q:P) Q-=Origin;
			Part->CreateMeshSection(Slot,P,Tri,N,UV,Paint,TArray<FProcMeshTangent>(),false);
			Part->SetMaterial(Slot,DBAssets::Find<UMaterialInterface>(Slot?TEXT("Trial/M_Painted_eye"):TEXT("Trial/M_Painted_bone")));
			P.Reset(); N.Reset(); Tri.Reset(); UV.Reset(); Paint.Reset();
		}
	};

	void Crown(FSculpt& M,double S)
	{
		auto P=[S](double X,double Y,double Z){return V(X,Y*S,Z+(S>0?0.:.056*Y));};
		const V Root=P(-4,15,20), Fork=P(-9,57,37), Elbow=P(-16,84,49);
		M.Bulb(Marrow,Root,V(10,10,9));
		M.Bend(Roots,Root,P(-4,32,34),Fork,8.,6.,5.5,18,14);
		M.Bend(Scar,Fork,Elbow,P(-8,105,81),5.8,4.3,.05,16,15);
		M.Bend(Scar,Fork,P(-3,66,64),P(1,53,98),6.,4.,.04,14,16);
		M.Bend(Marrow,P(-4,33,33),P(10,30,49),P(13,22,69),4.5,2.9,.05);
		M.Bend(Marrow,P(-4,66,66),P(-9,76,79),P(-12,75,94),3.6,1.97,.06);
		M.Bend(Scar,Elbow,P(-12,86,65),P(-10,81,76),3.,2.1,.05);
		M.Bend(Marrow,P(-5,49,36),P(9,51,46),P(16,47,60),3.4,2.1,.06);
		M.Bend(Marrow,P(-3,62,79),P(3,49,81),P(13,41,90),2.8,1.6,.04);
		// The burr is rough at the pedicle and tapers to polished ivory at each tine.
		for(int I=0;I<12;++I)
		{
			const double A=I*PI/6.;
			const V Burr=Root+V(7.9*FMath::Cos(A),S*5.*FMath::Sin(A),4.5-4.*FMath::Sin(A));
			M.Bulb(I%3?Marrow:Scar,Burr,V(1.35,1.65,1.6+.35*FMath::Sin(A*3.)),8);
		}
		for(int J=-1;J<=1;++J)
		{
			const V D(3.3,2.1*S*J,.4);
			M.Bend(J?Marrow:Scar,Fork+D,P(-3,66,64)+D,P(1,53,98),.95,.67,.03,6,13);
			M.Bend(J?Scar:Marrow,Fork+D,Elbow+D,P(-8,105,81),1.06,.78,.02,6,13);
		}
		M.Bend(Marrow,P(-12,89,59),P(-11,96,62),P(-8,101,67),2.2,1.04,.04);
		for(int I=0;I<7;++I)
		{
			const double H=I*.92;
			const V D=V(FMath::Cos(H),0,FMath::Sin(H))*5.;
			M.Bend(Marrow,Root+D,P(-4,32,34)+D,Fork+D,.9,.72,.31);
		}
		for(int I=0;I<11;++I)
		{
			const V A=I<6?P(-7,39+I*2,36):P(-16,81+I-6,50);
			M.Bend(Moss,A,A+V(-1,2*S,-9),A+V(-4,S*3,-15-9*FMath::Sin(I*7.4)),1.4,.68,.05,5,5);
		}
		M.Bend(Moss,P(-6,38,35),P(-9,58,18),P(-16,81,49),1.1,.81,.52,6,13);
		// Moss hangs in unequal curtains under the beam and snags the outer tine.
		for(int I=0;I<8;++I)
		{
			const V Base=P(-16,80.+I*1.44,49.+I*1.34);
			const double Drop=19.+13.*sin(I*2.37+S);
			M.Bend(I%3?Roots:Moss,Base,Base+V(-2,3*S,-Drop*.48),Base+V(1,S,-Drop),1.08,.62,.04,5,6);
		}
		M.Bend(Roots,P(-7,35,36),P(-6,49,26),P(-10,66,39),.92,.54,.71,5,10);
	}

	// Damp, flattened locks. A pair shares its root, then separates along
	// the temple. Each lock stays on the head mesh so the jaw can open freely.
	void CrawlerHair(FSculpt& M,V Root,double Side,int Group)
	{
		const double Wave=FMath::Sin(Group*2.41+Side);
		const double Sweep=Group/10.;
		const V Temple(13.-26.*Sweep,Side*(25.+2.1*Wave),11.+3.*Wave);
		for(int Strand=0;Strand<2;++Strand)
		{
			const double Split=Strand?1.:-.35;
			const double Curl=FMath::Cos(Group*4.38+Strand+Side);
			const V Hook=Temple+V(2.*Split,Side*Split*2.,-1.5*Split);
			const V End(8.-52.*Sweep+7.*Curl,Side*(29.+6.*Curl+3.*Split),
				-39.+17.*Sweep+13.*Wave+10.*Split*Curl);
			const V Arc=Root+V(4.-10.*Sweep,Side*10.,6.+1.8*Curl);
			const V Tangent(-1.-4.*Sweep,Side*(2.+Split),-11.);
			const V Drop=End+V(7.*Curl,Side*(5.*Wave-3.*Split),17.);
			const double Width=(Strand?.39:1.03)*(.92+.23*Curl);
			const C Shade=Strand?C(41,33,29):Group%3?Mane:C(21,16,15);
			M.Rings(Shade,4,16,[&](double Angle,double T)
			{
				const bool Top=T<.5;
				const double U=Top?T*2.:T*2.-1.,W=1.-U;
				const V A=Top?Root:Hook,B=Top?Arc:Hook+Tangent;
				const V D=Top?Hook-Tangent:Drop,E=Top?Hook:End;
				const V Centre=A*(W*W*W)+B*(3.*U*W*W)+D*(3.*U*U*W)+E*(U*U*U);
				const V Along=((B-A)*(W*W)+(D-B)*(2.*U*W)+(E-D)*(U*U)).GetSafeNormal();
				const V Wide=V::CrossProduct(Along,V(1.,Side*(.41+.3*Wave),.25)).GetSafeNormal();
				const V Thin=V::CrossProduct(Along,Wide);
				const double R=Width*(1.-.98*T*T)*(.8+.16*FMath::Sin(T*14.+Wave));
				return Centre+R*(Wide*FMath::Cos(Angle)+Thin*(.41*FMath::Sin(Angle)));
			});
		}
	}

	void Face(FSculpt& M,const FBody& B)
	{
		const bool Low=B.Low;
		const bool Crawler=Low && !B.Ghoul && !B.Grave;
		const double Snout=Low?27.:46.;
		const C SkullTone=B.Ghoul?C(182,142,126):Crawler?C(177,157,127):Ivory;
		// The temporal hollows pinch under the brow, with paired ridges framing
		// a shallow sagittal suture. Reuse this surface for cracks and scarring.
		const auto Cranium=[&](double A,double H)
		{
			const double W=FMath::Cos(H),Z=FMath::Sin(H);
			const double Y=FMath::Sin(A)*W;
			const double ScarLine=Y+.026*FMath::Sin(H*13.)+.014*FMath::Sin(H*25.);
			const double Dent=.095*FMath::Exp(-22.*FMath::Square(Y-.46)-48.*FMath::Square(Z-.49));
			const double R=1.-Dent-.04*FMath::Exp(-680.*ScarLine*ScarLine)
				+.021*FMath::Sin(8.*A+2.*H)*W+.012*FMath::Cos(11.*H-5.*A)*W;
			return V(-3.+22.*W*FMath::Cos(A)*R,23.*Y*(1.+.15*Z)*R,7.+Z*(B.Ghoul?31.:Crawler?30.:25.)*R);
		};
		M.Rings(SkullTone,46,28,[&](double A,double T){return Cranium(A,(T-.5)*(PI-.002));});
		M.Bulb(Marrow,V(5,0,-5),V(17,19,16),24);
		M.Bulb(Ivory,V(Low?16.:25.,0,-9),V(Low?12.:25.,13,11),26,Low?.1:.41);
		M.Bulb(Void,V(Crawler?-1:10,0,-20),V(12,14,14),16);
		// Stained palate and soft tissue behind the canines catch the light
		// when the head pitches back during a windup.
		M.Bulb(C(26,5,5),V(Crawler?5:17,0,-21),V(6.4,11.3,8.9),14);
		M.Bulb(Void,V(Crawler?7:19,0,-22),V(5.08,8.14,7.2),14);
		if(Crawler)
		{
			// Recessed temple fracture with an irregular lip of exposed bone.
			const V Wound=Cranium(.49,.69);
			M.Bulb(Scar,Wound,V(2.5,4.8,5.8),12,-.54);
			M.Bulb(Roots,Wound+V(1.1,.5,.9),V(1.75,3.6,4.75),10,-.54);
			M.Bend(SkullTone,Cranium(.28,.46),Wound+V(2,-3,3),Cranium(.64,.92),.4,1.3,.22);
		}
		for(int S:{-1,1})
		{
			if(!Low) Crown(M,S);
			if(Crawler)
			{
				// Carry the scowl up into the forehead and undercut the cheek.
				M.Bend(SkullTone,V(19,1*S,10),V(18,9*S,16+S*1.7),V(6,19*S,17),3.6,4.7,1.4,11,8);
				M.Bend(Marrow,V(20,1*S,13),V(17,8*S,20+S),V(8,17*S,22),.83,1.24,.33,6,7);
				M.Bend(Roots,V(21,8*S,-5),V(18,16*S,-9),V(5,19*S,-15),1.8,4.3,2.7);
				M.Bend(SkullTone,V(20,7*S,-4),V(19,16*S,-5),V(4,24*S,4),2.3,3.3,2.1,10,9);
				M.Bend(Void,V(28,3.1*S,-13),V(27.7,3.1*S,-9),V(24,0,-1),2.2,3.37,.61,9,7);
			}
			const V Eye(16,13*S,5);
			M.Bulb(B.Ghoul?C(15,5,4):Void,Eye,V(6.5,8.4,Crawler?7.91:6.77),20);
			M.Bend(SkullTone,V(19,2*S,Low?8.:6.),V(19,12*S,12.7+S*(Crawler?1.64:.35)),V(3,22*S,8),4.1,3.25,3.84,14,11);
			M.Bend(Marrow,V(22,7*S,1),V(18,15*S,-2),V(5,23*S,3),2.,2.12,2.95,12,9);
			M.Bend(Sinew,V(21,6*S,5),V(21,13*S,.68),V(13,21*S,5),.48,.68,.71);
			M.Bend(Scar,V(22,6*S,6),V(21,13*S,10.4),V(13,21*S,6),.8,1.17,.77);
			M.Bend(Ivory,V(22,5*S,6),V(21.3,13*S,-1.),V(12,21*S,1),.83,1.42,.78);
			M.Bend(Scar,V(20,3*S,7),V(15,8*S,17),V(9,11*S,24),1.07,.67,.07,6,9);
			if(!B.Ghoul)
			{
				M.Bulb(C(16,11,10),V(20,13*S,5),V(3.49,5.7,4.45),14);
				M.Bulb(C(37,30,27),V(22.55,13*S,5),V(1.43,3.48,3.),14);
				if(!B.Grave)
				{
					// Inset eyes beneath the projecting orbital rim. The crawler's
					// left orbit has collapsed and the skin hangs lower on that side.
					const double Sag=Crawler?S*1.47:0.;
					M.Bend(Void,V(22,7*S,5),V(23.1,13*S,8.65+Sag),V(16,20*S,6),1.24,1.67,1.16,9,8);
					M.Bend(Marrow,V(22,4*S,7),V(22,13*S,10.68+Sag),V(11,21*S,7),2.26,1.58,1.37,9,9);
					M.Bend(Scar,V(21.6,7*S,3),V(22.8,13*S,.36+Sag*.58),V(17,20*S,3),.79,.86,.48,7,9);
					M.Bend(Void,V(14,17*S,-4),V(18,14*S,-7),V(17,12*S,-13),1.34,2.14,.52,8,7);
				}
			}
			M.Bend(Ivory,V(1,23*S,0),V(13,20*S,-7),V(Snout-5,10*S,-15),3.1,3.76,2.4,12,11);
			M.Bend(Void,V(Snout,3.52*S,-14),V(Snout,3.15*S,Low?-9.:-11),V(Snout-(Low?3:6),S,Low?0.:-4.),1.4,Low?2.72:3.13,.23,12,8);
			if(!Low)
			{
				M.Bend(Marrow,V(21,1.8*S,6),V(32,3.2*S,1.4),V(43,2*S,-6),2.21,1.7,.67,9,10);
				M.Bend(Scar,V(23,5*S,3),V(33,7*S,-2.1),V(41,8*S,-12),.87,.53,.21,6,8);
				M.Bend(Sinew,V(46,0,-20),V(41,10*S,-19+S),V(22,14*S,-16),2.14,2.76,1.42,10,9);
			}
			M.Bend(Ivory,V(19,2*S,5),V(Snout-5,5*S,-4),V(Snout,7*S,-16),3.27,2.16,1.3);
			if(S>0) M.Bend(Marrow,V(Snout+1.2,0,-15),V(Snout+2.,0,-10),V(Snout-4,0,-4),.44,.59,.28);
			// Narrow maxilla, arch beneath each cheek and the ragged edge of a torn masseter.
			M.Bend(Marrow,V(18,16*S,-6),V(Snout-8,12*S,-8),V(Snout-6,11*S,-17),1.98,1.39,.62);
			for(int K=0;K<4;++K)
			{
				const V Root(4+K*2,(19-K)*S,-6);
				M.Bend(Sinew,Root,Root+V(1,S,-7),Root+V(2+K,0,-15-2*K),1.37,.75,.11,5,5);
			}
			for(int K=0;K<5;++K)
			{
				const V JawRoot(Snout-6.-K*1.7,S*(10.3+K*.8),-14.+K*.65);
				M.Bend(K%2?Sinew:Scar,JawRoot,JawRoot+V(-2,S*.4,-4.),V(10,14*S,-26+K),1.04,.57,.19,5,6);
			}
			M.Bend(Scar,V(-3,20*S,1),V(-9,27*S,6),V(-17,(Low?29:42)*S,Low?10:19),4.1,5.36,.1);
			M.Bend(Void,V(-2,23*S,2),V(-4,27*S,6),V(-13,(Low?28:39)*S,Low?9:16),2.7,2.83,.06);
			if(!B.Ghoul && !B.Grave)
			{
				// Sparse locks rooted along the cranium, arching over the temples
				// then hanging free of the moving jaw.
				for(int K=0;K<11;++K)
				{
					const double Jitter=sin(3.82*K+S);
					if(Crawler)
					{
						const V Root=Cranium(S*(.88+.122*K),.86+.32*Jitter);
						CrawlerHair(M,Root,S,K);
						continue;
					}
					const V Start=Cranium(S*(.71+.093*K),.69+.34*Jitter);
					const V Knot(12.-2.35*K,S*(24.+3.*Jitter),9.+3.*Jitter);
					const V Tip(7.-K*3.+9.*Jitter,S*(27.+6.*cos(K*2.3)),(Low?-43.:-30.)+15.*Jitter);
					const C Tone=K%4?Mane:C(41,33,28);
					M.Bend(Tone,Start,(Start+Knot)*.5+V(5,5*S,6),Knot,.49,.81,.66,5,7);
					M.Bend(Tone,Knot,(Knot+Tip)*.5+V(-5*Jitter,4*S,-1),Tip,.67,.54,.035,5,7);
				}
				M.Bend(Sinew,V(15,17*S,-4),V(17,16*S,-13),V(12,17*S,-26),1.58,.87,.14,6,7);
				M.Bend(Scar,V(9,21*S,-2),V(14,18*S,-8),V(12,17*S,-19),1.31,.81,.19,6,6);
			}
			for(int J=0;J<(B.Ghoul || Crawler?0:B.Grave?36:16);++J)
			{
				const double H=J*.39;
				if(B.Grave)
				{
					const V Start(-2.+12.*FMath::Cos(H),S*(2.+9.*FMath::Sin(H)),29.);
					const V Temple(15.*FMath::Cos(H),S*(23.+4.*FMath::Sin(H)),11.);
					const V Tip(-17.+29.*FMath::Cos(H),S*(30.+8.*FMath::Sin(H*3.)),-42.-25.*FMath::Cos(H*2.3));
					M.Bend(Mane,Start,(Start+Temple)*.5+V(4,S*6,7),Temple,1.37,1.8,1.4,6,8);
					M.Bend(Mane,Temple,(Temple+Tip)*.5+V(5,S*6,-1),Tip,1.67,1.13,.04,6,9);
					if(J%6==0) M.Bend(Mane,Start,V(15,9*S,23),V(23,4*S,8.),.79,.57,.05,5,8);
					continue;
				}
				const V A(-7+7*FMath::Sin(H),S*(17+6*FMath::Cos(H)),17-J);
				M.Bend(Mane,A,V(-12-J,26*S+3*FMath::Sin(H),3-J),V(-22-J*2,S*(24+6*FMath::Sin(J*1.3)),-22-16*FMath::Cos(H*3.)),1.5,1.1,.03,5,7);
			}
			for(int J=0;J<9;++J)
			{
				const double T=(J+.5)/9.;
				const double Offset=FMath::Sin(J*5.81+S*2.);
				const double Snarl=Crawler?1.3+S*2.46*T+.84*Offset:Low?0.:S*1.4*T+.42*Offset;
				const V A(Snout+(Crawler?1.1:-1.)-(Snout-12.)*T*T,S*14.*FMath::Sin(T*1.6),-16.-(Low?0.:4.)+T*4.+Snarl);
				const double L=(B.Ghoul?7.+(J%4):(!Low && J==4)?13.:4.+(J%3))+1.27*Offset;
				M.Bulb(Scar,A,V(2.7,2.3,2.6),8);
				if((B.Grave && S<0 && J==2) || (Crawler && ((S<0 && J==1) || (S>0 && J==5)))) continue;
				if(!Low && J==4)
				{
					const V Tip=A+V(-2.2,1.43*S,S>0?-16.8:-14.1);
					M.Bend(Marrow,A+V(0,0,2),A+V(0,S,-1),A+V(.8,1.5*S,-4),3.27,2.83,2.19,10,5);
					M.Bend(Amber,A,A+V(1.3,2.13*S,-7),Tip,2.83,1.83,.13,12,9);
					continue;
				}
				M.Bend(Crawler?C(214,190,148):J%3?Amber:Ivory,A,A+V(1,Offset*.47,-L*.55),A+V(Offset,.87*Offset,-L),
					1.74,1.32+Offset*.23,Low&&!B.Ghoul?.76:.05,8,4);
			}
		}
		for(int I=0;I<3;++I)
		{
			V Prev=Cranium((I-1)*.45,.27);
			for(int K=1;K<11;++K)
			{
				const double H=.27+K*.085;
				const double A=(I-1)*(.45+.22*H)+.07*FMath::Sin(K*4.8+I);
				const V Q=Cranium(A,H)+V(.12,0,.1);
				M.Fibre(Scar,Prev,Q,.25,.18);
				if(K==4+I) M.Fibre(Scar,Q,Cranium(A+.24,H+.14),.22,.07);
				Prev=Q;
			}
		}
	}

	// Taper the deer rostrum past the eye line. Use the same deformation on
	// the jaw so the upper and lower canine rows meet when the bite closes.
	void DeerMuzzle(FSculpt& M,bool Lower)
	{
		const double Stretch=Lower?.41:.54,Drop=Lower?.11:.43;
		for(int I=0;I<M.P.Num();++I)
		{
			V& Q=M.P[I];
			if(Q.X<=24.) continue;
			const double Along=Q.X-24.,Width=1.-.012*Along;
			V& Normal=M.N[I];
			Normal.Y/=Width;
			Normal.X=(Normal.X+.012*Q.Y*Normal.Y+Drop*Normal.Z)/(1.+Stretch);
			Normal.Normalize();
			Q=V(Q.X+Stretch*Along,Q.Y*Width,Q.Z-Drop*Along);
		}
	}

	void Jaw(FSculpt& M,bool Low,bool Crawler)
	{
		const double Length=Crawler?30.:Low?26.:44.;
		if(Crawler)
		{
			M.Bulb(Marrow,V(28,0,-15),V(5.4,10,6.3),14);
			M.Bend(Sinew,V(30,-4,-19),V(30,-5,-27),V(34,-3,-37),1.37,.78,.08,6,6);
		}
		M.Bulb(Scar,V(Length-3,0,-13),V(5,12,5),16);
		M.Bulb(Sinew,V(Length*.57,0,-10),V(Length*.39,10,4),16);
		M.Bend(C(69,14,15),V(6,0,-8),V(Length*.56,0,-6),V(Length-5,0,-10),4.1,5.08,2.89,12,8);
		for(int S:{-1,1})
		{
			M.Bend(Crawler?Ivory:Marrow,V(0,18*S,0),V(Length*.44,16*S,-12),V(Length,7*S,-13),4.5,3.32,3.5,14,9);
			for(int J=0;J<8;++J)
			{
				const double T=(J+.5)/8.;
				const V A(Length-2.-(Length-10.)*T*T,S*14.*FMath::Sin(T*1.6),-11.);
				const double L=(!Low && J==4)?10.:4.+(J%2)+.83*FMath::Cos(S+J*3.5);
				M.Bulb(Sinew,A,V(1.94,1.85,1.65),6);
				M.Bend(Crawler?C(204,171,122):J%3?Ivory:Marrow,A,A+V(1,0,L*.6),A+V(.55,.61*FMath::Sin(J*2.7),L),1.58,1.18,.13,7,4);
			}
			M.Bend(Sinew,V(Length-3,8*S,-16),V(Length,9*S,-20),V(Length,7*S,-25+S*3),.76,.48,.06,6,5);
		}
	}
	// An atrophied second body is bound across the pale ghoul's shoulders.
	void Burden(FSculpt& M,const FBody& B)
	{
		const C Pale(154,105,91),Light(175,131,114),Hurt(66,20,15);
		const V A=B.Shoulder;
		M.Bend(Pale,B.Hip,B.Hip+V(40,0,24),A,24,35,28,28,16);
		M.Bend(Pale,A,A+V(27,0,3),B.Skull,26,20,14,22,14);
		M.Bulb(Hurt,A+V(-32,0,13),V(47,34,24),24,-.21);
		M.Bulb(Pale,A+V(-45,7,25),V(34,23,18),24,.21);
		for(int I=0;I<6;++I)
		{
			const V Joint=A+V(-5-10*I,3*FMath::Cos(2.1*I),29+7.*FMath::Sin(.7*I));
			M.Bulb(Marrow,Joint,V(10.,8.,8.),12);
			M.Bend(Ivory,Joint,Joint+V(-4,0,10),Joint+V(-13,0,17+3*FMath::Sin(1.6*I)),5.,3.2,.05);
		}
		for(int S:{-1,1})
		{
			M.Bulb(Light,A+V(3,S*33,2),V(23,27,21),22);
			M.Bulb(Pale,A+V(-18,S*17,-18),V(39,26,24),24,-.56);
			M.Bend(Light,A+V(25,S*4,7),A+V(16,S*22,13),A+V(4,S*45,13),9,13,9,16,12);
			M.Chain(A+V(3,S*18,25),A+V(9,S*33,-19),A+V(-27,S*21,-57),15,1.14);
			M.Chain(A+V(-29,S*6,43),A+V(-19,S*37,22),A+V(3,S*18,25),11);
			for(int I=0;I<6;++I)
			{
				const V P=A+V(4-I*5.,S*35,-20-I*3.);
				M.Bend(Scar,P,P+V(10,-S*8,-6),P+V(15,-S*26,-8),3.,1.8,1.);
				M.Bend(Hurt,A+V(2+I*3,S*23,20),A+V(21,S*(27+I*3),10),P,.76,1.,.13);
			}
			for(int I=0;I<11;++I)
			{
				const V P=B.Hip+V(I*4.,S*(16.+9.*FMath::Sin(I*.79)),12.);
				M.Bend(Roots,P,P+V(-6,8*S,-26),P+V(2,6*S,-43.-17.*FMath::Sin(I*3.8)),4.,2.8,.07);
			}
		}
		const V Shoulder=A+V(-42,19,26),Elbow=A+V(-63,58,13),Palm=A+V(-61,94,21);
		M.Bend(Pale,Shoulder,Shoulder+V(-5,17,2),Elbow,13.,10.,5.,15,8);
		M.Bend(Scar,Elbow,Elbow+V(3,18,6),Palm,6.,4.,3.1,12,9);
		M.Bulb(Pale,Palm,V(6.,9.,5.));
		for(int I=-2;I<3;++I)
		{
			const V Tip=Palm+V(6*I,12,-14);
			M.Bend(Scar,Palm+V(2*I,1,1),Palm+V(5*I,11,-2),Tip,2.1,1.8,1.);
			M.Bend(Roots,Tip,Tip+V(0,-3,-5),Tip+V(0,-8,-6),1.41,.82,.04);
		}
		M.Chain(Elbow,Elbow+V(9,-11,-23),A+V(-41,14,18),11);
		M.Chain(A+V(-21,-20,-54),A+V(-9,4,-70),A+V(-28,20,-52),10);
	}

	void ChestCage(FSculpt& M,const FBody& B,bool Low)
	{
		if(B.Ghoul){ Burden(M,B); return; }
		const V Up=(B.Shoulder-B.Hip).GetSafeNormal(),Front(Up.Z,0,-Up.X);
		const V Chest=B.Shoulder-Up*26.;
		const C Flesh=Low?C(74,56,44):C(32,20,16);
		const C Rib=B.Grave?Marrow:Low?C(125,97,69):C(88,58,42);
		M.Bulb(Flesh,B.Hip,V(19,29,18),20);
		if(B.Grave)
		{
			// Tattered shroud and roots descend through the earth at the waist.
			for(int J=0;J<29;++J)
			{
				const double H=J*2.*PI/29.;
				const V Out(FMath::Cos(H),FMath::Sin(H),0);
				const V Base=B.Hip+V(8,0,34);
				M.Bend(J%3?Roots:Moss,Base+Out*12.,B.Hip+Out*24.+V(0,0,9),B.Hip+Out*(38.+7.*FMath::Cos(7*H))-V(0,0,19),4.,6.3,1.);
			}
		}
		M.Bend(Roots,B.Hip,B.Hip+Up*36.,B.Shoulder,18,15,23,22,18);
		M.Bulb(Mane,Chest,V(24,35,41),26,FMath::Atan2(Up.X,Up.Z));
		M.Bend(Flesh,B.Shoulder-V(0,43,4),B.Shoulder+V(0,0,4),B.Shoulder+V(0,43,-4),15,21,15,18,12);
		M.Bend(Flesh,B.Shoulder,(B.Shoulder+B.Skull)*.5+V(0,0,5),B.Skull,21,16,13,18,12);
		M.Bend(Rib,Chest-Up*36.+Front*14.,Chest+Front*27.,B.Shoulder+Front*19.,3.,4.5,4.,12,10);
		for(int S:{-1,1})
		{
			for(int I=0;I<9;++I)
			{
				const double H=(I-4.)/5.,R=1.-.45*H*H;
				const V A=Chest+Up*(H*37.);
				const double Twist=FMath::Cos(2.74*I+S);
				const V Side=A+V(0,40*R*S+Twist,Twist*(Low?2.5:1.28));
				const V Sternum=A+Front*(27*R)-Up*(4.+(Low?1.8*Twist:0.))+V(0,2*S,0);
				M.Bend(Rib,A-Front*(24*R)+Up*5.,Side+Up*3.,Sternum,3.4,2.54+.34*Twist,2.14,10,Low?16:19);
				if(!B.Grave)
				{
					// Raised ridges over the costal cartilage, bridged by thin
					// remnants of tissue that leave the spaces between ribs dark.
					const V Arch=A+Front*(23.*R)+V(0,S*R*23.,Twist);
					const V Joint=Sternum+Front*1.3+V(0,S*4.,Twist);
					M.Bend(Low?Ivory:Marrow,Joint,Arch,Side+Up*2.,1.67,1.34,.64,7,8);
					M.Bulb(Rib,Joint,V(2.12,2.68,2.11),8);
					if(I>0) M.Bend(I%2?Scar:Sinew,Arch,Arch-Up*4.+V(0,S*Twist*3.,0),Arch-Up*8.+V(0,4*S,0),1.14,.55,1.19,5,5);
				}
				if(I%2==0) M.Bend(Scar,Sternum,Sternum+V(0,12*S,1)+Front*.7,Sternum+V(0,27*S,7)-Front*6.,1.45,.82,.19,6,6);
				M.Bend(Sinew,Side*.95+A*.05,Side-Up*7.,Side-Up*(13+7*FMath::Cos(I*1.2)),2.39,.97,.05,6,4);
			}
			M.Bend(Rib,B.Shoulder+V(4,43*S,7),Chest+V(0,31*S,0)+Front*18.,Chest+Front*27.-Up*19.,3.77,2.4,1.07);
			if(Low)
			{
				// A broad eroded scapula bridges the ribs and the head of the
				// humerus. Keep the outer edge on the torso side of the pivot.
				const auto At=[&](double X,double Y,double Z){return B.Shoulder+V(X,S*Y,Z);};
				const V Socket=At(1,44,-3);
				const V Collar=At(5,23,13);
				const V Keel=Chest+Front*27.-Up*13.;
				M.Bend(Marrow,At(-16,14,7),At(-6,32,9),Socket,9.4,15.3,12.6,12,8);
				M.Bend(Ivory,At(12,11,10),At(8,33,20+S*2),At(2,51,3),4.1,5.4,4.5,9,7);
				M.Bend(Rib,Socket+V(12,0,0),At(18,34,-8),Keel,5.8,3.4,1.3);
				M.Bend(Marrow,Collar,At(15,25,-3),At(17,34,-8),5.2,1.9,3.1);
				M.Bend(Scar,At(12,18,9),At(17,20,-11),Keel,3.4,1.1,2.7);
				M.Bend(Sinew,At(16,34,-7),At(11,36,-19),At(9,39,-30+5*S),3.3,1.27,.1,6,5);
				if(!B.Grave)
				{
					// Deltoid remnant pulled into the collar, leaving two open
					// hollows above the surviving strips of pectoral muscle.
					M.Fascia(C(121,83,61),At(6,45,3),At(13,36,9),At(9,27,16),
						V::UpVector,V(9,5.3,7),4.4);
					M.Fascia(C(109,60,45),At(14,33,-7),At(18,28,-12),At(15,20,-15),
						V::UpVector,V(6,1.7,4),1.85);
					M.Fascia(Marrow,At(10,43,-2),At(14,39,-10),At(12,28,-16),
						V(0,S,0),V(5,2.2,4.5),1.7);
					// Short flared lateral processes break the outline on each
					// side of the tall dorsal ridge, with torn fascia between.
					V Last=Collar;
					for(int K=0;K<4;++K)
					{
						const V Root=At(-2-3*K,42-7*K,7);
						const V Fork=At(-7-6*K,56-7*K,15+6*K+3*S);
						const V End=At(-16-8*K,73-11*K,20+10*K+5*FMath::Cos(K*3.+S));
						M.Bend(Marrow,Root,Fork,End,8.3,4.5,3.1,9,6);
						M.Bulb(Ivory,End,V(5.1,4.1,3.5),8);
						M.Fascia(Scar,End,(End+Last)*.5+V(3,0,-7),Last,
							V::UpVector,V(4.7,1.24+K*.42,4.2),1.3);
						M.Bend(Mane,End,(End+Socket)*.5+V(3,6*S,-21),Socket,.91,1.32,.64,5,6);
						Last=End;
					}
				}
			}
			else
			{
				const V Base=B.Shoulder+V(0,35*S,8);
				for(int K=0;K<5;++K)
				{
					const V Root=Base+V(-3*K,S*(K*3-6),-2);
					const V Fork=Root+V(-12,11*S,14.+9.*sin(1.94*K+S));
					const V End=Fork+V(-17,15*S,4.+11.*cos(2.12*K));
					M.Bend(Roots,Root,Fork,End,3.1,1.47,.08,7,7);
					M.Bend(Scar,Fork,Fork+V(1,8*S,9),Fork+V(-5,16*S,13),1.79,.78,.08,5,5);
					M.Bend(Mane,End,(End+Base)*.5+V(3,4*S,-17),Base,.61,.39,.66,5,7);
				}
			}
			for(int I=0;I<(Low?9:16);++I)
			{
				V A=B.Shoulder+V(18-I*2,S*(8+I*1.72),14.);
				M.Bend(Mane,A,A+V(-10,S*5,7),A+V(-23-I,S*11,1+10*FMath::Sin(I*3.34)),3.4,2.4,.04,6,5);
			}
		}
		V PreviousTip=B.Hip;
		for(int I=0;I<11 && !B.Grave;++I)
		{
			const double R=FMath::Sin((I+1)*PI/12.);
			const V A=Chest+Up*(I*9.-49.)-Front*(12.+13.*R);
			const V Tip=A+V(-12,(Low?14.:4.)*FMath::Sin(I*3.8),10+R*R*(Low?62.:34.));
			M.Bulb(Rib,A,V(9,10,7),Low?10:12);
			M.Bend(Low?Marrow:Roots,A,A+V(-6,0,Low?14+R*18:10),Tip,7,4.6,Low?3.1:.04,Low?10:12,10);
			if(Low)
			{
				M.Bulb(Ivory,Tip,V(5.5,4.7,3.7),9);
				M.Bend(Ivory,A+V(5,0,0),A+V(0,1,14+R*18),Tip+V(2,0,0),2.31,1.74,.77,6,7);
				if(I) M.Bend(Roots,PreviousTip,(PreviousTip+Tip)*.5+V(-3,0,-12*R),Tip,2.4,.84,2.1,5,6);
				PreviousTip=Tip;
			}
			for(int S:{-1,1})
			{
				M.Bend(Rib,A,A+V(-8,11*S,8),A+V(-23,21*S,10+15*R),4.,2.5,.1);
				M.Bend(Mane,Tip,A+V(0,12*S,3),A+V(8,21*S,-17),1.27,.86,.03,6,9);
			}
		}
	}

	// Two bowed shafts expose the gap between the radius and ulna. The
	// shoulder retains a broader mass with a split under the deltoid.
	void CrawlerArm(FSculpt& M,V A,V D,double R,bool Lower)
	{
		const double S=A.Y>0.?1.:-1.;
		const V Axis=(D-A).GetSafeNormal();
		const V Across=(Lower?V(0,S,0):V::UpVector);
		const V Span=(Across-Axis*V::DotProduct(Axis,Across)).GetSafeNormal()*R;
		const V Front=V::CrossProduct(Axis,Span)*S;
		const auto At=[&](double T,double W,double H){return FMath::Lerp(A,D,T)+Span*W+Front*H;};
		const C Cortex(135,106,76),Ligament(85,43,31);
		M.Bulb(Ligament,A,V(1.09,1.16,1.14)*R,14);
		M.Bulb(Marrow,D,V(.74,.87,.76)*R,12);
		if(!Lower)
		{
			M.Bend(Ligament,A,At(.21,.04,0),At(.55,0,-.2),R,R*1.14,R*.31,14,9);
			M.Bend(Cortex,At(-.04,.6,.62),At(.17,.79,.83),At(.5,.28,.59),R*.42,R*.38,R*.14);
		}
		for(int Side:{-1,1})
		{
			const V Root=At(0,Side*.56,0),Mid=At(.48,Side*.73,.06),End=At(1,Side*.36,0);
			M.Bend(Side>0?Cortex:Ligament,Root,Mid,End,.69*R,.35*R,.48*R,12,11);
			M.Bend(Marrow,Root+Front*.44,At(.41,.66*Side,.38),End+Front*.32,.25*R,.17*R,.21*R,7,8);
			M.Bend(Sinew,At(.12,Side*.74,.5),At(.6,Side*.52,.32),At(.96,Side*.22,.49),R*.19,R*.09,R*.16,6,7);
			M.Bulb(Cortex,At(.018,Side*.81,.29),V(.64,.55,.67)*R,10);
			M.Bend(Cortex,At(.02,.48*Side,.91),At(.21,.87*Side,.54),At(.38,Side*.78,.34),R*.26,R*.21,.41);
		}
		// Long flexor and opposing extensor insert independently on this
		// segment. Nothing spans the elbow, even at maximum attack reach.
		const C Muscle(108,57,44),FasciaEdge(144,117,87);
		const double Split=Lower?.31+.025*S:.45+.031*S;
		M.Fascia(Muscle,At(.03,-.27,.42),At(Split,-.63,.49),At(.92,-.43,.15),
			Span,V(.73,.56,.13)*R,.41*R);
		M.Fascia(Ligament,At(.06,.27,-.16),At(Split,.8,-.13),At(.86,.49,.16),
			Span,V(.61,.53,.18)*R,.48*R);
		M.Fascia(FasciaEdge,At(.07,-.34,.73),At(Split,-.56,.89),At(.79,-.48,.32),
			Span,V(.23,.105,.06)*R,.075*R);
		M.Fascia(Cortex,At(.11,.69,.41),At(Split,.12,.6),At(Split+.12,-.69,.56),
			Axis,V(.76,.22,.46)*R,.19*R);
		M.Fascia(Marrow,At(.54,-.65,.28),At(.65+.025*S,.06,.19),At(.71,.59,.24),
			Axis,V(.45,.125,.36)*R,.14*R);
		M.Fascia(Muscle,At(.76,-.56,.16),At(.83,.14,.29),At(.94,.47,.26),
			Axis,V(.52,.34,.42)*R,.22*R);
		M.Fascia(FasciaEdge,At(.8,-.59,.28),At(.86,.12,.48),At(.96,.46,.34),
			Axis,V(.26,.096,.23)*R,.12*R);
		const V Loose=At(.39,-.78,.43);
		M.Bend(Roots,Loose,Loose+V(-3,S*2,-11),Loose+V(-4,S,-22+S*5),2.7,1.12,.05);
	}

	void Limb(FSculpt& M,V A,V D,double R,const FBody& B,bool Lower)
	{
		const V Axis=(D-A).GetSafeNormal();
		V X,Y;
		Axis.FindBestAxisVectors(X,Y);
		const C Flesh=B.Ghoul?C(144,98,85):B.Low?C(75,53,42):C(32,20,17);
		const C Tendon=B.Ghoul?C(164,114,97):B.Low?Marrow:C(64,38,29);
		const V Bend=X*(Lower?-.26:.28)*R+Y*(.18*R);
		M.Bulb(Flesh,A,V(R*1.06,R*1.11,R*1.13),18);
		// The forearm thickens just beyond the elbow and tapers into wrist tendons.
		const V Peak=FMath::Lerp(A,D,Lower?.31:.46)+Bend;
		M.Bend(Flesh,A,Peak,D,R*.93,R*(Lower?.94:1.02),R*.59,22,16);
		for(int J=0;J<7;++J)
		{
			const V Out=X*FMath::Cos(J*.898)+Y*FMath::Sin(J*.898);
			const V Middle=Peak+Out*R*(.99+.1*FMath::Sin(2.1*J));
			const V Twist=V::CrossProduct(Axis,Out)*R;
			M.Bend(J%3?Tendon:Sinew,A+Out*R*.68-Twist*.31,Middle,D+Out*R*.47+Twist*.34,R*.15,R*.17,R*.079,8,9);
			M.Bend(Scar,A+Out*R*.81,Middle+Twist*.15,D+Out*R*.65,.5,.72,.09,5,8);
			if(J%2)
			{
				const V Knot=Middle+Out*R*.16;
				M.Bend(Sinew,Knot-Twist*.28+Axis*3.,Knot,Knot+Twist*.24-Axis*5.,.18,.64,.08,5,5);
				M.Fibre(Scar,Knot,Knot+Axis*9.+Twist*.14,.53,.08);
			}
			if(R>9. && !B.Ghoul)
			{
				const V Fork=A+(D-A)*(.065*J)+V(0,0,R*.47);
				M.Bend(Roots,Fork,Fork+V(-3,Out.Y*R,1.14*R),Fork+V(-12,Out.Y*R*1.7,R*(2.+.76*FMath::Cos(double(J)))),R*.29,R*.14,.05);
				M.Bend(Mane,Middle,Middle+V(-5,2,-13),Middle+V(-7,4,-18-10*FMath::Cos(double(J))),1.32,.75,.04);
			}
		}
		if(Lower)
		{
			const V P=FMath::Lerp(A,D,.77);
			M.Fibre(Roots,P,P+Axis*4.,R*.92,R*.85);
			if(B.Low && R<6.)
			{
				// Alternating iron links hang from the vestigial wrists.
				for(int K=0;K<5;++K)
				{
					const V Horizontal=K%2?V(.94,.34,0):V(-.34,.94,0);
					const V Normal=V::CrossProduct(Horizontal,V::UpVector);
					M.Rings(C(22,23,24),6,14,[&](double Angle,double T)
					{
						const double H=T*2.*PI;
						const V Border=Horizontal*FMath::Cos(H)+V::UpVector*FMath::Sin(H);
						return P+V(1,0,-4.2*K-1.9)+Horizontal*(1.5*FMath::Cos(H))+V::UpVector*(2.93*FMath::Sin(H))
							+.53*(Border*FMath::Cos(Angle)-Normal*FMath::Sin(Angle));
					});
				}
			}
			for(int I=0;I<3;++I)
			{
				const V Q=A+(D-A)*(.21*I);
				M.Bend(Tendon,Q,Q+V(-R,0,R*.6),Q+V(-2*R,0,1.53*R),R*.46,R*.26,.04);
			}
			M.Bend(Mane,P,P+V(0,0,-16),P+V(-4,1,-24),2.,1.,.04);
		}
	}
	// Spineback carries its weight on the tips of the leading claws. Lay the
	// thumb against the inner edge and fan the other digits out from the wrist.
	void CrawlerGrip(FSculpt& M,double Side)
	{
		const auto P=[Side](double X,double Y,double Z){return V(X,Y*Side,Z);};
		const C Bone(141,115,86),Skin(91,56,40),Horn(44,31,24);
		M.Bulb(Skin,P(6,0,-1.7),V(12,10,5.9),12,.11);
		M.Bulb(Marrow,P(4,-7,-3),V(7.3,5.6,4.9),10,.28);
		// Each row describes the knuckle, the first bend, the nail bed
		// and its contact point, in centimetres relative to the wrist.
		struct FDigit
		{
			V Base,Joint,Nail,Tip;
			double Size;
		};
		const FDigit Fingers[]={
			{P(6,-10,-3),P(10,-17,-7),P(11,-21,-13),P(15,-22,-23),1.17},
			{P(18,-7,-1),P(28,-11,-4),P(32,-14,-12),P(35,-13,-23),1.},
			{P(21,-1,-.4),P(32,-2,-3),P(37,-2,-11),P(39,-1,-23),1.07},
			{P(19,5,-1),P(29,8,-4),P(33,10,-12),P(34,11,-23),.96},
			{P(15,10,-3),P(22,15,-6),P(25,18,-14),P(26,19,-23),.82}
		};
		for(const FDigit& Finger:Fingers)
		{
			const V A=Finger.Base,B=Finger.Joint,D=Finger.Nail;
			const double R=Finger.Size;
			const V Start(0,A.Y*.39,.4);
			const V Back=(Start+A)*.5+V(0,0,2.1);
			M.Bend(Skin,Start,Back,A,3.8*R,2.74*R,2.59*R,7,5);
			// Raised extensor cords run into the enlarged metacarpal joints.
			M.Bend(Bone,Start+V(0,0,3.7),Back+V(0,0,2.6),A+V(0,0,1.83),1.3,.83,1.17,5,5);
			M.Bulb(Bone,A,V(3.32,3.09,3.17)*R,8);
			M.Bend(Marrow,A,(A+B)*.5+V(0,0,1.02),B,2.67*R,1.97*R,2.12*R,7,4);
			M.Bulb(Bone,B,V(2.94,2.59,2.63)*R,8);
			M.Bend(Skin,B,(B+D)*.5+V(1.13,0,.52),D,2.35*R,1.84*R,2.16*R,7,4);
			const V Hook=(D+Finger.Tip)*.5+V(1.48,0,.57);
			M.Bend(Horn,D,Hook,Finger.Tip,2.12*R,1.31*R,.06,7,5);
			M.Bend(Marrow,D+V(1.84*R,0,.58),Hook+V(1.27*R,0,.17),Finger.Tip,.58,.41,.04,5,4);
		}
	}
	void Hand(FSculpt& M,int Side,double R,bool Flat,bool Foot,bool Low)
	{
		const V F=Flat?V(1,0,0):V(.44,0,-.9);
		const V Across(0,Side,0);
		const C Palm=Low?Marrow:C(45,24,19);
		M.Bulb(Palm,F*(R*8.),V(12,10,6)*R,14,Flat?0.:1.11);
		for(int J=0;J<5;++J)
		{
			const double D=J-2.;
			const V A=(F*5.+Across*(D*3.))*R;
			const V K=(F*(21.-D*D*1.72)+Across*(D*7.4)+V(0,0,Flat?-2.:1.))*R;
			const V Tip=K+V(Flat?10.:3.,D*Side*2.,Flat?-6.:-14.)*R;
			M.Bend(Palm,A,(A+K)*.5+V(0,0,2),K,3.2*R,2.2*R,2.*R);
			M.Bulb(Palm,K,V(2.94*R),8);
			M.Bend(Palm,K,(K+Tip)*.5+V(2,0,1)*R,Tip,R*2.38,R*1.89,R*1.64);
			M.Bend(Roots,Tip,Tip+V(Flat?5.:-1.,0,-6)*R,Tip+V(Flat?8.:-10.,-D*Side,Foot?-4.:-11.)*R,2.1*R,1.52*R,.05);
		}
	}
}

// Put the highlights on the head joint, never on a shared material slot
// (wet mouths, polished steel and the Warden's lantern use the same slots).
void ADBMonster::DressHunterEyes(USkeletalMeshComponent* Skin)
{
	using namespace ForestHorror;
	const bool Antlered=Rules.Kind==dblade::Species::Wendigo;
	const bool Crawler=Rules.Kind==dblade::Species::Spineback;
	const bool Vanguard=Rules.Kind==dblade::Species::Knight;
	const bool Warden=Vanguard && HordeSite==26;
	const bool Wolf=Rules.Kind==dblade::Species::Wolf;
	const bool Skull=Wolf && Rank==1;
	const bool Ossuary=IsOssuaryHound();
	const bool Orb=Rules.Kind==dblade::Species::Spinner;
	const bool Spriggan=Rules.Kind==dblade::Species::Walker;
	const auto& Ref=Skin->GetSkinnedAsset()->GetRefSkeleton();
	const FName Joint(Antlered || Vanguard || Crawler ? TEXT("headIV"):TEXT("Head"));
	const int32 Head=Ref.FindBoneIndex(Joint);
	if(Head==INDEX_NONE) return;
	FTransform Bind=Ref.GetRefBonePose()[Head];
	for(int32 I=Ref.GetParentIndex(Head);I!=INDEX_NONE;I=Ref.GetParentIndex(I))
		Bind=Bind*Ref.GetRefBonePose()[I];
	// Bind-space cm from the VI sources. Reject an unexpected head socket
	// rather than floating the highlights on an unrelated mesh.
	const FVector2D Expected=Antlered ? FVector2D(58.236,245.44) :
		Crawler ? FVector2D(108.993,118.515) :
		Ossuary ? FVector2D(80.598,117.173) :
		Orb ? FVector2D(30.576,109.76) :
		Spriggan ? FVector2D(16.281,177.21) :
		Warden ? FVector2D(29.019,195.88) : Vanguard ? FVector2D(32.815,208.86) :
		Skull ? FVector2D(69.69,87.86) : Wolf ? FVector2D(65.,224.) : FVector2D(34.008,86.11);
	const double Scale=Bind.GetLocation().Z/Expected.Y;
	if(Scale<=0. || FMath::Abs(Bind.GetLocation().Y/Scale-Expected.X)>1.) return;
	FSculpt Glints;
	for(double Side:{-1.,1.})
	{
		if(Spriggan)
		{
			// Amber irises nested beneath the raised bark of each brow.
			const V Eye(7.58*Side,48.11,184.69);
			Glints.Cornea(C(156,79,12),Eye+V(0,.9,0),V(2.38,1.22,1.83),-.22*Side);
			Glints.Cornea(C(255,214,89),Eye+V(-.1*Side,1.89,.09),V(1.02,.6,1.11));
			continue;
		}
		if(Crawler)
		{
			// The crawler's wet sockets are separate asymmetric lobes under
			// the brow. Their forward surfaces sit at Y=133.1 cm in bind
			// space. Inset the caps so they intersect the moving head.
			const V Eye=Side<0. ? V(-5.43,132.84,120.02) : V(5.02,132.84,120.84);
			Glints.Cornea(C(63,124,134),Eye,V(1.73,.69,1.11),-.17*Side);
			Glints.Cornea(C(167,216,213),Eye+V(-.09,.45,.07),V(.83,.34,.66));
			continue;
		}
		if(Vanguard)
		{
			// The imported glow sits inside the faceplate. Follow the bronze
			// visor rim on each helmet with tapered, recessed slits.
			const V A=Warden ? V(2.*Side,56.9,196.) : V(2.7*Side,65.8,208.9);
			const V B=Warden ? V(5.8*Side,55.7,197.7) : V(7.*Side,65.,210.8);
			const V D=Warden ? V(10.*Side,51.5,199.4) : V(11.7*Side,60.4,212.2);
			Glints.Fascia(Warden?C(221,77,13):C(93,149,205),A,B,D,V::UpVector,V(.18,1.13,.06),.42);
			Glints.Cornea(Warden?C(255,181,47):C(153,212,250),B+V(0,.35,0),V(1.27,.42,.71),-.36*Side);
			continue;
		}
		if(Wolf)
		{
			if(Ossuary)
			{
				// Centre on the iris UV pole, not the foremost point of
				// the eyeball. Each pole tilts outwards by about 25 degrees.
				const V Pole(19.76*Side,108.636,126.34);
				const V Axis=V(.4196*Side,.9077,0.).GetSafeNormal();
				const FQuat Tilt=FQuat::FindBetweenNormals(V::RightVector,Axis);
				const int32 First=Glints.P.Num();
				Glints.Cornea(C(22,68,113),V(0,-.22,0),V(2.21,.83,1.83));
				Glints.Cornea(C(111,189,223),V(-.09*Side,.42,.075),V(.98,.41,.87));
				for(int32 I=First;I<Glints.P.Num();++I)
				{
					Glints.P[I]=Pole+Tilt.RotateVector(Glints.P[I]);
					Glints.N[I]=Tilt.RotateVector(Glints.N[I]);
				}
				continue;
			}
			// A narrow warm catchlight under the Demon brow and a round
			// blue-white iris in the Skull Hound's deeper bony socket.
			const V Eye=Skull ? V(12.86*Side,92.36,95.) : V(17.36*Side,107.28,226.54);
			Glints.Cornea(Skull?C(55,125,157):C(192,95,24),Eye,
				Skull?V(1.94,.98,1.8):V(2.95,1.03,1.48),-.29*Side);
			Glints.Cornea(Skull?C(164,225,247):C(244,198,113),Eye+V(-.14*Side,.84,.11),
				Skull?V(1.05,.53,.94):V(1.17,.46,.73),-.29*Side);
			continue;
		}
		if(Antlered)
		{
			// The wet surface peaks at Y=80.19 cm, then recedes laterally.
			// Seat a single iris against it with only the pupil at full glow.
			const V Eye(5.41*Side,80.35,249.44);
			constexpr int Sides=16;
			const int First=Glints.Paint.Num();
			const C Iris[]={C(127,194,230),C(102,165,211),C(29,81,147),
				C(6,28,75),C(2,10,27),C(0,3,10),C(0,0,1)};
			Glints.Rings(C(1,2,4),Sides,UE_ARRAY_COUNT(Iris)-1,[&](double Angle,double Row)
			{
				const double R=.001+.999*Row;
				const double X=R*FMath::Cos(Angle)*1.31;
				return Eye+V(X,-.19*Side*X-.62*R*R,1.08*R*FMath::Sin(Angle));
			});
			for(int I=First;I<Glints.Paint.Num();++I) Glints.Paint[I]=Iris[(I-First)/Sides];
			continue;
		}
		// Bind-space centres and transverse radii of each wet iris.
		// The Orb's sockets sit closer together and higher on its face.
		struct FIris { double X,Y,Z,Radius; };
		constexpr FIris SpikedEyes[]={{4.86,92.15,94.52,2.1},{13.59,88.58,91.78,1.33},
			{22.23,81.60,97.24,1.05},{10.81,85.66,101.49,1.}};
		constexpr FIris OrbEyes[]={{4.09,83.58,115.16,2.03},{11.41,80.14,114.95,1.29},
			{18.64,74.55,119.66,1.01},{9.06,77.69,122.99,.97}};
		// The old pupil was inside the opaque cornea. Paint a single
		// convex surface from catchlight to rim. The scout's eyes are
		// moon-white, while the Webspinner retains its amber iris.
		const C Ice[]={C(213,238,255),C(158,206,226),C(82,145,168),C(21,62,78),C(3,12,18),C(0,1,2)};
		const C Honey[]={C(254,225,144),C(236,158,47),C(173,81,9),C(68,25,2),C(12,4,1),C(1,0,0)};
		const auto& Iris=Orb ? Honey : Ice;
		constexpr int Sides=12;
		for(int32 J=0;J<4;++J)
		{
			const auto& Eye=Orb ? OrbEyes[J] : SpikedEyes[J];
			const V P(Eye.X*Side,Eye.Y,Eye.Z);
			const int First=Glints.Paint.Num();
			Glints.Rings(C(1,2,4),Sides,UE_ARRAY_COUNT(Ice)-1,[&](double Angle,double Row)
			{
				// Clear both raised flecks on the VI wet section, then
				// roll the edge back inside the black socket.
				const double R=.001+.999*Row,R2=R*R;
				const double X=1.28*R*FMath::Cos(Angle)-.13*(1.-R);
				const double Z=1.18*R*FMath::Sin(Angle)+.12*(1.-R);
				return P+Eye.Radius*V(X,.92-.19*R2-.98*R2*R2*R2,Z);
			});
			for(int I=First;I<Glints.Paint.Num();++I) Glints.Paint[I]=Iris[(I-First)/Sides];
		}
	}
	for(V& P:Glints.P) P=Bind.InverseTransformPosition(P*Scale);
	for(V& N:Glints.N) N=Bind.InverseTransformVectorNoScale(N);
	auto* Caps=NewObject<UProceduralMeshComponent>(Skin->GetOwner());
	Caps->SetupAttachment(Skin,Joint);
	Caps->SetCanEverAffectNavigation(false);
	Caps->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Caps->SetCastShadow(false);
	Caps->SetCullDistance(3600.f);
	Glints.Bake(Caps,V::ZeroVector,1);
	Caps->RegisterComponent();
	if(Vanguard || Wolf || Crawler || Spriggan)
	{
		UE_LOG(LogTemp,Display,TEXT("Hunter eyes: %s on %s"),*Skin->GetSkinnedAsset()->GetName(),*Joint.ToString());
	}
	else
	{
		UE_LOG(LogTemp,Display,TEXT("%s"),Antlered ? TEXT("AntlerVI: paired iris caps on headIV") : TEXT("SpiderVI: eight iris caps on Head"));
	}
}

// The imported quadruped and spider face +Y in their reference skeletons.
// Bake their ornaments once in bone space, then let the pose carry them.
void DressForestHunter(UPoseableMeshComponent* Rig,bool Wolf)
{
	using namespace ForestHorror;
	FSculpt Detail,Reflection;
	const auto& Skeleton=Rig->GetSkinnedAsset()->GetRefSkeleton();
	auto BindPose=[&](int Index)
	{
		FTransform Bind=Skeleton.GetRefBonePose()[Index];
		for(int I=Skeleton.GetParentIndex(Index);I!=INDEX_NONE;I=Skeleton.GetParentIndex(I))
			Bind=Bind*Skeleton.GetRefBonePose()[I];
		return Bind;
	};
	auto Attach=[&](FName Joint,float Distance=3250.f)
	{
		const int Index=Skeleton.FindBoneIndex(Joint);
		if(Index==INDEX_NONE){ Detail=FSculpt(); Reflection=FSculpt(); return; }
		const FTransform Bind=BindPose(Index);
		for(V& Point:Detail.P) Point=Bind.InverseTransformPosition(Point);
		for(V& Normal:Detail.N) Normal=Bind.InverseTransformVectorNoScale(Normal);
		auto* Trim=NewObject<UProceduralMeshComponent>(Rig->GetOwner());
		Trim->SetupAttachment(Rig,Joint);
		Trim->SetCanEverAffectNavigation(false);
		Trim->SetGenerateOverlapEvents(false);
		Trim->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Trim->SetCullDistance(Reflection.P.IsEmpty()?Distance:4900.f);
		Trim->SetCastShadow(false);
		Detail.Bake(Trim,V::ZeroVector);
		if(!Reflection.P.IsEmpty())
		{
			for(V& Point:Reflection.P) Point=Bind.InverseTransformPosition(Point);
			for(V& Normal:Reflection.N) Normal=Bind.InverseTransformVectorNoScale(Normal);
			Reflection.Bake(Trim,V::ZeroVector,1);
			// Keep M_Painted_eye's vertex emission. The lantern material
			// clips the entire iris to a white disc in night exposure.
		}
		Trim->RegisterComponent();
	};
	if(Wolf)
	{
		// The imported bristle shell continues 11 cm through the soles and
		// obscures the paw joints. Keep the complete skinned hide underneath.
		const int32 Bristles=Rig->GetMaterialIndex(TEXT("lbm_hair"));
		if(Bristles!=INDEX_NONE)
		{
			// Target the material directly, regardless of section order in a LOD.
			for(int32 LOD=0;LOD<Rig->GetNumLODs();++LOD)
				Rig->ShowMaterialSection(Bristles,INDEX_NONE,false,LOD);
		}
		// The lone hunter and outriders have furred faces. Older pack
		// animals retain the full ivory mask behind the first rank.
		const auto* Hunter=Cast<ADBMonster>(Rig->GetOwner());
		const bool Furred=Hunter && (Hunter->HordeSite==INDEX_NONE || Hunter->Rank==0);
		const C Brow(111,83,62),Ruff(43,36,35),Hide(39,30,29),Ridge(77,60,51);
		// Flatten each lock along the skin and split its tip. Unequal
		// comb lengths break up parallel rows without adding more shells.
		auto GuardHair=[&](C Shade,V A,V Mid,V Tip,double Width,double S,int Strand)
		{
			const V Axis=(Tip-A).GetSafeNormal();
			const V Across=V::VectorPlaneProject(V::UpVector,Axis).GetSafeNormal();
			const V Out=Axis^Across;
			const double Bend=FMath::Sin(Strand*2.41+S);
			const V Bow=Mid-(A+Tip)*.5;
			Detail.Rings(Shade,7,5,[&](double Angle,double T)
			{
				const double Edge=FMath::Cos(Angle);
				const double U=T*(.92+.074*FMath::Sin(Angle*3.+Strand)+.07*Bend);
				const double Sweep=4.*U*(1.-U);
				const double W=Width*(1.-.94*T*T);
				const double Fold=FMath::Sin(Angle)*(.42+.16*FMath::Cos(Angle*3.+Strand));
				return FMath::Lerp(A,Tip,U)+Bow*Sweep+
					Across*(Edge*W+Bend*T*T*2.)+Out*(W*Fold-.68*Sweep*S);
			});
		};
		// The two planes of the nose meet at a recessed vertical groove. A
		// dark muzzle leaves the cheekbone and amber eye as the brightest areas.
		Detail.Bulb(C(17,13,13),V(0,119.25,87.88),V(3.75,2.63,2.24),14);
		Detail.Bend(Void,V(0,121.74,88.5),V(0,121.42,86.4),V(0,119.4,83.7),.23,.29,.08,5,4);
		const C Skull(169,147,116);
		if(!Furred)
		{
			// Exposed frontal bone narrows abruptly between the sockets and
			// continues down the nasal bridge. The dark tip of the nose stays clear.
			Detail.Rings(Skull,16,14,[](double Angle,double T)
			{
				const double X=FMath::Cos(Angle),Z=-FMath::Sin(Angle);
				const double Orbit=FMath::SmoothStep(.26,.56,T);
				const double Dome=FMath::Sin(PI*FMath::Min(T/.72,1.));
				const double Width=(6.6+4.4*Dome)*(1.-Orbit)+(3.25-1.7*T)*Orbit;
				const double Crown=4.3*Dome+1.85*(1.-T);
				const double Seam=.68*FMath::Max(0.,Z)*FMath::Max(0.,1.-4.*FMath::Abs(X));
				return V(Width*X+.27*FMath::Sin(T*8.),83.+34.*T,
					99.-10.*T+3.45*Dome+9.*T*(1.-T)+(.91+Crown)*Z-Seam+.42*X*FMath::Sin(12.*T));
			});
		}
		for(double S:{-1.,1.})
		{
			// The supplied eye is behind the new brow. Carry its amber iris
			// forward between the cheek and the orbital arch on the same rig.
			const V Iris(6.04*S,102.47,95.32);
			Detail.Bulb(Void,Iris-V(0,.57,0),V(3.53,1.48,2.25),12,-S*.26);
			Detail.Cornea(C(149,52,9),Iris,V(2.92,1.14,1.68),-S*.33);
			Reflection.Cornea(Furred?C(255,133,19):C(123,200,248),Iris+V(-.09*S,.65,.05),
				Furred?V(2.32,.97,1.04):V(1.96,1.,1.46),-S*.34);
			Detail.Bulb(Void,Iris+V(-.21*S,1.62,.06),V(.5,.19,.91),8);
			Reflection.Cornea(C(255,252,218),Iris+V(.42,1.63,.47),V(.52,.29,.41));
			Detail.Bend(C(153,89,40),Iris+V(-2.6*S,.47,-1.02),Iris+V(.3*S,.72,-1.72),
				Iris+V(3.12*S,-.19,-.33),.18,.39,.06,6,6);
			// Swept outer ear tufts, one torn short. Keep both on the head rig.
			const V EarTip(S*17.,80.,S>0.?121.:116.);
			Detail.Bend(Ruff,V(7*S,89,99),V(12*S,86,111),EarTip,4.4,3.25,.04,7,6);
			Detail.Bend(C(123,94,66),V(10*S,91,102),V(14.54*S,87,111),EarTip,.78,.62,.04,5,6);
			Detail.Bend(Scar,V(8*S,92,102),V(12*S,89,111),EarTip+V(-S,1,-2),1.6,1.34,.04,6,5);
			Detail.Bend(Mane,V(10*S,86,104),V(15*S,84,109),V(19*S,78,112),2.41,1.35,.03,5,4);
			if(Furred)
			{
				// A split sagittal crest sweeps from the brow to the ear.
				// Keep the nasal bridge pinched between the orbital ridges.
				Detail.Fascia(Ruff,V(1.8*S,103.1,99.7),V(4.8*S,95.4,105.6),
					V(7.9*S,84.4,100.7),V(1,0,0),V(1.25,3.38,1.47),1.67);
				Detail.Bend(Ridge,V(1.5*S,102,100.9),V(3.54*S,95,107.1),
					V(6.4*S,87.8,103.9),.41,.76,.07,6,6);
				// Fit the upper lid to the amber eye. The high outer corner
				// disappears into the mane instead of meeting a bony plate.
				Detail.Bend(Ruff,V(1.3*S,104,96.9),V(6.1*S,102.6,98.9),V(11.3*S,92,101.7),1.32,2.12,2.7,9,6);
				Detail.Bend(Mane,V(2.7*S,103,95.93),V(6*S,103.2,97.09),V(9.45*S,99,98.2),.39,.49,.22,6,6);
				for(int J=0;J<4;++J)
				{
					const V Root(S*(1.8+J*1.84),103.-J*.74,98.+J*.47);
					const V Peak=Root+V(2.6*S,-2.6,2.4+.24*S);
					const V Tip=Root+V((4.1+J*.67)*S,-9.-J*.63,4.7+.92*sin(2.1*J+S));
					Detail.Bend(J%2?C(56,51,49):Ruff,Root,Peak,Tip,.59,1.08,.04,5,4);
				}
				// Swept cheek pad and the rear corner of the lip pull back
				// toward the ear. Teeth stay clear of the moving lower jaw.
				Detail.Fascia(C(51,46,45),V(11*S,89,96),V(10.3*S,98,92.3),V(6.3*S,109,87),
					V(0,0,1),V(2.4,4.03,1.9),2.64);
				Detail.Bend(Mane,V(3.7*S,104,94.1),V(6.5*S,102,92.9),V(11.2*S,96.8,94.2),.36,.62,.07,6,4);
				Detail.Bend(Hide,V(1.5*S,118,85),V(5.33*S,111.3,87.61),V(8.33*S,100.1,90.06),1.87,2.74,1.43,9,7);
				Detail.Bend(Mane,V(.84*S,119.2,84),V(5.67*S,112.1,85.31),V(8.92*S,100.4,88.48),1.17,1.46,.64,8,6);
			}
			else
			{
				Detail.Bend(Skull,V(S,104,96.65),V(6*S,102,98.7),V(11.4*S,93,103),1.52,2.22,1.46,10,7);
				Detail.Bend(Void,V(2.7*S,103,95.93),V(6*S,103.2,97.09),V(9.45*S,99,98.2),.39,.49,.22,6,6);
				Detail.Bend(Ivory,V(2.3*S,103,97.45),V(8*S,99,101),V(11*S,88,105),2.17,2.74,.51,8,7);
				Detail.Bend(Scar,V(2*S,103,94),V(6*S,101.6,92.9),V(10*S,95,94),.59,1.,1.46);
				Detail.Bend(Skull,V(10*S,92,100),V(12.7*S,97,92),V(6*S,108,85),2.37,2.68,1.34);
				Detail.Bend(Ivory,V(11.5*S,98,93),V(7.3*S,102.5,91.6),V(3.5*S,110,89),1.81,1.16,.64,6,5);
				// Wrinkled lip pulled back against the canine, with two ridges
				// following the bridge into the cheek instead of a smooth cone.
				Detail.Bend(Hide,V(1.5*S,118,85),V(4.47*S,112,86.9),V(8*S,101,89.75),1.91,2.35,1.26,10,9);
				Detail.Bend(Ruff,V(.84*S,119.2,84),V(5.2*S,112.1,84.87),V(8.2*S,100.4,87),1.17,1.38,.87,8,7);
			}
			for(int J=0;J<2;++J)
			{
				const V A(S*.38,114.6-J*2.14,91.3+J*1.31);
				Detail.Bend(J==1?Ridge:Ruff,A,A+V(3.3*S,-1.1,-1.53),A+V(5.97*S,-3.84,-3.21),.23,.76,.16,6,5);
			}
			Detail.Bend(Sinew,V(3*S,118,83),V(6*S,109,84),V(8*S,98,87),1.17,1.53,.8);
			Detail.Bulb(Void,V(1.86*S,121.44,88.31),V(1.05,.58,.81),10,-S*.34);
			Detail.Bend(Ruff,V(.62*S,121.61,88.76),V(1.72*S,121.46,89.19),V(3.17*S,120.62,88.18),.23,.39,.18,6,6);
			for(int K=0;K<7;++K)
			{
				const double T=K/6.;
				const V A((3.+4.27*T)*S,117.-K*2.62,83.+3.*T);
				const double L=K==2?10.7+S:3.7+1.4*sin(K*2.7+S);
				if(K==2) Detail.Bulb(Scar,A+V(.44*S,0,.68),V(2.04,2.32,1.86),8);
				Detail.Bend(K==2?Amber:Ivory,A,A+V(S*.61,.57,-L*.53),A+V(.27*S,-L*.24,-L),K==2?1.85:1.,K==2?1.25:.72,.06,7,5);
			}
			for(int K=0;K<10;++K)
			{
				const V A(S*(9.+sin(K*3.6)),97.-K*.85,97.-K*1.38);
				Detail.Bend(K%3?Ruff:Mane,A,A+V(4*S,-6,1.5),A+V(S*(5.+3.*cos(2.1*K)),-14.,-6.+4.*sin(K*1.9)),2.,1.62,.03,5,4);
			}
		}
		Attach(TEXT("head"));
		// Bare neck runs from Y=56 to 86, narrowing from 14 to 10 cm
		// on either side. Sweep the ruff back over the scapula, keeping
		// its roots on the neck so the jaw can still open independently.
		for(double S:{-1.,1.})
		{
			Detail.Fascia(Hide,V(8.4*S,86,92),V(12.7*S,69,86),V(10.6*S,52,72),
				V::UpVector,V(3.6,9.3,5.4),3.2);
			Detail.Fascia(Ruff,V(6.5*S,86,98),V(10.8*S,70,96),V(9.8*S,54,95),
				V::UpVector,V(2.1,5.4,2.8),3.7);
			for(int J=0;J<8;++J)
			{
				const double Flare=sin(2.3*J+.47*S);
				const V A(S*(6.6+4.*sin(.36*J)),83.-J*.85,98.-J*2.9);
				const V B(S*(11.9+3.9*sin(.39*J)),69.+1.7*Flare,98.-J*3.73+Flare);
				const V Tip(S*(14.2+3.*Flare),49.-4.*Flare,97.-J*4.9+2.*Flare);
				Detail.Fascia(J%3?Ruff:Hide,A,B,Tip,V::UpVector,V(2.6,4.2,.07),2.17);
				Detail.Bend(J%2?Mane:Hide,A,B+V(S*1.84,0,.7),Tip,.69,.96,.04,5,6);
			}
			for(int J=0;J<5;++J)
			{
				const V A(S*(2.7+J*.68),82.-5.4*J,98.4);
				const double Lift=6.8+2.3*cos(2.4*J+S);
				Detail.Bend(J%2?Hide:Ruff,A,A+V(S*2.4,-5.,Lift*.62),
					A+V(S*4.4,-14.,Lift),3.52,2.83,.06,7,6);
			}
		}
		Attach(TEXT("neck"));
		// Layers of uneven guard hair flare out over each shoulder.
		for(double S:{-1.,1.})
		{
			// The imported ribs stop abruptly on a smooth red flank.
			// Seat their tips in intercostal muscle beneath the shoulder.
			Detail.Fascia(Hide,V(8.4*S,2,73),V(12.3*S,19,71),V(11.8*S,37,65),
				V::UpVector,V(2.5,3.8,4.2),2.41);
			Detail.Fascia(Ruff,V(7.7*S,4.,89.),V(10.7*S,20.,90.),V(12.1*S,36.,92.),
				V::UpVector,V(1.3,4.1,2.4),2.53);
			for(int I=0;I<4;++I)
			{
				const double Y=4.+I*6.35;
				const double X=11.8+.63*I;
				Detail.Bend(I%2?Scar:Sinew,V((X-2.)*S,Y+4.,89.3),V(X*S,Y,81.6),
					V((X-.35)*S,Y-3.,71.7),1.17,1.57,.52,6,6);
			}
			Detail.Bend(Hide,V(6*S,57,94),V(15*S,47,89),V(14*S,39,68),6.4,5.11,2.3,10,8);
			for(int K=0;K<4;++K)
			{
				const V A(S*(7.+K*.73),58.-K*4.53,94.-K*1.4);
				const V Mid=A+V(10.1*S,-5.2,-7.4);
				Detail.Bend(K%2?Ruff:Ridge,A,Mid,A+V(7.8*S,-3,-22.5),2.65,2.26,.42,7,7);
				Detail.Bend(Scar,Mid+V(1.52*S,0,1.7),Mid+V(2.03*S,-.2,-2.4),Mid+V(.67*S,0,-8.),.24,.63,.08,5,4);
			}
			for(int K=0;K<9;++K)
			{
				const V Base(S*(11.+K*.52),55.-K*1.7,98.-K*2.5);
				const double Curl=sin(2.35*K+S);
				GuardHair(K%3?Ruff:Mane,Base,Base+V(7*S,-5,1.6*Curl),
					Base+V((11.+2.*Curl)*S,-18.-5.*Curl,-10.+6.*Curl),3.95,S,K);
			}
		}
		// A serrated line of exposed vertebrae rises between the shoulders.
		for(int K=0;K<8;++K)
		{
			const V Root(0,9.+K*6.4,95.+6.*sin(K*.36));
			const double Rise=11.+14.*sin((K+.3)*.382)+5.*sin(K*2.28+.4);
			const V Tip=Root+V(3.2*sin(K*3.4),-12.+K*.55+3.7*cos(K*1.93),Rise);
			const V Shaft=Root+V(.71*sin(K*3.4),-3.,Rise*.58);
			Detail.Bulb(Hide,Root+V(0,0,2),V(5.32,5.1,4.1),8);
			Detail.Bend(Ridge,Root,Shaft,Tip,3.58,2.23,.07,9,7);
			Detail.Bend(C(154,119,81),Root+V(2.3,1.1,4),Shaft+V(1.55,1.35,0),Tip,.96,.65,.05,5,6);
			for(double S:{-1.,1.})
			{
				const V Start=Root+V(8*S,0,1.);
				GuardHair(K%3?Ruff:C(88,74,63),Start,Start+V(6*S,-5,2),
					Start+V(12*S,-15,-4+6*sin(K*2.7)),3.6,S,K+9);
				if(K%2)
				{
					const V Spur=Start+V(S*(12.+sin(K*2.27)),-11.,Rise*.68);
					Detail.Bend(Ruff,Start,Start+V(6*S,-2,6),Spur,3.71,2.51,.06,8,6);
					Detail.Bend(Brow,Start+V(5*S,0,5),Start+V(8*S,-4,8),Spur,1.15,.81,.05,5,5);
				}
			}
		}
		Attach(TEXT("chest"));
		// Taper the extensor into the wrist. Derive each insertion from
		// the actual asymmetric bind pose so the paw remains free to flex.
		for(const TCHAR* Prefix:{TEXT("fl"),TEXT("fr")})
		{
			const FName Lower(*FString::Printf(TEXT("%s_lower"),Prefix));
			const FName Foot(*FString::Printf(TEXT("%s_foot"),Prefix));
			const int Elbow=Skeleton.FindBoneIndex(Lower),Wrist=Skeleton.FindBoneIndex(Foot);
			if(Elbow==INDEX_NONE || Wrist==INDEX_NONE) continue;
			const V A=BindPose(Elbow).GetLocation(),D=BindPose(Wrist).GetLocation();
			const V Outer(FMath::Sign(A.X),0,0),Front(0,1,0);
			const V Belly=FMath::Lerp(A,D,.32)+Outer*3.35;
			Detail.Fascia(Hide,A+Outer*1.5,Belly,D+Outer*1.9,Front,V(4.4,5.1,2.26),3.76);
			Detail.Bend(Ruff,A+Outer*3.,Belly+Outer*2.73+Front*1.92,
				D+Outer*3.1,.94,1.31,.32,7,7);
			Detail.Bend(Ruff,A-Front*2.5,A-Front*6.+Outer*1.5,
				A-Front*12.+Outer*3.+V(0,0,4),3.8,2.34,.06,7,6);
			Attach(Lower,2100.f);
			// Authored toes point forward at different angles in the bind
			// pose. Follow each paw's own knuckle line rather than mirroring.
			const double ToeY=D.X>0.?78.8:38.65;
			for(int J=0;J<4;++J)
			{
				const double Spread=J-1.5,Fall=FMath::Abs(Spread);
				const V Knuckle(D.X+Spread*2.73,ToeY-1.5*Fall,8.64-.63*Fall);
				Detail.Fascia(Hide,D+V(Spread*1.1,1.,-3.5),Knuckle+V(0,-3.,.98),
					Knuckle+V(0,1.15,-2.),V::ForwardVector,V(1.31,1.87,1.48),2.35);
				Detail.Bend(Marrow,Knuckle,Knuckle+V(.29*Spread,3.13,-1.3),
					Knuckle+V(.66*Spread,5.82,-5.69),1.37,1.02,.05,7,6);
			}
			Attach(Foot,1650.f);
		}
		// Carry the blunt end of the imported tail into a hooked, tapered
		// point, leaving all four preceding articulated segments free.
		Detail.Bend(Hide,V(4.2,-122,44),V(5.1,-133,42.2),V(6.,-149.,47.7),2.25,1.89,.07,9,10);
		for(int J=0;J<4;++J)
		{
			const V A(4.+J*.39,-119.-J*4.8,45.5-J*.53);
			Detail.Bend(Ruff,A,A+V(0,-1.1,2.4),A+V(0,-3.7,4.8-.6*J),1.41,.94,.05,6,5);
		}
		Attach(TEXT("tail_4"),2350.f);
		// Keep the extra independently posed haunches for lone encounters.
		if(Hunter && Hunter->HordeSite==INDEX_NONE)
		{
			for(const TCHAR* Prefix:{TEXT("bl"),TEXT("br")})
			{
				const FName Thigh(*FString::Printf(TEXT("%s_upper"),Prefix));
				const FName Shin(*FString::Printf(TEXT("%s_lower"),Prefix));
				const int Hip=Skeleton.FindBoneIndex(Thigh),Knee=Skeleton.FindBoneIndex(Shin);
				if(Hip==INDEX_NONE || Knee==INDEX_NONE) continue;
				const V H=BindPose(Hip).GetLocation(),K=BindPose(Knee).GetLocation();
				const V Side(FMath::Sign(H.X),0,0);
				const V Centre=FMath::Lerp(H,K,.43)+Side*6.56;
				Detail.Fascia(Hide,H+Side*4.8+V(0,-2.,7.),Centre,K+Side*4.1,
					V::RightVector,V(4.2,7.8,2.3),3.72);
				Detail.Fascia(Ruff,H+Side*5.2+V(0,2.,4.),Centre+V(0,4.7,1.8),
					K+Side*4.4+V(0,3.,.6),V::RightVector,V(1.2,3.84,1.1),2.97);
				Detail.Bend(Scar,H+Side*7.8,Centre+Side*3.62+V(0,-1.9,0),
					K+Side*5.2,.56,.61,.08,6,7);
				Attach(Thigh,2200.f);
			}
		}
	}
	else
	{
		const bool Slender=Rig->GetSkinnedAsset()->GetName()==TEXT("bark_stalker");
		const C Bark(53,34,33),Edge(119,86,67),Lichen(64,64,43),Horn(83,51,43);
		// Replace the flat amber eye section with recessed, wet lenses.
		// All eight eyes share the existing body attachment and one glow pass.
		const int32 EyeSlot=Rig->GetMaterialIndex(TEXT("lbm_eye"));
		const bool Lens=EyeSlot!=INDEX_NONE && Skeleton.FindBoneIndex(TEXT("body"))!=INDEX_NONE &&
			DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_Painted_eye"));
		if(Lens)
			for(int32 LOD=0;LOD<Rig->GetNumLODs();++LOD)
				Rig->ShowMaterialSection(EyeSlot,INDEX_NONE,false,LOD);
		Detail.Bend(Edge,V(0,51,61),V(0,45,70),V(0,20,76),.62,1.55,.14,8,8);
		for(double S:{-1.,1.})
		{
			const V Ocular[]={{3.2*S,50.45,64.7},{8.2*S,48.75,63.5},
				{5.*S,51.38,60.3},{9.8*S,48.72,59.5}};
			const double Sizes[]={2.1,1.7,1.6,1.3};
			for(int J=0;J<4;++J)
			{
				const V P=Ocular[J];
				const double R=Sizes[J];
				Detail.Bulb(Void,P-V(0,.76,0),V(R*1.43,R*.88,R*1.39),10);
				Detail.Bend(J<2?Edge:Horn,P+V(-R*S,.18,-.7*R),P+V(0,.32,-R*1.24),
					P+V(1.36*R*S,-.56,.31*R),.27,.56,.19,6,5);
				if(Lens)
				{
					Detail.Cornea(C(23,27,29),P,V(1.08,.82,1.05)*R);
					Reflection.Cornea(C(73,108,114),P+V(0,.53*R,0),V(.73,.54,.72)*R);
					Reflection.Cornea(C(178,212,201),P+V(0,.88*R,0),V(.49,.26,.48)*R);
					Reflection.Cornea(C(255,255,243),P+V(-.31,.99,.32)*R,V(.18,.15,.18)*R);
				}
			}
			Detail.Bend(Bark,V(S,42,69),V(9*S,48,68),V(18*S,30,66),2.71,3.3,5.);
			Detail.Bend(Edge,V(3*S,46,68),V(11*S,50,69),V(20*S,33,72),.97,1.29,.04);
			Detail.Bend(Horn,V(2*S,47,68),V(7*S,39,73),V(9*S,31,84),2.41,2.13,.08,8,7);
			Detail.Bend(Edge,V(5*S,45,70),V(8*S,39,74),V(9*S,31,84),.64,.78,.04,5,6);
			Detail.Bend(Bark,V(11*S,47,62),V(16*S,47,57),V(17*S,54,50),4.,3.57,.14);
			Detail.Bend(Edge,V(12*S,48,64),V(18*S,48,58),V(17*S,54,50),.9,1.19,.08,6,6);
			for(int I=0;I<7;++I)
			{
				const V A((14+I)*S,40-I*4,62+2.*cos(2.5*I));
				Detail.Bend(I%2?Bark:Edge,A,A+V(4*S,0,6),A+V(8*S,-5,10+5.*sin(I*1.8)),2.58,1.68,.04,6,4);
			}
		}
		Attach(TEXT("body"));
		// Follow each independently articulated fang and the foremost four
		// tibiae. These small rigid meshes are baked once and culled nearby.
		for(const TCHAR* Side:{TEXT("l"),TEXT("r")})
		{
			const FName Fang(*FString::Printf(TEXT("fang_%s"),Side));
			const int FangBone=Skeleton.FindBoneIndex(Fang);
			if(FangBone!=INDEX_NONE)
			{
				const double S=FMath::Sign(BindPose(FangBone).GetLocation().X);
				// The chelicera narrows into a hooked fang. Its small inner
				// tooth follows the same joint through the bite animation.
				const V Tip(2.55*S,48.95,27.6);
				Detail.Bend(Bark,V(5*S,47,56),V(6.4*S,53,50),V(6*S,53,43),4.1,5.69,3.34,10,8);
				Detail.Bend(Horn,V(6*S,53,45),V(4.67*S,52.61,35.8),Tip,3.14,2.16,.05,9,8);
				Detail.Bend(Edge,V(5*S,54,54),V(6*S,58.5,49),V(6*S,56,42),.72,1.04,.38,6,6);
				Detail.Bend(Marrow,V(6*S,56,43),V(4.67*S,54.61,35.8),Tip,.81,.51,.05,5,6);
				Detail.Bend(Roots,V(4.2*S,55,47),V(2.6*S,55.5,42),V(2.1*S,54,37),1.64,1.16,.05,6,5);
				Attach(Fang,1900.f);
			}
			for(int Leg=0;Leg<2;++Leg)
			{
				const FName Tibia(*FString::Printf(TEXT("tibia%d_%s"),Leg,Side));
				const FName Tarsus(*FString::Printf(TEXT("tarsus%d_%s"),Leg,Side));
				const int Knee=Skeleton.FindBoneIndex(Tibia),Ankle=Skeleton.FindBoneIndex(Tarsus);
				if(Knee==INDEX_NONE || Ankle==INDEX_NONE) continue;
				const V Start=BindPose(Knee).GetLocation(),End=BindPose(Ankle).GetLocation();
				const V Axis=(End-Start).GetSafeNormal();
				const V Out=V::VectorPlaneProject(V::UpVector,Axis).GetSafeNormal();
				const V Sideways=V::CrossProduct(Axis,Out);
				// Follow the smaller centreline bow of the resculpted tibia.
				const V Bow=Out*((End-Start).Size()*(Slender?.047:.09));
				const double Width=Slender?.58:1.;
				// Faceted patella overlaps the long shin. The concave side
				// remains clear of the femur as the knee folds underneath.
				Detail.Fascia(Bark,Start-Axis*5.,Start+Axis*3.+Out*1.2,
					Start+Axis*13.+Out*(3.*Width),Sideways,
					Slender?V(3.67,5.26,2.67):V(4.72,7.4,4.6),Slender?4.79:6.8);
				for(double S:{-1.,1.})
				{
					const V Flank=Sideways*S;
					Detail.Bend(Horn,Start+Flank*(Slender?3.:4.),Start+Axis*4.+Flank*(Slender?4.72:6.52)+Out*1.8,
						Start+Axis*14.+Flank*(5.1*Width)+Out*(3.85*Width),.94,Slender?1.06:1.62,.08,6,6);
				}
				Detail.Bend(Horn,Start,Start+Out*5.-Axis*3.,Start+Out*11.-Axis*9.,3.46,1.85,.06,8,6);
				Detail.Bend(Horn,Start+Out*3.,(Start+End)*.5+Bow+Out*(4.4*Width),End+Out*2.31,
					1.36*Width,1.94*Width,.72*Width,7,10);
				for(int K=0;K<5;++K)
				{
					const double T=.147+.157*K+.025*sin(2.7*K+Leg);
					const V P=FMath::Lerp(Start,End,T)+Bow*(4.*T*(1.-T));
					const V Direction=(Out+Sideways*(K%2?-.83:.53)).GetSafeNormal();
					const V Tip=P+Direction*((14.3-K*1.09+1.66*cos(2.1*K+Leg))*Width)+Axis*(2.+K*.93);
					Detail.Bend(Bark,P+Direction*(1.6*Width),P+Direction*(7.*Width)+Axis,Tip,2.54*Width,1.7*Width,.06,7,5);
					Detail.Bend(Edge,P+Direction*(4.*Width)-Axis*(1.3*Width),P+Direction*(7.*Width)-Axis*.42,Tip,
						.77*Width,.51*Width,.03,5,4);
				}
				Attach(Tibia,2200.f);
			}
		}
		// Shingled plates follow the ellipsoid of the abdomen. A narrow ridge
		// runs down each plate to break up the smooth bulb under raking light.
		for(int Row=0;Row<5;++Row)
		{
			for(int J=-3;J<=3;++J)
			{
				const double A=J*.44+.11*(Row%2),Y=-25.-Row*13.;
				const double D=(Y+54.)/44.,R=sqrt(FMath::Max(.1,1.-D*D));
				const V Out(sin(A),0,cos(A));
				const V P(31.*R*sin(A),Y,72.-D*6.+R*34.*cos(A));
				const V Tip=P+V(0,-16,0)+Out*(4.+6.*cos(1.5*J+Row));
				const V Ridge=P+Out*4.-V(0,6.,0);
				Detail.Bend((J+Row)%3?Bark:Roots,P-Out*7.,Ridge,Tip,6.4,5.2,.11,8,5);
				Detail.Bend((J+Row)%4?Edge:Lichen,P+Out*1.5,Ridge+Out*4.9,Tip,1.79,1.13,.11,5,5);
				if((Row+J)%2==0)
				{
					const V Spike=Ridge+Out*(13.+4.*cos(2.8*Row+J))-V(0,9,0);
					Detail.Bend(Horn,Ridge,Ridge+Out*8.-V(0,2,0),Spike,4.15,2.45,.04,8,6);
					Detail.Bend(Edge,Ridge+V(0,3,0),Ridge+Out*8.,Spike,.91,.76,.04,5,5);
				}
			}
		}
		Attach(TEXT("abdomen"));
	}
}

void ADBMonster::BuildHorror()
{
	using namespace ForestHorror;
	const FBody B(Rules.Kind);
	const bool Low=B.Low;
	TargetHeight=B.Ghoul?121.f:Low?94.f:158.f;
	FSculpt M;
	const bool Crawler=Low && !B.Ghoul && !B.Grave;
	M.bSpineback=Crawler;
	auto Finish=[&](V Origin)
	{
		auto* Part=NewObject<UProceduralMeshComponent>(this);
		Part->SetupAttachment(Pivot);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		Part->SetCullDistance(10200.f);
		Part->RegisterComponent();
		M.Bake(Part,Origin);
		HorrorBones.Add(Part);
	};
	ChestCage(M,B,Low);
	Finish(B.Hip);
	Face(M,B);
	if(!Low) DeerMuzzle(M,false);
	Finish(V::ZeroVector);
	// Moon-pale wendigo, cold spineback and warm sunken revenant eyes.
	// Keep the ghoul's hollow sockets with only a small ember deep inside.
	for(int S:{-1,1})
	{
		const V Eye(B.Ghoul?22.53:23.88,12.5*S,5.1+(Low && !B.Ghoul && !B.Grave?.74*S:0.));
		const double Iris=B.Ghoul?1.76:B.Grave?2.32:Low?2.72:2.59;
		const C Tint=B.Ghoul?C(249,89,25):B.Grave?C(241,178,88):Low?C(180,224,225):C(121,211,255);
		M.Cornea(Tint,Eye,V(.86,Iris,Iris*(Low?.76:.88)));
		M.Cornea(B.Ghoul?Amber:C(250,252,237),Eye+V(.68,-.36,.43),V(.46,.82,.79));
	}
	M.Bake(HorrorBones[1],V::ZeroVector,1);
	Jaw(M,Low,Crawler);
	if(!Low) DeerMuzzle(M,true);
	Finish(V::ZeroVector);
	for(int I=0;I<6;++I)
	{
		if(!B.Active(I)) continue;
		const auto& J=B.Limb[I];
		const double R=B.Ghoul?17.4:B.Grave?10.6:I<2?13.:(I<4?6.:14.);
		if(Crawler && I<4) CrawlerArm(M,J[0],J[1],R,false);
		else Limb(M,J[0],J[1],R,B,false);
		Finish(J[0]);
		if(Crawler && I<2) CrawlerArm(M,J[1],J[2],R*.77,true);
		else Limb(M,J[1],J[2],R*.77,B,true);
		if(B.Ghoul && I==0) M.Chain(J[2]+V(0,-9,7),J[2]+V(-27,0,1),J[2]+V(0,9,7),9);
		Finish(J[1]);
		if(Crawler && I<2) CrawlerGrip(M,I%2?1.:-1.);
		else Hand(M,I%2?1:-1,I<2?1.15:(I<4?.63:.79),I>=4 || (Low && I<2),I>=4,Low);
		Finish(V::ZeroVector);
	}
	if(B.Ghoul)
	{
		M.Chain(V::ZeroVector,V(86,-13,-9),V(174,0,0),25,1.1);
		M.Bulb(Roots,V(174,0,0),V(6.),12);
		M.Bend(Marrow,V(174,0,0),V(186,0,8),V(180,0,18),4.,2.5,.1);
		Finish(V::ZeroVector);
	}
}

void ADBMonster::AnimateHorror(float DeltaSeconds)
{
	using namespace ForestHorror;
	using State=dblade::MonsterState;
	const FBody B(Rules.Kind);
	const bool Low=B.Low;
	const bool Walk=Rules.State==State::Engage || Rules.State==State::Return;
	if(Freeze>0) DeltaSeconds=0.f;
	Motion=FMath::FInterpTo(Motion,Walk?1.f:0.f,DeltaSeconds,9.f);
	Stride+=DeltaSeconds*(1.2f+Motion*(B.Grave?5.8f:Low?8.7f:7.6f))*Rules.Speed;
	const double Breathe=FMath::Sin(Clock*2.83);
	const bool LongAttack=Rules.AttackIndex==1;
	const double Charge=Rules.State==State::Windup?double(Rules.Frame)/Rules.WindupFrames():0.;
	const double Strike=Rules.State==State::Strike?double(Rules.Frame)/Rules.Attack().Active:-1.;
	const double Rest=Rules.State==State::Recover?1.-FMath::Clamp(double(Rules.Frame)/Rules.Attack().Recovery,0.,1.):0.;
	// Contact is on the first active frame. Release the pose at the moment aim locks.
	const double Release=Charge>0.?FMath::SmoothStep(0.,1.,1.-Rules.FramesToContact()/8.):0.;
	const double Hit=Strike>=0.?1.:Rest*Rest+Release;
	const double Stun=Rules.State==State::Broken?1.:Fall;
	const double Draw=FMath::Min(1.,Charge*1.5)*(1.-Release);
	const double Drive=Hit;
	const double Rush=LongAttack && !Low?Drive:0.;
	const double Leap=LongAttack && Low && !B.Grave && Strike>=0.?FMath::Sin(PI*Strike)*(B.Ghoul?11.:33.):0.;
	const double Snap=B.Grave && LongAttack?Drive:0.;
	const double Brace=B.Ghoul && LongAttack?Draw:0.;
	const double Sway=Motion*FMath::Cos(Stride);
	const V Hip=B.Hip+V(Drive*17.-Draw*8.,Sway*7.,Breathe*1.6+Motion*4.*FMath::Cos(2.*Stride)-Stun*24.+Leap-Rush*12.);
	const FQuat BodyRot=FRotator(Draw*(LongAttack?-6.:13.)-Drive*16.-Rush*11.-Stun*23.+Breathe*1.7
		-Snap*18.-Brace*11.,Sway*5.+(Drive-Draw)*(LongAttack || B.Grave?2.:15.),Sway*(B.Grave?8.:3.)).Quaternion();
	auto Place=[&](int Index,V P,FQuat Q){HorrorBones[Index]->SetRelativeLocationAndRotation(P,Q);};
	auto ChestPoint=[&](V P){return Hip+BodyRot.RotateVector(P-B.Hip);};
	Place(0,Hip,BodyRot);
	const V Head=ChestPoint(B.Skull);
	const bool Crawler=Low && !B.Ghoul && !B.Grave;
	const FQuat Look=FRotator(Breathe*3.+Draw*(LongAttack && !B.Grave?-19.:21.)-Drive*15.-Rush*47.-Stun*34.+(Low?0.:-5.),
		(Low?6.:10.)*FMath::Sin(Clock*1.53),5.*FMath::Cos(Clock*1.23)+Draw*13.+(B.Grave?-13.:Crawler?8.:0.)).Quaternion();
	Place(1,Head,Look);
	const double Gape=Crawler?44.+Breathe*5.+Draw*9.+Drive*7.:28.+Breathe*6.+Draw*(B.Grave?24.:11.)+Drive*14.;
	JawOpen=FMath::FInterpTo(JawOpen,float(Gape+Rear*7.-Snap*40.),DeltaSeconds,Snap>0?45.f:13.f);
	Place(2,Head+Look.RotateVector(Crawler?V(2,0,-10):V(0,0,-8)),Look*FRotator(-JawOpen,Crawler?-5.:0.,Crawler?4.:0.).Quaternion());
	Glint->SetRelativeLocation(Head+V(34,0,7));
	int NextPart=3;
	for(int I=0;I<6;++I)
	{
		if(!B.Active(I)) continue;
		const auto& J=B.Limb[I];
		const double S=I%2?1.:-1.;
		const bool Foot=I>=4,Fore=I<2;
		const double Phase=Stride+(I%2?PI:0.)+(Foot?PI:0.);
		const double Step=Motion*FMath::Sin(Phase),Lift=Motion*FMath::Max(0.,FMath::Cos(Phase));
		const V Root=ChestPoint(J[0]);
		V End=J[2]+V(0,0,Leap);
		if(Foot || (Low && Fore))
			End+=V(31.*Step,3.*S*Lift,Lift*22.);
		else
			End+=V(Step*24.+Breathe*3.,S*Breathe*4.,Lift*8.+S*Breathe*4.-Stun*24.);
		if(!Foot)
		{
			const double Reach=B.Grave?(LongAttack?.1:.95):(Fore?1.:.44)*(LongAttack?(Low?1.:.24):(S<0?1.:.23));
			End+=V(Drive*113.-Draw*32.,S*(Draw*25.-Drive*67.),Draw*104.+Drive*(Low?39.:36.))*Reach;
			if(!LongAttack && Fore && S<0 && !B.Grave) End.Y+=Drive*49.;
			if(B.Ghoul && LongAttack) End.Z-=Draw*81.;
			if(!Fore) End+=V(-13.*S*Breathe,0,5.*FMath::Cos(Clock*3.+I));
		}
		// Analytic two-link solve with an outward elbow pole. Limit extension
		// before straightening so that the elbow never flips between steps.
		const double A=(J[1]-J[0]).Size(),D=(J[2]-J[1]).Size();
		const V Axis=(End-Root).GetSafeNormal();
		const double Length=FMath::Clamp((End-Root).Size(),FMath::Abs(A-D)+.1,A+D-.1);
		End=Root+Length*Axis;
		const double X=(Length*Length+A*A-D*D)/(2.*Length);
		const V Pole=Foot?V(.8,S*.8,.2):V(-.88,S*.95,.17);
		const V BendAxis=(Pole-Axis*V::DotProduct(Pole,Axis)).GetSafeNormal();
		const V Elbow=Root+X*Axis+BendAxis*FMath::Sqrt(FMath::Max(0.,A*A-X*X));
		Place(NextPart++,Root,FQuat::FindBetweenVectors(J[1]-J[0],Elbow-Root));
		Place(NextPart++,Elbow,FQuat::FindBetweenVectors(J[2]-J[1],End-Elbow));
		// Let the chest breathe through the elbow solve without rocking the
		// planted foreclaws into the floor. Curl the wrist during the swing.
		const double WristPitch=Crawler && Fore ? Lift*9. : Breathe*3.;
		Place(NextPart++,End,FRotator(Foot?Lift*13.:Drive*18.+Draw*22.+WristPitch,S*(8.-Drive*33.),S*Lift*5.).Quaternion());
		if(B.Ghoul && I==0)
		{
			const double Lash=LongAttack?0.:Drive+Draw*.51;
			auto* Chain=HorrorBones.Last().Get();
			Chain->SetVisibility(Lash>.03);
			if(Lash>.03)
			{
				Chain->SetRelativeLocationAndRotation(End,FRotator(-15.*Draw,-88.*Draw+8.*Drive,12.));
				Chain->SetRelativeScale3D(V(FMath::Max(.06,Lash),1.,1.));
			}
		}
	}
	Pivot->SetRelativeLocationAndRotation(V(0,0,Fall*24.),FRotator(0,0,Fall*86.));
}
