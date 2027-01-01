#include "World/DBWorld.h"
#include "Player/DBCast.h"
#include "Settlement/DBCaravan.h"
#include "Player/DBAnimInstance.h"
#include "DBAssets.h"
#include "Player/DBHero.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Misc/CommandLine.h"
#include "ProceduralMeshComponent.h"

void DressMarketResident(USkeletalMeshComponent* Body,int TradeIndex,int Variant);
void DressCastHair(UPoseableMeshComponent* Body,const FString& Style);
void AnimateResidentFabric(FResidentMotion& Motion,float DeltaSeconds,float Range);
void DressWorkingCloth(USkinnedMeshComponent* Costume,UDBAnimInstance* Anim,int Role);
void DressShepherdLayers(USkeletalMeshComponent* Outfit,UDBAnimInstance* Driver);
void DressSquareCap(USkeletalMeshComponent* Outfit,bool Clerk);

namespace
{
	struct FResidentPreview
	{
		const TCHAR* Role;
		const TCHAR* Person;
		float Smile;
	};
	// A single role name selects the Handoff-05 mesh, its own six-second
	// idle and the optional individual preview switch. No cross-rig clips.
	constexpr FResidentPreview BramForge{TEXT("Smith"),TEXT("Bram"),.17f};
	constexpr FResidentPreview OrrenGuild{TEXT("Wayfarer"),TEXT("Orren"),.21f};
	constexpr FResidentPreview MinaBakery{TEXT("Innkeeper"),TEXT("Mina"),.39f};
	constexpr FResidentPreview EdricWatch{TEXT("Guard"),TEXT("Edric"),.06f};
	constexpr FResidentPreview ElsbethHerbs{TEXT("Healer"),TEXT("Elsbeth"),.36f};
	constexpr FResidentPreview CalStables{TEXT("Stablehand"),TEXT("Cal"),.21f};
	constexpr FResidentPreview MaretFerry{TEXT("Merchant"),TEXT("Maret"),.32f};
	constexpr FResidentPreview AvenPass{TEXT("Wayfarer"),TEXT("Aven"),.14f};
	constexpr FResidentPreview CobbField{TEXT("Farmer"),TEXT("Cobb"),.25f};
	constexpr FResidentPreview AlbaInn{TEXT("Innkeeper"),TEXT("Alba"),.42f};
	constexpr FResidentPreview AnselStories{TEXT("Elder"),TEXT("Ansel"),.27f};
	constexpr FResidentPreview IsaFurs{TEXT("Hunter"),TEXT("Isa"),.12f};

	const FName BlinkLeft(TEXT("Blink_L")),BlinkRight(TEXT("Blink_R"));
	const FName RaiseBrow(TEXT("BrowRaise")),SmileShape(TEXT("Smile"));
	const FName ShepherdDriver(TEXT("ShepherdDriver")),HerbalistDriver(TEXT("HealerMasterPreview"));
	const FName CaptainDriver(TEXT("GuardMasterPreview"));
	const FName ClerkDriver(TEXT("GuildClerk")),BakerDriver(TEXT("HearthBaker"));

	void DressSquareWorker(USkeletalMeshComponent* Body,bool Clerk)
	{
		Body->ComponentTags.Add(Clerk ? ClerkDriver : BakerDriver);
		// The two Close outfits already have a laced jerkin and a tucked
		// apron. Retain the inherited weave maps and use local dyes so that
		// Aven and Alba keep their original clothes in other settlements.
		auto Dye=[Body](FName Part,FLinearColor Pigment)
		{
			const int32 Slot=Body->GetMaterialIndex(Part);
			if(Slot!=INDEX_NONE)
				if(auto* Cloth=Body->CreateDynamicMaterialInstance(Slot))
					Cloth->SetVectorParameterValue(TEXT("Dye"),Pigment);
		};
		Dye(TEXT("shirt"),Clerk ? FLinearColor(.27f,.32f,.355f) : FLinearColor(.915f,.56f,.34f));
		Dye(TEXT("jerkin"),Clerk ? FLinearColor(.598f,.44f,.296f) : FLinearColor(.434f,.26f,.178f));
		Dye(TEXT("skirt"),Clerk ? FLinearColor(.114f,.127f,.122f) : FLinearColor(.39f,.161f,.081f));
		Dye(TEXT("thread"),Clerk ? FLinearColor(.65f,.395f,.16f) : FLinearColor(.896f,.56f,.31f));
		DressSquareCap(Body,Clerk);
		if(!Clerk) return;

		// The clerk's closed ledger rides opposite the stitched leather
		// satchel. Its origin is the spine, 6.7 cm from the cover centre.
		const auto& Rig=Body->GetSkeletalMeshAsset()->GetRefSkeleton();
		const int32 Hip=Rig.FindBoneIndex(TEXT("pelvis"));
		if(Hip==INDEX_NONE) return;
		auto* Book=DBAssets::Find<UStaticMesh>(TEXT("ArtExpansion/Characters/Tools/TradeTools/TradeTools/StaticMeshes/TT_Waybook"));
		if(!Book) return;
		FTransform Bind=Rig.GetRefBonePose()[Hip];
		for(int32 P=Rig.GetParentIndex(Hip);P!=INDEX_NONE;P=Rig.GetParentIndex(P))
			Bind*=Rig.GetRefBonePose()[P];
		const FTransform Holster(FRotator(-8.,-36.,-5.),FVector(9.9,20.,97.),FVector(.86));
		auto* Ledger=NewObject<UStaticMeshComponent>(Body->GetOwner());
		Ledger->SetupAttachment(Body,TEXT("pelvis"));
		Ledger->SetRelativeTransform(Holster.GetRelativeTransform(Bind));
		Ledger->SetStaticMesh(Book);
		Ledger->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Ledger->SetCanEverAffectNavigation(false);
		Ledger->SetGenerateOverlapEvents(false);
		Ledger->SetCullDistance(3200);
		Ledger->RegisterComponent();
	}

	void DressWatchCaptain(USkeletalMeshComponent* Body)
	{
		// Keep the facial morphs and original plate atlas. The captain
		// shares the road watch's steelwork, with a brass rim for rank.
		CaravanArt::FitWatchHelm(Body,true);
		CaravanArt::FitArmour(Body,true);
		for(const FName Part : {FName(TEXT("plate")),FName(TEXT("pauldrons")),FName(TEXT("greaves"))})
		{
			const int32 Slot=Body->GetMaterialIndex(Part);
			if(Slot==INDEX_NONE) continue;
			if(auto* Steel=Body->CreateDynamicMaterialInstance(Slot))
			{
				Steel->SetVectorParameterValue(TEXT("BaseColorFactor"),FLinearColor(.153f,.162f,.177f));
				Steel->SetScalarParameterValue(TEXT("MetallicFactor"),.68f);
				Steel->SetScalarParameterValue(TEXT("RoughnessFactor"),.49f);
			}
		}
		for(const FName Part : {FName(TEXT("shirt")),FName(TEXT("skirt"))})
		{
			const int32 Slot=Body->GetMaterialIndex(Part);
			if(Slot==INDEX_NONE) continue;
			auto* Wool=DBAssets::Find<UMaterialInterface>(
				FString(TEXT("ArtExpansion/Materials/Close/MI_Close_Guard_"))+Part.ToString());
			if(Wool)
				if(auto* Dyed=Body->CreateDynamicMaterialInstance(Slot,Wool))
					Dyed->SetVectorParameterValue(TEXT("Dye"),FLinearColor(.109f,.128f,.152f));
		}
	}

