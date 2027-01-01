// Plays a written list of steps through the real mouse and key handlers, for testing. Not part of shipping builds.
// Console: DBScript <file>. Each line is "<seconds to wait first> <step> [values]". Results go to the log as "DBScript:".
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Containers/Ticker.h"
#include "RenderTimer.h"
#include "DynamicRHI.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "DBAssets.h"
#include "Encounters/DBGameMode.h"
#include "Encounters/DBPatrols.h"
#include "Player/DBHero.h"
#include "UI/DBHud.h"
#include "Creatures/DBMonster.h"
#include "Player/DBPlayerController.h"
#include "World/DBWorld.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "UObject/GarbageCollection.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Misc/FileHelper.h"
#include "Misc/App.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/UObjectIterator.h"

using namespace dblade;

// Reproduce exiting twice during the same encounter, then resting during
// recovery grace. The test must never write to an interactive save.
bool ADBGameMode::CheckWatchRecovery()
{
	auto Failed=[](const TCHAR* Reason)
	{
		UE_LOG(LogTemp,Error,TEXT("Watch recovery failed at %s"),Reason);
		return false;
	};
	if(Slot(TEXT("world"))!=TEXT("test_patrol_world") ||
		!FParse::Param(FCommandLine::Get(),TEXT("FreshFrontierTest")) ||
		InFight() || !Safe() || bNight || !Monsters.IsValidIndex(DBPatrols::First))
		return Failed(TEXT("isolated test setup"));
	constexpr int32 Index=DBPatrols::First;
	auto& Scout=*Monsters[Index];
	const FGuid ScoutId=Scout.Id;
	const FVector Offset=Scout.Capture().Home+FVector(150.,0.,0.);
	Scout.SetActorLocation(Offset);
	Scout.Rules.State=MonsterState::Return;
	const auto Interrupt=[this](FGuid Foe)
	{
		Snapshot->WorstEnemy=Foe;
		if(!DBFiles::Write(Snapshot,Slot(TEXT("snapshot")),1)) return false;
		auto* Saved=DBFiles::Read<UDBSnapshotSave>(Slot(TEXT("snapshot")),1);
		if(!Saved || Saved->Encounter!=Encounter) return false;
		ResumeSnapshot(Saved);
		return true;
	};
	BeginEncounter();
	const FGuid FirstFight=Encounter;
	const FGuid Attacker=Monsters[0]->Id;
	if(!Interrupt(Attacker) || !Profile->Forfeited.IsEmpty() || !Monsters.IsValidIndex(Index))
		return Failed(TEXT("first interruption"));
	const auto& Returned=*Monsters[Index];
	if(Returned.Id!=ScoutId || Returned.Rules.State!=MonsterState::Return ||
		!Returned.GetActorLocation().Equals(Offset,1.)) return Failed(TEXT("returning scout restore"));
	BeginEncounter();
	if(Encounter!=FirstFight || !Interrupt(Attacker) || !Profile->Forfeited.Contains(Attacker))
		return Failed(TEXT("same-watch repeat penalty"));
	Rest();
	const auto* Disk=DBFiles::Read<UDBProfileSave>(Slot(TEXT("profile")),2);
	if(!bNight || !Disk || Disk->LastExitEncounter.IsValid() || !Disk->Forfeited.IsEmpty())
		return Failed(TEXT("profile after rest"));
	BeginEncounter();
	if(!Encounter.IsValid() || Encounter==FirstFight || !Interrupt(Monsters[0]->Id) || !Profile->Forfeited.IsEmpty())
		return Failed(TEXT("first interruption after rest"));
	return true;
}

namespace
{
	const TCHAR* MoveNames[] = { TEXT("-"), TEXT("Light1"), TEXT("Light2"), TEXT("Light3"), TEXT("Heavy"), TEXT("ChargedHeavy"), TEXT("Palm"), TEXT("Kick"),
		TEXT("Crescent"), TEXT("LightLance"), TEXT("Finisher"), TEXT("Mend"), TEXT("DawnSurge") };
	const TCHAR* HeroNames[] = { TEXT("Ready"), TEXT("Attacking"), TEXT("Warding"), TEXT("Dodging"), TEXT("Flinching"), TEXT("Dead") };
	const TCHAR* MonsterNames[] = { TEXT("Rest"), TEXT("Suspect"), TEXT("Engage"), TEXT("Windup"), TEXT("Strike"), TEXT("Recover"), TEXT("Broken"), TEXT("Return"), TEXT("Dead") };

	struct FScript
	{
		TWeakObjectPtr<UWorld> World;
		TArray<FString> Lines;
		int32 Next = 0;
		double WaitRange=0., RangeDeadline=0.;
		double BreakDeadline=0., ImpactDeadline=0.;
		float BeforeFinisher=0.f;
		double Clock = 0.0, DueAt = 0.0, FightFrom = -1.0, FightEnd = -1.0, FightLimit = 0.0, DefendAt = -1.0, LetGoAt = -1.0, CountFrom = 0.0;
		TArray<double> FrameMs;
		double GameMs=0., RenderMs=0., RHIMs=0., GPUMs=0.;
		int32 GPUSamples=0;
		double PreviousFrame=0.;
		float CountFor=0.f, MinMetres=0.f, PanRate=0.f;
		FVector RunStart=FVector::ZeroVector, PreviousPoint=FVector::ZeroVector;
		double LongestStep=0.;
		bool bDefend = false, bGlinting = false;
		TWeakObjectPtr<ADBMonster> Foe;
		TWeakObjectPtr<ACameraActor> WildlifeCamera;
		TWeakObjectPtr<UProceduralMeshComponent> Subject;
		FVector CameraOffset=FVector::ZeroVector;
		double FocusHeight=0.;
		int SupplyStartFrame=0;

		// Inspect real animals without moving the hero into their flight radius.
		// Keep the viewing angle fixed so head turns remain visible.
		void FollowAnimal()
		{
			if(!WildlifeCamera.IsValid() || !Subject.IsValid()) return;
			const FVector P=Subject->GetComponentLocation();
			const FVector Eye=P+CameraOffset;
			const FVector Focus=P+FVector(0,0,FocusHeight);
			WildlifeCamera->SetActorLocationAndRotation(Eye,(Focus-Eye).Rotation());
		}
		FString LastState;

		ADBGameMode* Game() const { return World.IsValid() ? World->GetAuthGameMode<ADBGameMode>() : nullptr; }
		APlayerController* Player() const { return World.IsValid() ? World->GetFirstPlayerController() : nullptr; }
		void Say(const FString& Text) const { UE_LOG(LogTemp, Display, TEXT("DBScript: %7.2f %s"), Clock, *Text); }

		void Key(const FKey& Which, EInputEvent Event) const
		{
			UGameViewportClient* View = World->GetGameViewport();
			View->InputKey(FInputKeyEventArgs(View->Viewport, IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(), Which, Event, FPlatformTime::Cycles64()));
		}

		void Point(const FVector2D& At) const { CastChecked<ADBPlayerController>(Player())->TestMouse = At; }

		ADBMonster* Nearest() const
		{
			ADBMonster* Best = nullptr;
			const FVector Here = Game()->Hero->GetActorLocation();
			for (ADBMonster* Monster : Game()->Monsters)
			{
				if (Monster->Alive() && (!Best || FVector::Dist2D(Here, Monster->GetActorLocation()) < FVector::Dist2D(Here, Best->GetActorLocation()))) Best = Monster;
			}
			return Best;
		}

		FString State() const
		{
			const ADBHero* Hero = Game()->Hero;
			const Hero_t& Rules = Hero->Rules;
			FString Text = FString::Printf(TEXT("%s/%s"), HeroNames[static_cast<int32>(Rules.State)], MoveNames[static_cast<int32>(Rules.Current)]);
			if (const ADBMonster* Monster = Foe.Get()) Text += FString::Printf(TEXT(" vs %s/%s"), MonsterNames[static_cast<int32>(Monster->Rules.State)], UTF8_TO_TCHAR(Monster->Rules.Attack().Name));
			return Text;
		}
		using Hero_t = dblade::Hero;

		FString Numbers() const
		{
			const Hero_t& Rules = Game()->Hero->Rules;
			FString Text = FString::Printf(TEXT("hp %.0f st %.0f fo %.0f"), Rules.Health, Rules.Stamina, Rules.Focus);
			if (const ADBMonster* Monster = Foe.Get())
			{
				Text += FString::Printf(TEXT(" foe %.0f/%.0f at %.0f cm"), Monster->Rules.Health, Monster->Rules.MaxHealth, FVector::Dist2D(Monster->GetActorLocation(), Game()->Hero->GetActorLocation()));
			}
			return Text;
		}

