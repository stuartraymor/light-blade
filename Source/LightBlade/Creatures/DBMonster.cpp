#include "Creatures/DBMonster.h"
#include "Creatures/DBAntlerFinish.h"

#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Player/DBAnimInstance.h"
#include "Player/DBCast.h"
#include "DBAssets.h"
#include "Encounters/DBOutlaws.h"
#include "Encounters/DBPatrols.h"
#include "World/DBWorld.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "Rendering/SkeletalMeshRenderData.h"

using namespace dblade;

namespace
{
	// Imported models point along +Y, as Unreal's importer leaves them.
	const FRotator ModelForward(0.f, -90.f, 0.f);
	constexpr float SegmentLengths[4] = { 32.f, 100.f, 95.f, 115.f };
	constexpr float CoilLength = 620.f;
	// Colony Stride moves the planted feet through a sinusoidal 25 cm
	// sweep at gameplay scale. Match the peak speed at mid-stance.
	constexpr float SpiderCycle = 79.f;

	FColor WolfIris(double X,double Z)
	{
		const double Radius=X*X+1.52*Z*Z;
		const double Rim=1.-FMath::SmoothStep(.69,2.94,Radius);
		const double Core=1.-FMath::SmoothStep(.24,1.88,Radius);
		const double Pupil=FMath::SmoothStep(.16,.41,FMath::Abs(X)+.32*Z*Z);
		const double Amber=(.14*Rim+.86*Core)*Pupil;
		const double Glint=1.-FMath::SmoothStep(.014,.158,FMath::Square(X-.41)+FMath::Square(Z-.21));
		return FColor(uint8(1.+52.*Amber+157.*Glint),
			uint8(1.+13.*Amber+132.*Glint),uint8(1.6*Amber+94.*Glint),255);
	}

	// The imported reduction chain leaves too few vertices on the curved
	// eye to carry a slit. Fit both irises to the head in one draw, with
	// the perimeter of each surface buried in the dark skinned eyeball.
	bool FitWolfCorneas(USkeletalMeshComponent& Body)
	{
		auto* Material=DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_Painted_eye"));
		const auto& Ref=Body.GetSkeletalMeshAsset()->GetRefSkeleton();
		const FName Joint(TEXT("head"));
		const int32 Head=Ref.FindBoneIndex(Joint);
		if(Head==INDEX_NONE || !Material) return false;
		FTransform Bind=Ref.GetRefBonePose()[Head];
		for(int32 I=Ref.GetParentIndex(Head);I!=INDEX_NONE;I=Ref.GetParentIndex(I))
			Bind=Bind*Ref.GetRefBonePose()[I];
		const double Scale=Bind.GetLocation().Z/224.;
		TArray<FVector> Points,Normals;
		TArray<int32> Triangles;
		TArray<FVector2D> UV;
		TArray<FColor> Colours;
		constexpr int32 Width=20,Height=14;
		for(double Side:{-1.,1.})
		{
			const FVector Pole(17.935*Side,106.54,226.334);
			const FVector Axis(.425*Side,.905,0.),Across(.905*Side,-.425,0.);
			for(int32 J=0;J<=Height;++J) for(int32 I=0;I<=Width;++I)
			{
				const double U=double(I)/Width,V=double(J)/Height;
				const double X=(U-.5)*4.2,Z=(V-.5)*2.94;
				const double L=X-.24,H=Z+.31*X;
				const double Edge=FMath::Square(X/2.1)+FMath::Square(Z/1.47);
				const double D=.32-.1*(L*L+H*H)-.76*FMath::SmoothStep(.65,1.,Edge);
				const FVector P=Pole+Across*L+FVector::UpVector*H+Axis*D;
				const FVector N=(Axis+.2*(Across*L+FVector::UpVector*H)).GetSafeNormal();
				const int32 A=Points.Add(Bind.InverseTransformPosition(P*Scale));
				Normals.Add(Bind.InverseTransformVectorNoScale(N));
				UV.Emplace(U,V);
				Colours.Add(WolfIris(X,Z));
				if(I==Width || J==Height) continue;
				const int32 B=A+Width+1;
				if(Side>0.) Triangles.Append({A,A+1,B,B,A+1,B+1});
				else Triangles.Append({A,B,A+1,B,B+1,A+1});
			}
		}
		auto* Eyes=NewObject<UProceduralMeshComponent>(Body.GetOwner());
		Eyes->SetupAttachment(&Body,Joint);
		Eyes->SetCanEverAffectNavigation(false);
		Eyes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Eyes->SetCastShadow(false);
		Eyes->SetCullDistance(3600.f);
		Eyes->CreateMeshSection(0,Points,Triangles,Normals,UV,Colours,TArray<FProcMeshTangent>(),false);
		Eyes->SetMaterial(0,Material);
		Eyes->RegisterComponent();
		UE_LOG(LogTemp,Display,TEXT("Hunter eyes: SK_WolfDemonBeastVI on Head, fitted amber corneas"));
		return true;
	}

	bool DressWolfDemon(USkeletalMeshComponent& Body,const FVector& Head,int32 FirstLOD)
	{
		int32 Hair=INDEX_NONE,Bone=INDEX_NONE,Eye=INDEX_NONE,Hide=INDEX_NONE;
		for(int32 Slot=0;Slot<Body.GetNumMaterials();++Slot)
		{
			const auto* Material=Body.GetMaterial(Slot);
			if(!Material) continue;
			const FName Name=Material->GetFName();
			if(Name==TEXT("M_WolfDemonBeastVI_hair")) Hair=Slot;
			if(Name==TEXT("M_WolfDemonBeastVI_bone")) Bone=Slot;
			if(Name==TEXT("M_WolfDemonBeastVI_eye")) Eye=Slot;
			if(Name==TEXT("M_WolfDemonBeastVI_hide")) Hide=Slot;
		}
		if(Hair==INDEX_NONE || Bone==INDEX_NONE) return false;

		// The imported guard hairs carry a fine, directional normal map.
		// Temper its contrast on the reduced ribbons while keeping the
		// authored .85 normal scale for the cinematic sculpt.
		if(FirstLOD>0)
			if(auto* Coat=Body.CreateDynamicMaterialInstance(Hair))
				Coat->SetScalarParameterValue(TEXT("NormalScale"),.5f);

		// Horns, shoulder spikes, claws and teeth share one material. Only
		// the two rows of enamel occupy this part of the VI bind pose.
		const double Scale=Head.Z/224.;
		if(Scale<=0. || FMath::Abs(Head.Y/Scale-65.)>1.) return false;
		const auto* Mesh=Body.GetSkeletalMeshAsset();
		const auto* Data=Mesh ? Mesh->GetResourceForRendering() : nullptr;
		if(!Data || !Data->LODRenderData.IsValidIndex(FirstLOD)) return false;
		auto* IrisMaterial=Eye!=INDEX_NONE ? DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_Painted_eye")) : nullptr;
		TArray<TArray<FColor>,TInlineAllocator<4>> Paint;
		for(int32 Level=FirstLOD;Level<Data->LODRenderData.Num();++Level)
		{
			const auto& LOD=Data->LODRenderData[Level];
			const auto& Positions=LOD.StaticVertexBuffers.PositionVertexBuffer;
			const auto& Source=LOD.StaticVertexBuffers.ColorVertexBuffer;
			const uint32 Count=LOD.GetNumVertices();
			if(!Count || !Positions.GetAllowCPUAccess() || !Positions.GetVertexData() ||
				!Source.GetAllowCPUAccess() || !Source.GetVertexData() ||
				Source.GetNumVertices()!=Count || Positions.GetNumVertices()!=Count) return false;
			auto& Colours=Paint.AddDefaulted_GetRef();
			Source.GetVertexColors(Colours);
			if(uint32(Colours.Num())!=Count) return false;
			int32 Teeth=0;
			int32 Eyes=0;
			for(const auto& Section:LOD.RenderSections)
			{
				const int32 Slot=Section.MaterialIndex;
				if(Slot!=Bone && Slot!=Hide && (!IrisMaterial || Slot!=Eye)) continue;
				if(Section.BaseVertexIndex>=Count || Section.NumVertices>Count-Section.BaseVertexIndex) return false;
				const uint32 End=Section.BaseVertexIndex+Section.NumVertices;
				for(uint32 I=Section.BaseVertexIndex;I<End;++I)
				{
					const FVector P=FVector(Positions.VertexPosition(I))/Scale;
					if(Slot==Eye)
					{
						// Only the sculpt's two tiny flecks project past the
						// corneal pole. Keep them from punching black holes
						// through the fitted iris on the cinematic model.
						const double Depth=.425*(FMath::Abs(P.X)-17.935)+.905*(P.Y-106.54);
						Colours[I]=Depth>.21 ? FColor(24,7,1,255) : FColor(1,1,1,255);
						Eyes|=P.X<0. ? 1 : 2;
						continue;
					}
					if(Slot==Hide)
					{
						// Cast the socket into the lowered brow. Stay clear of
						// the muzzle, cheek scars, ears and curved horns.
						if(P.Y<97. || P.Z<219. || P.Z>234.) continue;
						const double X=FMath::Abs(P.X)-17.935;
						const double Z=P.Z-226.33-.31*X;
						const double Orbit=FMath::Square(X/5.6)+FMath::Square(Z/3.65);
						if(Orbit>=1.8) continue;
						const double Shadow=.37+.63*FMath::SmoothStep(.39,1.8,Orbit);
						auto& C=Colours[I];
						C.R=uint8(C.R*Shadow+.5);
						C.G=uint8(C.G*Shadow+.5);
						C.B=uint8(C.B*Shadow+.5);
						continue;
					}
					if(FMath::Abs(P.X)>17.5 || P.Y<90. || P.Z<186. || P.Z>217.) continue;
					// Keep the stained roots dark. Lift the warm ivory midtones
					// without clipping the naturally pale canine points.
					auto& C=Colours[I];
					const double Wear=FMath::SmoothStep(10.,64.,double(C.G));
					const double Enamel=202.*C.G/(C.G+32.)*Wear;
					C.R=uint8(.44*C.R+.72*Enamel);
					C.G=uint8(.38*C.G+.78*Enamel);
					C.B=uint8(.46*C.B+.69*Enamel);
					++Teeth;
				}
			}
			if(!Teeth || (IrisMaterial && Eyes!=3)) return false;
		}
		for(int32 I=0;I<Paint.Num();++I) Body.SetVertexColorOverride(FirstLOD+I,Paint[I]);
		UE_LOG(LogTemp,Display,TEXT("WolfVI: enamel across %d LODs starting at %d"),Paint.Num(),FirstLOD);
		if(!IrisMaterial) return false;
		Body.SetMaterial(Eye,IrisMaterial);
		return true;
	}

	// The Orb's pigment map multiplies vertex colours averaging just .01
	// in the abdomen. Open the middle of that range without clipping
	// pale shell markings or tinting the dark seams between the plates.
	uint8 ShellPigment(uint8 Value,float Gain)
	{
		const float V=float(Value);
		return uint8(FMath::RoundToInt(255.f*V*Gain/(255.f+V*(Gain-1.f))));
	}