	void FinishTradingClothes(USkeletalMeshComponent* Outfit,bool Shepherd)
	{
		// Keep the Close export's woven linen, hide, stitched borders and
		// iris pigments. Tint only the local instances on these two traders.
		auto Dye=[&](FName Part,const FLinearColor& Colour)
		{
			const int32 Index=Outfit->GetMaterialIndex(Part);
			if(Index!=INDEX_NONE)
				if(auto* Cloth=Outfit->CreateDynamicMaterialInstance(Index))
					Cloth->SetVectorParameterValue(TEXT("Dye"),Colour);
		};
		if(Shepherd)
		{
			// The rough linen scan is blue-grey. Balance the weave back to
			// warm flax, then use the same hide on the cap and work apron.
			Dye(TEXT("jerkin"),FLinearColor(.61f,.445f,.268f));
			Dye(TEXT("shirt"),FLinearColor(1.23f,.728f,.388f));
			Dye(TEXT("thread"),FLinearColor(.87f,.467f,.186f));
			Dye(TEXT("skirt"),FLinearColor(.36f,.17f,.077f));
			Dye(TEXT("skin"),FLinearColor(1.025f,.999f,.96f));
		}
		else
		{
			Dye(TEXT("shirt"),FLinearColor(.19f,.335f,.305f));
			Dye(TEXT("thread"),FLinearColor(.73f,.505f,.249f));
		}
		const int32 Eyes=Outfit->GetMaterialIndex(TEXT("eyes"));
		if(Eyes!=INDEX_NONE)
			if(auto* Iris=Outfit->CreateDynamicMaterialInstance(Eyes))
			{
				Iris->SetVectorParameterValue(TEXT("BaseColorFactor"),FLinearColor(.99f,.965f,.925f));
				Iris->SetScalarParameterValue(TEXT("RoughnessFactor"),.235f);
			}
	}

	// Wren has an active walking route. Keep the original clip driver and
	// forward both the bone pose and conversation curves to the close mesh.
	bool DressShepherd(USkeletalMeshComponent* Driver,UDBAnimInstance* Motion)
	{
		auto* Suit=DBAssets::Find<USkeletalMesh>(TEXT("ArtExpansion/Characters/Close/StablehandMasterClose/StablehandMasterClose/SkeletalMeshes/StablehandMasterClose"));
		if(!Suit || !Suit->FindMorphTarget(BlinkLeft) || !Suit->FindMorphTarget(BlinkRight)
			|| !Suit->FindMorphTarget(RaiseBrow) || !Suit->FindMorphTarget(SmileShape)) return false;
		const auto& A=Driver->GetSkeletalMeshAsset()->GetRefSkeleton();
		const auto& B=Suit->GetRefSkeleton();
		if(A.GetNum()!=B.GetNum()) return false;
		for(int32 I=0;I<B.GetNum();++I)
		{
			const int32 J=A.FindBoneIndex(B.GetBoneName(I));
			if(J==INDEX_NONE || (B.GetParentIndex(I)==INDEX_NONE)!=(A.GetParentIndex(J)==INDEX_NONE)) return false;
			if(I>0 && B.GetBoneName(B.GetParentIndex(I))!=A.GetBoneName(A.GetParentIndex(J))) return false;
		}
		for(const auto& Slot:Suit->GetMaterials()) if(!Slot.MaterialInterface) return false;
		auto* Skin=DBAssets::Find<UMaterialInterface>(TEXT("World/ResidentFinishes/MI_Close_Stablehand_skin"));
		auto* Brows=DBAssets::Find<UMaterialInterface>(TEXT("World/ResidentFinishes/M_Locks"));
		if(!Skin || !Brows) return false;
		auto* Outfit=NewObject<USkeletalMeshComponent>(Driver->GetOwner());
		Outfit->SetupAttachment(Driver);
		Outfit->SetSkeletalMeshAsset(Suit);
		Outfit->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Outfit->SetCanEverAffectNavigation(false);
		Outfit->SetCullDistance(6200);
		Outfit->SetMaterialByName(TEXT("skin"),Skin);
		Outfit->SetMaterialByName(TEXT("brows"),Brows);
		FinishTradingClothes(Outfit,true);
		Driver->ComponentTags.Add(ShepherdDriver);
		Driver->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		Driver->SetVisibility(false);
		Driver->SetCastShadow(false);
		Outfit->SetLeaderPoseComponent(Driver);
		Outfit->RegisterComponent();
		DressShepherdLayers(Outfit,Motion);
		UE_LOG(LogTemp,Display,TEXT("Wren: walking StablehandMasterClose bones=%d face=1"),B.GetNum());
		return true;
	}

	void AnimateGreeting(USkeletalMeshComponent* Resident,double RangeSq,double Time,float Phase,float Smile)
	{
		// Vary the gap between blinks independently of the looping work pose.
		// The lids close quickly, pause for a frame and reopen more slowly.
		const double T=FMath::Fmod(Time+Phase,8.6);
		const double Start=3.05+.24*Phase;
		const double Elapsed=T>=Start ? T-Start : T;
		const double Fade=1.-FMath::SmoothStep(400.*400.,700.*700.,RangeSq);
		const float Blink=float(Fade*FMath::SmoothStep(0.,.076,Elapsed)*
			(1.-FMath::SmoothStep(.112,.246,Elapsed)));
		const double Interest=1.-FMath::SmoothStep(190.*190.,390.*390.,RangeSq);
		const double Breath=.5+.5*FMath::Sin(Time*1.82+Phase);
		auto Set=[Resident](FName Target,float Weight)
		{
			const float Previous=Resident->GetMorphTarget(Target);
			if(FMath::Abs(Previous-Weight)>.004f || (Weight==0.f && Previous!=0.f))
				Resident->SetMorphTarget(Target,Weight);
		};
		Set(BlinkLeft,Blink);
		Set(BlinkRight,Blink);
		Set(RaiseBrow,float(Interest*(.08+.17*Breath)*(1.-Blink)));
		Set(SmileShape,float(Interest*Smile*(1.-.21*Breath)));
	}

	void TurnToCustomer(USkeletalMeshComponent* Resident,const FVector& Here,double RangeSq,float Dt,float RestYaw)
	{
		// The model looks along local +Y. Ease away from the work pose on
		// approach and face the visitor throughout the 3.1 m talk range.
		const FVector ToCustomer=Here-Resident->GetComponentLocation();
		if(ToCustomer.SizeSquared2D()<FMath::Square(24.)) return;
		const double Attention=1.-FMath::SmoothStep(310.,510.,FMath::Sqrt(RangeSq));
		const double Rest=RestYaw-90.;
		const double Bearing=ToCustomer.Rotation().Yaw-90.;
		const double Wanted=Rest+Attention*FMath::FindDeltaAngleDegrees(Rest,Bearing);
		const double Current=Resident->GetComponentRotation().Yaw;
		const double Error=FMath::FindDeltaAngleDegrees(Current,Wanted);
		if(FMath::Abs(Error)<.15) return;
		const double Limit=(92.+54.*Attention)*Dt;
		const double Step=FMath::Clamp(Error*(1.-FMath::Exp(-5.6*Dt)),-Limit,Limit);
		Resident->SetWorldRotation(FRotator(0.,Current+Step,0.));
	}

