#include "Creatures/DBMonster.h"
#include "DBAssets.h"
#include "Encounters/DBGameMode.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Math/RandomStream.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

using namespace dblade;
void DressForestHunter(UPoseableMeshComponent* Rig,bool Wolf);

// No two of a kind look the same: a heavier skull, longer horns or tail, a
// darker, paler, redder or colder coat, and a drier or wetter hide. The pose
// code only writes rotations, so these bone sizes hold for the whole fight.
void ADBMonster::Individual(FRandomStream& Own)
{
	const auto& Ref=Rig->GetSkinnedAsset()->GetRefSkeleton();
	const float Skull=Own.FRandRange(.94f,1.10f), Tail=Own.FRandRange(.94f,1.05f), Horn=Own.FRandRange(.88f,1.18f);
	for (int I=0;I<Ref.GetNum() && I<Rig->BoneSpaceTransforms.Num();++I)
	{
		const FString Part=Ref.GetBoneName(I).ToString().ToLower();
		const float Size=Part==TEXT("head") ? Skull : Part.StartsWith(TEXT("tail")) ? Tail :
			Part.StartsWith(TEXT("horn")) || Part.StartsWith(TEXT("antler")) ? Horn : 1.f;
		if (Size!=1.f) Rig->BoneSpaceTransforms[I].SetScale3D(FVector(Size));
	}
	DressHide(Own);
}

// One set of adjustable materials per creature: its own coat, and eyes and
// wet highlights that Menace can change with the light and its mood.
void ADBMonster::DressHide(FRandomStream& Own)
{
	// There is only one of each great one, and it looks as it was painted.
	const float Vary=IsTitan(Rules.Kind) ? 0.f : 1.f;
	const float Light=FMath::Lerp(1.f,Own.FRandRange(.74f,1.14f),Vary), Warm=Vary*Own.FRandRange(-.13f,.13f), Green=Vary*Own.FRandRange(-.05f,.05f);
	const FLinearColor Coat(Light*(1+Warm),Light*(1+Green),Light*(1-Warm));
	HideDry=Own.FRandRange(.80f,1.f);
	HideWet=-1.f;
	EyeShine=-1.f;
	Hides.Reset();
	Lamps.Reset();
	for (int I=0;I<Rig->GetNumMaterials();++I)
		if (auto* Hide=Rig->CreateDynamicMaterialInstance(I))
		{
			Hide->SetVectorParameterValue(TEXT("BaseColorFactor"),Coat);
			Hides.Add(Hide);
			// Fur cards have no glow of their own and must not be given one.
			FLinearColor Glow(0,0,0);
			if (Hide->GetVectorParameterValue(FMaterialParameterInfo(TEXT("EmissiveFactor")),Glow) && Glow.GetMax()>.01f)
			{
				EyeColour=Glow;
				Lamps.Add(Hide);
			}
		}
	NextBlink=Own.FRandRange(1.f,7.f);
	NextStare=Own.FRandRange(0.f,1.f);
}