		void CheckTrees() const
		{
			const ADBWorld* Land=Game()->World;
			if(!Land->bFrontier || !Land->Stops.IsValidIndex(26))
			{
				Say(TEXT("FAIL: no Hollowpine terrain"));
				return;
			}
			// Exercise the actual hero swept movement without teleporting the pawn
			// or allowing encounters to change the route between probes.
			constexpr float Body=35.f;
			const auto& Site=Land->Stops[26];
			const FVector Axis=FRotator(0.,Site.Yaw,0.).Vector();
			const FVector Across(-Axis.Y,Axis.X,0.);
			int Tested=0;
			for(const auto& Cell:Land->TreeGrid()) for(const auto& Tree:Cell.Value)
			{
				if(Tree.Radius<48.f || Tree.CoverHeight<240.f) continue;
				FVector C(Tree.Centre,0.);
				const double D=(C-Site.Position)|Axis,W=(C-Site.Position)|Across;
				if(D<900. || D>7800. || FMath::Abs(W)>2750.) continue;
				C.Z=Land->Elevation(C.X,C.Y);
				const double Gap=Tree.Radius+Body;
				const FVector In=W>0.?Across:-Across;
				const FVector Side=Axis*(Tested%2?1.:-1.);
				auto Ground=[&](FVector P){ P.Z=Land->Elevation(P.X,P.Y); return P; };
				const FVector Start=Ground(C-In*(Gap+60.));
				const FVector End=Ground(C+In*(Gap+60.));
				const FVector Bypass=Ground(C+Side*(Gap+20.)-In*70.);
				// Exclude steep slopes and crowded trunks before testing movement,
				// so a different obstacle cannot mask a tunnelling regression.
				if(FMath::Abs(End.Z-Start.Z)>36. || FMath::Abs(Start.Z-C.Z)>24.) continue;
				bool Isolated=true;
				for(int X=-1;X<=1;++X) for(int Y=-1;Y<=1;++Y)
				{
					const auto* Group=Land->TreeGrid().Find(Cell.Key+FIntPoint(X,Y));
					if(!Group) continue;
					for(const auto& Other:*Group)
						if(&Other!=&Tree && (Other.Centre-Tree.Centre).SizeSquared()<
							FMath::Square(Gap+65.+Body+Other.Radius)) Isolated=false;
				}
				if(!Isolated) continue;
				const FVector LongStop=Land->MoveOnGround(Start,End,Body);
				FVector P=Start;
				for(int I=0;I<12;++I) P=Land->MoveOnGround(P,P+In*10.,Body);
				const double LongGap=(C-LongStop)|In,WalkGap=(C-P)|In;
				const FVector Back=Land->MoveOnGround(P,P-In*36.,Body);
				const double Retreat=(P-Back)|In;
				const FVector Escape=Land->MoveOnGround(C,C,Body);
				const double EscapeGap=FVector::Dist2D(Escape,C);
				P=Bypass;
				for(int I=0;I<14;++I) P=Land->MoveOnGround(P,P+In*10.,Body);
				const double Passed=(P-Bypass)|In;
				Say(FString::Printf(TEXT("tree probe %.2f %.2f gap %.2f sweep %.2f walk %.2f exit %.2f retreat %.2f beside %.2f"),
					C.X,C.Y,Gap,LongGap,WalkGap,EscapeGap,Retreat,Passed));
				if(LongGap<Gap-.5 || WalkGap<Gap-.5 || WalkGap>Gap+10.5 || EscapeGap<Gap-.5 || Retreat<35. || Passed<139.)
					Say(TEXT("FAIL: trunk collision or escape"));
				if(++Tested==6) return;
			}
			if(Tested<3) Say(TEXT("FAIL: insufficient isolated Hollowpine trunks"));
		}