	// The Spiked scout has a different paint range to the Orb. Its brow
	// averages only (8,3,2) before the texture is applied. Distinguish
	// worn ridges from the dark membrane under the plates in bind space.
	void ScuffSpikedShell(FColor& C,const FVector3f& P,float Forward,float Up,bool Plate)
	{
		const float Wear=FMath::SmoothStep(-.32f,.85f,Up+.21f*Forward);
		if(!Plate)
		{
			C.R=ShellPigment(C.R,1.4f+.95f*Wear);
			C.G=ShellPigment(C.G,1.5f+1.3f*Wear);
			C.B=ShellPigment(C.B,1.6f+1.4f*Wear);
			return;
		}
		// Both sides share the same VI carving. Copper at the roots of
		// the fangs, a cooler rubbed edge over the eyes and dorsal barbs.
		const float Front=FMath::SmoothStep(44.f,73.f,P.Y)*(1.f-FMath::SmoothStep(34.f,48.f,FMath::Abs(P.X)));
		const float Brow=Front*FMath::SmoothStep(75.f,97.f,P.Z);
		const float Fang=Front*(1.f-FMath::SmoothStep(62.f,83.f,P.Z));
		const float Tip=FMath::SmoothStep(171.f,207.f,P.Z);
		const float Groove=.58f+.42f*FMath::SmoothStep(2.f,15.f,float(C.R));
		const float Raised=Wear*Groove*(1.f+.34f*Brow)+.57f*Tip;
		C.R=ShellPigment(C.R,2.5f+2.1f*Raised+1.1f*Fang);
		C.G=ShellPigment(C.G,2.3f+4.6f*Raised+.29f*Fang);
		C.B=ShellPigment(C.B,2.25f+6.45f*Raised);
	}

	void DressColonyShell(USkeletalMeshComponent& Body,bool Orb,const FVector& Head)
	{
		const auto* Mesh=Body.GetSkeletalMeshAsset();
		const auto* Data=Mesh ? Mesh->GetResourceForRendering() : nullptr;
		if(!Data || Data->LODRenderData.Num()==0) return;
		const float Scale=float(Head.Z/86.11);
		if(!Orb && (Scale<=0.f || FMath::Abs(Head.Y/Scale-34.008)>1.)) return;
		const FName HideName(Orb ? TEXT("M_OrbSpiderColonyVI_hide") : TEXT("M_SpikedSpiderColonyVI_hide"));
		const FName BoneName(Orb ? TEXT("M_OrbSpiderColonyVI_bone") : TEXT("M_SpikedSpiderColonyVI_bone"));
		int32 Hide=INDEX_NONE,Bone=INDEX_NONE;
		for(int32 Slot=0;Slot<Body.GetNumMaterials();++Slot)
		{
			const auto* Surface=Body.GetMaterial(Slot);
			if(!Surface) continue;
			if(Surface->GetFName()==HideName) Hide=Slot;
			if(Surface->GetFName()==BoneName) Bone=Slot;
		}
		if(Hide==INDEX_NONE || Bone==INDEX_NONE) return;

		// Prepare all levels together before registration. A stripped or
		// partially streamed mesh retains its original paint at every LOD.
		TArray<TArray<FColor>,TInlineAllocator<3>> Coats;
		for(const auto& Level:Data->LODRenderData)
		{
			const auto& Positions=Level.StaticVertexBuffers.PositionVertexBuffer;
			const auto& Source=Level.StaticVertexBuffers.ColorVertexBuffer;
			const auto& Basis=Level.StaticVertexBuffers.StaticMeshVertexBuffer;
			const uint32 Count=Level.GetNumVertices();
			if(!Orb && (!Positions.GetAllowCPUAccess() || !Positions.GetVertexData() || Positions.GetNumVertices()!=Count)) return;
			if(!Count || !Source.GetAllowCPUAccess() || !Source.GetVertexData() ||
				!Basis.GetAllowCPUAccess() || !Basis.GetTangentData() ||
				Source.GetNumVertices()!=Count || Basis.GetNumVertices()!=Count) return;
			auto& Paint=Coats.AddDefaulted_GetRef();
			Source.GetVertexColors(Paint);
			if(uint32(Paint.Num())!=Count) return;
			bool bHide=false,bBone=false;
			for(const auto& Section:Level.RenderSections)
			{
				if(Section.MaterialIndex!=Hide && Section.MaterialIndex!=Bone) continue;
				if(Section.BaseVertexIndex>=Count || Section.NumVertices>Count-Section.BaseVertexIndex) return;
				bHide|=Section.MaterialIndex==Hide;
				bBone|=Section.MaterialIndex==Bone;
				const uint32 End=Section.BaseVertexIndex+Section.NumVertices;
				for(uint32 I=Section.BaseVertexIndex;I<End;++I)
				{
					// Pale upper ridges, copper undersides. This gradient moves
					// with the leg plates. Lighting still comes from the scene.
					const auto N=Basis.VertexTangentZ(I);
					FColor& C=Paint[I];
					if(!Orb)
					{
						ScuffSpikedShell(C,Positions.VertexPosition(I)/Scale,N.Y,N.Z,Section.MaterialIndex==Bone);
						continue;
					}
					const float Ridge=.5f+.5f*N.Z;
					C.R=ShellPigment(C.R,2.4f+2.1f*Ridge);
					C.G=ShellPigment(C.G,2.2f+3.3f*Ridge);
					C.B=ShellPigment(C.B,2.1f+4.8f*Ridge);
				}
			}
			if(!bHide || !bBone) return;
		}
		for(int32 Level=0;Level<Coats.Num();++Level) Body.SetVertexColorOverride(Level,Coats[Level]);
		UE_LOG(LogTemp,Display,TEXT("SpiderVI: %s shell pigment on %d LODs"),Orb ? TEXT("Orb") : TEXT("Spiked"),Coats.Num());
	}

	// Leave the handoff and generated distance mesh unchanged. Both use
	// the same five slots, but individual LODs can reorder their sections.
	void ApplyOssuaryFinishes(USkeletalMeshComponent& Body)
	{
		int32 HideSlot=INDEX_NONE, BoneSlot=INDEX_NONE;
		const FName HideName(TEXT("M_OssuaryHoundBeastVI_hide"));
		const FName BoneName(TEXT("M_OssuaryHoundBeastVI_bone"));
		for(int32 Slot=0;Slot<Body.GetNumMaterials();++Slot)
		{
			const auto* Source=Body.GetMaterial(Slot);
			if(!Source) continue;
			if(Source->GetFName()==HideName) HideSlot=Slot;
			if(Source->GetFName()==BoneName) BoneSlot=Slot;
		}
		if(HideSlot==INDEX_NONE || BoneSlot==INDEX_NONE) return;
		auto* Hide=DBAssets::Find<UMaterialInterface>(TEXT("World/Finishes/M_OssuaryHideVI"));
		auto* Bone=DBAssets::Find<UMaterialInterface>(TEXT("World/Finishes/M_OssuaryBoneVI"));
		if(!Hide || !Bone) return;
		Body.SetMaterial(HideSlot,Hide);
		Body.SetMaterial(BoneSlot,Bone);
		UE_LOG(LogTemp,Display,TEXT("OssuaryFinish: hide slot %d, bone slot %d"),HideSlot,BoneSlot);
	}
}

ADBMonster::ADBMonster()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	Pivot->SetupAttachment(RootComponent);
	Coils = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Coils"));
	Coils->SetupAttachment(RootComponent);
	Coils->SetUsingAbsoluteLocation(true);
	Coils->SetUsingAbsoluteRotation(true);
	Coils->SetUsingAbsoluteScale(true);
	Coils->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Glint = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glint"));
	Glint->SetupAttachment(Pivot);
	// The light follows the jaw and can pass through skin during a lunge.
	// Bound its peak even at contact distance, especially during pack attacks.
	Glint->SetUseInverseSquaredFalloff(false);
	Glint->SetIntensityUnits(ELightUnits::Unitless);
	Glint->SetLightFalloffExponent(3.f);
	Glint->SetAttenuationRadius(205.f);
	Glint->SetSourceRadius(16.f);
	Glint->SetIntensity(0.f);
	Glint->SetCastShadows(false);
	for (int32 I = 0; I < LegCount; ++I) StepTime[I] = 1.f;
}

void ADBMonster::SetActorHiddenInGame(bool bNewHidden)
{
	if(IsHidden()==bNewHidden) return;
	Super::SetActorHiddenInGame(bNewHidden);
	// Pause the hidden knight's driver only when the entire actor disappears.
	// The visible suit still needs its invisible skeleton to animate every frame.
	for(auto* Skin:{Adversary.Get(),HunterRig.Get(),ColonySpider.Get()})
		if(Skin) Skin->SetComponentTickEnabled(!bNewHidden);
	// The poseable fallback meshes also refresh their bones and child
	// attachments on tick, even when the frontier has hidden the actor.
	if(Rig) Rig->SetComponentTickEnabled(!bNewHidden);
	if(Outlaw) Outlaw->SetComponentTickEnabled(!bNewHidden);
}

UStaticMeshComponent* ADBMonster::AddPart(const FString& Model, const TCHAR* Fallback, const FString& Material)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
	UStaticMesh* Mesh = DBAssets::Mesh(Model);
	Part->SetStaticMesh(Mesh ? Mesh : DBAssets::Shape(Fallback));
	if (!Mesh) Part->SetMaterial(0, DBAssets::Material(Material));
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetupAttachment(Pivot);
	Part->RegisterComponent();
	Parts.Add(Part);
	return Part;
}

bool ADBMonster::HunterContact(bool Frontal,FVector& OutContact) const
{
	// Sample the presented pose once, including the spider's vertical leap.
	// The legacy poseable hunters use different bones and bind coordinates.
	const auto* Skin=HunterRig ? HunterRig.Get() : ColonySpider.Get();
	if(!Skin || !Skin->GetSkinnedAsset()) return false;
	if(Rules.Kind==Species::Walker)
	{
		// The chest pivot sits just below the bark plates. Follow the
		// animated sternum as the shoulder roots rock through a slam.
		const FTransform ChestPose=Skin->GetSocketTransform(TEXT("chest"));
		OutContact=ChestPose.TransformPosition(FVector(0,Frontal?18.:0.,11.));
		return true;
	}
	// Aim at the chest of the taller hunter, within sword reach.
	if(HunterRig && (Rules.Kind==Species::Wendigo || Rules.Kind==Species::Knight))
	{
		if(Skin->GetBoneIndex(TEXT("chestIV"))==INDEX_NONE) return false;
		OutContact=Skin->GetSocketLocation(TEXT("chestIV"));
		return true;
	}
	const bool Crawler=Rules.Kind==Species::Spineback;
	const FName Joint=Crawler ? (Frontal?TEXT("headIV"):TEXT("chestIV")) :
		Frontal ? TEXT("head") : (HunterRig ? TEXT("chest") : TEXT("Thorax"));
	if(Skin->GetBoneIndex(Joint)==INDEX_NONE) return false;
	OutContact=Skin->GetSocketLocation(Joint);
	if(Frontal)
	{
		const FName Left=Crawler ? TEXT("jawIV") : HunterRig ? TEXT("jaw") : TEXT("LFang");
		const FName Right=HunterRig ? Left : FName(TEXT("RFang"));
		if(Skin->GetBoneIndex(Left)!=INDEX_NONE && Skin->GetBoneIndex(Right)!=INDEX_NONE)
		{
			const FVector Bite=(Skin->GetSocketLocation(Left)+Skin->GetSocketLocation(Right))*.5;
			OutContact=FMath::Lerp(OutContact,Bite,.65);
		}
	}
	return true;
}