	// Finish garments in bind space once. Their existing animated sections
	// keep the weave and edging attached when the hem deforms.
	void FinishResidentCloth(FResidentMotion& R)
	{
		const bool Smith=R.Trade==0;
		auto* Material=DBAssets::Find<UMaterialInterface>(Smith?TEXT("Trial/Wardrobe/M_TravellerHide"):TEXT("Trial/Wardrobe/M_TravellerWool"));
		if(!Material) return;
		for(auto& Sheet:R.Panels)
		{
			auto* Mesh=Sheet.Mesh.Get();
			if(!Mesh) continue;
			auto* Body=Cast<USkinnedMeshComponent>(Mesh->GetAttachParent());
			const auto* Section=Mesh->GetProcMeshSection(0);
			if(!Body || !Body->GetSkinnedAsset() || !Section || Section->ProcVertexBuffer.Num()!=Sheet.Rest.Num()) continue;
			const auto& Ref=Body->GetSkinnedAsset()->GetRefSkeleton();
			const FName Joint=Mesh->GetAttachSocketName();
			const int Bone=Ref.FindBoneIndex(Joint);
			if(Bone==INDEX_NONE) continue;
			FTransform Bind=Ref.GetRefBonePose()[Bone];
			for(int P=Ref.GetParentIndex(Bone);P!=INDEX_NONE;P=Ref.GetParentIndex(P))
				Bind=Bind*Ref.GetRefBonePose()[P];
			const bool Cowl=Joint==TEXT("spine_03");
			TArray<FVector2D> UV;
			TArray<FColor> Dye;
			TArray<FProcMeshTangent> Tangents;
			UV.Reserve(Sheet.Rest.Num());
			Dye.Reserve(Sheet.Rest.Num());
			Tangents.Reserve(Sheet.Rest.Num());
			for(int I=0;I<Sheet.Rest.Num();++I)
			{
				FVector Q=Bind.TransformPosition(Sheet.Rest[I]);
				const FVector N=Bind.TransformVectorNoScale(Sheet.Normals[I]);
				FColor Tint=Section->ProcVertexBuffer[I].Color;
				if(Sheet.Motion.IsValidIndex(I))
				{
					auto& Motion=Sheet.Motion[I];
					const double Drop=Motion.X;
					// Bake the drape into the existing motion field. Leather
					// swings as a heavier sheet and light aprons trail the hips.
					if(Smith)
					{
						Motion.X*=.79+.12*Drop;
						Motion.Y+=.39*Drop;
					}
					else if(!Cowl && (R.Trade==2 || R.Trade==5))
						Motion.Y+=.28*Drop;
					if(Cowl)
					{
						// Give the cape room over the upper arm when it rises.
						const double Side=FMath::SmoothStep(10.,20.,FMath::Abs(Q.X));
						Q.X+=FMath::Sign(Q.X)*Side*3.5;
						Q.Z+=Side*(1.9-Drop);
						Sheet.Rest[I]=Bind.InverseTransformPosition(Q);
					}
					const double Patina=.93+.22*N.Z+.085*sin(Q.X*.34+Q.Z*.11)-.14*Drop;
					const double Border=FMath::SmoothStep(.77,.98,Drop);
					auto Channel=[&](uint8 Value,double Trim)
					{
						return uint8(FMath::Clamp(Value*Patina+Trim*Border,0.,255.));
					};
					Tint=FColor(Channel(Tint.R,23.),Channel(Tint.G,16.),Channel(Tint.B,8.));
				}
				Dye.Add(Tint);
				UV.Emplace((Q.X+.56*Q.Y)/48.,(Q.Z-.33*Q.Y)/48.);
				const FVector Tangent=FVector::VectorPlaneProject(FVector(1.,.56,0.),N).GetSafeNormal();
				Tangents.Emplace(Bind.InverseTransformVectorNoScale(Tangent),false);
			}
			Sheet.Deformed=Sheet.Rest;
			Mesh->UpdateMeshSection(0,Sheet.Rest,Sheet.Normals,UV,Dye,Tangents);
			Mesh->SetMaterial(0,Material);
		}
	}

	// The imported skeleton looks along mesh +Y. A yaw about +Z looks toward
	// mesh -X, and a positive rotation about X lifts the chin.
	FQuat ResidentTurn(double Yaw,double Pitch,double Tilt)
	{
		return FQuat(FVector::UpVector,FMath::DegreesToRadians(Yaw))*
			FQuat(FVector::ForwardVector,FMath::DegreesToRadians(Pitch))*
			FQuat(FVector::RightVector,FMath::DegreesToRadians(Tilt));
	}

	void AnimateCloseGreeting(USkeletalMeshComponent* Body,UDBAnimInstance& Anim,const FVector& Here,float Dt,double RangeSq,bool Captain)
	{
		// The authored idles look down. Raise the gaze only on approach.
		auto& R=Anim.Resident;
		Anim.Advance(Dt,R.Tempo,true);
		const FVector Eyes=Body->GetComponentTransform().InverseTransformPosition(Here+FVector(0.,0.,165.));
		const double Yaw=FMath::RadiansToDegrees(FMath::Atan2(-Eyes.X,Eyes.Y));
		const bool Clerk=Body->ComponentHasTag(ClerkDriver);
		const double EyeHeight=Captain || Clerk ? 165.7 : 151.5;
		const double Pitch=FMath::RadiansToDegrees(FMath::Atan2(Eyes.Z-EyeHeight,FMath::Max(80.,Eyes.Size2D())));
		const double Attention=(1.-FMath::SmoothStep(300.*300.,510.*510.,RangeSq))*
			(1.-FMath::SmoothStep(42.,100.,FMath::Abs(Yaw)));
		const float Aim=float(Attention*FMath::Clamp(Yaw,-34.,34.));
		const float Lift=float(Attention*(15.+FMath::Clamp(Pitch,-10.,9.)));
		R.Look=FMath::FInterpTo(R.Look,Aim,Dt,7.f);
		R.Nod=FMath::FInterpTo(R.Nod,Lift,Dt,5.8f);
		double Look=R.Look;
		if(Captain)
		{
			// GuardIdle scans ~39 degrees each side over six seconds.
			// Ease out the broad sweep during G contact, retaining the
			// smaller glances, breathing and original loop phase.
			R.Attention=FMath::FInterpTo(R.Attention,float(Attention),Dt,6.f);
			Look+=R.Attention*(36.*FMath::Sin(Anim.CurrentTime*PI/3.)-1.9);
		}
		R.Layer.Joints[0].Turn=ResidentTurn(.35*Look,.40*R.Nod,0.);
		R.Layer.Joints[1].Turn=ResidentTurn(.65*Look,.60*R.Nod,-.04*R.Look);
		if(Clerk || Body->ComponentHasTag(BakerDriver))
		{
			// Let the authored work loop play between visitors. Orren
			// counts off two beats with his free hand. Mina opens both
			// palms, then nods as the hands return to her apron.
			R.Attention=FMath::FInterpTo(R.Attention,float(Attention),Dt,4.f);
			const double T=Anim.CurrentTime;
			const double Offer=R.Attention*FMath::SmoothStep(.37,1.11,T)*(1.-FMath::SmoothStep(2.16,3.08,T));
			const double Count=Offer*FMath::Sin((T-1.)*7.2);
			const double Answer=R.Attention*FMath::SmoothStep(2.12,2.46,T)*(1.-FMath::SmoothStep(2.46,2.92,T));
			auto& Hands=R.Layer.Joints;
			Hands[1].Turn=ResidentTurn(.65*Look,.60*R.Nod-4.2*Answer,-.04*R.Look+(Clerk ? 1.6 : -2.4)*Offer);
			Hands[2].Turn=ResidentTurn(-3.*Offer,(Clerk ? 9.5 : 6.)*Offer+1.4*Count,2.6*Offer);
			Hands[3].Turn=ResidentTurn(Clerk ? 5.*Count : -5.*Offer,Clerk ? 7.*Count : 1.8*Count,6.*Offer);
			Hands[4].Turn=ResidentTurn(3.*Offer,(Clerk ? 1.5 : 7.2)*Offer,-2.6*Offer);
			Hands[5].Turn=ResidentTurn(4.*Offer,1.8*Count,-6.*Offer);
		}
	}