// What makes them frightening in the dark. A resting creature that senses
// the hero stops breathing, stands dead still and stares without blinking.
// Only its head follows, in sudden snaps, sometimes tilted. Nothing here
// touches the rules: hearing, timing and reach stay as they are.
void ADBMonster::Menace(float DeltaSeconds,const FVector& HeroLocation)
{
	const FVector Offset=HeroLocation-GetActorLocation();
	const float Range=float(Offset.Size2D());
	const float Bearing=FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw,Offset.Rotation().Yaw);
	const bool Idle=Rules.State==MonsterState::Rest || Rules.State==MonsterState::Suspect;
	const bool Senses=Alive() && Idle && Range>300.f && Range<3400.f && FMath::Abs(Bearing)<125.f;
	Watch=FMath::FInterpTo(Watch,Senses ? 1.f:0.f,DeltaSeconds,Senses ? 5.f:9.f);
	Lull+=DeltaSeconds*(1.f-.94f*Watch);
	if (Clock>=NextStare)
	{
		const float Dice=FMath::Frac(FMath::Sin(Clock*91.7f+float(uint32(Seed)%997u))*43758.5f);
		NextStare=Clock+.55f+2.1f*FMath::Abs(Dice);
		StareGoal=Senses ? FMath::Clamp(Bearing,-68.f,68.f):0.f;
		HeadTiltGoal=Senses && FMath::Abs(Dice)>.62f ? (Dice>0.f ? 17.f:-17.f):0.f;
	}
	Stare=FMath::FInterpTo(Stare,StareGoal,DeltaSeconds,19.f);
	HeadTilt=FMath::FInterpTo(HeadTilt,HeadTiltGoal,DeltaSeconds,8.f);
	if (!Hides.Num()) return;

	const auto* Mode=GetWorld()->GetAuthGameMode<ADBGameMode>();
	const bool Dark=Mode && Mode->bNight;
	const float Wet=HideDry*(Dark ? .70f:1.f);
	if (!FMath::IsNearlyEqual(Wet,HideWet,.01f))
	{
		HideWet=Wet;
		for (auto& Hide:Hides) if (Hide) Hide->SetScalarParameterValue(TEXT("RoughnessFactor"),Wet);
	}
	// Eyes that can be seen 20 to 30 metres off, flare before a strike and
	// die with the creature. The golem's glow is sap and the dead have no
	// lids, so those never blink.
	if (Clock>NextBlink+.12f) NextBlink=Clock+2.5f+4.5f*FMath::Abs(FMath::Frac(FMath::Sin(Clock*37.3f+float(uint32(Seed)%911u))*24634.6f));
	const bool Shut=Alive() && Rules.Kind!=Species::Golem && Rules.Kind<Species::Spineback && Watch<.35f && Clock>=NextBlink;
	bLidsShut=Shut;
	const float Wind=Rules.State==MonsterState::Windup ? float(Rules.Frame)/Rules.WindupFrames():0.f;
	const float Far=FMath::SmoothStep(700.f,2600.f,Range);
	const float Shine=Shut ? 0.f:(IsTitan(Rules.Kind) ? 2.1f:1.f)*(Dark ? 1.7f:1.f)*(1.f+(Dark ? 1.8f:.6f)*Far)*(1.f+.9f*Wind+.35f*Watch+.45f*Rules.Rage())*(1.f-Fall);
	if (!FMath::IsNearlyEqual(Shine,EyeShine,.02f))
	{
		EyeShine=Shine;
		for (auto& Hide:Lamps) if (Hide) Hide->SetVectorParameterValue(TEXT("EmissiveFactor"),EyeColour*Shine);
	}
}