USkeletalMesh* ADBMonster::LoadHunterMesh(const FString& Source, std::initializer_list<FName> Joints)
{
	// tools/build_vanguard_lods.py verifies LOD 0 and every material section.
	// Load just one copy in normal play. Each source folder has its own skeleton.
	if(!FParse::Param(FCommandLine::Get(),TEXT("CinematicFrontier")))
	{
		const FString Distance=TEXT("World/Distance/")+FPaths::GetCleanFilename(Source);
		auto* Copy=DBAssets::Find<USkeletalMesh>(Distance);
		if(Copy && Copy->GetLODNum()>=3 && Copy->GetSkeleton() &&
			FPaths::GetPath(Copy->GetSkeleton()->GetPathName())==TEXT("/Game/LightBlade/")+FPaths::GetPath(Source))
		{
			const auto& Ref=Copy->GetRefSkeleton();
			bool Complete=true;
			for(const FName Joint : Joints)
				if(Ref.FindBoneIndex(Joint)==INDEX_NONE) { Complete=false; break; }
			if(Complete)
			{
				UE_LOG(LogTemp,Display,TEXT("HunterLOD %s, %d LODs"),*Distance,Copy->GetLODNum());
				return Copy;
			}
		}
	}
	return DBAssets::Find<USkeletalMesh>(Source);
}

bool ADBMonster::BuildHunterRig()
{
	const bool Antlered=Rules.Kind==Species::Wendigo;
	const bool Skull=Rules.Kind==Species::Wolf && Rank==1;
	const bool Ossuary=IsOssuaryHound();
	const bool Crawler=Rules.Kind==Species::Spineback;
	const bool Haunted=Antlered || Crawler;
	const FString Name=Crawler ? TEXT("SK_SpinebackCorpseCrawlerHauntVI") :
		Antlered ? TEXT("SK_AntleredForestHorrorHauntVI") : Ossuary ? TEXT("SK_OssuaryHoundBeastVI") :
		Skull ? TEXT("SK_SkullHoundBeastVI") : TEXT("SK_WolfDemonBeastVI");
	const FString Folder=Haunted ? TEXT("Haunted/") : TEXT("Beasts/");
	const FString Base=TEXT("ArtExpansion/Creatures/")+Folder+Name+TEXT("/")+Name+TEXT("/SkeletalMeshes/");
	auto* Mesh=Crawler ? LoadHunterMesh(Base+TEXT("SK_SpinebackCor_seCrawlerHauntVI"),
		{TEXT("headIV"),TEXT("hipsIV"),TEXT("jawIV"),TEXT("chestIV")}) :
		Antlered ? LoadHunterMesh(Base+Name,{TEXT("headIV"),TEXT("hipsIV"),TEXT("chestIV")}) :
		(Skull || Ossuary) ? LoadHunterMesh(Base+Name,{TEXT("head"),TEXT("hips"),TEXT("jaw"),TEXT("chest")}) :
		DBAssets::Find<USkeletalMesh>(Base+Name);
	if(!Mesh || !Mesh->GetSkeleton()) return false;
	const auto& Ref=Mesh->GetRefSkeleton();
	const int Head=Ref.FindBoneIndex(Haunted?TEXT("headIV"):TEXT("head")), Hips=Ref.FindBoneIndex(Haunted?TEXT("hipsIV"):TEXT("hips"));
	if(Crawler && (Ref.FindBoneIndex(TEXT("jawIV"))==INDEX_NONE || Ref.FindBoneIndex(TEXT("chestIV"))==INDEX_NONE)) return false;
	if(Ossuary && (Ref.FindBoneIndex(TEXT("jaw"))==INDEX_NONE || Ref.FindBoneIndex(TEXT("chest"))==INDEX_NONE)) return false;
	if(Head==INDEX_NONE || Hips==INDEX_NONE) return false;
	auto BindPoint=[&](int Bone)
	{
		FTransform Bind=FTransform::Identity;
		for(;Bone!=INDEX_NONE;Bone=Ref.GetParentIndex(Bone)) Bind=Bind*Ref.GetRefBonePose()[Bone];
		return Bind.GetLocation();
	};
	const FVector Facing=(BindPoint(Head)-BindPoint(Hips)).GetSafeNormal2D();
	if(Facing.IsNearlyZero()) return false;
	static const TCHAR* const StandardClips[]={TEXT("Survey"),TEXT("Defiance"),TEXT("Run"),TEXT("Walk"),TEXT("Rake"),
		TEXT("Lunge"),TEXT("Stagger"),TEXT("Fall")};
	static const TCHAR* const SkullClips[]={TEXT("Idle"),TEXT("Prowl"),TEXT("Run"),TEXT("Snap"),TEXT("Recoil"),TEXT("Fall")};
	static const TCHAR* const OssuaryClips[]={TEXT("Idle"),TEXT("Prowl"),TEXT("Run"),TEXT("Crush"),TEXT("Recoil"),TEXT("Fall")};
	for(const TCHAR* Clip : (Ossuary ? MakeArrayView(OssuaryClips) : Skull ? MakeArrayView(SkullClips) : MakeArrayView(StandardClips)))
	{
		// Interchange truncates the VI package prefix to fit each suffix.
		FString Package;
		if(Skull || Ossuary) Package=Base+Name+Clip;
		else if(Haunted)
		{
			if(FCString::Strcmp(Clip,TEXT("Defiance"))==0) continue;
			const FString Prefix=Crawler?TEXT("awlerHauntVI_"):TEXT("tHorrorHauntVI_");
			Package=Base+(Crawler?TEXT("SK_SpinebackCor_"):TEXT("SK_AntleredForest_"))+
				Prefix.Right((Crawler?16:18)-FCString::Strlen(Clip))+Clip;
		}
		else Package=Base+Name+TEXT("A_Diremaw_")+Clip;
		auto* Sequence=DBAssets::Find<UAnimSequence>(Package);
		if(!Sequence || Sequence->GetSkeleton()!=Mesh->GetSkeleton() || Sequence->GetPlayLength()<=0.f)
		{
			EnemyClips.Reset();
			return false;
		}
		EnemyClips.Add(FName(Clip),Sequence);
	}
	HunterRig=NewObject<USkeletalMeshComponent>(this);
	HunterRig->SetupAttachment(Pivot);
	HunterRig->SetSkeletalMeshAsset(Mesh);
	bool WolfEyes=false;
	// Reserve the full 910k-triangle sculpt for cinematic close-ups.
	if(!Haunted && !Skull && !Ossuary)
	{
		const bool Reduced=Mesh->GetLODNum()>1 && !FParse::Param(FCommandLine::Get(),TEXT("CinematicFrontier"));
		if(Reduced) HunterRig->OverrideMinLOD(1);
		WolfEyes=DressWolfDemon(*HunterRig.Get(),BindPoint(Head),Reduced ? 1 : 0);
	}
	HunterRig->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HunterRig->SetCanEverAffectNavigation(false);
	HunterRig->SetRelativeRotation(FRotator(0.,-Facing.Rotation().Yaw,0.));
	// The original scout's 70.1 cm trace point falls between the imported
	// pelvis (65 cm) and spine (78 cm). Keep obstruction tests unchanged.
	// Skull Hound's bind jaw sits at 70.7 cm at 90% scale.
	// Native Spineback bind hips and chest bracket the original 94 cm trace.
	// Blackthorn's larger 105.15 cm bind jaw reaches 70.45 cm at 67%.
	HunterRig->SetRelativeScale3D(FVector(Haunted?1.:Ossuary?.67:Skull?.90:.56));
	if(Antlered) DBAntlerFinish::Apply(*HunterRig.Get());
	if(Ossuary) ApplyOssuaryFinishes(*HunterRig.Get());
	const bool PaintedEyes=Ossuary && PaintOssuaryFace();
	TargetHeight=Crawler?94.f:Antlered?158.f:70.0944f;
	HunterRig->SetAnimInstanceClass(UDBAnimInstance::StaticClass());
	HunterRig->SetLightingChannels(true,false,true);
	HunterRig->RegisterComponent();
	if(!PaintedEyes && !(WolfEyes && FitWolfCorneas(*HunterRig.Get()))) DressHunterEyes(HunterRig);
	if(Ossuary)
	{
		// The bleached skull and exposed ribs use the existing moonlight.
		Glint->SetRelativeLocation(FVector(138,0,95));
		UE_LOG(LogTemp,Display,TEXT("OssuaryVI: Blackthorn hound, %d clips, %d LODs, forward %s"),
			EnemyClips.Num(),Mesh->GetLODNum(),*Facing.ToString());
		return true;
	}
	Glint->SetRelativeLocation(Crawler?FVector(153,0,126):Antlered?FVector(113,0,228):Skull?FVector(157,0,93):FVector(167,0,124));
	// A cool key catches the brow and guard hairs without lifting the road
	// or the hero. Glint remains the attack signal.
	auto* BrowKey=NewObject<UPointLightComponent>(this);
	BrowKey->SetupAttachment(Pivot);
	// At this scale the muzzle moves forward by 32 cm on a lunge.
	// Keep the key ahead of it, close enough to skim the lifted mane.
	BrowKey->SetRelativeLocation(Crawler?FVector(175,-58,183):Antlered?FVector(143,-75,274):Skull?FVector(145,-48,144):FVector(136,-40,178));
	BrowKey->SetLightingChannels(false,false,true);
	BrowKey->SetUseInverseSquaredFalloff(false);
	BrowKey->SetIntensityUnits(ELightUnits::Unitless);
	BrowKey->SetLightFalloffExponent(2.f);
	BrowKey->SetAttenuationRadius(270.f);
	BrowKey->SetLightColor(FLinearColor(.65f,.8f,1.f));
	BrowKey->SetIntensity(1.65f);
	BrowKey->SetCastShadows(false);
	BrowKey->MaxDrawDistance=1200.f;
	BrowKey->MaxDistanceFadeRange=600.f;
	if(Rules.Kind==Species::Wolf && !Skull)
	{
		// Hollowpine's lead demon is ~18 m from the approach camera.
		// UE scales both cutoff and fade by 0.5 on the laptop preset.
		// Compensate only this existing, channel-isolated mane light.
		// A custom scale below 0.5 can still reduce or disable its reach.
		const auto* DrawScale=IConsoleManager::Get().FindConsoleVariable(TEXT("r.LightMaxDrawDistanceScale"));
		const float Scale=DrawScale ? FMath::Clamp(DrawScale->GetFloat(),.5f,1.f) : 1.f;
		BrowKey->MaxDrawDistance=2380.f/Scale;
		BrowKey->MaxDistanceFadeRange=620.f/Scale;
		UE_LOG(LogTemp,Display,TEXT("WolfVI brow: preset scale %.2f, key cutoff %.0f cm, fade %.0f cm"),
			Scale,BrowKey->MaxDrawDistance,BrowKey->MaxDistanceFadeRange);
	}
	BrowKey->RegisterComponent();
	if(Antlered)
	{
		UE_LOG(LogTemp,Display,TEXT("AntlerVI: %s forest horror, %d clips, forward %s"),
			HordeSite==26?TEXT("Hollowpine"):TEXT("solo"),EnemyClips.Num(),*Facing.ToString());
	}
	else if(Crawler)
	{
		UE_LOG(LogTemp,Display,TEXT("SpineVI: Hollowpine spineback, %d clips, forward %s"),EnemyClips.Num(),*Facing.ToString());
	}
	else if(Skull)
	{
		UE_LOG(LogTemp,Display,TEXT("SkullVI: Hollowpine skull hound, %d clips, forward %s"),EnemyClips.Num(),*Facing.ToString());
	}
	else
	{
		UE_LOG(LogTemp,Display,TEXT("WolfVI: Hollowpine lead wolf, %d clips, forward %s"),EnemyClips.Num(),*Facing.ToString());
	}
	return true;
}