	void AnimateResident(USkeletalMeshComponent* Body,UDBAnimInstance& Anim,const FVector& Here,float Dt,float Range,bool Shepherd)
	{
		auto& R=Anim.Resident;
		if(Anim.ResidentClips.Num()<4) return;
		R.Time+=Dt*R.Tempo;
		const float T=R.Time;
		const bool Watch=R.Trade==3 || R.Trade==7;
		const bool Smith=R.Trade==0;
		const bool Mage=R.Trade==9;
		const FVector Target=Body->GetComponentTransform().InverseTransformPosition(Here+FVector(0,0,Shepherd?165.:154.));
		const float Angle=FMath::RadiansToDegrees(FMath::Atan2(-Target.X,Target.Y));
		const float Pitch=FMath::RadiansToDegrees(FMath::Atan2(Target.Z-163.,FMath::Max(48.,Target.Size2D())));
		// Hysteresis keeps a conversation from repeatedly restarting at the edge.
		const bool Close=Range<(R.Nearby?600.f:490.f) && FMath::Abs(Angle)<(R.Nearby?116.f:104.f);
		if(Close && !R.Nearby)
		{
			R.NextGesture=T+.17f+(R.Tempo-.84f)*1.9f;
			if(R.GestureEnd>T) R.GestureEnd=FMath::Min(R.GestureEnd,T+.32f);
			R.NextGesture=FMath::Max(R.NextGesture,R.GestureEnd+.12f);
		}
		R.Nearby=Close;
		R.Attention=FMath::FInterpTo(R.Attention,Close?1.f:0.f,Dt,Close?6.f:3.f);
		const bool StartGesture=T>=R.NextGesture;
		if(StartGesture) ++R.Gesture;
		const float Variation=.5f+.5f*FMath::Sin(R.Gesture*2.39996f+R.Tempo*19.f);
		if(StartGesture)
		{
			R.GestureStart=T;
			const bool Greeting=Close && R.Gesture%2!=0;
			R.GestureEnd=T+(Smith?(Greeting?1.45f:2.48f+.34f*Variation):(Close?2.15f:1.4f)+Variation*1.65f);
			R.NextGesture=R.GestureEnd+(Smith?.78f+Variation*1.12f:(Close?1.55f:3.5f)+Variation*2.8f);
		}
		const bool Busy=T<R.GestureEnd;
		int Clip=Mage?3:0;
		if(Busy)
		{
			// The smith points with his empty hand only during a greeting.
			// The talk clip brings the skinned hammer through his face.
			if(Smith) Clip=Close && R.Gesture%2!=0 ? 2:0;
			else if(Close || R.Trade==8) Clip=1;
			else if(!Watch && !Mage && (R.Trade==4 || R.Gesture%3==1)) Clip=2;
		}
		Anim.Play(Anim.ResidentClips[Clip].Get(),Clip==2?.31f:.51f);
		Anim.Advance(Dt,R.Tempo,Clip!=2);

		const double Breath=FMath::Sin(T*1.92+.23*FMath::Sin(.61*T));
		// Rest on one side, transfer, then settle. The clip owns pelvis,
		// knees and ankles throughout so the feet never inherit this lean.
		const double Shift=2.*FMath::SmoothStep(-.59,.59,FMath::Sin(.84*T+.36*FMath::Sin(1.31*T)+.84*FMath::Sin(.32*T)))-1.;
		R.Weight=FMath::FInterpTo(R.Weight,float(Shift),Dt,3.5f);
		const double Scan=2.*FMath::SmoothStep(-.42,.42,FMath::Sin(.72*T+.6*FMath::Sin(.91*T)))-1.;
		const double Search=(Watch?32.:Smith?11.:18.)*Scan+5.*FMath::Sin(1.48*T);
		const double Aside=FMath::SmoothStep(.65,.99,FMath::Sin(T*1.14+.5*FMath::Sin(T*1.7)));
		const bool Handwork=Busy && R.Trade>=1 && R.Trade<=6 && !Watch;
		const float TaskGaze=Handwork?(R.Trade==5?-16.f:R.Trade==1?9.f:float(Search*.28)):float(Search);
		// Let the smith return to the anvil between greetings, even with a
		// spectator at the side. Leave the hammer down if someone steps in.
		const double Elapsed=T-R.GestureStart;
		const double ClearArc=FMath::SmoothStep(125.,199.,double(Range))*
			FMath::SmoothStep(23.,46.,double(FMath::Abs(Angle)));
		const double Forge=Smith && Busy ? FMath::SmoothStep(0.,.35,Elapsed)*
			FMath::SmoothStep(0.,.42,double(R.GestureEnd-T))*
			(1.-R.Attention*(R.Gesture%2?1.:1.-ClearArc)) : 0.;
		const float Gaze=FMath::Lerp(TaskGaze,FMath::Clamp(Angle,-68.f,68.f),R.Attention*float(1.-.23*Aside))*float(1.-Forge);
		// Look down at the work before lifting the hands. Keep the guards'
		// horizon scan and release the nod as the player draws attention.
		// Wren's driver already looks down by 10–15 degrees before the
		// layered greeting. Compensate for that bias beneath the hat brim.
		const float Chin=Shepherd ? 9.f+5.f*R.Attention : 0.f;
		const float Nod=Chin+FMath::Lerp(Smith?-15.f:Handwork?-13.f:-3.f,FMath::Clamp(Pitch,-18.f,15.f),R.Attention)-float(Aside*5.);
		R.Look=FMath::FInterpTo(R.Look,Gaze,Dt,7.f);
		R.ShoulderLook=FMath::FInterpTo(R.ShoulderLook,R.Look,Dt,3.25f);
		R.Nod=FMath::FInterpTo(R.Nod,FMath::Lerp(Nod,-19.f,float(Forge)),Dt,5.2f);
		const double Gesture=Busy?FMath::SmoothStep(0.,.54,double(R.GestureEnd-T))*
			FMath::SmoothStep(0.,.54,double(T-R.GestureStart)):0.;
		// Hands follow the first nod, then settle instead of repeating the
		// same full-amplitude wave until the conversation clip ends.
		double Beat=0.,Emphasis=0.;
		if(Busy)
		{
			const double Pace=(1.10-.32*Variation)*(R.Trade==6?1.34:R.Trade==4?.78:1.);
			double Swing,Recovery;
			FMath::SinCos(&Swing,&Recovery,Elapsed*5.2*Pace);
			Beat=Gesture*Swing*(1.-.53*FMath::SmoothStep(.9,2.4,Elapsed));
			Emphasis=Gesture*(1.-Recovery)*.5;
		}
		const double Greet=R.Attention*(1.-Forge)*Gesture*FMath::SmoothStep(.08,.46,Elapsed)*(1.-FMath::SmoothStep(.46,.95,Elapsed));
		const double Patrol=Watch && !Shepherd ? (1.-R.Attention)*Gesture : 0.;
		const double Lean=(Smith?4.1:3.3)*R.Weight;
		double Offer=Gesture*(R.Gesture%2?1.:.32);
		double Answer=Gesture-.68*Offer;
		double Work=0.,Lift=0.,Settle=0.,Rebound=0.;
		// Let the trunk lead the working hands. Fade back to the talk clip
		// when greeted, keeping root motion and foot placement untouched.
		const double Intent=Gesture*(1.-R.Attention);
		double Bend=0.,Twist=0.,Tilt=0.;
		if(Busy)
		{
			switch(R.Trade)
			{
			case 0:
			{
				// A forming blow and a shorter planishing tap. The wrist
				// recoils before the shoulders recover over the planted feet.
				Work=Gesture*Forge;
				auto Blow=[&](double Contact,double Rise,double Force)
				{
					const double D=Elapsed-Contact;
					Lift+=Work*Force*FMath::SmoothStep(-Rise,-.18,D)*(1.-FMath::SmoothStep(-.18,0.,D));
					Settle+=Work*Force*FMath::SmoothStep(-.14,.04,D)*(1.-FMath::SmoothStep(.04,.32,D));
					Rebound+=Work*Force*FMath::SmoothStep(0.,.105,D)*(1.-FMath::SmoothStep(.105,.29,D));
				};
				Blow(.97+.12*Variation,.75,1.);
				Blow(1.77+.24*Variation,.56,.64+.19*Variation);
				Twist=Work*5.+Lift*4.-Settle*6.;
				Bend=2.*Work+3.*Settle;
				Offer=Offer*R.Attention*.48*(1.-Forge)+.52*Work;
				Answer*=.24;
				Beat*=1.-Forge;
				Emphasis*=1.-Forge;
				break;
			}
			case 1: // Clerk, one hand counting into the other.
				Offer=.63*Gesture+.23*Beat; Answer=.42*Gesture+.45*Emphasis;
				Bend=2.6*Intent;
				Twist=3.*Emphasis*(1.-R.Attention);
				break;
			case 2: // Counter worker, both hands presenting goods.
				Offer=.76*Gesture+.26*Beat; Answer=.68*Gesture-.21*Beat;
				Bend=4.*Intent+1.5*Greet;
				Twist=Intent*(Variation-.5)*13.+Beat*3.;
				break;
			case 4: // Field and dock workers, a longer two-handed pull.
				Offer=.36*Gesture+.52*Emphasis; Answer=.82*Gesture;
				Bend=Intent*(6.-9.*FMath::SmoothStep(.42,1.08,Elapsed));
				Twist=.83*Bend;
				break;
			case 5: // Herbalist, inspecting one palm.
				Offer=.73*Gesture+.31*Emphasis; Answer=.18*Gesture+.18*Emphasis;
				Tilt=-(4.+4.*Variation)*Intent;
				Bend=3.*Intent;
				break;
			case 6: // Weaver, alternating the hands.
				Offer=.57*Gesture+.38*Beat; Answer=.57*Gesture-.38*Beat;
				Twist=3.5*Beat*(1.-R.Attention);
				Bend=3.*Intent;
				break;
			case 7:
				if(Shepherd)
				{
					// Wren follows the flock with the shoulders and gives a
					// low, one-handed signal, then relaxes into the greeting.
					const double Beckon=Intent*FMath::SmoothStep(.14,.64,Elapsed)
						*(1.-FMath::SmoothStep(.88,1.44,Elapsed));
					Offer=Offer*R.Attention+.38*Intent;
					Answer=Answer*R.Attention+.86*Beckon;
					Bend=1.9*Intent+.87*Beckon;
					Twist=6.4*Scan*Intent;
					Tilt=-2.8*Beckon+2.6*Greet;
					Beat=Beat*R.Attention+.36*Beckon*FMath::Sin(Elapsed*8.2);
				}
				break;
			case 8: // Turn into the opening gesture, then address the other side.
				Twist=Gesture*(R.Gesture%2?1.:-1.)*(5.-9.*FMath::SmoothStep(.55,1.42,Elapsed));
				break;
			}
		}
		R.Work=float(Smith ? .46*Work+.78*Settle+.28*Greet : Emphasis*.42+.48*Patrol+.45*Greet);
		auto& J=R.Layer.Joints;
		J[0].Turn=ResidentTurn(.12*R.ShoulderLook+Twist,Breath*1.2-Work*4.-3.*Settle-Bend,Lean);
		J[1].Turn=ResidentTurn(.17*R.ShoulderLook+4.*(Offer-Answer)+Patrol*6.*Scan,Breath*.86-Emphasis*3.-Work*3.-Greet*2.+Lift*4.-3.*Settle,-.38*Lean);
		J[2].Turn=ResidentTurn(.24*R.Look,.31*R.Nod+Beat,-.29*Lean);
		J[3].Turn=ResidentTurn(.47*R.Look-.55*Twist,.69*R.Nod+Beat*3.6-Breath-Greet*5.4+Patrol*4.,2.3*FMath::Sin(T*1.21)+2.9*(Answer-Offer)+Tilt);
		J[4].Turn=ResidentTurn(2.*Shift+6.*Offer,2.7*Breath+Offer*7.,2.4*Shift-8.*Offer);
		J[5].Turn=ResidentTurn(-2.*Shift-6.*Answer-8.*Work,-2.2*Breath+(Smith?22.*Lift+24.*Work:Answer*5.),-2.4*Shift+8.*Answer-6.*Work);
		J[6].Turn=ResidentTurn(-3.*Shift+14.*Patrol-9.*Work,Smith?29.*Lift+21.*Work-4.*Settle+8.*Rebound:Answer*12.+Beat*6.+Patrol*20.,4.*Shift-Emphasis*6.);
		J[7].Turn=ResidentTurn(-9.*Offer,Offer*12.-Beat*5.+Greet*9.,Emphasis*7.);
		J[8].Turn=ResidentTurn(7.*Beat,6.*Emphasis,-12.*Offer);
		J[9].Turn=ResidentTurn(-7.*Beat,Smith?-12.*Lift-9.*Settle+16.*Rebound:8.*Beat,9.*Answer);
		AnimateResidentFabric(R,Dt,Range);
	}
}