bool ADBMonster::BuildRig(bool SecondOnly)
{
	static const TCHAR* Names[] = {
		TEXT("ironhide_boar"),
		TEXT("ghoul_wolf"),
		TEXT("grave_drake"),
		TEXT("rootstone_golem"),
		TEXT("shellback_crawler"),
		TEXT("bog_crocodile"),
		TEXT("elder_hornbeast"),
		TEXT("rootwalker"),
		TEXT("thornback_cat"),
		TEXT("wart_toad"),
		TEXT("antlered_wendigo"),
		TEXT("bark_spider"),
		TEXT("centipede"),
		TEXT("egg_grub"),
		TEXT("gloomweaver_queen"),
		TEXT("moss_spiderling"),
		TEXT("spotted_webspinner"),
	};
	static_assert(UE_ARRAY_COUNT(Names)==int(Species::Knight)-int(Species::Boar));
	// The undead, in the order of the species list.
	static const TCHAR* Risen[] = {
		TEXT("corpse_crawler"),
		TEXT("scythe_revenant"),
		TEXT("ruin_wraith"),
		TEXT("pale_ghoul"),
		TEXT("graveyard_revenant"),
	};
	static_assert(UE_ARRAY_COUNT(Risen)==int(Species::Reaver)-int(Species::Spineback));
	static const TCHAR* Lords[] = { TEXT("cathedral_dragon"), TEXT("winged_demon"), TEXT("horned_demon") };
	static_assert(UE_ARRAY_COUNT(Lords)==int(Species::HornedDemon)-int(Species::Dragon)+1);
	const bool Lord=IsTitan(Rules.Kind), Undead=Rules.Kind>=Species::Spineback && Rules.Kind<Species::Reaver;
	if ((Undead || Lord) && !SecondOnly) return false;
	const FString Name=Lord ? Lords[int(Rules.Kind)-int(Species::Dragon)] : Undead ? Risen[int(Rules.Kind)-int(Species::Spineback)] : Names[int(Rules.Kind)-int(Species::Boar)];
	const FString Folder=Rules.Kind==Species::Boar ? TEXT("Trial/Boar/") : TEXT("Trial/Creatures/")+Name+TEXT("/");
	// Second-generation bodies share the old bone names, carry their own
	// baked textures and stand with their soles on the origin.
	static const bool Old=FParse::Param(FCommandLine::Get(),TEXT("OldMonsters"));
	auto* Mesh=Old ? nullptr : DBAssets::Find<USkeletalMesh>(TEXT("Trial/Monsters2/")+Name+TEXT("/")+Name+TEXT("/SkeletalMeshes/")+Name);
	const bool Second=Mesh!=nullptr;
	if (SecondOnly && !Second) return false;
	if (!Mesh) Mesh=Rules.Kind==Species::Bark ?
		DBAssets::Find<USkeletalMesh>(TEXT("Trial/Creatures/bark_stalker/bark_stalker/SkeletalMeshes/bark_stalker")) : nullptr;
	if (!Mesh) Mesh=DBAssets::Find<USkeletalMesh>(Folder+Name+TEXT("/SkeletalMeshes/")+Name);
	if (!Mesh) return false;
	Rig=NewObject<UPoseableMeshComponent>(this);
	Rig->SetupAttachment(Pivot);
	Rig->SetSkinnedAssetAndUpdate(Mesh);
	for (int32 Slot=0; !Second && Slot<Mesh->GetMaterials().Num(); ++Slot)
	{
		FString Part=Mesh->GetMaterials()[Slot].MaterialSlotName.ToString();
		int32 Cut;
		if (Part.FindLastChar(TEXT('_'),Cut)) Part.RightChopInline(Cut+1);
		UMaterialInterface* Surface=nullptr;
		if (Rules.Kind==Species::Wolf && Part==TEXT("hide"))
			Surface=DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_WolfUndercoat"));
		if (Rules.Kind==Species::Bark && Part==TEXT("chitin"))
			Surface=DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_BarkChitin"));
		if (!Surface) Surface=DBAssets::Find<UMaterialInterface>(TEXT("Trial/M_Painted_")+Part);
		if (Surface)
			Rig->SetMaterial(Slot,Surface);
		else UE_LOG(LogTemp,Warning,TEXT("Missing painted material %s on %s"),*Part,*Name);
	}
	Rig->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Rig->RegisterComponent();
	FRandomStream Own(int32(uint32(Seed)*7919u+uint32(Rules.Kind)*104729u+17u));
	if (Second && Lord) DressHide(Own);
	else if (Second) Individual(Own);
	const FBox Box=Mesh->GetImportedBounds().GetBox();
	const FVector Size=Box.GetSize();
	// Fit melee silhouettes to the playable reach while preserving relative proportions.
	const double Longest=FMath::Max3(Size.X,Size.Y,Size.Z);
	ModelScale=FMath::Clamp(410./FMath::Max(1.,Longest),.30,1.15);
	if (Rules.Kind==Species::Queen || Rules.Kind==Species::Drake) ModelScale*=1.25f;
	if (Second) ModelScale*=Own.FRandRange(.93f,1.09f);
	// The great ones were sculpted at full size. The dragon still has to fill a nave.
	if (Lord) ModelScale=Rules.Kind==Species::Dragon ? 1.38f : Rules.Kind==Species::Stormwing ? 1.22f : 1.16f;
	FootLift=-Box.Min.Z*ModelScale;
	// The long fur below the wolf's paws extends 11 cm below the sole plane.
	if(Second || Rules.Kind==Species::Wolf) FootLift=0.f;
	TargetHeight=FMath::Clamp(float(Size.Z)*ModelScale*.48f,38.f,160.f);
	if (Lord) TargetHeight=Rules.Kind==Species::Dragon ? 205.f : 170.f;
	Rig->SetRelativeScale3D(FVector(ModelScale));
	Rig->SetRelativeLocationAndRotation(FVector(0,0,FootLift),FRotator(0,-90,0));
	if(!Second && (Rules.Kind==Species::Wolf || Rules.Kind==Species::Bark))
		DressForestHunter(Rig,Rules.Kind==Species::Wolf);
	const auto& Skeleton=Mesh->GetRefSkeleton();
	const auto& Rest=Skeleton.GetRefBonePose();
	TArray<FQuat> Axes;
	for (int I=0;I<Rest.Num();++I)
	{
		const int Parent=Skeleton.GetParentIndex(I);
		const FQuat Axis=Parent<0 ? Rest[I].GetRotation() : Axes[Parent]*Rest[I].GetRotation();
		Axes.Add(Axis);
		BindJoints.Add({Skeleton.GetBoneName(I).ToString().ToLower(),Rest[I].GetRotation(),
			Axis.UnrotateVector(FVector::ForwardVector), Axis.UnrotateVector(FVector::UpVector),
			Axis.UnrotateVector(FVector::RightVector)});
	}
	UE_LOG(LogTemp,Display,TEXT("Hunt rig %s bones %d size %s"),*Name,BindJoints.Num(),*(Size*ModelScale).ToString());
	return true;
}