bool ADBMonster::BuildRootwalker()
{
	const FString Name=TEXT("SK_RootSprigganColonyVI");
	const FString Base=TEXT("ArtExpansion/Creatures/Colony/")+Name+TEXT("/")+Name+TEXT("/SkeletalMeshes/")+Name;
	auto* Mesh=LoadHunterMesh(Base,{TEXT("hips"),TEXT("chest"),TEXT("head"),TEXT("LHand"),TEXT("RHand")});
	if(!Mesh || !Mesh->GetSkeleton()) return false;
	const auto& Ref=Mesh->GetRefSkeleton();
	for(const TCHAR* Joint:{TEXT("hips"),TEXT("chest"),TEXT("head"),TEXT("LHand"),TEXT("RHand")})
		if(Ref.FindBoneIndex(FName(Joint))==INDEX_NONE) return false;
	const auto Box=Mesh->GetImportedBounds().GetBox();
	if(Box.GetSize().Z<1.) return false;

	// These Interchange package stems differ by the length of the action.
	struct FAction { const TCHAR* Clip; const TCHAR* Stem; };
	static constexpr FAction Actions[]={
		{TEXT("Watch"),TEXT("A__ootSprigganColonyVI_")},
		{TEXT("Stride"),TEXT("A__otSprigganColonyVI_")},
		{TEXT("Slam"),TEXT("A_RootSprigganColonyVI_")},
		{TEXT("Recoil"),TEXT("A__otSprigganColonyVI_")}
	};
	decltype(EnemyClips) Validated;
	for(const auto& Action:Actions)
	{
		auto* Sequence=DBAssets::Find<UAnimSequence>(Base+Action.Stem+Action.Clip);
		if(!Sequence || Sequence->GetSkeleton()!=Mesh->GetSkeleton() || Sequence->GetPlayLength()<=0.f)
			return false;
		Validated.Add(FName(Action.Clip),Sequence);
	}
	EnemyClips=MoveTemp(Validated);
	// Preserve the old 270 cm crown and 48% chest trace. The extra
	// branch spread has no effect on the movement capsule.
	ModelScale=float(270.017/Box.GetSize().Z);
	FootLift=float(-Box.Min.Z*ModelScale);
	TargetHeight=270.017f*.48f;
	HunterRig=NewObject<USkeletalMeshComponent>(this);
	HunterRig->SetupAttachment(Pivot);
	HunterRig->SetSkeletalMeshAsset(Mesh);
	HunterRig->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HunterRig->SetCanEverAffectNavigation(false);
	HunterRig->SetRelativeRotation(ModelForward);
	HunterRig->SetRelativeLocation(FVector(0,0,FootLift));
	HunterRig->SetRelativeScale3D(FVector(ModelScale));
	HunterRig->SetAnimInstanceClass(UDBAnimInstance::StaticClass());
	HunterRig->RegisterComponent();
	DressHunterEyes(HunterRig);
	// The spriggan never uses the procedural snake body. Its existing
	// world-space component can carry the complete surge in two sections.
	Coils->SetCanEverAffectNavigation(false);
	Coils->SetCastShadow(false);
	Coils->SetVisibility(false);
	Coils->SetMaterial(0,DBAssets::Material(TEXT("bark_oak")));
	Coils->SetMaterial(1,DBAssets::Material(TEXT("farm_soil")));
	Glint->SetRelativeLocation(FVector(110,0,TargetHeight+28.f));
	UE_LOG(LogTemp,Display,TEXT("RootVI: Rootwalker, %d clips, %d LODs, scale %.3f, chest %.2f"),
		EnemyClips.Num(),Mesh->GetLODNum(),ModelScale,TargetHeight);
	return true;
}

void ADBMonster::AnimateRootwalker(float DeltaSeconds)
{
	auto* Anim=Cast<UDBAnimInstance>(HunterRig->GetAnimInstance());
	if(!Anim) return;
	const TCHAR* Clip=TEXT("Watch");
	bool Loop=true;
	float Phase=-1.f;
	switch(Rules.State)
	{
	case MonsterState::Engage:
	case MonsterState::Return:
		// The planted root travels forward in source time. Reverse
		// locomotion alone so that it plants while the actor advances.
		if(Motion>12.f) { Clip=TEXT("Stride"); Phase=1.f-Stride; }
		break;
	case MonsterState::Windup:
	case MonsterState::Strike:
	case MonsterState::Recover:
	{
		// The outermost left claw reaches its peak at key 18 of 28.
		constexpr float Contact=18.f/28.f;
		const auto& Attack=Rules.Attack();
		Clip=TEXT("Slam");
		Loop=false;
		if(Rules.State==MonsterState::Windup) Phase=Contact*Rules.Frame/Rules.WindupFrames();
		else if(Rules.State==MonsterState::Strike) Phase=Contact+(.74f-Contact)*Rules.Frame/Attack.Active;
		else Phase=.74f+.26f*Rules.Frame/Attack.Recovery;
		break;
	}
	case MonsterState::Broken:
		Clip=TEXT("Recoil"); Loop=false; Phase=Rules.Frame/150.f;
		break;
	case MonsterState::Dead:
		// Colony has no fall clip. Let the roots topple from the last
		// recoil, keeping the shoulder spread clear of the ground.
		Clip=TEXT("Recoil"); Loop=false; Phase=.5f*FMath::SmoothStep(0.f,.6f,Fall);
		break;
	default: break;
	}
	const float Tip=FMath::SmoothStep(.1f,1.f,Fall);
	Pivot->SetRelativeLocationAndRotation(FVector(0,0,24.f*Tip*Tip),FRotator(89.f*Tip,0,0));
	auto* Sequence=EnemyClips.FindChecked(FName(Clip)).Get();
	Anim->Play(Sequence,.09f);
	Anim->Advance(Freeze>0?0.f:DeltaSeconds,1.f,Loop,Phase*Sequence->GetPlayLength());
}

void ADBMonster::AnimateHunterRig(float DeltaSeconds)
{
	const bool Antlered=Rules.Kind==Species::Wendigo;
	const bool Ossuary=IsOssuaryHound();
	const bool Hound=Ossuary || (Rules.Kind==Species::Wolf && Rank==1);
	const bool Crawler=Rules.Kind==Species::Spineback;
	const bool Vanguard=Rules.Kind==Species::Knight;
	auto* Anim=Cast<UDBAnimInstance>(HunterRig->GetAnimInstance());
	if(!Anim) return;
	const TCHAR* Clip=Hound?TEXT("Idle"):TEXT("Survey");
	float Phase=-1.f;
	bool Loop=false;
	switch(Rules.State)
	{
	case MonsterState::Rest: Loop=true; break;
	case MonsterState::Suspect: if(Antlered || Hound || Crawler || Vanguard) Loop=true; else Clip=TEXT("Defiance"); break;
	case MonsterState::Engage:
	case MonsterState::Return:
	{
		// Orbiting uses less than half the pursuit speed. Preserve the
		// planted paw across gait changes and stop stepping into walls.
		Loop=true;
		if(Motion<12.f) break;
		const bool Running=Anim->Playing()==EnemyClips.FindChecked(FName(TEXT("Run"))).Get();
		Clip=Motion>(Running?262.f:302.f)?TEXT("Run"):Hound?TEXT("Prowl"):TEXT("Walk");
		// In the Ossuary rig the planted foot advances along local +Z
		// in Prowl and Run. Reverse only locomotion to plant it in world space.
		Phase=Ossuary ? 1.f-Stride : Stride;
		break;
	}
	case MonsterState::Windup:
	case MonsterState::Strike:
	case MonsterState::Recover:
	{
		// The sampled hip tracks peak at different keys despite sharing
		// a source curve. Pin maximum extension to the first strike tick.
		const auto& Attack=Rules.Attack();
		// Grave lunge advances only 2.3 m. Bone rake has no forward travel.
		// The knights' 1.1 m cleave and 2.9 m falling blow use different clips.
		// The axe grip reaches its maximum one key before the spear on Rake.
		const bool Pounce=Attack.Lunge>(Crawler?0.f:Vanguard?2.f:3.f);
		const float SwipeContact=Vanguard && HordeSite==27 ? 13.f/28.f : 14.f/28.f;
		// Both VI hound heads reach maximum extension on key 17 of 34.
		const float Contact=Hound?17.f/34.f:Pounce?16.f/34.f:SwipeContact;
		Clip=Ossuary?TEXT("Crush"):Hound?TEXT("Snap"):Pounce?TEXT("Lunge"):TEXT("Rake");
		if(Rules.State==MonsterState::Windup) Phase=Contact*Rules.Frame/Rules.WindupFrames();
		else if(Rules.State==MonsterState::Strike) Phase=Contact+(.62f-Contact)*Rules.Frame/Attack.Active;
		else Phase=.62f+.38f*Rules.Frame/Attack.Recovery;
		break;
	}
	case MonsterState::Broken: Clip=Hound?TEXT("Recoil"):TEXT("Stagger"); Phase=Rules.Frame/150.f; break;
	case MonsterState::Dead: Clip=TEXT("Fall"); break;
	}
	auto* Sequence=EnemyClips.FindChecked(FName(Clip)).Get();
	if(Ossuary && Anim->Playing()!=Sequence && FParse::Param(FCommandLine::Get(),TEXT("FrontierTest")))
		UE_LOG(LogTemp,Display,TEXT("OssuaryVI pose %s from %s"),Clip,*Sequence->GetName());
	Anim->Play(Sequence,.09f);
	Anim->Advance(Freeze>0?0.f:DeltaSeconds,1.f,Loop,Phase*Sequence->GetPlayLength());
}