void ADBWorld::Residents()
{
	auto* Human=DBAssets::Find<USkeletalMesh>(TEXT("Hero/hero"));
	if (!Human) return;
	TArray<UAnimSequence*> CommonClips;
	for(const TCHAR* ClipName:{TEXT("idle"),TEXT("talk"),TEXT("interact"),TEXT("cast_loop")})
		CommonClips.Add(DBAssets::Find<UAnimSequence>(FString(TEXT("Hero/A_"))+ClipName));
	auto Add=[&](FVector P,float Yaw,const TCHAR* Action,const TCHAR* Hair,float Size,bool Smith=false,FString Style=FString(),int TradeIndex=0,bool Shepherd=false)
	{
		auto* Body=NewObject<USkeletalMeshComponent>(this);
		Body->SetupAttachment(RootComponent);
		Body->SetSkeletalMeshAsset(Human);
		Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Body->SetCullDistance(6200);
		Body->RegisterComponent();
		Body->SetWorldLocationAndRotation(P,FRotator(0,Yaw-90,0));
		Body->SetWorldScale3D(FVector(Size));
		for (int I=0; I<Human->GetMaterials().Num(); ++I)
		{
			const FString Part=Human->GetMaterials()[I].MaterialSlotName.ToString();
			if (Part.StartsWith(TEXT("hair_")) && Part!=Hair) Body->ShowMaterialSection(I,I,false,0);
		}
		Body->SetAnimInstanceClass(UDBAnimInstance::StaticClass());
		auto* ResidentAnim=Cast<UDBAnimInstance>(Body->GetAnimInstance());
		if(ResidentAnim)
		{
			const int I=LocalDrivers.Add(FResidentDriver{Body});
			auto& R=ResidentAnim->Resident;
			R.Trade=Style.IsEmpty()?TradeIndex:Style==TEXT("Tide")?9:8;
			R.Tempo=.84f+.038f*((I*5)%9);
			R.Time=I*2.37f;
			R.NextGesture=R.Time+.65f+.37f*((I*7)%11);
			R.Layer.Active=true;
			const FName Bones[]={TEXT("spine_01"),TEXT("spine_03"),TEXT("neck_01"),TEXT("head"),
				TEXT("upperarm_l"),TEXT("upperarm_r"),TEXT("lowerarm_r"),
				TEXT("lowerarm_l"),TEXT("hand_l"),TEXT("hand_r")};
			static_assert(UE_ARRAY_COUNT(Bones)==FResidentPoseLayer::JointCount);
			for(int J=0;J<FResidentPoseLayer::JointCount;++J) R.Layer.Joints[J].Index=Body->GetBoneIndex(Bones[J]);
			for(auto* CommonClip:CommonClips) ResidentAnim->ResidentClips.Add(CommonClip);
			auto* Base=ResidentAnim->ResidentClips[R.Trade==9?3:0].Get();
			if(Base)
			{
				ResidentAnim->Play(Base,.1f);
				ResidentAnim->CurrentTime=FMath::Fmod(R.Time,FMath::Max(.01f,Base->GetPlayLength()));
			}
		}
		else if(auto* Clip=DBAssets::Find<UAnimSequence>(FString(TEXT("Hero/A_"))+Action)) Body->PlayAnimation(Clip,true);
		if(Shepherd && ResidentAnim && DressShepherd(Body,ResidentAnim))
		{
			FinishResidentCloth(ResidentAnim->Resident);
			auto& Local=LocalDrivers.Last();
			Local.HasFace=true;
			Local.Phase=1.66f;
			Local.Smile=.29f;
			return;
		}
		if(TradeIndex>0)
		{
			DressMarketResident(Body,TradeIndex,LocalNames.Num());
			if(ResidentAnim) FinishResidentCloth(ResidentAnim->Resident);
		}
		if (!Style.IsEmpty())
		{
			const FString Name=Style.ToLower();
			auto* Fresh=DBCast::Figure(Name);
			auto* Mesh=Fresh ? Fresh : DBAssets::Find<USkeletalMesh>(TEXT("Trial/Cast/")+Name+TEXT("/")+Name+TEXT("/SkeletalMeshes/")+Name);
			if (!Mesh) return;
			Body->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			Body->SetVisibility(false);
			UDBCastFigure* Figure=Fresh ? NewObject<UDBCastFigure>(this) : nullptr;
			auto* Costume=Figure ? static_cast<UPoseableMeshComponent*>(Figure) : NewObject<UPoseableMeshComponent>(this);
			Costume->SetupAttachment(Body);
			Costume->SetSkinnedAssetAndUpdate(Mesh);
			Costume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Costume->SetCullDistance(5100);
			ADBHero::Dress(Costume,Style);
			Costume->RegisterComponent();
			if(Figure) Figure->Wear(Body,Name);
			else
			{
				DressCastHair(Costume,Style);
				if(ResidentAnim) DressWorkingCloth(Costume,ResidentAnim,ResidentAnim->Resident.Trade);
			}
			FResidentPose Entry{Body,Costume,{}};
			const auto& Ref=Mesh->GetRefSkeleton();
			for (int I=0;I<Ref.GetNum();++I) Entry.Map.Add(Body->GetBoneIndex(Ref.GetBoneName(I)));
			Villagers.Add(MoveTemp(Entry));
			const bool Mage=Style==TEXT("Tide");
			auto* Bottle=NewObject<UStaticMeshComponent>(this);
			Bottle->SetStaticMesh(DBAssets::Shape(TEXT("Sphere")));
			Bottle->SetupAttachment(Costume,TEXT("hand_l"));
			Bottle->SetRelativeLocation(FVector(1.8,6.7,-6.6));
			Bottle->SetCullDistance(4800);
			Bottle->SetRelativeScale3D(Mage?FVector(.105):FVector(.064,.064,.097));
			Bottle->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Bottle->SetMaterial(0,DBAssets::Find<UMaterialInterface>(Mage?TEXT("Trial/Wardrobe/M_Star"):TEXT("Trial/Wardrobe/M_Tonic")));
			Bottle->RegisterComponent();
			if (!Mage)
			{
				auto Top=[&](FVector Position,FVector Scale,const TCHAR* Finish)
				{
					auto* Neck=NewObject<UStaticMeshComponent>(this);
					Neck->SetupAttachment(Costume,TEXT("hand_l"));
					Neck->SetStaticMesh(DBAssets::Shape(TEXT("Cylinder")));
					Neck->SetMaterial(0,DBAssets::Find<UMaterialInterface>(Finish));
					Neck->SetRelativeLocation(Position);
					Neck->SetRelativeScale3D(Scale);
					Neck->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					Neck->SetCullDistance(3200);
					Neck->RegisterComponent();
				};
				Top(FVector(1.8,6.7,-1.2),FVector(.035,.035,.037),TEXT("Trial/Wardrobe/M_Dawn_gold"));
				Top(FVector(1.8,6.7,1.0),FVector(.028,.028,.017),TEXT("Trial/Wardrobe/M_Dawn_brown"));
			}
			StreetLight(P+FRotator(0,Yaw,0).Vector()*112+FVector(0,0,227));
			StreetLights.Last()->SetAttenuationRadius(475.f);
			auto* Magic=NewObject<UPointLightComponent>(this);
			Magic->SetupAttachment(Bottle);
			Magic->SetLightColor(FLinearColor(.12f,.51f,1.f));
			Magic->SetIntensityUnits(ELightUnits::Lumens);
			Magic->SetIntensity(Mage?2.8f:.55f);
			Magic->SetAttenuationRadius(124);
			Magic->SetCastShadows(false);
			Magic->MaxDrawDistance=2400;
			Magic->RegisterComponent();
			return;
		}
		if (Smith)
		{
			auto* Mesh=DBAssets::Find<USkeletalMesh>(TEXT("Trial/People/blacksmith/SkeletalMeshes/blacksmith"));
			if (!Mesh) return;
			Body->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			Body->SetVisibility(false);
			auto* Artisan=NewObject<USkeletalMeshComponent>(this);
			Artisan->SetupAttachment(Body);
			Artisan->SetSkeletalMeshAsset(Mesh);
			// The artisan import has untextured skin and hair slots. Its head
			// shares the base human's atlas and the strand slot includes the beard.
			for(int Slot=0;Slot<Mesh->GetMaterials().Num();++Slot)
			{
				const FName Part=Mesh->GetMaterials()[Slot].MaterialSlotName;
				UMaterialInterface* Finish=nullptr;
				if(Part==TEXT("lb_face")) Finish=DBAssets::Material(TEXT("skin"));
				else if(Part==TEXT("lb_eye")) Finish=DBAssets::Material(TEXT("eyes"));
				else if(Part==TEXT("lb_strand")) Finish=DBAssets::Material(TEXT("brows"));
				if(Finish) Artisan->SetMaterial(Slot,Finish);
			}
			Artisan->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Artisan->RegisterComponent();
			Artisan->SetLeaderPoseComponent(Body);
			if(ResidentAnim)
			{
				DressWorkingCloth(Artisan,ResidentAnim,0);
				FinishResidentCloth(ResidentAnim->Resident);
			}
			Artisan->SetCullDistance(4800);
		}
	};
	const bool WholeVillage=FParse::Param(FCommandLine::Get(),TEXT("VillagePreview"));
	// Each Close resident replaces the original body and all its overlays.
	// Failed checks fall through to the existing work pose and costume.
	auto TryResidentPreview=[&](const FVector& P,float Yaw,float Size,const FResidentPreview& Preview)
	{
		const FString Asset=FString(Preview.Role)+TEXT("MasterClose");
		const FString Base=FString::Printf(TEXT("ArtExpansion/Characters/Close/%s/%s/SkeletalMeshes/%s"),*Asset,*Asset,*Asset);
		auto* Mesh=DBAssets::Find<USkeletalMesh>(Base);
		auto* Idle=DBAssets::Find<UAnimSequence>(Base+TEXT("_Anim"));
		if(!Mesh || !Mesh->GetSkeleton() || !Idle || Idle->GetSkeleton()!=Mesh->GetSkeleton() ||
			!FMath::IsNearlyEqual(Idle->GetPlayLength(),6.f,.05f) || Mesh->GetMaterials().IsEmpty()) return false;
		for(const auto& Slot:Mesh->GetMaterials()) if(!Slot.MaterialInterface) return false;
		const auto& Rig=Mesh->GetRefSkeleton();
		if(Rig.FindBoneIndex(TEXT("hand_r"))==INDEX_NONE || Rig.FindBoneIndex(TEXT("head"))==INDEX_NONE) return false;
		auto* Master=NewObject<USkeletalMeshComponent>(this);
		Master->SetupAttachment(RootComponent);
		Master->SetSkeletalMeshAsset(Mesh);
		// The original imported skin and hair shaders were authored for idle
		// poses. Both sections carry nonzero blink or brow deltas. Bind the
		// morph-capable copies before registration, leaving the art intact.
		const int32 SkinSlot=Master->GetMaterialIndex(TEXT("skin"));
		const int32 BrowSlot=Master->GetMaterialIndex(TEXT("brows"));
		auto* Skin=DBAssets::Find<UMaterialInterface>(
			FString::Printf(TEXT("World/ResidentFinishes/MI_Close_%s_skin"),Preview.Role));
		auto* Hair=DBAssets::Find<UMaterialInterface>(TEXT("World/ResidentFinishes/M_Locks"));
		const bool Ready=Skin && Hair && SkinSlot!=INDEX_NONE && BrowSlot!=INDEX_NONE;
		if(Ready)
		{
			Master->SetMaterial(SkinSlot,Skin);
			Master->SetMaterial(BrowSlot,Hair);
		}
		else UE_LOG(LogTemp,Warning,TEXT("%sPreview: missing expression finish, keeping the original idle"),Preview.Role);
		Master->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Master->SetCanEverAffectNavigation(false);
		Master->SetCullDistance(4800);
		Master->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPose;
		Master->RegisterComponent();
		Master->SetWorldLocationAndRotation(P,FRotator(0,Yaw-90,0));
		Master->SetWorldScale3D(FVector(Size));
		// Preserve the native work loops under the greeting gestures.
		const bool Captain=&Preview==&EdricWatch;
		const bool Clerk=&Preview==&OrrenGuild;
		const bool Counter=Clerk || &Preview==&MinaBakery;
		UDBAnimInstance* Greeting=nullptr;
		if((Captain || Counter || &Preview==&ElsbethHerbs) && Rig.FindBoneIndex(TEXT("neck_01"))!=INDEX_NONE)
		{
			if(&Preview==&ElsbethHerbs) FinishTradingClothes(Master,false);
			Master->SetAnimInstanceClass(UDBAnimInstance::StaticClass());
			Greeting=Cast<UDBAnimInstance>(Master->GetAnimInstance());
		}
		if(!Greeting) Master->PlayAnimation(Idle,true);
		if(!Master->GetAnimInstance())
		{
			Master->DestroyComponent();
			return false;
		}
		// Stagger loops so people working together don't all turn in unison.
		const int32 Index=LocalDrivers.Num();
		const float Phase=FMath::Fmod(Index*2.37f,Idle->GetPlayLength());
		const float Tempo=.94f+.02f*((Index*5)%7);
		if(Captain) DressWatchCaptain(Master);
		if(Counter) DressSquareWorker(Master,Clerk);
		if(Greeting)
		{
			Greeting->Resident.Tempo=Tempo;
			Greeting->Resident.Layer.Active=true;
			Greeting->Resident.Layer.Joints[0].Index=Rig.FindBoneIndex(TEXT("neck_01"));
			Greeting->Resident.Layer.Joints[1].Index=Rig.FindBoneIndex(TEXT("head"));
			if(Counter)
			{
				Greeting->Resident.Layer.Joints[2].Index=Rig.FindBoneIndex(TEXT("lowerarm_r"));
				Greeting->Resident.Layer.Joints[3].Index=Rig.FindBoneIndex(TEXT("hand_r"));
				Greeting->Resident.Layer.Joints[4].Index=Rig.FindBoneIndex(TEXT("lowerarm_l"));
				Greeting->Resident.Layer.Joints[5].Index=Rig.FindBoneIndex(TEXT("hand_l"));
			}
			Greeting->Play(Idle,.1f);
			Greeting->CurrentTime=Phase;
		}
		else
		{
			Master->SetPosition(Phase,false);
			Master->SetPlayRate(Tempo);
		}
		const bool HasFace=Ready && Mesh->FindMorphTarget(BlinkLeft) && Mesh->FindMorphTarget(BlinkRight)
			&& Mesh->FindMorphTarget(RaiseBrow) && Mesh->FindMorphTarget(SmileShape);
		// Aven and Alba keep the unique tags used by the pose inspector
		// even though the clerk and baker share their underlying outfits.
		const TCHAR* PoseName=Counter ? Preview.Person : Preview.Role;
		Master->ComponentTags.Add(FName(*(FString(PoseName)+TEXT("MasterPreview"))));
		LocalDrivers.Add(FResidentDriver{Master,Yaw,Phase,Preview.Smile,HasFace});
		UE_LOG(LogTemp,Display,TEXT("%sPreview: %s %s idle %.2f s at %s face=%d"),
			Preview.Role,Preview.Person,*Asset,Idle->GetPlayLength(),*P.ToString(),int32(HasFace));
		return true;
	};
	auto Meet=[&](FVector P,float Yaw,int TradeIndex,const TCHAR* Name,const TCHAR* Line,const FResidentPreview* Preview=nullptr)
	{
		LocalNames.Add(Name);
		LocalPositions.Add(P);
		LocalLines.Add(Line);
		const TCHAR* Hair[]={TEXT("hair_short"),TEXT("hair_swept"),TEXT("hair_tied"),TEXT("hair_short"),
			TEXT("hair_short"),TEXT("hair_long"),TEXT("hair_tied"),TEXT("hair_swept")};
		const float BuildScale[]={1.07f,.99f,.943f,1.075f,1.019f,.965f,.973f,1.02f};
		const TCHAR* Clip=TradeIndex==0 ? TEXT("interact") : TradeIndex==3 || TradeIndex==7 ? TEXT("idle") :
			LocalNames.Num()%2 ? TEXT("talk") : TEXT("idle");
		const float Size=BuildScale[TradeIndex]+.009f*(LocalNames.Num()%4);
		if(Preview && (WholeVillage || FParse::Param(FCommandLine::Get(),*(FString(Preview->Role)+TEXT("Preview")))))
		{
			if(TryResidentPreview(P,Yaw,Size,*Preview)) return;
			UE_LOG(LogTemp,Warning,TEXT("%sPreview: incomplete mesh, materials or idle, using original %s"),Preview->Role,Preview->Person);
		}
		Add(P,Yaw,Clip,Hair[TradeIndex],Size,TradeIndex==0,FString(),TradeIndex,FCString::Strcmp(Name,TEXT("Wren / Shepherd"))==0);
	};
	Meet({225184,23158,6869},126,0,TEXT("Bram / Blacksmith"),TEXT("Bring your hunting materials back to town. A fresh edge makes a long hunt kinder."),&BramForge);
	// Keep the two contacts on opposite sides of the square's lamp.
	// Orren used to stand only 28 cm from the timber post. Leave room
	// for both the greeting reach and the approach from the west.
	Meet({224210,23278,6869},140,1,TEXT("Orren / Guild clerk"),TEXT("My sister keeps the ferry ledger at Rivers Bend. She writes a much neater hand than I do."),&OrrenGuild);
	Meet({224160,23590,6869},-152,2,TEXT("Mina / Baker"),TEXT("The watch buys every loaf before sunup. I keep one back for the night patrol."),&MinaBakery);
	Meet({224140,22560,6869},-40,3,TEXT("Edric / Watch captain"),TEXT("If the trail goes quiet, look up. The largest spiders barely stir the leaves."),&EdricWatch);
	Meet({223570,23358,6869},-62,5,TEXT("Elsbeth / Herbalist"),TEXT("See the purple bells along the road? Bruise the leaves and they smell of black tea."),&ElsbethHerbs);
	// Keep the west approach to Edric clear. Cal used to win the nearest
	// conversation while standing offscreen beside the player.
	Meet({223868,22840,6869},104,7,TEXT("Cal / Outrider"),TEXT("I rode through Sunfield yesterday. Something had dragged an entire fence into the wood."),&CalStables);
	struct FNeighbour { int Stop,TradeIndex; const TCHAR *Name,*Line; const FResidentPreview* Preview=nullptr; };
	const FNeighbour Neighbours[]={
		{3,1,TEXT("Maret / Ferry clerk"),TEXT("Orren still owes me two silver for his last crossing. Tell him I keep good records."),&MaretFerry},
		{3,4,TEXT("Iven / Ferryman"),TEXT("The current pulls east past the second pier. I lost my best pole there.")},
		{3,2,TEXT("Lyra / Dyer"),TEXT("The red pennants are mine. Madder root and a little patience.")},
		{3,3,TEXT("Tobin / Gate watch"),TEXT("The north gate takes four of us to close when the wind turns.")},
		{4,0,TEXT("Hagen / Armorer"),TEXT("Hear that thin ring? Too much carbon. Back into the fire it goes.")},
		{4,3,TEXT("Kerr / Pass warden"),TEXT("Beyond the arch the road narrows twice. Keep the cliff on your right.")},
		{4,6,TEXT("Sella / Wool spinner"),TEXT("One winter cloak takes me six days. The miners wear through one in a month.")},
		{4,7,TEXT("Aven / Mountain guide"),TEXT("I mark the safe trail with three stones. Snow covered every one last night."),&AvenPass},
		{6,2,TEXT("Nessa / Miller"),TEXT("We sow rye along the hedges. It stands up better in a hard wind.")},
		{6,4,TEXT("Cobb / Field hand"),TEXT("I saw a stag step clean over the fence. Never touched the top rail."),&CobbField},
		{6,7,TEXT("Wren / Shepherd"),TEXT("My old dog refuses to cross that tree line. I trust her more than any map.")},
		{7,5,TEXT("Yara / Marsh healer"),TEXT("Cut the reeds above the waterline. The sap below it burns.")},
		{7,6,TEXT("Fenn / Reed weaver"),TEXT("A basket needs a strong rim. The rest can bend as much as it likes.")},
		{7,7,TEXT("Bran / Fen scout"),TEXT("A lantern that moves against the wind belongs to no patrol of ours.")},
		{8,4,TEXT("Petra / Net maker"),TEXT("A torn net tells you what slipped through. Those holes are the size of a horse.")},
		{8,1,TEXT("Dain / Harbor master"),TEXT("Three boats came in on the evening tide. All three carried letters for the same house.")},
		{8,2,TEXT("Edda / Salter"),TEXT("You can smell a storm in the salt sheds hours before the sky changes.")},
		{17,7,TEXT("Remy / Lamplighter"),TEXT("I trim the wicks one by one. At dusk I count the lights all the way home.")},
		{17,2,TEXT("Alba / Innkeeper"),TEXT("Rowan left fresh draughts at the stall. Best stop there before heading out."),&AlbaInn},
		{17,3,TEXT("Bryn / Palisade watch"),TEXT("We drove those stakes deep. Something on the other side still shakes them loose.")},
		{18,6,TEXT("Ansel / Storykeeper"),TEXT("I remember the lake before it froze. There were red sails on it every summer."),&AnselStories},
		{18,2,TEXT("Isa / Furrier"),TEXT("Turn the seams inward. Even a finger of exposed skin will freeze on the pass."),&IsaFurs},
		{18,3,TEXT("Nils / Ridge patrol"),TEXT("Listen for the bell when the snow gets thick. It carries farther than a shout.")},
		{19,4,TEXT("Jory / Boatwright"),TEXT("Every plank in that bow was bent over steam. Took us three days.")},
		{19,1,TEXT("Una / Customs clerk"),TEXT("Tide studies the water for hours. I think she can read it like a book.")},
		{19,7,TEXT("Marin / River pilot"),TEXT("The deep channel bends close to the bank here. Stay off the wet stones.")}
	};
	TArray<FIntPoint,TInlineAllocator<32>> Candidates;
	for (int I:{3,4,6,7,8,17,18,19})
	{
		if (!Stops.IsValidIndex(I)) continue;
		const auto& S=Stops[I];
		auto Local=[&](double X,double Y)
		{
			FVector P=S.Position+FRotator(0,S.Yaw,0).RotateVector(FVector(X*100,Y*100,0));
			P.Z=Elevation(P.X,P.Y)+2;
			return P;
		};
		const double Along=I==19 ? -5.:10.;
		const FVector2D Spots[]={{Along,4.1},{Along+.35,5.83},{I==19 ? -3.4 : 2.1,-3.7},{16.,-4.3}};
		const float Bearings[]={79,-102,126,102};
		int J=0;
		for(const auto& N:Neighbours) if(N.Stop==I)
		{
			Meet(Local(Spots[J].X,Spots[J].Y),S.Yaw+Bearings[J],N.TradeIndex,N.Name,N.Line,N.Preview);
			Candidates.Emplace(I,LocalNames.Num()-1);
			++J;
		}
		if (I==17) Add(Local(4.2,-2.35),S.Yaw+145,TEXT("talk"),TEXT("hair_long"),1.f,false,TEXT("Rowan"));
		if (I==19) Add(Local(4.8,2.1),S.Yaw-152,TEXT("cast_loop"),TEXT("hair_short"),1.02f,false,TEXT("Tide"));
		if (I==18) Meet(Local(6.1,-3.3),S.Yaw+125,0,TEXT("Tor / Toolsmith"),TEXT("I heat the tongs first. A cold grip can crack the finest blade in this weather."));
	}
	// Plan only after the last stall, villager and vendor has a position.
	for (const auto& Candidate : Candidates) PlanVillageWalk(Candidate.X,Candidate.Y);
}