void ADBMonster::AnimateRig(float DeltaSeconds)
{
	if (Rig->BoneSpaceTransforms.Num()!=BindJoints.Num()) return;
	const bool Moving=Rules.State==MonsterState::Engage || Rules.State==MonsterState::Return;
	const bool Walking=Rules.State==MonsterState::Rest && PatrolSpeed>1.f;
	Motion=FMath::FInterpTo(Motion,Moving?1.f:Walking?.69f:0.f,DeltaSeconds,9.f);
	const float Cadence=Walking ? PatrolSpeed*(2.f*PI/162.f) : (4.f+Rules.Data().MoveSpeed*2.1f)*Rules.Speed;
	Stride+=DeltaSeconds*Cadence;
	const float Wind=Rules.State==MonsterState::Windup ? float(Rules.Frame)/Rules.WindupFrames() : 0.f;
	const float Slam=Rules.State==MonsterState::Strike ? FMath::Sin(PI*Rules.Frame/Rules.Attack().Active) : 0.f;
	const float Sag=Rules.State==MonsterState::Broken ? 1.f:Fall;
	// The undead: three of them go on all fours and strike with one hand while
	// the other holds their weight, the wraith glides, the reaper swings.
	const bool Crawling=Rules.Kind==Species::Spineback || Rules.Kind==Species::Ghoul || Rules.Kind==Species::Graveyard;
	const bool Gliding=Rules.Kind==Species::Wraith, Reaping=Rules.Kind==Species::Reaper;
	const float Bob=Gliding ? 5.f+2.5f*FMath::Sin(Lull*1.7f) :
		FMath::Sin(Lull*2.2f)*1.3f + Motion*FMath::Abs(FMath::Sin(Stride))*4.f;
	// The wolf's rake is a planted, one-paw cut. Only the pounce should
	// leave the ground. Both reach the target pose on the first Strike tick,
	// using the eight frames after the aim locks to unfold the limbs.
	const bool WolfAttack=Rules.Kind==Species::Wolf && (Rules.State==MonsterState::Windup ||
		Rules.State==MonsterState::Strike || Rules.State==MonsterState::Recover);
	const bool Pouncing=WolfAttack && Rules.AttackIndex==1;
	// The ghoul's lashing chain hangs from its left wrist.
	const float Lead=Rules.Kind==Species::Ghoul || (Seed&1) ? 1.f:-1.f;
	float Gather=0.f,Reach=0.f,Land=0.f,Flight=0.f,Brace=0.f;
	if(WolfAttack)
	{
		const bool Loading=Rules.State==MonsterState::Windup;
		const bool Striking=Rules.State==MonsterState::Strike;
		const float Active=float(Rules.Attack().Active);
		const float Time=Loading ? -float(Rules.FramesToContact()) :
			Striking ? float(Rules.Frame) : Active+Rules.Frame;
		const float Release=FMath::SmoothStep(-8.f,0.f,Time);
		Gather=FMath::SmoothStep(0.f,.58f,Wind)*(1.f-Release);
		Reach=Release*(1.f-FMath::SmoothStep(0.f,Active,Time));
		Land=FMath::SmoothStep(Active*.44f,Active,Time)*(1.f-FMath::SmoothStep(Active,Active+13.f,Time));
		if(Pouncing)
		{
			const float T=FMath::Clamp((Time+6.f)/(Active+6.f),0.f,1.f);
			Flight=4.f*T*(1.f-T);
		}
		// Actor motion already supplies the lunge. Shift weight toward the
		// supporting forepaw without projecting the muzzle through the player.
		Brace=(Pouncing ? 1.f : .46f)*Gather+(Pouncing ? .72f : .21f)*Land;
		const float Shift=Pouncing?0.f:Lead*(4.3f*Gather-2.2f*Reach);
		const float Height=Bob+43.f*Flight-9.f*Brace;
		Pivot->SetRelativeLocationAndRotation(FVector(-4.f*Gather,Shift,Height),
			FRotator(0,0,Pouncing?0.f:Lead*(3.f*Gather-3.f*Reach)));
	}
	else
	{
		const bool Jumper=Rules.Kind==Species::Toad || Rules.Kind==Species::Drake || Rules.Kind==Species::Cat ||
			(Rules.Kind>=Species::Bark && Rules.Kind<Species::Spineback);
		Pivot->SetRelativeLocationAndRotation(FVector(Slam*28-Wind*12,0,Bob+Slam*(Jumper?66:3)-Sag*TargetHeight*.36),
			FRotator(Wind*7-Slam*9,0,Fall*72));
	}
	for (int I=0;I<BindJoints.Num();++I)
	{
		const FJoint& J=BindJoints[I];
		const FString& N=J.Name;
		float Flex=0, Sweep=0, Roll=0;
		const float Side=N.EndsWith(TEXT("_l")) || N.StartsWith(TEXT("fl_")) || N.StartsWith(TEXT("bl_")) ? 1.f:-1.f;
		const float Phase=Stride+(Side<0 ? PI:0.f)+(N.StartsWith(TEXT("b"))?PI:0.f);
		const float Step=FMath::Sin(Phase)*Motion, Lift=FMath::Max(0.f,FMath::Cos(Phase))*Motion;
		if(N.StartsWith(TEXT("fang_")) || N.StartsWith(TEXT("palp_")))
		{
			const bool Fang=N.StartsWith(TEXT("fang_"));
			Sweep=Side*((Fang?4.f:9.f)*FMath::Sin(Lull*(Fang?3.7f:5.2f)+Side)+17*Wind-12*Slam);
			Flex=(Fang?3.f:8.f)*FMath::Sin(Lull*4.2f+Side)-17*Slam;
		}
		else if (N==TEXT("jaw"))
			Flex=-5.f+3.f*FMath::Sin(Lull*3)+(WolfAttack ? -18.f*Gather+(Pouncing?23.f:-6.f)*Reach : -12*Wind-24*Slam);
		else if (N==TEXT("head") || N==TEXT("neck"))
		{
			Flex=3*FMath::Sin(Lull*2.4f);
			Sweep=4*FMath::Sin(Lull*1.5f);
			if(WolfAttack)
			{
				// Keep the eyes toward the target while the shoulders dip.
				const bool Neck=N==TEXT("neck");
				Flex+=(Neck?-13.f:9.f)*Gather+(Neck?6.f:-11.f)*Reach+(Neck?-9.f:5.f)*Land;
				Sweep*=1.f-Gather-Reach;
				if(!Pouncing) Roll=Lead*(Neck?3.f:7.f)*(Gather-Reach);
			}
			else Flex+=12*Wind-16*Slam-18*Sag;
			// Shared out so the neck starts the turn and the skull finishes it.
			const float Share=N==TEXT("head") ? .62f:.38f;
			Sweep=FMath::Lerp(Sweep,Stare*Share,Watch);
			Flex-=5.f*Watch;
			if(N==TEXT("head")) Roll+=HeadTilt*Watch;
		}
		else if (N==TEXT("chest") || N==TEXT("spine") || N==TEXT("body"))
		{
			Flex=1.5f*FMath::Sin(Lull*2)+(WolfAttack ? -1.25f*Brace+2.f*Flight : 7*Wind-12*Sag);
			if(WolfAttack && !Pouncing && N==TEXT("chest")) Sweep=Lead*(7.f*Gather-8.f*Reach);
		}
		else if (N.StartsWith(TEXT("tail_")) || N.StartsWith(TEXT("tentacle_")) || N.StartsWith(TEXT("seg_")))
			Sweep=FMath::Sin(Lull*3.5f-I*.5f)*(N.StartsWith(TEXT("seg_"))?2.5f:6.f);
		else if (N.StartsWith(TEXT("wing_upper"))) Roll=Side*(16*FMath::Sin(Lull*3)+32*Wind-26*Slam);
		else if (N.StartsWith(TEXT("upperarm")))
		{
			// The reaper's scythe is in its right hand.
			const float Share=Crawling ? (Side==Lead ? 1.f:.12f) : Reaping ? .35f : 1.f;
			Flex=(Gliding?-7:-18)*Step+(45*Wind-38*Slam)*Share;
			if(Reaping && Side<0)
			{
				// Drawn out wide, cut across the front, then slowly let down.
				const bool Cutting=Rules.State==MonsterState::Strike, Spent=Rules.State==MonsterState::Recover;
				const float Cut=Cutting ? FMath::Min(1.f,float(Rules.Frame)/Rules.Attack().Active) : Spent ? 1.f:0.f;
				const float Out=Cutting ? 1.f : Spent ? FMath::Max(0.f,1.f-float(Rules.Frame)/(.6f*Rules.Attack().Recovery)) : Wind;
				Flex=-18*Step+Out*FMath::Lerp(62.f,38.f,Cut);
				Sweep=Out*FMath::Lerp(-30.f,48.f,Cut);
			}
			if(Gliding) Flex-=9*Watch;
		}
		else if (N.StartsWith(TEXT("chain_")))
		{
			// Dragged on the ground, then whipped up and over the shoulder.
			Flex=(Rules.AttackIndex==0 ? -42.f*Slam-6.f*Wind:0.f)-(N==TEXT("chain_0") ? 18.f*Step:0.f);
			Sweep=2.f*Motion*FMath::Sin(Stride*2.f-I*.8f);
		}
		else if (N.StartsWith(TEXT("lowerarm")))
			Flex=-12*Lift-28*Wind*(Crawling && Side!=Lead ? .12f:1.f);
		else if(WolfAttack && (N.EndsWith(TEXT("_upper")) || N.EndsWith(TEXT("_lower")) || N.EndsWith(TEXT("_foot"))))
		{
			const bool Fore=N.StartsWith(TEXT("f"));
			const bool Cutting=Fore && !Pouncing && Side==Lead;
			// Elbows fold back and hocks fold forward. Counter-rotate
			// the paws during compression to keep their pads level.
			if(N.EndsWith(TEXT("_upper")))
			{
				Flex=24.f*Step+10.f*Lift+(Fore?-15.f:14.f)*Brace+(Fore?24.f:-26.f)*Flight;
				if(Cutting)
				{
					Flex+=39.f*Gather+48.f*Reach;
					Roll=Side*(19.f*Gather-6.f*Reach);
				}
			}
			else if(N.EndsWith(TEXT("_lower")))
			{
				Flex=-29.f*Lift+(Fore?31.f:-24.f)*Brace+(Fore?13.f:22.f)*Flight;
				if(Cutting) Flex+=10.f*Gather-12.f*Reach;
			}
			else
			{
				Flex=-16.f*Step+12.f*Lift+(Fore?-16.f:10.f)*Brace+(Fore?-32.f:-15.f)*Flight;
				if(Cutting) Flex-=48.f*Gather+38.f*Reach;
			}
		}
		else if (N.EndsWith(TEXT("_upper")) || N.StartsWith(TEXT("thigh")) || N.StartsWith(TEXT("leg0_")))
			Flex=(Gliding?9:24)*Step+(Gliding?4:10)*Lift-11*Wind;
		else if (N.EndsWith(TEXT("_lower")) || N.StartsWith(TEXT("calf")) || N.StartsWith(TEXT("leg1_")))
			Flex=(Gliding?-10:-29)*Lift+17*Wind;
		else if (N.EndsWith(TEXT("_foot")) || N.StartsWith(TEXT("foot_"))) Flex=-16*Step+12*Lift;
		else if (N.StartsWith(TEXT("coxa")) || N.StartsWith(TEXT("femur")) || N.StartsWith(TEXT("leg")))
		{
			const float Cycle=Phase+FCString::Atoi(*N+(N.StartsWith(TEXT("leg"))?3:N.Len()-3))*2.65f;
			Sweep=Side*FMath::Sin(Cycle)*Motion*13;
			Roll=Side*(Motion*FMath::Max(0.f,FMath::Cos(Cycle))*14+8*Wind);
		}
		else continue;
		Rig->BoneSpaceTransforms[I].SetRotation((J.Rest*FQuat(J.Flex,FMath::DegreesToRadians(Flex))*
			FQuat(J.Sweep,FMath::DegreesToRadians(Sweep))*FQuat(J.Roll,FMath::DegreesToRadians(Roll))).GetNormalized());
	}
	Rig->MarkRefreshTransformDirty();
	// In a tight lair the camera can end up inside a large body. Leave the
	// body out of the picture while it is, but keep its shadow on the ground.
	if (const auto* Player=GetWorld()->GetFirstPlayerController(); Player && Player->PlayerCameraManager)
	{
		const FVector Middle=GetActorLocation()+FVector(0,0,TargetHeight);
		const float Room=FMath::Clamp(TargetHeight*.95f,45.f,150.f)*(Rig->bRenderInMainPass ? 1.f:1.18f);
		const bool Clear=FVector::DistSquared(Player->PlayerCameraManager->GetCameraLocation(),Middle)>FMath::Square(Room);
		if (Clear!=bool(Rig->bRenderInMainPass)) Rig->SetRenderInMainPass(Clear);
	}
}