bool ADBMonster::BuildColonySpider()
{
	const bool Orb=Rules.Kind==Species::Spinner;
	const FString Name=Orb ? TEXT("SK_OrbSpiderColonyVI") : TEXT("SK_SpikedSpiderColonyVI");
	const FString Base=TEXT("ArtExpansion/Creatures/Colony/")+Name+TEXT("/")+Name+TEXT("/SkeletalMeshes/")+Name;
	auto* Mesh=LoadHunterMesh(Base,{TEXT("Head"),TEXT("Hips"),TEXT("Thorax"),TEXT("LFang"),TEXT("RFang")});
	if(!Mesh || !Mesh->GetSkeleton()) return false;
	const auto& Ref=Mesh->GetRefSkeleton();
	const int Head=Ref.FindBoneIndex(TEXT("Head")), Hips=Ref.FindBoneIndex(TEXT("Hips"));
	if(Head==INDEX_NONE || Hips==INDEX_NONE || Ref.FindBoneIndex(TEXT("Thorax"))==INDEX_NONE ||
		Ref.FindBoneIndex(TEXT("LFang"))==INDEX_NONE || Ref.FindBoneIndex(TEXT("RFang"))==INDEX_NONE) return false;
	auto BindPoint=[&](int Bone)
	{
		FTransform Bind=FTransform::Identity;
		for(;Bone!=INDEX_NONE;Bone=Ref.GetParentIndex(Bone)) Bind=Bind*Ref.GetRefBonePose()[Bone];
		return Bind.GetLocation();
	};
	const FVector HeadPosition=BindPoint(Head);
	const FVector Facing=(HeadPosition-BindPoint(Hips)).GetSafeNormal2D();
	const FVector Size=Mesh->GetImportedBounds().GetBox().GetSize();
	const double Width=FMath::Abs(Facing.Y)*Size.X+FMath::Abs(Facing.X)*Size.Y;
	if(Facing.IsNearlyZero() || Width<1. || Size.Z<1.) return false;

	// Only Spiked Spider has truncated clip names. Both have distinct
	// skeletons and their own authored contact poses.
	for(const TCHAR* Clip : {TEXT("Watch"),TEXT("Stride"),TEXT("Strike"),TEXT("Recoil")})
	{
		const TCHAR* Prefix=Orb ? TEXT("A_OrbSpiderColonyVI_") : FCString::Strcmp(Clip,TEXT("Watch"))==0 ?
			TEXT("A__pikedSpiderColonyVI_") : TEXT("A__ikedSpiderColonyVI_");
		auto* Sequence=DBAssets::Find<UAnimSequence>(Base+Prefix+Clip);
		if(!Sequence || Sequence->GetSkeleton()!=Mesh->GetSkeleton() || Sequence->GetPlayLength()<=0.f)
		{
			EnemyClips.Reset();
			return false;
		}
		EnemyClips.Add(FName(Clip),Sequence);
	}
	// The colony rig is authored with grounded feet. Fit the scout's
	// leg span and preserve its original chest trace and collision.
	ModelScale=float((Orb ? 255.479 : 263.8)/Width);
	TargetHeight=Orb ? 68.7864f : 61.39344f;
	FootLift=float(Size.Z)*ModelScale;
	ColonySpider=NewObject<USkeletalMeshComponent>(this);
	ColonySpider->SetupAttachment(Pivot);
	ColonySpider->SetSkeletalMeshAsset(Mesh);
	ColonySpider->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ColonySpider->SetCanEverAffectNavigation(false);
	ColonySpider->SetRelativeRotation(FRotator(0.,-Facing.Rotation().Yaw,0.));
	ColonySpider->SetRelativeScale3D(FVector(ModelScale));
	ColonySpider->SetAnimInstanceClass(UDBAnimInstance::StaticClass());
	DressColonyShell(*ColonySpider.Get(),Orb,HeadPosition);
	// The VI bone section includes the ridged leg plates, dorsal spines
	// and hooks. Let a damp bevel pick up the moon; leave the softer hide,
	// wet sockets and bristles at their authored material settings.
	const FName ShellName(Orb ? TEXT("M_OrbSpiderColonyVI_bone") : TEXT("M_SpikedSpiderColonyVI_bone"));
	for(int32 Slot=0;Slot<ColonySpider->GetNumMaterials();++Slot)
	{
		auto* Surface=ColonySpider->GetMaterial(Slot);
		if(!Surface || Surface->GetFName()!=ShellName) continue;
		if(auto* Plate=ColonySpider->CreateDynamicMaterialInstance(Slot))
		{
			Plate->SetScalarParameterValue(TEXT("Reflection"),.49f);
			Plate->SetScalarParameterValue(TEXT("Dryness"),.81f);
			Plate->SetScalarParameterValue(TEXT("Relief"),.54f);
			UE_LOG(LogTemp,Display,TEXT("SpiderVI: damp carapace on slot %d"),Slot);
		}
		break;
	}
	ColonySpider->RegisterComponent();
	DressHunterEyes(ColonySpider);
	// Preserve the Webspinner warning light at its old chest offset.
	// Unlike the Bark scout, it only lights up for a hit or a tell.
	Glint->SetRelativeLocation(Orb ? FVector(110.,0.,TargetHeight+28.f) : FVector(103,0,92));
	UE_LOG(LogTemp,Display,TEXT("SpiderVI: %s, %d clips, forward %s size %s"),
		Orb ? TEXT("Webspinner Orb") : TEXT("Hollowpine lead spider"),
		EnemyClips.Num(),*Facing.ToString(),*(Size*ModelScale).ToString());
	return true;
}

void ADBMonster::AnimateColonySpider(float DeltaSeconds)
{
	auto* Anim=Cast<UDBAnimInstance>(ColonySpider->GetAnimInstance());
	if(!Anim) return;
	const TCHAR* Clip=TEXT("Watch");
	float Phase=-1.f, Lift=0.f, Roll=0.f;
	bool Loop=true;
	switch(Rules.State)
	{
	case MonsterState::Rest:
		if(PatrolSpeed>12.f) { Clip=TEXT("Stride"); Phase=Stride; }
		break;
	case MonsterState::Suspect: break;
	case MonsterState::Engage:
	case MonsterState::Return:
		if(Motion>=12.f) { Clip=TEXT("Stride"); Phase=Stride; }
		break;
	case MonsterState::Windup:
	case MonsterState::Strike:
	case MonsterState::Recover:
	{
		Clip=TEXT("Strike");
		Loop=false;
		const auto& Attack=Rules.Attack();
		// The mandibles reach their forward swing near key 19 of 28.
		// Align this with contact, independently of the attack windup.
		constexpr float Contact=19.f/28.f;
		if(Rules.State==MonsterState::Windup) Phase=Contact*Rules.Frame/Rules.WindupFrames();
		else if(Rules.State==MonsterState::Strike)
		{
			const float U=float(Rules.Frame)/Attack.Active;
			Phase=FMath::Lerp(Contact,.8f,U);
			if(Attack.Lunge>3.f) Lift=56.f*4.f*U*(1.f-U);
		}
		else Phase=.8f+.2f*Rules.Frame/Attack.Recovery;
		break;
	}
	case MonsterState::Broken:
		Clip=TEXT("Recoil");
		Loop=false;
		Phase=Rules.Frame/150.f;
		break;
	case MonsterState::Dead:
	{
		// No Fall clip in Colony VI. Hold recoil at its peak and tip
		// onto the shell. Offset the pivot as the legs pass underneath.
		Clip=TEXT("Recoil");
		Loop=false;
		Phase=.5f*FMath::SmoothStep(0.f,.6f,Fall);
		const float Turn=FMath::SmoothStep(.08f,.94f,Fall);
		Roll=174.f*Turn;
		const float Angle=FMath::DegreesToRadians(Roll);
		const float OuterLeg=130.f*FMath::Sin(Angle);
		const float Back=-FootLift*FMath::Cos(Angle);
		Lift=FMath::Max3(OuterLeg,.77f*OuterLeg+.68f*Back,Back);
		break;
	}
	}
	Pivot->SetRelativeLocationAndRotation(FVector(0,0,Lift),FRotator(0,0,Roll));
	auto* Sequence=EnemyClips.FindChecked(FName(Clip)).Get();
	Anim->Play(Sequence,.09f);
	Anim->Advance(Freeze>0?0.f:DeltaSeconds,1.f,Loop,Phase*Sequence->GetPlayLength());
}