		void Do(const FString& Line)
		{
			TArray<FString> A;
			Line.ParseIntoArrayWS(A);
			if (A.Num() < 2) return;
			const FString& Step = A[1];
			auto Value = [&A](int32 I) { return A.IsValidIndex(I) ? FCString::Atof(*A[I]) : 0.f; };
			ADBHero* Hero = Game()->Hero;
			Say(TEXT("> ") + Line);

			if (Step == TEXT("tp")) // X, distance from the path's centre, yaw
			{
				Hero->SetActorLocationAndRotation(DBPath::OnGround(Value(2), Value(3)), FRotator(0.f, Value(4), 0.f));
				Hero->CameraYaw = Value(4);
			}
			else if (Step == TEXT("key") || Step == TEXT("release")) Key(FKey(FName(*A[2])),Step==TEXT("key") ? IE_Pressed : IE_Released);
			else if (Step == TEXT("travel")) Game()->Travel(FMath::RoundToInt(Value(2)));
			else if (Step == TEXT("checktrees")) CheckTrees();
			else if (Step==TEXT("orbit"))
			{
				auto* Controller=CastChecked<ADBPlayerController>(Player());
				Controller->bTestOrbit=true;
				Controller->TestMouse=FVector2D(-1,-1);
			}
			else if (Step==TEXT("delta"))
			{
				UGameViewportClient* View=World->GetGameViewport();
				auto Axis=[&](FKey Which,float Amount)
				{
					FInputKeyEventArgs Args(View->Viewport,IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(),
						Which,Amount,FApp::GetDeltaTime(),1,FPlatformTime::Cycles64());
					View->InputAxis(Args);
				};
				Axis(EKeys::MouseX,Value(2));
				Axis(EKeys::MouseY,Value(3));
			}
			else if (Step==TEXT("pointer"))
			{
				auto* Controller=CastChecked<ADBPlayerController>(Player());
				int32 W,H;
				Controller->GetViewportSize(W,H);
				if(bool(Controller->bShowMouseCursor)!=(Value(2)>0)) Say(TEXT("FAIL: pointer mode"));
				else if(!Controller->bShowMouseCursor && !Controller->Cursor().Equals(FVector2D(W*.5,H*.5),1.))
					Say(TEXT("FAIL: off-centre reticle"));
				else Say(Controller->bShowMouseCursor ? TEXT("free pointer") : TEXT("centred reticle"));
			}
			else if (Step==TEXT("centrefoe"))
			{
				Foe=Nearest();
				if(!Foe.IsValid()) { Say(TEXT("FAIL: no foe to centre")); return; }
				FVector Eye;
				FRotator View;
				Player()->GetPlayerViewPoint(Eye,View);
				const FRotator Difference=((Foe->Chest()-Eye).Rotation()-View).GetNormalized();
				// Adjust the view only, never the cursor or the chosen target.
				Hero->TurnCamera(Difference.Yaw,Difference.Pitch);
			}
			else if (Step==TEXT("requiretarget"))
			{
				if(!Hero->GetTarget()) Say(TEXT("FAIL: reticle selection"));
				else Say(TEXT("reticle selected ")+Hero->GetTarget()->Title());
			}
			else if (Step==TEXT("halltest"))
			{
				const ADBWorld* Land=Game()->World.Get();
				FVector P(228821.63155,69314.37240,5209.57349);
				if(!Land->RecoverGuildHall(P) || Land->RecoverGuildHall(P))
					Say(TEXT("FAIL: embedded guild hall recovery"));
				const FVector Safe=P;
				// Approach perpendicular to the rotated wing. A world-X walk
				// slides along the wall and cannot measure clearance.
				const FVector Normal=FRotator(0,-45,0).Vector();
				P=FVector(228821.63155,69314.37240,5209.57349)-Normal*600.;
				P.Z=Land->Elevation(P.X,P.Y);
				const FVector Start=P;
				if(Land->RecoverGuildHall(P)) Say(TEXT("FAIL: courtyard blocked"));
				for(int I=0;I<80;++I) P=Land->MoveOnGround(P,P+Normal*10.,35.f);
				const double Advance=(P-Start)|Normal;
				if(Advance<450. || Advance>565. || Land->RecoverGuildHall(P))
					Say(TEXT("FAIL: guild wall crossing"));
				const FVector Retreat=Land->MoveOnGround(P,P-Normal*40.,35.f);
				if(((P-Retreat)|Normal)<35.) Say(TEXT("FAIL: guild wall retreat"));
				Say(FString::Printf(TEXT("guild recovery %s approach %s"),*Safe.ToString(),*P.ToString()));
			}
			else if (Step==TEXT("pitchtest"))
			{
				FVector Eye;
				FRotator View;
				Player()->GetPlayerViewPoint(Eye,View);
				Say(FString::Printf(TEXT("orbit pitch %.1f"),View.Pitch));
				if(FMath::Abs(View.Pitch-Value(2))>1.) Say(TEXT("FAIL: orbit pitch"));
			}
			else if (Step==TEXT("door"))
			{
				const ADBWorld* Land=Game()->World.Get();
				const int Slot=FMath::RoundToInt(Value(2));
				if(!Land->Stops.IsValidIndex(Slot)) { Say(TEXT("FAIL: no site")); return; }
				const auto& Site=Land->Stops[Slot];
				FVector P=Site.Position+FVector(Value(3),Value(4),0);
				P.Z=Land->Elevation(P.X,P.Y);
				const FVector Start=P,Axis=FRotator(0,Value(5),0).Vector();
				for(int Leg:{1,-1})
				{
					for(int N=0;N<70;++N)
						P=Land->MoveOnGround(P,P+Axis*(Leg*10.),35.f);
					const double Travel=(P-Start)|Axis;
					Say(FString::Printf(TEXT("door %s leg %d depth %.1f height %.1f"),*Site.Label,Leg,Travel,P.Z-Start.Z));
					if((Leg==1 && Travel<650.) || (Leg==-1 && FMath::Abs(Travel)>50.)) Say(TEXT("FAIL: door blocked"));
				}
				// Approach both jambs off-centre, lean into the masonry while
				// sliding back to the door, walk through and reverse out.
				for(double Side:{-1.,1.})
				{
					const FVector Lateral=FVector::CrossProduct(FVector::UpVector,Axis)*Side;
					P=Start+Lateral*185.;
					P.Z=Land->Elevation(P.X,P.Y);
					auto Walk=[&](FVector Delta,int Count)
					{
						for(int N=0;N<Count;++N)
							P=Land->MoveOnGround(P,P+Delta,35.f);
					};
					Walk(Axis*10.,31);
					const double Wall=(P-Start)|Axis;
					Walk(Axis*6.-Lateral*8.,23);
					const double Drift=(P-Start)|Lateral;
					Walk(Axis*10.,35);
					const double Inside=(P-Start)|Axis;
					Walk(Axis*-10.,65);
					const double Outside=(P-Start)|Axis;
					Say(FString::Printf(TEXT("jamb %s %.0f wall %.1f offset %.1f in %.1f out %.1f"),
						*Site.Label,Side,Wall,Drift,Inside,Outside));
					if(Wall>225. || FMath::Abs(Drift)>22. || Inside<515. || Outside>50.)
						Say(TEXT("FAIL: blocked jamb ")+Site.Label);
				}
			}
			else if (Step==TEXT("portrait") && A.Num()>=6)
			{
				// Inspect the idle rig without moving the hero or starting combat.
				const auto* Enemy=Nearest();
				const bool Vanguard=A.Num()>=7 && (A[6]==TEXT("warden") || A[6]==TEXT("axeman"));
				if(A.Num()>=7 && (Vanguard || A[6]==TEXT("spider") || A[6]==TEXT("antler") ||
					A[6]==TEXT("skull") || A[6]==TEXT("spine")))
				{
					const int Site=A[6]==TEXT("axeman") ? 27 : 26;
					const int Rank=A[6]==TEXT("antler") ? 2 : A[6]==TEXT("spider") ? 0 : 1;
					const auto Kind=Vanguard ? dblade::Species::Knight : Rank==2 ? dblade::Species::Wendigo : Rank==0 ? dblade::Species::Bark :
						A[6]==TEXT("spine") ? dblade::Species::Spineback : dblade::Species::Wolf;
					Enemy=nullptr;
					for(const ADBMonster* Hunter:Game()->Monsters)
						if(Hunter->HordeSite==Site && Hunter->Rank==Rank && Hunter->Rules.Kind==Kind && Hunter->Alive())
						{
							Enemy=Hunter;
							break;
						}
				}
				if(!Enemy){Say(TEXT("FAIL: no portrait target"));return;}
				Subject.Reset();
				if(!WildlifeCamera.IsValid()) WildlifeCamera=World->SpawnActor<ACameraActor>();
				if(!WildlifeCamera.IsValid()){Say(TEXT("FAIL: portrait camera"));return;}
				const FVector Base=Enemy->GetActorLocation();
				const FVector Eye=Base+FRotator(0,Enemy->GetActorRotation().Yaw+Value(2),0).Vector()*Value(3)+FVector(0,0,Value(4));
				const FVector Focus=Base+FVector(0,0,Value(5));
				WildlifeCamera->GetCameraComponent()->SetFieldOfView(51.f);
				WildlifeCamera->SetActorLocationAndRotation(Eye,(Focus-Eye).Rotation());
				Player()->SetViewTarget(WildlifeCamera.Get());
			}
			else if (Step==TEXT("animal") && A.Num()>=7)
			{
				// animal <breed> <range> <camera height> <relative yaw> <focus height>
				Subject.Reset();
				double Best=DBL_MAX;
				TInlineComponentArray<UProceduralMeshComponent*> Bodies(Game()->World.Get());
				for(auto* Body:Bodies)
				{
					if(!Body->IsVisible() || !Body->ComponentHasTag(FName(*A[2]))) continue;
					const double D=FVector::DistSquared2D(Body->GetComponentLocation(),Hero->GetActorLocation());
					if(D<Best) { Best=D; Subject=Body; }
				}
				if(!Subject.IsValid()){Say(TEXT("FAIL: no visible ")+A[2]);return;}
				if(!WildlifeCamera.IsValid()) WildlifeCamera=World->SpawnActor<ACameraActor>();
				if(!WildlifeCamera.IsValid()){Say(TEXT("FAIL: wildlife camera"));return;}
				WildlifeCamera->GetCameraComponent()->SetFieldOfView(51.f);
				CameraOffset=FRotator(0,Subject->GetComponentRotation().Yaw+Value(5),0).Vector()*Value(3);
				CameraOffset.Z=Value(4);
				FocusHeight=Value(6);
				FollowAnimal();
				Player()->SetViewTarget(WildlifeCamera.Get());
				Say(TEXT("wildlife in view ")+A[2]);
			}
			else if (Step==TEXT("camera") && A.Num()>=8)
			{
				// camera <eye x y z> <target x y z> [field of view]: a fixed view, such as a reference picture's. playercam ends it.
				Subject.Reset();
				if(!WildlifeCamera.IsValid()) WildlifeCamera=World->SpawnActor<ACameraActor>();
				if(!WildlifeCamera.IsValid()){Say(TEXT("FAIL: fixed camera"));return;}
				const FVector Eye(Value(2),Value(3),Value(4)),Focus(Value(5),Value(6),Value(7));
				WildlifeCamera->GetCameraComponent()->SetFieldOfView(A.IsValidIndex(8) ? Value(8) : 72.f);
				WildlifeCamera->SetActorLocationAndRotation(Eye,(Focus-Eye).Rotation());
				Player()->SetViewTarget(WildlifeCamera.Get());
			}
			else if (Step==TEXT("playercam"))
			{
				Player()->SetViewTarget(Hero);
				Subject.Reset();
				if(WildlifeCamera.IsValid()) WildlifeCamera->Destroy();
				WildlifeCamera.Reset();
			}
			else if (Step==TEXT("checkcover"))
			{
				// Two chest-height rays 143 cm long, across the plaster and
				// the open entrance of the same Greenvale granary.
				auto Blocked=[&](double Y)
				{
					return Game()->AttackBlocked(FVector(309613,Y,5394),FVector(309470,Y,5418));
				};
				const bool Wall=Blocked(-185588),Door=Blocked(-185788);
				Say(FString::Printf(TEXT("attack cover wall %d doorway %d"),int(Wall),int(Door)));
				if (!Wall || Door) Say(TEXT("FAIL: incorrect granary cover"));
				const FVector Start(241330,259990,Game()->World->Elevation(241560,259990)+120.f);
				const float Oak=Game()->AttackReach(Start,FVector::ForwardVector,460.f);
				auto GateRay=[&](double Y,double Z) {
					return Game()->AttackReach(FVector(131207,Y,Z),FVector::ForwardVector,170.f);
				};
				const float Post=GateRay(-3339.4,8807.5), Gate=GateRay(-3953,8807.5), Above=GateRay(-3302.7,9007.5);
				if(GateRay(-3339.4,9007.5)>=170.f) Say(TEXT("FAIL: gallery support missing"));
				auto CameraBlock=[&](double Y,double H) {
					return World->LineTraceTestByChannel(FVector(131087,Y,H),FVector(131487,Y,H),ECC_Camera);
				};
				if(!CameraBlock(-3953,9150.) || CameraBlock(-3953,8850.) || !CameraBlock(-3339.4,8850.))
					Say(TEXT("FAIL: East Lantern camera clearance"));
				Say(FString::Printf(TEXT("cover oak %.1f stake %.1f gate %.1f above %.1f"),Oak,Post,Gate,Above));
				if(Oak>=460.f || FMath::Abs(Post-60.4f)>2.f || Gate<170.f || Above<170.f) Say(TEXT("FAIL: incorrect natural or stockade cover"));
			}
			else if (Step==TEXT("checkcamera"))
			{
				FVector Camera;
				FRotator View;
				Player()->GetPlayerViewPoint(Camera,View);
				const FVector Origin=Hero->GetActorLocation()+FVector(0,0,140);
				const bool Blocked=World->LineTraceTestByChannel(Origin,Camera,ECC_Camera,
					FCollisionQueryParams(NAME_None,true,Hero));
				Say(FString::Printf(TEXT("camera wall test %.1f cm blocked %d"),
					FVector::Dist(Origin,Camera),int(Blocked)));
				if(Blocked) Say(TEXT("FAIL: camera crossed wall"));
				const double Distance=FVector::Dist(Origin,Camera);
				const bool Hidden=Player()->HiddenActors.Contains(Hero);
				if((Distance<65. && !Hidden) || (Distance>85. && Hidden))
					Say(TEXT("FAIL: incorrect close camera visibility"));
			}
			else if (Step==TEXT("viewpoint"))
			{
				const bool OnTrail=A.IsValidIndex(4) && A[4]==TEXT("ground");
				const float Z=OnTrail ? Game()->World->Elevation(Value(2),Value(3)) : Value(4);
				Hero->SetActorLocation(FVector(Value(2),Value(3),Z));
				if(OnTrail) Say(FString::Printf(TEXT("trail height %.1f"),Z));
				Hero->CameraYaw=Value(5);
				Hero->ViewDistance=Value(6);
			}
			else if (Step==TEXT("room"))
			{
				// room inn: stand on the doorstep of the nearest inn, facing its door.
				FVector Spot;
				double Yaw=0.,Depth=0.;
				if(!Game()->World->FindRoom(A.IsValidIndex(2) ? A[2] : FString(TEXT("any")),Hero->GetActorLocation(),Spot,Yaw,Depth)) { Say(TEXT("FAIL: no such room")); return; }
				// room inn 220 400 180: four metres further in, looking back at the door.
				if(A.IsValidIndex(4)) Spot+=FRotator(0,Yaw,0).Vector()*Value(4);
				Hero->SetActorLocation(Spot);
				Hero->CameraYaw=float(Yaw)+(A.IsValidIndex(5) ? Value(5) : 0.f);
				Hero->ViewDistance=A.IsValidIndex(3) ? Value(3) : 260.f;
				Say(FString::Printf(TEXT("room %s at %s, way in %.0f"),A.IsValidIndex(2) ? *A[2] : TEXT("any"),*Spot.ToCompactString(),Yaw));
			}
			else if (Step==TEXT("roomwalk"))
			{
				// Straight in from the doorstep and out again by the game's own movement. Wait a few seconds after room first.
				const ADBWorld* Land=Game()->World.Get();
				FVector Spot;
				double Yaw=0.,Depth=0.;
				if(!Land->FindRoom(TEXT("any"),Hero->GetActorLocation(),Spot,Yaw,Depth)) { Say(TEXT("FAIL: no room here")); return; }
				const FVector Axis=FRotator(0,Yaw,0).Vector();
				FVector P=Spot;
				for(int N=0;N<34;++N) P=Land->MoveOnGround(P,P+Axis*10.,35.f);
				const double In=(P-Spot)|Axis;
				for(int N=0;N<34;++N) P=Land->MoveOnGround(P,P-Axis*10.,35.f);
				const double Out=(P-Spot)|Axis;
				Say(FString::Printf(TEXT("roomwalk in %.0f out %.0f"),In,Out));
				if(In<325. || FMath::Abs(Out)>25.) Say(TEXT("FAIL: the doorway is blocked"));
			}
			else if (Step==TEXT("pacecart"))
			{
				FVector Centre, Facing;
				if(!Game()->World->CaravanPosition(Centre,Facing)) {Say(TEXT("FAIL: lost cart"));return;}
				// Aim along the trail. The test uses ordinary key down/up events
				// for each advance, never moving either actor on this command.
				Hero->CameraYaw=Facing.Rotation().Yaw;
				const auto& Bag=Hero->Record;
				Say(FString::Printf(TEXT("pace route=%d cm=%d gold=%d gap=%.1f"),Bag.ParcelOrigin,
					Bag.EscortCentimetres,Bag.Gold,FVector::Dist2D(Centre,Hero->GetActorLocation())));
			}
			else if (Step==TEXT("caravan"))
			{
				auto* Land=Game()->World.Get();
				FVector Centre, Facing;
				if(!Land->CaravanPosition(Centre,Facing)){Say(TEXT("FAIL: no nearby caravan"));return;}
				const FVector Right(-Facing.Y,Facing.X,0.);
				if (A.IsValidIndex(2))
				{
					const bool Greet=A[2]==TEXT("hail");
					// The company can reach a different building by the time
					// shaders finish. Select a walkable shoulder for this view.
					double Best=-DBL_MAX;
					FVector Position=Centre;
					for(double Side : {-1.,1.}) for(double Ahead : {1.,.6,-.7,1.6})
					{
						FVector P=Centre+Facing*(Greet ? 90. : Ahead*450.)+Right*Side*(Greet ? 237. : 375.);
						P.Z=Land->Elevation(P.X,P.Y);
						const FVector Look=(Centre-P).GetSafeNormal2D();
						const double Room=Land->ClearDistance(P,-Look,Greet ? 340.f : 435.f);
						const FVector Start=P+FVector(0.,0.,113.);
						const FVector End=Centre+FVector(0.,0.,113.);
						// Test static obstructions only. The target cart itself
						// deliberately blocks the camera at this height.
						if (Land->TrunkFraction(Start,End)<.999 ||
							World->LineTraceTestByChannel(Start,End,ECC_Visibility,FCollisionQueryParams(NAME_None,true))) continue;
						const auto AtFeet=Land->MoveOnGround(Centre,P,35.);
						if(FVector::DistSquared2D(P,AtFeet)>FMath::Square(8.)) continue;
						const double Score=Room-FMath::Abs(Ahead-1.)*18.-(Side>0.?10.:0.);
						if(Score>Best) {Best=Score;Position=P;}
					}
					if(Best==-DBL_MAX){Say(TEXT("FAIL: no walkable caravan viewpoint"));return;}
					Hero->SetActorLocation(Position);
					Hero->CameraYaw=(Centre-Position).Rotation().Yaw;
					Hero->ViewDistance=Greet ? 340.f : 435.f;
				}
				Say(FString::Printf(TEXT("caravan at %.1f %.1f %.1f route %d carrying %d gold %d"),
					Centre.X,Centre.Y,Centre.Z,Land->NearbyCaravan(Hero->GetActorLocation()),
					Hero->Record.ParcelOrigin,Hero->Record.Gold));
			}
			else if (Step==TEXT("recipient") || (Step==TEXT("speaker") && A.IsValidIndex(2)))
			{
				auto* Land=Game()->World.Get();
				const int I=Step==TEXT("recipient") ? Game()->DeliveryContact() :
					Land->LocalNames.IndexOfByPredicate([&](const FString& Name){return Name.StartsWith(A[2]+TEXT(" /"));});
				if (!Land->LocalPositions.IsValidIndex(I)){Say(TEXT("FAIL: no interaction contact"));return;}
				const FVector Goal=Land->LocalPositions[I];
				if(FVector::DistSquared2D(Hero->GetActorLocation(),Goal)>FMath::Square(10000.))
				{Say(TEXT("FAIL: contact outside village"));return;}
				for(int J=0;J<16;++J)
				{
					const FVector Offset=FRotator(0.,J*22.5,0.).Vector()*171.;
					FVector P=Goal-Offset;
					P.Z=Land->Elevation(P.X,P.Y);
					if(Land->NearbyLocal(P)!=I || Land->NearbyVendor(P)!=INDEX_NONE) continue;
					if(FVector::DistSquared2D(Land->MoveOnGround(Goal,P,35.),P)>64.) continue;
					Hero->SetActorLocation(P);
					Hero->CameraYaw=Offset.Rotation().Yaw;
					Say(FString(Step==TEXT("recipient") ? TEXT("delivery contact ") : TEXT("talking distance "))+Land->LocalNames[I]);
					return;
				}
				Say(TEXT("FAIL: no clear interaction point for ")+Land->LocalNames[I]);
			}
			else if (Step==TEXT("resident"))
			{
				ADBWorld* Land=Game()->World.Get();
				const int I=FMath::RoundToInt(Value(2));
				if(!Land->LocalPositions.IsValidIndex(I)){Say(TEXT("FAIL: missing resident"));return;}
				FVector P=Land->LocalPositions[I]-FVector(216,72,0);
				P.Z=Land->Elevation(P.X,P.Y);
				Hero->SetActorLocation(P);
				Hero->CameraYaw=10;
				Hero->ViewDistance=236;
				Say(FString::Printf(TEXT("residents %d, visiting %s"),Land->LocalPositions.Num(),*Land->LocalNames[I]));
			}
			else if(Step==TEXT("residentpose") && A.IsValidIndex(2))
			{
				const FString Role=A[2];
				if(!FParse::Param(FCommandLine::Get(),*(Role+TEXT("Preview")))) return;
				const FName Tag(*(Role+TEXT("MasterPreview")));
				const auto Found=Game()->World->GetComponentsByTag(USkeletalMeshComponent::StaticClass(),Tag);
				if(Found.Num()!=1){Say(TEXT("FAIL: expected one resident with tag ")+Tag.ToString());return;}
				const auto* Body=CastChecked<USkeletalMeshComponent>(Found[0]);
				// Sample in mesh space so turning to greet Kaelen cannot pass
				// this check on a resident whose skeleton is actually frozen.
				const FName Hand(TEXT("hand_r")), Head(TEXT("head"));
				if(Body->GetBoneIndex(Hand)==INDEX_NONE || Body->GetBoneIndex(Head)==INDEX_NONE)
				{Say(TEXT("FAIL: missing resident pose bones ")+Role);return;}
				const FVector Wrist=Body->GetSocketTransform(Hand,RTS_Component).GetLocation();
				const FVector Crown=Body->GetSocketTransform(Head,RTS_Component).GetLocation();
				const double Bearing=(Hero->GetActorLocation()-Body->GetComponentLocation()).Rotation().Yaw;
				const double Error=FMath::Abs(FMath::FindDeltaAngleDegrees(Body->GetComponentRotation().Yaw+90.,Bearing));
				Say(FString::Printf(TEXT("resident pose %s facing %.2f joints %.3f %.3f %.3f %.3f %.3f %.3f"),
					*Role,Error,Wrist.X,Wrist.Y,Wrist.Z,Crown.X,Crown.Y,Crown.Z));
			}
			else if(Step==TEXT("pack"))
			{
				int Live=0,Active=0;
				for(const ADBMonster* M:Game()->Monsters)
					if(M->HordeSite==FMath::RoundToInt(Value(2)) && M->Alive())
					{
						++Live;
						if(M->Rules.InFight()) ++Active;
					}
				Say(FString::Printf(TEXT("pack %d alive %d engaged %d"),FMath::RoundToInt(Value(2)),Live,Active));
			}
			else if (Step == TEXT("approach"))
			{
				const auto& Stops=Game()->World->Stops;
				const int Index=FMath::RoundToInt(Value(2));
				if (!Stops.IsValidIndex(Index)) return;
				const auto& Site=Stops[Index];
				const FRotator Facing(0,Site.Yaw,0);
				FVector P=Site.Position+Facing.RotateVector(Index==17?FVector(-3800,0,0):FVector(1510,-110,0));
				P.Z=Game()->World->Elevation(P.X,P.Y);
				Hero->SetActorLocation(P);
				Hero->CameraYaw=Site.Yaw+(Index==17?0:7);
				Hero->ViewDistance=Index==17?420:214;
				if (const ADBMonster* Nearby=Nearest())
					Say(TEXT("approached ")+Nearby->Title());
			}
			else if (Step == TEXT("supplycase"))
			{
				// Only seed the bag in a fresh disposable test profile.
				if(!Game()->World->bFrontier || !FParse::Param(FCommandLine::Get(),TEXT("FrontierTest")) ||
					!FParse::Param(FCommandLine::Get(),TEXT("FreshFrontierTest")) ||
					!FParse::Param(FCommandLine::Get(),TEXT("ControlsTest")) ||
					FParse::Param(FCommandLine::Get(),TEXT("FieldPreview")) || Hero->Rules.State!=HeroState::Ready)
				{
					Say(TEXT("FAIL: supplycase requires a fresh idle controls test"));
					return;
				}
				CastChecked<ADBHud>(Player()->GetHUD())->bWasd=Value(2)!=0.f;
				auto& Bag=Hero->Record;
				Bag.Draughts=Bag.ManaTonics=Bag.StaminaTonics=Bag.Wards=int32(Value(3));
				Bag.WardFrames=int32(Value(4));
				SupplyStartFrame=Hero->Rules.Frame;
			}
			else if (Step == TEXT("supplyresult"))
			{
				const auto& Bag=Hero->Record;
				const auto& Rules=Hero->Rules;
				if(Rules.State!=HeroState::Ready) Say(TEXT("FAIL: supply case interrupted"));
				Say(FString::Printf(TEXT("supply wasd %d ticks %d moving %d hp %.2f/%.2f focus %.2f stamina %.2f items %d %d %d %d ward %d"),
					int(CastChecked<ADBHud>(Player()->GetHUD())->bWasd),Rules.Frame-SupplyStartFrame,
					int(!Hero->Steer.IsNearlyZero()),Rules.Health,Rules.MaxHealth,Rules.Focus,Rules.Stamina,
					Bag.Draughts,Bag.ManaTonics,Bag.StaminaTonics,Bag.Wards,Bag.WardFrames));
			}
			else if (Step==TEXT("craftkit") && FParse::Param(FCommandLine::Get(),TEXT("FrontierTest"))
				&& FParse::Param(FCommandLine::Get(),TEXT("FreshFrontierTest")))
			{
				// Fixed pouch for mouse-driven crafting and charge checks on a disposable save.
				Hero->Record.Scales=6;
				Hero->Record.Silk=3;
				Hero->Record.Gold=10;
			}
			else if (Step==TEXT("checksurvey") && FParse::Param(FCommandLine::Get(),TEXT("FrontierTest")))
			{
				const auto* Saved=DBFiles::Read<UDBWorldSave>(Game()->Slot(TEXT("world")),3);
				if(!Saved) { Say(TEXT("FAIL: missing survey save")); return; }
				const auto& File=Saved->Hero;
				const auto& Bag=Hero->Record;
				if(File.Gold!=Bag.Gold || File.bSurveyPaid!=Bag.bSurveyPaid || File.SurveyKinds!=Bag.SurveyKinds ||
					File.bSurveyOpen!=Bag.bSurveyOpen) Say(TEXT("FAIL: survey record differs from saved state"));
				else Say(FString::Printf(TEXT("survey save active=%d kinds=%d paid=%d gold=%d"),
					int(File.bSurveyOpen),int(File.SurveyKinds),int(File.bSurveyPaid),File.Gold));
			}
			else if (Step==TEXT("checkbounty") && FParse::Param(FCommandLine::Get(),TEXT("FrontierTest")))
			{
				const auto* Saved=DBFiles::Read<UDBWorldSave>(Game()->Slot(TEXT("world")),3);
				if (!Saved) { Say(TEXT("FAIL: missing bounty save")); return; }
				const auto& File=Saved->Hero;
				const auto& Bag=Hero->Record;
				if (File.Gold!=Bag.Gold || File.Kills!=Bag.Kills || File.BountyStop!=Bag.BountyStop ||
					File.BountyStartKills!=Bag.BountyStartKills || File.PaidBounties!=Bag.PaidBounties)
					Say(TEXT("FAIL: bounty record differs from saved state"));
				else Say(FString::Printf(TEXT("saved bounty stop=%d start=%d kills=%d paid=%u gold=%d"),
					File.BountyStop,File.BountyStartKills,File.Kills,File.PaidBounties,File.Gold));
			}
			else if (Step==TEXT("watchrecovery"))
				Say(Game()->CheckWatchRecovery() ? TEXT("verified returning patrol, repeat exit and fresh watch rewards")
					: TEXT("FAIL: watch recovery"));
			else if (Step==TEXT("checktrade") && FParse::Param(FCommandLine::Get(),TEXT("FrontierTest")))
			{
				const auto* Saved=DBFiles::Read<UDBWorldSave>(Game()->Slot(TEXT("world")),3);
				if (!Saved) { Say(TEXT("FAIL: missing trade save")); return; }
				const auto& File=Saved->Hero;
				const auto& Bag=Hero->Record;
				if (File.Gold!=Bag.Gold || File.Draughts!=Bag.Draughts || File.StaminaTonics!=Bag.StaminaTonics ||
					File.ManaTonics!=Bag.ManaTonics || File.Wards!=Bag.Wards || File.VillageGifts!=Bag.VillageGifts ||
					File.Scales!=Bag.Scales || File.Silk!=Bag.Silk ||
					File.ParcelOrigin!=Bag.ParcelOrigin || File.DeliveredRoutes!=Bag.DeliveredRoutes ||
					File.EscortCentimetres!=Bag.EscortCentimetres)
					Say(TEXT("FAIL: trade record differs from saved state"));
				else Say(FString::Printf(TEXT("verified trade save gold=%d parcel=%d materials=%d silk=%d"),
					File.Gold,File.ParcelOrigin,File.Scales,File.Silk));
			}
			else if (Step == TEXT("hud"))
			{
				const auto* Hud=CastChecked<ADBHud>(Player()->GetHUD());
				const auto& B=Hero->Record;
				Say(FString::Printf(TEXT("panel %d magic %d wasd %d items %d %d %d %d"),Hud->ActiveTab(),int(Hud->bMagic),int(Hud->bWasd),B.Draughts,B.ManaTonics,B.StaminaTonics,B.Wards));
			}
			else if (Step == TEXT("around")) // names every model within so many centimetres of the hero
			{
				const FVector Here=Hero->GetActorLocation();
				const double Reach=Value(2);
				TMap<FString,FVector2D> Found; // how many, and the nearest
				for(TObjectIterator<UStaticMeshComponent> It;It;++It)
				{
					if(It->GetWorld()!=Hero->GetWorld() || !It->GetStaticMesh() || !It->IsVisible()) continue;
					const FString Name=It->GetStaticMesh()->GetName()+TEXT(" / ")+GetNameSafe(It->GetMaterial(0));
					auto Count=[&](const FVector& P)
					{
						const double Gap=FVector::Dist2D(P,Here);
						if(Gap>Reach || FMath::Abs(P.Z-Here.Z)>3000.) return;
						FVector2D& Row=Found.FindOrAdd(Name,FVector2D(0.,1.e9));
						Row.X+=1.; Row.Y=FMath::Min(Row.Y,Gap);
					};
					if(const auto* Many=Cast<UInstancedStaticMeshComponent>(*It))
					{
						FTransform Pose;
						for(int32 K=0;K<Many->GetInstanceCount();++K) if(Many->GetInstanceTransform(K,Pose,true)) Count(Pose.GetLocation());
					}
					else Count(It->GetComponentLocation());
				}
				Found.ValueSort([](const FVector2D& A,const FVector2D& B){ return A.Y<B.Y; });
				for(const auto& Row:Found) Say(FString::Printf(TEXT("around %5.0f cm  x%d  %s"),Row.Value.Y,int(Row.Value.X),*Row.Key));
			}
			else if (Step == TEXT("location")) Say(Hero->GetActorLocation().ToString()+FString::Printf(TEXT(" kills %d edge %d"),Hero->Record.Kills,Hero->Record.Weapon));
			else if (Step == TEXT("nightcheck"))
			{
				if(!Game()->bNight) Say(TEXT("FAIL: expected night lighting"));
				else Say(TEXT("verified night lighting"));
			}
			else if (Step == TEXT("hour")) // jump to a time of day, such as 18.75
			{
				Game()->World->SetHour(Value(2));
				Game()->bNight=Game()->World->IsNight();
				Say(FString::Printf(TEXT("clock %.2f night %d"),Game()->World->GetHour(),int(Game()->bNight)));
			}
			else if (Step == TEXT("gust")) Game()->World->RaiseGust(Hero->GetActorLocation());
			else if (Step == TEXT("flash")) Game()->World->HoldFlash(Value(2)); // holds lightning still for a picture
			else if (Step == TEXT("weather")) // cloud from -1 to 1, rain and mist from 0 to 1
			{
				Game()->World->SetWeather(Value(2),Value(3),Value(4));
				Say(FString::Printf(TEXT("weather %.2f %.2f %.2f"),Value(2),Value(3),Value(4)));
			}
			else if (Step == TEXT("run")) // let the clock run fast: hours, over seconds
			{
				const float From=Game()->World->GetHour();
				Say(FString::Printf(TEXT("clock from %.2f"),From));
				ClockRate=Value(3)>0.f ? Value(2)*DBDaylight::SecondsPerHour/Value(3) : 0.f;
				ClockLeft=Value(3);
			}
			else if (Step == TEXT("wade")) // walk towards a yaw from here and report the ground
			{
				const FVector Way=FRotator(0.f,Value(2),0.f).Vector();
				FVector P=Hero->GetActorLocation();
				double Deepest=-1.;
				float Slowest=1.f;
				int32 Steps=0;
				for(;Steps<900;++Steps)
				{
					const float Pace=Game()->World->Footing(P,Way);
					const FVector Landing=Game()->World->MoveOnGround(P,P+Way*7.*Pace,35.f);
					if(Game()->World->TooDeep(P,Landing) || Landing.Equals(P,.01)) break;
					P=Landing;
					Deepest=FMath::Max(Deepest,Game()->World->WaterDepth(P));
					Slowest=FMath::Min(Slowest,Pace);
				}
				Say(FString::Printf(TEXT("waded %d steps deepest %.1f slowest %.2f"),Steps,Deepest,Slowest));
				if(Deepest>126.) Say(TEXT("FAIL: walked below the wading depth"));
				if(Deepest<20. || Slowest>.9f) Say(TEXT("FAIL: the water did not slow the walk"));
			}
			else if (Step == TEXT("walk") || Step == TEXT("stalk") || Step == TEXT("chase")) // walk x y seconds, stalk 0 0 seconds (an animal), chase 0 0 seconds (a monster)
			{
				bChase=Step == TEXT("chase");
				StalkGold=Step == TEXT("stalk") ? Hero->Record.Gold : -1;
				WalkTo=StalkGold>=0 ? FVector2D(Hero->GetActorLocation()) : FVector2D(Value(2),Value(3));
				WalkMark=WalkLast=Hero->GetActorLocation();
				WalkDeadline=Clock+FMath::Max(5.f,Value(4));
				WalkCheck=Clock+2.;
				WalkAsideUntil=0.;
				WalkSnags=0;
				Key(EKeys::Up,IE_Pressed);
			}
			else if (Step == TEXT("look")) Hero->TurnCamera(Value(2), Value(3));
			else if (Step == TEXT("practice") && FParse::Param(FCommandLine::Get(),TEXT("FreshFrontierTest")))
			{
				Hero->Rules.HealingPractice=FMath::Clamp(int(Value(2)),0,12);
				Hero->Rules.WardPractice=FMath::Clamp(int(Value(3)),0,12);
				Hero->Rules.ShieldCooldown=Hero->Rules.ShieldFrames=0;
				Hero->Rules.ShieldPoints=0;
			}
			else if (Step == TEXT("set")) { Hero->Rules.Health = FMath::Min(Value(2), Hero->Rules.MaxHealth); Hero->Rules.Focus = Value(3); Hero->Rules.Stamina = A.IsValidIndex(4)?Value(4):100.f; }
			else if (Step == TEXT("mouse") || Step == TEXT("click")) // design pixels at 1080p
			{
				int32 W = 0, H = 0;
				Player()->GetViewportSize(W, H);
				Point(FVector2D(W * 0.5f + (Value(2) - 960.f) * H / 1080.f, Value(3) * H / 1080.f));
				if (Step == TEXT("click")) Lines.Insert({ TEXT("0.1 down left"), TEXT("0.06 up left") }, Next);
			}
			else if (Step == TEXT("facefoe"))
			{
				// A flanking enemy can finish its leap outside the viewport.
				// Turn the camera first, leaving selection to the mouse event.
				if (const ADBMonster* Nearby=Nearest())
					Hero->CameraYaw=(Nearby->Chest()-Hero->GetActorLocation()).Rotation().Yaw;
			}
			else if (Step == TEXT("clickfoe") || Step == TEXT("aimfoe") || Step == TEXT("finishfoe"))
			{
				const bool FinishClick=Step==TEXT("finishfoe");
				if(!FinishClick) Foe=Nearest();
				else if(!Foe.IsValid() || Hero->GetTarget()!=Foe.Get() || Foe->Rules.State!=MonsterState::Broken)
				{
					Say(TEXT("FAIL: finisher needs the selected broken enemy"));
					return;
				}
				FVector2D At;
				if (!Foe.IsValid() || !Player()->ProjectWorldLocationToScreen(Foe->Chest(), At)) { Say(TEXT("FAIL: no monster on screen")); return; }
				int32 Width=0, Height=0;
				Player()->GetViewportSize(Width,Height);
				Say(FString::Printf(TEXT("projected chest %.1f %.1f in %dx%d"),At.X,At.Y,Width,Height));
				if (At.X<0 || At.X>=Width || At.Y<0 || At.Y>=Height)
				{
					Say(TEXT("FAIL: monster outside viewport"));
					return;
				}
				// When a leaping foe overlaps the bottom action bar, aim at the
				// visible upper body instead. Leave normal HUD hit testing active.
				if (Step != TEXT("aimfoe") && At.Y>Height*.86)
				{
					At.Y=Height*.86;
					Say(FString::Printf(TEXT("upper body click %.1f %.1f"),At.X,At.Y));
				}
				Point(At);
				if (Step != TEXT("aimfoe"))
				{
					// A second click during a break must not restart the fight clock.
					if(FinishClick) BeforeFinisher=Foe->Rules.Health;
					else
					{
						FightFrom=Clock;
						FightEnd=-1.0;
					}
					// Use the same projected frame for aiming and pressing. The camera
					// swings to the next threat as soon as the previous foe falls.
					Key(EKeys::LeftMouseButton, IE_Pressed);
					Lines.Insert({ TEXT("0.06 up left"), TEXT("0.1 target") }, Next);
				}
			}
			else if (Step==TEXT("frameantlers"))
			{
				const ADBMonster* Hunter=Hero->GetTarget();
				if(!Hunter || Hunter->Rules.Kind!=dblade::Species::Wendigo)
				{
					Say(TEXT("FAIL: missing selected antlered horror"));
					return;
				}
				// Fixed standing height from the VI source bounds. This checks
				// camera clearance independently of the current attack pose.
				int32 Width=0,Height=0;
				Player()->GetViewportSize(Width,Height);
				FVector2D Crown,Feet;
				if(!Player()->ProjectWorldLocationToScreen(Hunter->GetActorLocation()+FVector(0,0,353),Crown) ||
					!Player()->ProjectWorldLocationToScreen(Hero->GetActorLocation(),Feet))
				{
					Say(TEXT("FAIL: combat subjects behind camera"));
					return;
				}
				Say(FString::Printf(TEXT("antler framing crown %.1f feet %.1f height %d"),Crown.Y,Feet.Y,Height));
				if(Crown.Y<Height*.13 || Crown.X<0 || Crown.X>=Width || Feet.Y>=Height)
					Say(TEXT("FAIL: antlers under HUD or hero clipped"));
			}
			else if (Step == TEXT("target")) Say(Hero->GetTarget() ? TEXT("engaged ") + Hero->GetTarget()->Title() : TEXT("nothing engaged"));
			else if (Step == TEXT("down") || Step == TEXT("up")) Key(A.IsValidIndex(2) && A[2] == TEXT("right") ? EKeys::RightMouseButton : EKeys::LeftMouseButton, Step == TEXT("down") ? IE_Pressed : IE_Released);
			else if (Step == TEXT("defend")) bDefend = Value(2) > 0.f; // right-click whenever something glints
			else if (Step == TEXT("waitbreak")) BreakDeadline=Clock+Value(2);
			else if (Step == TEXT("waitimpact")) ImpactDeadline=Clock+Value(2);
			else if (Step == TEXT("waitnear")) { WaitRange=Value(2); RangeDeadline=Clock+10.; }
			else if (Step == TEXT("fight")) {
				if (FightFrom < 0.) Say(TEXT("FAIL: fight requires clickfoe"));
				else FightLimit = Clock + Value(2);
			}
			else if (Step == TEXT("fps")) // seconds [minimum net ground distance in metres] [yaw degrees/sec]
			{
				CountFor=Value(2);
				MinMetres=Value(3);
				PanRate=Value(4);
				FrameMs.Reset();
				GameMs=RenderMs=RHIMs=GPUMs=0.;
				GPUSamples=0;
				LongestStep=0.;
				RunStart=PreviousPoint=Hero->GetActorLocation();
				CountFrom=PreviousFrame=FPlatformTime::Seconds();
			}
			else if (Step == TEXT("cvar")) { Player()->ConsoleCommand(A[2]+TEXT(" ")+(A.IsValidIndex(3) ? A[3] : FString())); }
			else if (Step == TEXT("say")) Say(State() + TEXT(" ") + Numbers());
			else if (Step == TEXT("motion30")) // Capture only. Screenshot readback stalls make real-time sampling uneven.
			{
				FApp::SetFixedDeltaTime(1.0 / 30.0);
				FApp::SetUseFixedTimeStep(true);
			}
			else if (Step == TEXT("shot")) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Test") / A[2] + TEXT(".png"), true, false);
			else if (Step == TEXT("lightstudy"))
			{
				// Fixed, offscreen comparisons only. These overrides expire with
				// this process and never change the player's quality settings.
				if (!A.IsValidIndex(2) || !FParse::Param(FCommandLine::Get(),TEXT("FrontierTest")) ||
					!FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")))
				{ Say(TEXT("FAIL: lightstudy needs an isolated field run")); return; }
				const auto& Variant=A[2];
				const bool Split=Variant==TEXT("split");
				const bool NoSharpen=Variant==TEXT("natural");
				const bool Responsive=Variant==TEXT("responsive");
				const bool Fine=Variant==TEXT("fine");
				if (!(Split || NoSharpen || Responsive || Fine || Variant==TEXT("base") || Variant==TEXT("nofilter") ||
					Variant==TEXT("noao") || Variant==TEXT("unshadowed")))
				{ Say(TEXT("FAIL: unknown lighting comparison")); return; }
				Player()->ConsoleCommand(Variant==TEXT("unshadowed") ? TEXT("r.ShadowQuality 0") : TEXT("r.ShadowQuality 3"));
				Player()->ConsoleCommand(Variant==TEXT("noao") ? TEXT("r.AmbientOcclusionLevels 0") : TEXT("r.AmbientOcclusionLevels 1"));
				Player()->ConsoleCommand(Variant==TEXT("nofilter") ? TEXT("r.AntiAliasingMethod 0") : TEXT("r.AntiAliasingMethod 2"));
				Player()->ConsoleCommand(Split ? TEXT("r.Shadow.CSM.MaxCascades 2") : TEXT("r.Shadow.CSM.MaxCascades 1"));
				Player()->ConsoleCommand(NoSharpen ? TEXT("r.Tonemapper.Sharpen 0") :
					(Responsive || Fine ? TEXT("r.Tonemapper.Sharpen 0.28") : TEXT("r.Tonemapper.Sharpen 0.65")));
				Player()->ConsoleCommand(Responsive || Fine ? TEXT("r.TemporalAACurrentFrameWeight 0.085") : TEXT("r.TemporalAACurrentFrameWeight 0.04"));
				Player()->ConsoleCommand(Responsive || Fine ? TEXT("r.TemporalAAFilterSize 0.84") : TEXT("r.TemporalAAFilterSize 1.0"));
				Player()->ConsoleCommand(Fine ? TEXT("r.TemporalAA.HistoryScreenPercentage 125") : TEXT("r.TemporalAA.HistoryScreenPercentage 100"));
			}
			else if (Step == TEXT("gpupass"))
			{
				// Only request a log dump from the dedicated offscreen run.
				if(FParse::Param(FCommandLine::Get(),TEXT("FrontierTest")) &&
					FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")))
				{
					// Indirect foliage draws do not contribute full primitive
					// counts to ProfileGPU. Capture HISM runs alongside it.
					Player()->ConsoleCommand(TEXT("foliage.LogFoliageFrame"));
					Player()->ConsoleCommand(TEXT("ProfileGPU"));
				}
			}
			else if (Step == TEXT("quit")) Player()->ConsoleCommand(TEXT("quit"));
			else Say(TEXT("FAIL: unknown step"));
		}

		// Walks to a point with the ordinary keys, going round what is in the way as a player would.
		FVector2D WalkTo=FVector2D::ZeroVector;
		FVector WalkMark=FVector::ZeroVector, WalkLast=FVector::ZeroVector;
		double WalkDeadline=0., WalkCheck=0., WalkAsideUntil=0.;
		float WalkAside=0.f;
		int32 WalkSnags=0, StalkGold=-1;
		double NextStab=0.;
		bool bStab=false;
		void StopWalk(const FString& Words)
		{
			Key(EKeys::Up,IE_Released);
			if(bStab) { Key(EKeys::One,IE_Released); bStab=false; }
			StalkGold=-1;
			Say(Words+TEXT(" at ")+Game()->Hero->GetActorLocation().ToString());
			WalkDeadline=0.;
			DueAt=Clock;
		}
		bool bChase=false;
		bool Walk()
		{
			ADBHero* Pawn=Game()->Hero;
			const FVector P=Pawn->GetActorLocation();
			if(FVector::Dist2D(P,WalkLast)>3000.)
			{
				StopWalk(TEXT("walk broken off, the hero was set back"));
				return false;
			}
			WalkLast=P;
			if(StalkGold>=0)
			{
				// Runs down the nearest animal and swings at it until it pays.
				if(Pawn->Record.Gold>StalkGold) { StopWalk(FString::Printf(TEXT("hunt paid %d gold"),Pawn->Record.Gold-StalkGold)); return false; }
				if(Clock>WalkDeadline) { StopWalk(TEXT("FAIL: no animal caught")); return false; }
				double Best=DBL_MAX;
				for(const FVector& Prey:Game()->World->Quarry(P,12000.))
					if(const double D=FVector::Dist2D(P,Prey);D<Best) { Best=D; WalkTo=FVector2D(Prey); }
				if(Best<330. && Clock>NextStab) { bStab=!bStab; Key(EKeys::One,bStab ? IE_Pressed : IE_Released); NextStab=Clock+(bStab ? .08 : .35); }
				WalkCheck=FMath::Max(WalkCheck,Best<500. ? Clock+1. : 0.);
			}
			else if(bChase)
			{
				// Walks up to the nearest monster the way a player would, so that a fight can begin.
				const ADBMonster* Prey=Nearest();
				if(!Prey) { StopWalk(TEXT("FAIL: nothing to fight here")); return false; }
				WalkTo=FVector2D(Prey->GetActorLocation());
				const double Gap=FVector2D::Distance(FVector2D(P),WalkTo);
				if(Gap<450.) { StopWalk(TEXT("walk reached ")+Prey->Title()); return false; }
				if(Gap<800.) WalkCheck=Clock+2.;
			}
			else if(FVector2D::Distance(FVector2D(P),WalkTo)<250.) { StopWalk(TEXT("walk arrived")); return false; }
			if(Clock>WalkDeadline) { StopWalk(TEXT("FAIL: walk took too long")); return false; }
			if(Clock>WalkCheck)
			{
				// Less than 3 m in two seconds means something is in the way.
				if(FVector::Dist2D(P,WalkMark)<300.)
				{
					if(++WalkSnags>9) { StopWalk(TEXT("FAIL: stuck")); return false; }
					WalkAside=(WalkSnags%2 ? 1.f : -1.f)*(45.f+WalkSnags*12.f);
					WalkAsideUntil=Clock+1.+WalkSnags*.35;
					WalkCheck=WalkAsideUntil+1.;
				}
				else
				{
					if(WalkSnags>0 && Clock>WalkAsideUntil+3.) { Say(FString::Printf(TEXT("walk got round something after %d tries at "),WalkSnags)+P.ToString()); WalkSnags=0; }
					WalkCheck=Clock+2.;
				}
				WalkMark=P;
			}
			Pawn->CameraYaw=float(FMath::RadiansToDegrees(FMath::Atan2(WalkTo.Y-P.Y,WalkTo.X-P.X)))+(Clock<WalkAsideUntil ? WalkAside : 0.f);
			return true;
		}

		bool bPotionDown=false;
		float ClockRate=0.f, ClockLeft=0.f;
		bool Tick(float)
		{
			if (!Game() || !Game()->Hero || !Player()) return World.IsValid();
			const float Delta = FApp::GetDeltaTime();
			Clock += Delta;
			// Observe every simulation tick, including those consumed by fps.
			if (FightFrom >= 0. && FightEnd < 0. && Foe.IsValid() && !Foe->Alive())
				FightEnd = Clock;
			if(Subject.IsValid()) FollowAnimal();

			const FString Now = State();
			if (Now != LastState) { LastState = Now; Say(Now + TEXT("  ") + Numbers()); }

			bool bGlint = false;
			for (const ADBMonster* Monster : Game()->Monsters) bGlint |= Monster->GlintLeft > 0.f;
			if (bGlint && !bGlinting && bDefend) DefendAt = Clock + 0.2; // about as fast as a person
			bGlinting = bGlint;
			if (DefendAt >= 0.0 && Clock >= DefendAt)
			{
				Say(Game()->RedGlintNear() ? TEXT("right-click on a red ring") : TEXT("right-click on a white cross"));
				Key(EKeys::RightMouseButton, IE_Pressed); DefendAt = -1.0; LetGoAt = Clock + 0.25;
			}
			if (LetGoAt >= 0.0 && Clock >= LetGoAt) { Key(EKeys::RightMouseButton, IE_Released); LetGoAt = -1.0; }

			if (bPotionDown) {Key(EKeys::Q,IE_Released); bPotionDown=false;}
			else if (bDefend && Game()->InFight() && Game()->Hero->Record.Draughts>0 &&
				Game()->Hero->Rules.Health>0 && Game()->Hero->Rules.Health<Game()->Hero->Rules.MaxHealth*.61f)
			{
				Say(TEXT("Q to drink a healing draught"));
				Key(EKeys::Q,IE_Pressed); bPotionDown=true;
			}
			if (ClockLeft > 0.f)
			{
				ClockLeft -= Delta;
				Game()->World->AdvanceClock(Delta*ClockRate);
				Game()->bNight=Game()->World->IsNight();
				if (ClockLeft <= 0.f) Say(FString::Printf(TEXT("clock to %.2f night %d"),Game()->World->GetHour(),int(Game()->bNight)));
			}
			if (CountFor > 0.f)
			{
				// Measure wall time, including hitches beyond the simulation's catch-up cap.
				const double Wall=FPlatformTime::Seconds();
				FrameMs.Add((Wall-PreviousFrame)*1000.);
				// Thread times overlap. Read the latest available counters without
				// flushing the render queue or blocking on a GPU timestamp.
				GameMs+=FPlatformTime::ToMilliseconds(GGameThreadTime);
				RenderMs+=FPlatformTime::ToMilliseconds(GRenderThreadTime);
				RHIMs+=FPlatformTime::ToMilliseconds(GRHIThreadTime);
				if(const uint32 Cycles=RHIGetGPUFrameCycles())
				{
					GPUMs+=FPlatformTime::ToMilliseconds(Cycles);
					++GPUSamples;
				}
				if(PanRate!=0.f) Game()->Hero->TurnCamera(PanRate*Delta,0.f);
				if (FrameMs.Last()>55.)
				{
					const double GC=GetLastGCTime()>=PreviousFrame ? GetLastGCDuration()*1000. : 0.;
					Say(FString::Printf(TEXT("slow frame %.2f ms, GC %.2f ms, sample %d"),FrameMs.Last(),GC,FrameMs.Num()));
				}
				PreviousFrame=Wall;
				const FVector Position=Game()->Hero->GetActorLocation();
				LongestStep=FMath::Max(LongestStep,FVector::Dist2D(PreviousPoint,Position));
				PreviousPoint=Position;
				if (Wall-CountFrom >= CountFor)
				{
					// Count consecutive slow frames before sorting for percentiles.
					int32 OverBudget=0, Streak=0, LongestStreak=0, Hitches=0;
					for(double Ms:FrameMs)
					{
						if(Ms>40.) ++OverBudget;
						if(Ms>50.) ++Hitches;
						Streak=Ms>50. ? Streak+1 : 0;
						LongestStreak=FMath::Max(LongestStreak,Streak);
					}
					Say(FString::Printf(TEXT("pacing %d frames over 40ms, %d over 50ms, longest over 50ms streak %d of %d frames"),
						OverBudget,Hitches,LongestStreak,FrameMs.Num()));
					FrameMs.Sort();
					const int32 Count=FrameMs.Num();
					auto Percentile=[&](double Q){return FrameMs[FMath::CeilToInt(Count*Q)-1];};
					Say(FString::Printf(TEXT("average %.1f frames a second, slowest frame %.0f ms, p95 %.2f ms, p99 %.2f ms (%d frames)"),
						Count/(Wall-CountFrom),FrameMs.Last(),Percentile(.95),Percentile(.99),Count));
					Say(FString::Printf(TEXT("stage averages ms game %.2f render %.2f RHI %.2f GPU %.2f (%d GPU samples)"),
						GameMs/Count,RenderMs/Count,RHIMs/Count,GPUSamples ? GPUMs/GPUSamples : 0.,GPUSamples));
					if(MinMetres>0.f)
					{
						const double Metres=FVector::Dist2D(RunStart,Position)*.01;
						// At 720 cm/s and six simulation ticks per frame, a multi-metre
						// jump would mean a teleport or restore, not a continuous run.
						const bool Passed=Metres>=MinMetres && LongestStep<200.;
						Say(FString::Printf(TEXT("%s %.2f m, required %.1f m, longest step %.1f cm"),
							Passed ? TEXT("run passed") : TEXT("FAIL: running distance"),Metres,MinMetres,LongestStep));
					}
					CountFor = 0.f;
				}
				DueAt = Clock;
				return true;
			}
			if(BreakDeadline>0.)
			{
				const auto* Pawn=Game()->Hero.Get();
				const auto& Rules=Pawn->Rules;
				// Wait for a natural opening within the twelve-tick input buffer.
				// Leave margin for the viewport input and the combat tick.
				const bool CanQueue=Rules.State==HeroState::Ready || Rules.State==HeroState::Warding ||
					(Rules.State==HeroState::Attacking && Rules.Frame+6>=GetMove(Rules.Current).ChainFrame());
				const bool Selected=Foe.IsValid() && Pawn->GetTarget()==Foe.Get();
				const bool Open=Selected && Foe->Rules.State==MonsterState::Broken && CanQueue &&
					Rules.CanPay(Action::Finisher) && FVector::Dist2D(Pawn->GetActorLocation(),Foe->GetActorLocation())<320.f;
				if(!Open && Selected && Rules.State!=HeroState::Dead && Clock<BreakDeadline) return true;
				if(!Open) Say(TEXT("FAIL: no reachable break before timeout"));
				else Say(TEXT("finisher opportunity ")+State()+TEXT(" ")+Numbers());
				BreakDeadline=0.;
				DueAt=Clock;
			}
			if(ImpactDeadline>0.)
			{
				const auto* Pawn=Game()->Hero.Get();
				const auto& Rules=Pawn->Rules;
				const auto& Finish=GetMove(Move::Finisher);
				const bool Hit=Foe.IsValid() && Rules.Current==Move::Finisher &&
					Rules.Frame>=Finish.Startup && Rules.Frame<Finish.Startup+Finish.Active &&
					Pawn->Freeze>0 && Foe->Rules.Health<BeforeFinisher;
				if(!Hit && Clock<ImpactDeadline) return true;
				if(!Hit) Say(TEXT("FAIL: no finisher contact on selected enemy"));
				else Say(FString::Printf(TEXT("finisher impact tick %d freeze %d damage %.1f"),Rules.Frame,Pawn->Freeze,BeforeFinisher-Foe->Rules.Health));
				ImpactDeadline=0.;
				DueAt=Clock;
			}
			if(WaitRange>0.)
			{
				const double Range=Foe.IsValid() ? FVector::Dist2D(Game()->Hero->GetActorLocation(),Foe->GetActorLocation()) : -1.;
				if (Range>WaitRange && Clock<RangeDeadline) return true;
				if (Range<0. || Range>WaitRange) Say(TEXT("FAIL: approach timed out"));
				Say(FString::Printf(TEXT("approach %.1f cm, %s"),Range,*Numbers()));
				WaitRange=0.;
				DueAt=Clock;
			}
			if(WalkDeadline>0. && Walk()) { DueAt=Clock; return true; }
			if (FightLimit > 0.0)
			{
				const bool bWon = FightEnd >= 0., bLost = Game()->Hero->Rules.State == HeroState::Dead;
				if (!bWon && !Foe.IsValid())
				{
					Say(TEXT("FAIL: target vanished before confirmed defeat"));
					FightLimit = 0.;
					FightFrom = -1.;
					return true;
				}
				if (!bWon && !bLost && Clock < FightLimit) { DueAt = Clock; return true; }
				Say(FString::Printf(TEXT("fight %s after %.1f seconds, %s"), bWon ? TEXT("WON") : bLost ? TEXT("LOST") : TEXT("TIMED OUT"), (bWon ? FightEnd : Clock) - FightFrom, *Numbers()));
				FightLimit = 0.0;
				FightFrom = -1.;
				DueAt = Clock;
			}
			while (Next < Lines.Num() && Clock >= DueAt + FCString::Atof(*Lines[Next]))
			{
				DueAt = Clock;
				const FString Line = Lines[Next++];
				Do(Line);
				if (CountFor > 0.f || FightLimit > 0.0 || WaitRange>0. || BreakDeadline>0. || ImpactDeadline>0. || WalkDeadline>0.) break;
			}
			if (Next >= Lines.Num() && FightLimit <= 0.0 && CountFor <= 0.f && WaitRange<=0. && BreakDeadline<=0. && ImpactDeadline<=0. && WalkDeadline<=0.) { Say(TEXT("finished")); return false; }
			return true;
		}
	};

	FAutoConsoleCommandWithWorldAndArgs ScriptCommand(TEXT("DBScript"), TEXT("Plays a list of test steps from a file"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			TSharedRef<FScript> Script = MakeShared<FScript>();
			Script->World = World;
			if (Args.IsEmpty() || !FFileHelper::LoadFileToStringArray(Script->Lines, *(FPaths::ProjectSavedDir() / TEXT("Test") / Args[0])))
			{
				UE_LOG(LogTemp, Warning, TEXT("DBScript: put the steps in Saved/Test and give the file's name"));
				return;
			}
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Script](float Delta) { return Script->Tick(Delta); }));
		}));
}

#endif