int ADBWorld::NearbyVendor(const FVector& Here) const
{
	const int Local=NearbyLocal(Here);
	const double Range=Local==INDEX_NONE ? FMath::Square(550.) : FVector::DistSquared(Here,LocalPositions[Local]);
	for (int I=0;I<Villagers.Num();++I)
		if (FVector::DistSquared(Here,Villagers[I].Driver->GetComponentLocation())<Range) return I;
	return INDEX_NONE;
}

void ADBWorld::UpdateResidents()
{
	const auto* Player=GetWorld()->GetFirstPlayerController();
	if (!Player || !Player->GetPawn()) return;
	const FVector Here=Player->GetPawn()->GetActorLocation();
	const float Dt=FMath::Min(GetWorld()->GetDeltaSeconds(),.15f);
	const double Time=GetWorld()->GetTimeSeconds();
	for(auto& Local:LocalDrivers)
	{
		auto* Driver=Local.Mesh;
		// The pose clock already stops at 63 m, but hidden costume drivers
		// otherwise keep evaluating the same pose and refreshing every bone.
		// Wake beyond the 62 m mesh cull plus the 7.1 m camera boom. Separate
		// sleep and wake distances avoid tick registration churn at the edge.
		const double RangeSq=FVector::DistSquared(Here,Driver->GetComponentLocation());
		const bool Ticking=Driver->IsComponentTickEnabled();
		const bool Needed=RangeSq<FMath::Square(Ticking?8000.:7400.);
		if(Ticking!=Needed) Driver->SetComponentTickEnabled(Needed);
		// Keep morph work within conversation distance. Clear once, even
		// after fast travel, so a hidden villager can't return mid-blink.
		if(Local.HasFace && RangeSq<FMath::Square(700.))
		{
			AnimateGreeting(Driver,RangeSq,Time,Local.Phase,Local.Smile);
			Local.FaceActive=true;
		}
		else if(Local.FaceActive)
		{
			Driver->ClearMorphTargets();
			Local.FaceActive=false;
		}
		if(RangeSq>FMath::Square(6300.)) continue;
		if(Local.WalkIndex!=INDEX_NONE && StepVillageWalk(Local,Here,Dt)) continue;
		auto* ResidentAnim=Cast<UDBAnimInstance>(Driver->GetAnimInstance());
		const bool Captain=ResidentAnim && Driver->ComponentHasTag(CaptainDriver);
		const bool Counter=Driver->ComponentHasTag(ClerkDriver) || Driver->ComponentHasTag(BakerDriver);
		if(ResidentAnim && !Captain && !Counter && !Driver->ComponentHasTag(HerbalistDriver))
			AnimateResident(Driver,*ResidentAnim,Here,Dt,float(FMath::Sqrt(RangeSq)),Driver->ComponentHasTag(ShepherdDriver));
		else
		{
			TurnToCustomer(Driver,Here,RangeSq,Dt,Local.RestYaw);
			if(ResidentAnim) AnimateCloseGreeting(Driver,*ResidentAnim,Here,Dt,RangeSq,Captain);
		}
	}
	for (const auto& R:Villagers)
		if (FVector::DistSquared(Here,R.Driver->GetComponentLocation())<FMath::Square(5500.))
			ADBHero::TransferPose(R.Driver,R.Outfit,R.Map);
}