void ADBMonster::Build()
{
	bBuilt = true;
	if (IsOutlaw(Rules.Kind)) { BuildOutlaw(); return; }
	if (IsTitan(Rules.Kind) && BuildRig(true)) { BuildTitan(); return; }
	if(Rules.Kind==Species::Walker && FParse::Param(FCommandLine::Get(),TEXT("AntlerVI")))
	{
		if(BuildRootwalker()) return;
		UE_LOG(LogTemp,Warning,TEXT("RootVI: incomplete assets, retaining original Rootwalker"));
	}
	// Sculpted undead, when their models are present.
	if (Rules.Kind>=Species::Spineback && Rules.Kind<Species::Reaver && BuildRig(true)) return;
	if (Rules.Kind==Species::Reaper || Rules.Kind==Species::Wraith) { BuildRevenant(); return; }
	// Redesigned bodies come first. The Skull Hound and Ossuary Hound are
	// creatures of their own that borrow the wolf rules, so they keep theirs.
	const bool OwnHound=Rules.Kind==Species::Wolf && (IsOssuaryHound() || (HordeSite==26 && Rank==1));
	if (Rules.Kind>=Species::Boar && Rules.Kind<Species::Knight && !OwnHound && BuildRig(true)) return;
	if((HordeSite==26 || HordeSite==INDEX_NONE) && Rules.Kind==Species::Wendigo && FParse::Param(FCommandLine::Get(),TEXT("AntlerVI")))
	{
		if(BuildHunterRig()) return;
		UE_LOG(LogTemp,Warning,TEXT("AntlerVI: incomplete assets, using original horror"));
	}
	if(HordeSite==26 && Rank==1 && Rules.Kind==Species::Spineback && FParse::Param(FCommandLine::Get(),TEXT("SpineVI")))
	{
		if(BuildHunterRig()) return;
		UE_LOG(LogTemp,Warning,TEXT("SpineVI: incomplete assets, using original horror"));
	}
	if (Rules.Kind==Species::Wendigo || Rules.Kind==Species::Spineback ||
		Rules.Kind==Species::Ghoul || Rules.Kind==Species::Graveyard) { BuildHorror(); return; }
	if (Rules.Kind==Species::Knight && ((Rank==1 && (HordeSite==26 || HordeSite==27)) || DBPatrols::PackOf(Rank)==DBOutlaws::MarchBand) &&
		FParse::Param(FCommandLine::Get(),TEXT("VanguardVI")))
	{
		if(BuildVanguard()) return;
		UE_LOG(LogTemp,Warning,TEXT("VanguardVI: incomplete assets for site %d, retaining knight"),HordeSite);
	}
	if (Rules.Kind==Species::Knight || Rules.Kind==Species::Sorcerer) { BuildAdversary(); return; }
	if (Terrain && Terrain->bFrontier && Rules.Kind == Species::Rootcoil && BuildSerpent()) return;
	if(IsOssuaryHound() && FParse::Param(FCommandLine::Get(),TEXT("OssuaryVI")))
	{
		if(BuildHunterRig()) return;
		UE_LOG(LogTemp,Warning,TEXT("OssuaryVI: incomplete assets, using scout rig"));
	}
	if (HordeSite==26 && Rank==0 && Rules.Kind==Species::Wolf &&
		FParse::Param(FCommandLine::Get(),TEXT("WolfVI")))
	{
		if(BuildHunterRig()) return;
		UE_LOG(LogTemp,Warning,TEXT("WolfVI: incomplete assets, using scout rig"));
	}
	if (HordeSite==26 && Rank==1 && Rules.Kind==Species::Wolf &&
		FParse::Param(FCommandLine::Get(),TEXT("SkullVI")))
	{
		if(BuildHunterRig()) return;
		UE_LOG(LogTemp,Warning,TEXT("SkullVI: incomplete assets, using scout rig"));
	}
	const bool BarkScout=Rules.Kind==Species::Bark && ((HordeSite==26 && Rank==0) || Rank>=4);
	if ((BarkScout || Rules.Kind==Species::Spinner) && FParse::Param(FCommandLine::Get(),TEXT("SpiderVI")))
	{
		if(BuildColonySpider()) return;
		UE_LOG(LogTemp,Warning,TEXT("SpiderVI: incomplete assets, using original %s rig"), UTF8_TO_TCHAR(Rules.Data().Name));
	}
	if (Rules.Kind >= Species::Boar && BuildRig()) return;
	if (Rules.Kind == Species::Weaver)
	{
		AddPart(TEXT("body"), TEXT("Sphere"), TEXT("chitin"));
		AddPart(TEXT("abdomen"), TEXT("Sphere"), TEXT("chitin"));
		const TCHAR* Names[4] = { TEXT("coxa"), TEXT("femur"), TEXT("tibia"), TEXT("tarsus") };
		for (int32 Leg = 0; Leg < LegCount; ++Leg)
		{
			for (const TCHAR* Name : Names)
			{
				UStaticMeshComponent* Part = AddPart(Name, TEXT("Cylinder"), TEXT("chitin"));
				Part->SetUsingAbsoluteLocation(true);
				Part->SetUsingAbsoluteRotation(true);
			}
		}
	}
	else
	{
		AddPart(TEXT("head"), TEXT("Sphere"), TEXT("snake"));
		AddPart(TEXT("jaw"), TEXT("Cube"), TEXT("snake"));
	}
}

void ADBMonster::Apply(const FDBMonsterRecord& Record, int32 HeroLevel, bool bNight)
{
	Id = Record.Id;
	Seed = Record.Seed;
	Home = Record.Home;
	Rules.Init(static_cast<Species>(Record.Species), Record.Level, HeroLevel, bNight, static_cast<uint64>(Record.Seed));
	Rules.Health = FMath::Min(Record.Health, Rules.MaxHealth);
	if (Record.bDead) { Rules.Health = 0.f; Rules.State = MonsterState::Dead; }
	else if (Record.bReturning) Rules.State = MonsterState::Return;
	// The people wait unseen until a band is called up, so their bodies are made then.
	if (!bBuilt && !((IsOutlaw(Rules.Kind) || IsTitan(Rules.Kind)) && Record.bDead)) Build();
	BuildLiving();
	Living.Reset();
	bStruck = bAloft = bTitanStruck = bTitanRoared = false;
	TitanBreath = TitanBolt = TitanSplash = 99.f;

	// Install each fixed warning socket once. Procedural heads override
	// this with their animated position. Resetting the socket to the
	// chest and back each frame dirtied even unlit, stationary actors.
	if(!ColonySpider && !HunterRig)
	{
		const FVector Anchor=Rig && Rules.Kind==Species::Wolf ? FVector(167,0,124) :
			Rig && Rules.Kind==Species::Bark ? FVector(103,0,92) :
			FVector(110.f,0.f,(Rig || Adversary) ? TargetHeight+28.f : 60.f);
		Glint->SetRelativeLocation(Anchor);
	}
	SetActorLocationAndRotation(Record.Location, FRotator(0.f, Record.Yaw, 0.f));
	SetActorHiddenInGame(Record.bDead);
	BodyScale = 1.f;
	Freeze = 0;
	Motion = Stride = PatrolSpeed = NextLampPulse = 0.f;
	DamageDealt = GlintLeft = FlashLeft = Fall = Rear = 0.f;
	RestOutlaw();
	Trail.Reset();
	HeadLift = 54.f;
	JawOpen = 0.f;
	const FVector Forward = GetActorForwardVector();
	const FVector Right = GetActorRightVector();
	for (int32 I = 0; I < 40; ++I)
	{
		Trail.Add(Record.Location - Forward * I * 16.f + Right * 45.f * FMath::Sin(I * 0.35f));
	}
	for (int32 I = 0; I < LegCount; ++I) { Feet[I] = FVector::ZeroVector; StepTime[I] = 1.f; }
	Animate(0.f, Record.Location + Forward * 500.f);
}

FDBMonsterRecord ADBMonster::Capture() const
{
	FDBMonsterRecord Out;
	Out.Id = Id;
	Out.Species = static_cast<uint8>(Rules.Kind);
	Out.Level = Rules.Level;
	Out.Seed = Seed;
	Out.Home = Home;
	Out.Location = GetActorLocation();
	Out.Yaw = GetActorRotation().Yaw;
	Out.Health = Rules.Health;
	Out.bDead = !Alive();
	Out.bReturning = Rules.State == MonsterState::Return;
	Out.Pack = uint8(DBPatrols::PackOf(Rank));
	return Out;
}

FString ADBMonster::Title() const
{
	if(HunterRig && Rules.Kind==Species::Knight)
		return FString::Printf(TEXT("%s  Lv %d"),HordeSite==26?TEXT("Lantern Warden"):TEXT("Marching Axeman"),Rules.Level);
	if(HunterRig && IsOssuaryHound()) return FString::Printf(TEXT("Ossuary Hound  Lv %d"), Rules.Level);
	if(HunterRig && Rules.Kind==Species::Wolf && Rank==1) return FString::Printf(TEXT("Skull Hound  Lv %d"), Rules.Level);
	if(HunterRig && Rules.Kind==Species::Wolf) return FString::Printf(TEXT("Wolf Demon  Lv %d"), Rules.Level);
	if(ColonySpider && Rules.Kind==Species::Bark) return FString::Printf(TEXT("Spiked Spider  Lv %d"), Rules.Level);
	return FString::Printf(TEXT("%s  Lv %d"), UTF8_TO_TCHAR(Rules.Data().Name), Rules.Level);
}

bool ADBMonster::StrikeCovers(const FVector& Point) const
{
	const FVector Offset = (Point - (bAloft ? LeapFrom : GetActorLocation())) * FVector(1.f, 1.f, 0.f);
	const float Along = Offset | Aim;
	const float Across = (Offset - Aim * Along).Size();
	return Offset.Size() < StrikeRadius() && Along > -StrikeBack && Across < StrikeHalfWidth;
}

double ADBMonster::WalkPatrol(const ADBWorld& World, double Radius, const FVector* Prey)
{
	PatrolSpeed=0.f;
	if(!World.Stops.IsValidIndex(HordeSite)) return 0.;
	// Different paces and pauses for each animal. Turn in place at the
	// end of each leg. Never consume the RNG used for attacks and rewards.
	const int32 Duration=320+int32((Seed>>2)&95);
	const bool Reverse=bool(Seed&1)!=bool((Rules.Frame/Duration)&1);
	const FVector Axis=FRotator(0.,World.Stops[HordeSite].Yaw,0.).Vector();
	const FVector Here=GetActorLocation();
	// While it stalks, home is wherever it has got to.
	if(Prey) Home=Here;
	const FVector Offset=((Prey ? *Prey : Home+Axis*(Reverse?-Radius:Radius))-Here)*FVector(1.,1.,0.);
	const double Remaining=Offset.SizeSquared();
	if(Remaining<25.) return 0.;
	const FVector Direction=Offset.GetSafeNormal();
	const FRotator Face=FMath::RInterpConstantTo(GetActorRotation(),Direction.Rotation(),1.f/TicksPerSecond,145.f);
	const double Alignment=FMath::SmoothStep(.80,1.,Direction|Face.Vector());
	const double Speed=FMath::Clamp(Rules.Data().MoveSpeed*37.,110.,166.)*(Prey ? 1.45 : 1.);
	const FVector Goal=Here+Direction*(Speed*Alignment/TicksPerSecond);
	const FVector Next=Alignment>0. ? World.MoveOnGround(Here,Goal,85.f) : Here;
	if(FMath::Abs(Next.Z-Here.Z)>40.) return 0.;
	SetActorLocationAndRotation(Next,Face);
	const double Distance=FVector::Dist2D(Next,Here);
	PatrolSpeed=float(Distance*TicksPerSecond);
	if(ColonySpider) Stride=FMath::Fmod(Stride+float(Distance)/SpiderCycle,1.f);
	return Distance;
}

MonsterEvents ADBMonster::Step(const FVector& HeroLocation, bool bNoticeable, bool bTokenFree, const ADBWorld& World)
{
	if (Freeze > 0) { --Freeze; return MonsterEvents(); }
	// Rest and death advance timers but cannot move or choose an attack.
	// Keep the first notice on the full path so the creature turns immediately.
	if (Rules.State==MonsterState::Dead || (Rules.State==MonsterState::Rest && !bNoticeable))
	{
		if(Rank<4 || !Alive()) Motion=0.f;
		return Rules.Tick(0.f,false,bTokenFree);
	}
	PatrolSpeed=0.f;

	const FVector Here = GetActorLocation();
	const FVector ToHero = (HeroLocation - Here) * FVector(1.f, 1.f, 0.f);
	const float Distance = ToHero.Size() / 100.f;
	const MonsterEvents Events = Rules.Tick(Distance, bNoticeable, bTokenFree);
	if (Events.Glint) { GlintLeft = 18.f / TicksPerSecond; bGlintWardable = Rules.Attack().Wardable; }

	const FVector Toward = ToHero.GetSafeNormal();
	const float MoveStep = Rules.Data().MoveSpeed * Rules.Speed * 100.f / TicksPerSecond;
	FVector Move = FVector::ZeroVector;
	FVector Face = GetActorForwardVector();
	if (Rules.State != MonsterState::Windup && Rules.State != MonsterState::Strike) bAloft = false;

	switch (Rules.State)
	{
	case MonsterState::Suspect: Face = Toward; break;
	case MonsterState::Engage:
	{
		Face = Toward;
		const float Gap = Distance - Rules.WantedRange();
		const FVector Circle = FVector::CrossProduct(FVector::UpVector, Toward) * ((Seed & 1) ? 0.45f : -0.45f);
		Move = (Toward * FMath::Clamp(Gap * 2.f, -1.f, 1.f) + Circle) * MoveStep;
		break;
	}
	case MonsterState::Windup:
		// The line is fixed 8 frames before contact, so a sidestep at the glint works.
		if (Rules.FramesToContact() > 8) Aim = Toward;
		Face = Aim;
		Move = LeapStep(HeroLocation);
		break;
	case MonsterState::Strike:
		Face = Aim;
		if (Distance > 1.3f) Move = Aim * FMath::Min(Rules.Attack().Lunge * (bAloft ? 15.f : 100.f) / Rules.Attack().Active, (Distance - 1.3f) * 100.f);
		// Where the first step of the old, late lunge would have measured the blow from.
		if (bAloft && Events.Contact) LeapFrom += Aim * FMath::Clamp(FVector::Dist2D(LeapFrom, HeroLocation) - 130., 0., Rules.Attack().Lunge * 100. / Rules.Attack().Active);
		break;
	case MonsterState::Return:
	{
		const FVector HomeDelta = (Home - Here) * FVector(1.f, 1.f, 0.f);
		Face = HomeDelta.GetSafeNormal();
		Move = Face * FMath::Min(MoveStep, HomeDelta.Size());
		// A trunk or cliff in the way must not leave it walking on the spot and
		// ignoring the hero for ever. After 25 seconds, and only well out of
		// the way, it is simply put back where it lives.
		const bool Stuck=Rules.Frame>25*TicksPerSecond && Distance>40.f;
		if (Stuck) { SetActorLocation(World.MoveOnGround(Home,Home,60.f)); Move=FVector::ZeroVector; }
		if (Stuck || HomeDelta.Size() < 60.f) { Rules.Health = Rules.MaxHealth; Rules.State = MonsterState::Rest; Rules.Frame = 0; }
		break;
	}
	default: break;
	}

	if (!Face.IsNearlyZero())
	{
		SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), Face.Rotation(), 1.f / TicksPerSecond,
			Rules.Kind == Species::Dragon ? 82.f : IsTitan(Rules.Kind) ? 190.f : 260.f));
	}
	// The dragon never leaves its pool: it glides after the hero across the nave, nine metres and no further.
	if (Rules.Kind == Species::Dragon && !Move.IsNearlyZero())
		Move = Home + ((Here + Move - Home) * FVector(1., 1., 0.)).GetClampedToMaxSize(900.) - Here * FVector(1., 1., 0.) - Home * FVector(0., 0., 1.);
	if (!Move.IsNearlyZero()) SetActorLocation(World.MoveOnGround(Here, Here + Move, IsTitan(Rules.Kind) ? 95.f : 60.f));
	// The strike test uses the first active frame's resolved position.
	// Later lunge steps must never drag the cracked ground with the feet.
	if(HunterRig && Rules.Kind==Species::Walker && (Events.Contact || Rules.FramesToContact()==8))
		AnchorRootSurge(World);
	if(HunterRig || ColonySpider)
	{
		// Advance by the resolved distance on the fixed simulation clock,
		// not by render time or the requested (possibly blocked) velocity.
		const float Travel=float(FVector::Dist2D(Here,GetActorLocation()));
		if(Rules.State==MonsterState::Engage || Rules.State==MonsterState::Return)
		{
			Motion=FMath::Lerp(Motion,Travel*TicksPerSecond,.28f);
			const float Gait=FMath::SmoothStep(220.f,365.f,Motion);
			float Cycle=ColonySpider ? SpiderCycle : FMath::Lerp(176.f,313.f,Gait);
			// Two rear-foot excursions per loop, sampled in bind-space cm.
			if(Rules.Kind==Species::Knight)
				Cycle=HordeSite==26 ? FMath::Lerp(108.f,170.f,Gait) : FMath::Lerp(115.f,181.f,Gait);
			// Match peak planted speed of the sinusoidal 25.6/49.5 cm sweeps.
			if(IsOssuaryHound()) Cycle=FMath::Lerp(80.5f,155.5f,Gait);
			if(Rules.Kind==Species::Walker) Cycle=104.6f;
			Stride=FMath::Fmod(Stride+Travel/Cycle,1.f);
		}
		else Motion=0.f;
	}
	return Events;
}

void ADBMonster::PoseBone(UStaticMeshComponent* Part, const FVector& From, const FVector& To, float ModelLength, float Thickness)
{
	const FVector Along = To - From;
	const bool bImported = Part->GetStaticMesh() && !Part->GetStaticMesh()->GetPathName().StartsWith(TEXT("/Engine"));
	if (bImported)
	{
		Part->SetWorldLocationAndRotation(From, FRotationMatrix::MakeFromYZ(Along, FVector::UpVector).Rotator());
		Part->SetWorldScale3D(FVector(Thickness, Along.Size() / ModelLength, Thickness));
	}
	else
	{
		Part->SetWorldLocationAndRotation((From + To) * 0.5f, FRotationMatrix::MakeFromZ(Along).Rotator());
		Part->SetWorldScale3D(FVector(0.12f, 0.12f, Along.Size() / 100.f));
	}
}

void ADBMonster::Animate(float DeltaSeconds, const FVector& HeroLocation)
{
	// The game mode still calls Animate for nearby killed records after
	// the corpse has been hidden. The simulation owns their timers.
	if(IsHidden() && !Alive()) return;
	Clock += DeltaSeconds;
	// Outstretched legs, horns and weapons inflate UE's projected bounding
	// sphere. Keep the complete VI silhouette, eyes and shadows, but avoid
	// rendering a close-up sculpt for a distant pack member. Use the camera
	// (not the hero) so a monster between them retains its detail.
	static const bool Cinematic=FParse::Param(FCommandLine::Get(),TEXT("CinematicFrontier"));
	auto* PackSkin=HunterRig ? HunterRig.Get() : ColonySpider.Get();
	if(!Cinematic && PackSkin && Rules.Kind!=Species::Knight)
	{
		// Keep driving the clip clock below, but a distant resting scout
		// needs no bone evaluation while offscreen. Close and active
		// hunters still have current impact sockets in every direction.
		const bool DistantIdle=Rules.State==MonsterState::Rest &&
			FVector::DistSquared2D(HeroLocation,GetActorLocation())>FMath::Square(2200.);
		PackSkin->VisibilityBasedAnimTickOption=DistantIdle ?
			EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered :
			EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	}
	if(!Cinematic && (HordeSite!=INDEX_NONE || Rules.Kind==Species::Walker) && PackSkin && PackSkin->GetNumLODs()==3)
	{
		const auto* Player=GetWorld()->GetFirstPlayerController();
		if(Player && Player->PlayerCameraManager)
		{
			const double RangeSq=FVector::DistSquared(Player->PlayerCameraManager->GetCameraLocation(),GetActorLocation());
			const int32 Current=PackSkin->ComputeMinLOD();
			// A metre of hysteresis on each boundary. OverrideMinLOD rebuilds
			// render state, so change it only on crossing. The original wolf
			// already reserves LOD 0 for cinematic play.
			const bool Demon=Rules.Kind==Species::Wolf && Rank!=1 && !IsOssuaryHound();
			const bool Far=RangeSq>FMath::Square(Current==2 ? 1220. : 1360.);
			const bool Mid=RangeSq>FMath::Square(Current>=1 ? 710. : 820.);
			const int32 Minimum=Far ? 2 : (Mid || Demon) ? 1 : 0;
			if(Current!=Minimum) PackSkin->OverrideMinLOD(Minimum);
		}
	}
	GlintLeft = FMath::Max(0.f, GlintLeft - DeltaSeconds);
	FlashLeft = FMath::Max(0.f, FlashLeft - DeltaSeconds);
	if (!Alive())
	{
		Fall = FMath::Min(1.f, Fall + DeltaSeconds * 1.6f);
		if (Rules.Frame > 60 * 8) SetActorHiddenInGame(true);
	}
	if(WardenLamp && Clock>=NextLampPulse)
	{
		// A warm pool follows the animated cage. Leave the attack tell independent.
		NextLampPulse=Clock+.05f;
		const bool Near=FVector::DistSquared2D(HeroLocation,GetActorLocation())<FMath::Square(3600.);
		const float Pulse=Near && Fall<1.f ? 1.f+.06f*FMath::Sin(Clock*8.f)+.033f*FMath::Sin(Clock*17.f) : 0.f;
		WardenLamp->SetIntensity(24.f*Pulse*(1.f-Fall));
	}
	const float Burst=GlintLeft>0.f ? 2.8f*FMath::SmoothStep(0.f,.095f,GlintLeft)
		: 1.08f*FMath::SmoothStep(0.f,.1f,FlashLeft);
	float Glimmer=0.f;
	if(ColonySpider && Rules.Kind==Species::Bark)
	{
		// The first scout stands 17.3 m from the hero. Keep its existing
		// light volume and cutoff, but rake the brow and near knee from
		// above instead of lighting the underside of the fangs head-on.
		const float Range=float(FVector::Dist(HeroLocation,GetActorLocation()));
		Glimmer=.78f*(1.f-Fall)*(1.f-FMath::SmoothStep(1630.f,1950.f,Range));
		// Return to the original jaw anchor for the hit and ward pulses.
		const FVector Position=FMath::Lerp(FVector(121,-38,121),FVector(103,0,92),
			FMath::SmoothStep(0.f,.78f,Burst));
		if(!Glint->GetRelativeLocation().Equals(Position)) Glint->SetRelativeLocation(Position);
	}
	const float Glow=FMath::Max(Glimmer,Burst);
	if(Glow>0.f)
	{
		const FLinearColor TellColor=bGlintWardable ? FLinearColor(.9f,.95f,1.f) : FLinearColor(1.f,.22f,.06f);
		const FLinearColor Signal=GlintLeft>0.f ? TellColor : FLinearColor(1.f,.61f,.36f);
		Glint->SetLightColor(Glimmer>0.f ? FMath::Lerp(FLinearColor(.56f,.77f,1.f),Signal,
			FMath::Clamp(Burst/Glimmer,0.f,1.f)) : Signal);
	}
	Glint->SetIntensity(Glow);

	const bool bRaised = Rules.State == MonsterState::Windup || Rules.State == MonsterState::Suspect;
	if (Rig) Menace(DeltaSeconds,HeroLocation);
	Rear = FMath::FInterpTo(Rear, bRaised ? 1.f : 0.f, DeltaSeconds, 6.f);
	if (!Rig && (Rules.Kind==Species::Reaper || Rules.Kind==Species::Wraith)) AnimateRevenant(DeltaSeconds);
	else if (HorrorBones.Num()) AnimateHorror(DeltaSeconds);
	else if (IsOutlaw(Rules.Kind)) AnimateOutlaw(DeltaSeconds, HeroLocation);
	else if (Adversary) AnimateAdversary(DeltaSeconds);
	else if (HunterRig && Rules.Kind==Species::Walker)
	{
		AnimateRootwalker(DeltaSeconds);
		AnimateRootSurge();
	}
	else if (HunterRig) AnimateHunterRig(DeltaSeconds);
	else if (ColonySpider) AnimateColonySpider(DeltaSeconds);
	else if (Rig && Living.Ready()) AnimateLiving(DeltaSeconds, HeroLocation);
	else if (Rig && Rules.Kind == Species::Rootcoil) AnimateSerpent(DeltaSeconds);
	else if (Rig) AnimateRig(DeltaSeconds);
	else if (Rules.Kind == Species::Weaver) AnimateWeaver(DeltaSeconds);
	else AnimateRootcoil(DeltaSeconds);
	if (TitanFx) AnimateTitan(DeltaSeconds, HeroLocation);
	NightEyes();
}

void ADBMonster::AnimateWeaver(float DeltaSeconds)
{
	const bool bLeaping = Rules.State == MonsterState::Strike && Rules.Attack().Lunge > 3.f;
	const float Jump = bLeaping ? FMath::Sin(PI * Rules.Frame / static_cast<float>(Rules.Attack().Active)) * 140.f : 0.f;
	const float Sag = Rules.State == MonsterState::Broken ? 45.f : 0.f;
	const float BodyHeight = FMath::Lerp(105.f + 4.f * FMath::Sin(Clock * 2.1f) - Sag - Rear * 22.f + Jump, 38.f, Fall);
	Pivot->SetRelativeLocation(FVector(Rules.State == MonsterState::Strike ? 25.f : -20.f * Rear, 0.f, BodyHeight));
	Pivot->SetRelativeRotation(FRotator(Rear * 16.f, 0.f, Fall * 172.f));

	const bool bImported = DBAssets::Mesh(TEXT("body")) != nullptr;
	Parts[0]->SetRelativeRotation(ModelForward);
	Parts[1]->SetRelativeRotation(ModelForward);
	Parts[1]->SetRelativeLocation(FVector(-45.f, 0.f, 12.f));
	if (!bImported)
	{
		Parts[0]->SetRelativeScale3D(FVector(0.8f, 1.1f, 0.6f));
		Parts[1]->SetRelativeScale3D(FVector(1.3f, 1.7f, 1.1f));
		Parts[1]->SetRelativeLocation(FVector(-120.f, 0.f, 20.f));
	}

	const FTransform Body = Pivot->GetComponentTransform();
	const FTransform Base = GetActorTransform();
	for (int32 Leg = 0; Leg < LegCount; ++Leg)
	{
		const float Side = Leg < 4 ? 1.f : -1.f;
		const int32 Row = Leg % 4;
		const float Angle = FMath::DegreesToRadians(35.f + Row * 38.f);
		const FVector Out(FMath::Cos(Angle), Side * FMath::Sin(Angle), 0.f);
		const FVector Hip = Body.TransformPosition(Out * 34.f);

		// Feet stay planted and step in two alternating groups when the body has moved on.
		FVector Rest = Base.TransformPosition(Out * 185.f);
		Rest.Z = Terrain ? Terrain->Elevation(Rest.X, Rest.Y) : DBPath::Height(Rest.X, Rest.Y);
		if (Feet[Leg].IsZero()) Feet[Leg] = StepFrom[Leg] = Rest;
		const bool bMyTurn = (static_cast<int32>(Clock * 7.f) + Row + (Leg < 4 ? 0 : 1)) % 2 == 0;
		if (StepTime[Leg] >= 1.f && bMyTurn && FVector::Dist2D(Feet[Leg], Rest) > 45.f) { StepFrom[Leg] = Feet[Leg]; StepTime[Leg] = 0.f; }
		if (StepTime[Leg] < 1.f)
		{
			StepTime[Leg] = FMath::Min(1.f, StepTime[Leg] + DeltaSeconds * 7.f);
			Feet[Leg] = FMath::Lerp(StepFrom[Leg], Rest, StepTime[Leg]) + FVector(0.f, 0.f, 35.f * FMath::Sin(PI * StepTime[Leg]));
		}
		FVector Foot = Feet[Leg] + FVector(0.f, 0.f, Jump);
		if (Row == 0) Foot += (GetActorForwardVector() * 60.f + FVector(0.f, 0.f, 130.f)) * Rear;
		if (Fall > 0.f) Foot = FMath::Lerp(Foot, Hip + Base.TransformVector(Out) * 40.f + FVector(0.f, 0.f, 90.f), Fall);

		const FVector Away = ((Foot - Hip) * FVector(1.f, 1.f, 0.f)).GetSafeNormal();
		const FVector Knuckle = Hip + Away * 28.f + FVector(0.f, 0.f, 10.f);
		const FVector Ankle = Foot - Away * 28.f + FVector(0.f, 0.f, 98.f * (1.f - Fall));
		const float Upper = 100.f, Lower = 95.f;
		const FVector Reach = Ankle - Knuckle;
		const float Length = FMath::Clamp(Reach.Size(), 10.f, Upper + Lower - 1.f);
		const float Bend = FMath::Acos(FMath::Clamp((Upper * Upper + Length * Length - Lower * Lower) / (2.f * Upper * Length), -1.f, 1.f));
		const FVector Direction = Reach.GetSafeNormal();
		const FVector Axis = FVector::CrossProduct(Direction, FVector::UpVector).GetSafeNormal();
		const FVector Knee = Knuckle + Direction.RotateAngleAxisRad(Bend, Axis) * Upper;

		const int32 First = 2 + Leg * 4;
		const FVector Joints[5] = { Hip, Knuckle, Knee, Ankle, Foot };
		for (int32 Bone = 0; Bone < 4; ++Bone) PoseBone(Parts[First + Bone], Joints[Bone], Joints[Bone + 1], SegmentLengths[Bone], BodyScale);
	}
}

void ADBMonster::AnimateRootcoil(float DeltaSeconds)
{
	const FVector Ground = GetActorLocation();
	const bool bResting = Rules.State == MonsterState::Rest;
	const bool bCrush = Rules.State == MonsterState::Windup && !Rules.Attack().Wardable;
	const float Raise = bResting ? 8.f : FMath::Lerp(55.f, bCrush ? 190.f : 120.f, Rear);
	const float Sway = Rules.State == MonsterState::Engage ? 22.f * FMath::Sin(Clock * 2.4f) : 0.f;
	const float Droop = Rules.State == MonsterState::Broken ? 0.25f : 1.f;
	const FVector Head = Ground + GetActorRightVector() * Sway
		- GetActorForwardVector() * 55.f * Rear
		+ FVector(0.f, 0.f, FMath::Lerp(Raise * Droop, 12.f, Fall));

	Pivot->SetWorldLocation(Head);
	Pivot->SetRelativeRotation(FRotator(-6.f * Rear, 0.f, Fall * 80.f));
	const float Gape = Rules.State == MonsterState::Strike ? 48.f : 26.f * Rear;
	Parts[0]->SetRelativeRotation(FRotator(0.f, -90.f, -Gape * 0.35f));
	Parts[1]->SetRelativeRotation(FRotator(0.f, -90.f, Gape * 0.65f));
	if (!DBAssets::Mesh(TEXT("head")))
	{
		Parts[0]->SetRelativeScale3D(FVector(0.5f, 0.9f, 0.35f));
		Parts[1]->SetRelativeScale3D(FVector(0.4f, 0.8f, 0.1f));
		Parts[1]->SetRelativeLocation(FVector(10.f, 0.f, -16.f));
	}

	// The body follows the ground the head has crossed.
	if (Trail.Num() == 0 || FVector::Dist2D(Trail[0], Ground) > 16.f) Trail.Insert(Ground, 0);
	if (Trail.Num() > 60) Trail.SetNum(60);

	constexpr int32 Rings = 34, Around = 12;
	TArray<FVector> Points, Normals;
	TArray<FVector2D> UV;
	TArray<int32> Triangles;
	TArray<FProcMeshTangent> Tangents;
	FVector Last = Head;
	for (int32 I = 0; I <= Rings; ++I)
	{
		const float T = I / static_cast<float>(Rings);
		const float Along = T * CoilLength / 16.f;
		const int32 A = FMath::Min(FMath::FloorToInt(Along), Trail.Num() - 1), B = FMath::Min(A + 1, Trail.Num() - 1);
		FVector Centre = FMath::Lerp(Trail[A], Trail[B], FMath::Frac(Along));
		const float Radius = FMath::Max(2.f, 25.f * BodyScale * FMath::Min(1.f, 0.72f + T * 1.6f) * FMath::Pow(1.f - T, 0.55f));
		const float Neck = FMath::Square(FMath::Clamp(1.f - T * 3.4f, 0.f, 1.f));
		Centre = FMath::Lerp(FVector(Centre.X, Centre.Y, (Terrain ? Terrain->Elevation(Centre.X, Centre.Y) : DBPath::Height(Centre.X, Centre.Y)) + Radius * (bResting ? 0.45f : 0.85f)), Head, Neck);
		FVector Direction = I == 0 ? -GetActorForwardVector() : (Centre - Last).GetSafeNormal();
		if (Direction.IsNearlyZero()) Direction = -GetActorForwardVector();
		Last = Centre;
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Direction).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
		const FVector Up = FVector::CrossProduct(Direction, Side);
		for (int32 J = 0; J <= Around; ++J)
		{
			const float Angle = UE_TWO_PI * J / Around;
			const FVector Normal = Side * FMath::Cos(Angle) + Up * FMath::Sin(Angle);
			Points.Add(Centre + Normal * Radius);
			Normals.Add(Normal);
			UV.Add(FVector2D(J * 2.f / Around, T * 9.f));
			Tangents.Add(FProcMeshTangent(Direction, false));
			if (I < Rings && J < Around)
			{
				const int32 P = I * (Around + 1) + J, Q = P + Around + 1;
				Triangles.Append({ P, Q, P + 1, P + 1, Q, Q + 1 });
			}
		}
	}
	if (Coils->GetNumSections() == 0)
	{
		Coils->CreateMeshSection(0, Points, Triangles, Normals, UV, TArray<FColor>(), Tangents, false);
		Coils->SetMaterial(0, DBAssets::Material(TEXT("snake")));
	}
	else Coils->UpdateMeshSection(0, Points, Normals, UV, TArray<FColor>(), Tangents);
}
