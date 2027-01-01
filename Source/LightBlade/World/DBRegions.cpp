#include "World/DBWorld.h"
#include "DBRoadLantern.h"
#include "DBAssets.h"
#include "CollisionShape.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Json.h"
#include "Materials/MaterialInterface.h"

// The kit's pivots sit on different corners. Place footprints by their centre
// so a change of facing never pushes a house into the main street.
UStaticMeshComponent* ADBWorld::Landmark(const FString& Model,FVector Position,double Yaw,
	FVector Scale,bool Solid,const FString& Surface,double Pitch)
{
	auto& Mesh=Kit.FindOrAdd(Model);
	if (!Mesh)
	{
		if (Model==TEXT("Cube")) Mesh=DBAssets::Shape(TEXT("Cube"));
		else if (Model.StartsWith(TEXT("@"))) Mesh=DBAssets::Mesh(Model.Mid(1));
		else if (Model==TEXT("hall")) Mesh=DBAssets::Find<UStaticMesh>(TEXT("Trial/Hall/guild_hall/StaticMeshes/guild_hall"));
		else Mesh=DBAssets::Find<UStaticMesh>(TEXT("Trial/Town/")+Model+TEXT("/")+Model+TEXT("/StaticMeshes/")+Model);
	}
	if (!ensure(Mesh)) return nullptr;
	const FBox Bounds=Mesh->GetBoundingBox();
	const FVector Centre=Bounds.GetCenter();
	const FRotator Rot(Pitch,Yaw,0);
	auto* Item=NewObject<UStaticMeshComponent>(this);
	Item->SetupAttachment(RootComponent);
	Item->SetStaticMesh(Mesh);
	Item->SetRelativeTransform(FTransform(Rot,Position-Rot.RotateVector(Scale*FVector(Centre.X,Centre.Y,Bounds.Min.Z)),Scale));
	Item->SetCollisionEnabled(Solid ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	Item->SetCollisionResponseToAllChannels(ECR_Ignore);
	Item->SetCollisionResponseToChannel(ECC_Camera,ECR_Block);
	Item->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
	if (!Surface.IsEmpty())
		Item->SetMaterial(0,Surface.StartsWith(TEXT("Trial/")) ?
			DBAssets::Find<UMaterialInterface>(Surface) : DBAssets::Material(Surface));
	const double Size=(Bounds.GetSize()*Scale).GetMax();
	Item->SetCullDistance(Size>700 ? 24500.f : (Size>240 ? 13000.f : 6800.f));
	Item->SetCastShadow(Size>100);
	Item->RegisterComponent();
	if(Solid && Model==TEXT("hall")) RegisterGuildHall(Item);
	return Item;
}

void ADBWorld::RegisterGuildHall(UStaticMeshComponent* Mesh)
{
	// The imported stonework is made of separate courses. The old floor
	// probe could climb their internal faces like a ladder. Use two solid
	// wings in mesh coordinates, preserving the courtyard between them.
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	const FTransform Placement=Mesh->GetComponentTransform();
	auto Wing=[&](FVector Low,FVector High)
	{
		const FVector Mid=Placement.TransformPosition((Low+High)*.5);
		const FVector Extent=(High-Low)*.5*Placement.GetScale3D().GetAbs();
		const FTransform Frame(Placement.GetRotation(),Mid);
		GuildWings.Add(FHallWing{Frame,Extent});
		auto* Wall=NewObject<UBoxComponent>(this);
		Wall->SetupAttachment(RootComponent);
		Wall->SetRelativeTransform(Frame.GetRelativeTransform(GetActorTransform()));
		Wall->InitBoxExtent(Extent);
		Wall->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Wall->SetCollisionResponseToAllChannels(ECR_Ignore);
		Wall->SetCollisionResponseToChannel(ECC_Camera,ECR_Block);
		Wall->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
		Wall->SetGenerateOverlapEvents(false);
		Wall->SetCanEverAffectNavigation(false);
		Wall->RegisterComponent();
	};
	// Stone projects up to 8 cm beyond the nominal 17 x 8 and 8 x 13 m walls.
	Wing(FVector(-8,-808,-280),FVector(1708,8,645));
	Wing(FVector(-8,-8,-280),FVector(808,1308,645));
}

bool ADBWorld::InGuildHall(const FVector& Position) const
{
	for(const FHallWing& Wing:GuildWings)
	{
		if(FVector::DistSquared2D(Wing.Frame.GetLocation(),Position)>FMath::Square(2100.)) continue;
		const FVector Local=Wing.Frame.InverseTransformPosition(Position).GetAbs();
		if(Local.X<=Wing.Extent.X && Local.Y<=Wing.Extent.Y && Local.Z<=Wing.Extent.Z) return true;
	}
	return false;
}

bool ADBWorld::RecoverGuildHall(FVector& Position) const
{
	if(!InGuildHall(Position)) return RecoverGorge(Position);
	// Search outward from the saved position, testing the whole body and
	// enough surrounding space to take a step. Run only for trapped saves.
	const FCollisionQueryParams Query(NAME_None,true);
	auto TryGround=[&](FVector P)
	{
		P.Z=Elevation(P.X,P.Y);
		if(P.Z < -65 || InGuildHall(P)) return false;
		if(GetWorld()->OverlapBlockingTestByChannel(P+FVector(0,0,104),FQuat::Identity,
			ECC_Visibility,FCollisionShape::MakeCapsule(66.f,92.f),Query)) return false;
		for(const FVector& D:{FVector(45,0,0),FVector(-45,0,0),FVector(0,45,0),FVector(0,-45,0)})
		{
			const FVector End=MoveOnGround(P,P+D,35.f);
			if(FVector::DistSquared2D(End,P+D)>4. || FMath::Abs(End.Z-P.Z)>35.) return false;
		}
		UE_LOG(LogTemp,Display,TEXT("Recovered guild hall position %s at %s"),*Position.ToString(),*P.ToString());
		Position=P;
		return true;
	};
	for(int Ring=1;Ring<=24;++Ring)
		for(int K=0;K<16;++K)
		{
			const double A=K*UE_TWO_PI/16.;
			if(TryGround(Position+FVector(FMath::Cos(A),FMath::Sin(A),0.)*(Ring*90.))) return true;
		}
	for(const FStop& Site:Stops)
		if(FVector::DistSquared2D(Site.Position,Position)<FMath::Square(14000.) && TryGround(Site.Position)) return true;
	return false;
}

void ADBWorld::StreetLight(const FVector& P)
{
	auto* L=NewObject<UPointLightComponent>(this);
	L->SetupAttachment(RootComponent);
	L->SetRelativeLocation(P);
	L->SetMobility(EComponentMobility::Movable);
	L->SetLightColor(FLinearColor(1,.46f,.16f));
	L->SetIntensityUnits(ELightUnits::Lumens);
	L->SetAttenuationRadius(1080);
	L->SetCastShadows(false);
	L->MaxDrawDistance=8000;
	L->MaxDistanceFadeRange=1600;
	L->RegisterComponent();
	StreetLights.Add(L);
}

void ADBWorld::Waylamp(FVector P,double Yaw,bool Timber)
{
	FVector Bulb=P+FVector(0,0,245);
	const bool Hollowpine=Stops.IsValidIndex(26) &&
		FVector::DistSquared2D(P,Stops[26].Position)<FMath::Square(6200.);
	if(!(Hollowpine || Timber) || !DBRoadLantern::Build(*this,P,Yaw,RoadLanterns.Num()%6,Bulb))
	{
		if(auto* Fixture=Landmark(TEXT("lamp_post"),P,Yaw,FVector::OneVector,false))
		{
			Fixture->SetLightingChannels(false,true,false);
			Fixture->ComponentTags.Add(TEXT("RoadBurner"));
			Bulb=Fixture->GetComponentTransform().TransformPosition(FVector(85,0,245));
		}
	}
	LampSpots.Add(P);
	StreetLight(Bulb);
	auto* Lamp=StreetLights.Last().Get();
	RoadLanterns.Add(StreetLights.Num()-1);
	Lamp->SetLightColor(FLinearColor(1,.45f,.16f));
	Lamp->SetSourceRadius(9);
	Lamp->SetSoftSourceRadius(24);
	Lamp->SetAttenuationRadius(885);
}

void ADBWorld::Crossings(const TSharedPtr<FJsonObject>& Data)
{
	auto Point=[](const TSharedPtr<FJsonValue>& Entry)
	{
		const auto& P=Entry->AsArray();
		return FVector(P[0]->AsNumber(),P[1]->AsNumber(),P[2]->AsNumber());
	};
	auto Cross=[](FVector A,FVector B){return A.X*B.Y-A.Y*B.X;};
	for (const auto& Road:Data->GetObjectField(TEXT("roads"))->Values)
	{
		const auto& Path=Road.Value->AsArray();
		for (int I=1;I<Path.Num();++I)
		{
			const FVector Start=Point(Path[I-1]),D=Point(Path[I])-Start;
			for (const auto& River:Data->GetObjectField(TEXT("rivers"))->Values)
			{
				const auto& Points=River.Value->AsObject()->GetArrayField(TEXT("points"));
				const auto& Width=River.Value->AsObject()->GetArrayField(TEXT("half_width"));
				for (int J=1;J<Points.Num();++J)
				{
					const FVector A=Point(Points[J-1]),B=Point(Points[J]),S=B-A;
					const double Det=Cross(D,S);
					if (FMath::Abs(Det)<1.) continue;
					const double T=Cross(A-Start,S)/Det,U=Cross(A-Start,D)/Det;
					if (T<0||T>=1||U<0||U>=1) continue;
					const FVector Mid=A+S*U;
					const FVector Dir=D.GetSafeNormal2D();
					const FVector Side(-Dir.Y,Dir.X,0);
					const double Reach=(FMath::Max(Width[J-1]->AsNumber(),Width[J]->AsNumber())+700)/
						FMath::Max(.48,FMath::Abs(Cross(Dir,S.GetSafeNormal2D())));
					FVector L=Mid-Dir*Reach,R=Mid+Dir*Reach;
					L.Z=Elevation(L.X,L.Y)+5; R.Z=Elevation(R.X,R.Y)+5;
					if (FVector::DistSquared2D(Mid,FVector(41629,3582,0))<10000. && Stops.Num()==19)
					{
						auto StartBank=L-Dir*1280.;
						StartBank.Z=Elevation(StartBank.X,StartBank.Y);
						Stops.Add({TEXT("Rivergate Quay"),StartBank,float(Dir.Rotation().Yaw)});
					}
					const int Segments=FMath::CeilToInt(Reach/180.);
					auto Deck=[&](int K)
					{
						const double F=double(K)/Segments;
						return FMath::Lerp(L,R,F)+FVector(0,0,4*F*(1-F)*FMath::Clamp(Mid.Z+240.-(L.Z+R.Z)*.5,90.,450.));
					};
					for (int K=0;K<Segments;++K)
					{
						const FVector P=Deck(K),Q=Deck(K+1),C=(P+Q)*.5;
						const FRotator Turn=(Q-P).Rotation();
						const double Span=(Q-P).Size()/100.+.025;
						Bridges.Add({P,Q});
						Landmark(TEXT("Cube"),C-FVector(0,0,46),Turn.Yaw,FVector(Span,5.2,.46),false,TEXT("cobblestone"),Turn.Pitch);
						for (int Sign:{-1,1})
						{
							Landmark(TEXT("Cube"),C+Side*Sign*246,Turn.Yaw,FVector(Span,.27,.72),true,TEXT("castle_wall"),Turn.Pitch);
							if (K%3==0)
								Landmark(TEXT("Cube"),P+Side*Sign*246-FVector(0,0,780),Turn.Yaw,FVector(.8,.8,8.95),false,TEXT("castle_wall"));
						}
					}
					for (int Sign:{-1,1})
					{
						Waylamp(L+Side*Sign*301,Dir.Rotation().Yaw);
						Waylamp(R+Side*Sign*301,Dir.Rotation().Yaw+180);
					}
					UE_LOG(LogTemp,Display,TEXT("Frontier bridge %s %.1f m"),*Mid.ToString(),Reach*.02);
				}
			}
		}
	}
}

void ADBWorld::BuildRegions()
{
	// Hearthhaven's copy is baked into the map instead of spawned by Landmark.
	for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)
	{
		auto* Mesh=It->GetStaticMeshComponent();
		if(Mesh && Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetName()==TEXT("guild_hall"))
			RegisterGuildHall(Mesh);
	}
	// Existing lantern hooks and warm window pools in the training square.
	const FVector Hall(225474,23718,6866);
	for (const FVector& Offset : {FVector(-1300,-265,230),FVector(140,120,384),FVector(-1450,-1440,244),
		FVector(-100,-1150,285),FVector(780,920,405),FVector(-1140,1550,240),FVector(-2520,-825,295)})
		StreetLight(Hall+Offset);

	// Orchards frame the road into town, leaving the approach to the square open.
	FRandomStream Orchard(12731);
	for (int Side : {-1,1})
	{
		for (int Row=0;Row<3;++Row) for (int K=0;K<6;++K)
		{
			if ((Side==1 && Row==0 && K<4) || Orchard.FRand()<.18f) continue;
			FVector P(222180.-K*830+Orchard.FRandRange(-190,190),23718.+Side*(1360+Row*980+Orchard.FRandRange(-220,220)),0);
			P.Z=Elevation(P.X,P.Y)-22;
			const double Size=Orchard.FRandRange(.64f,1.04f);
			Place(FString::Printf(TEXT("oak%d"),K%3),TEXT("Cone"),FVector(500,500,1800),
				FTransform(FRotator(0,Orchard.FRandRange(0,360),0),P,FVector(Size)),18500);
			AddTree(P,Size*55.);
		}
		for (int J=0;J<12;++J)
		{
			if (J==4 || J==5) continue;
			FVector P(222395.-J*255,23718.+Side*735.,0);
			P.Z=Elevation(P.X,P.Y)-5;
			Landmark(TEXT("picket_fence"),P,0,FVector(.94),true);
		}
	}

	RaiseHearthhaven();
	RaiseHavenSquare();
	for (int I=1;I<FMath::Min(Stops.Num(),20);++I)
	{
		const auto& Site=Stops[I];
		const FRotator Bearing(0,Site.Yaw,0);
		FRandomStream Random(828+I);
		auto At=[&](double X,double Y,double Lift=0.)
		{
			FVector P=Site.Position+Bearing.RotateVector(FVector(X*100,Y*100,0));
			P.Z=Elevation(P.X,P.Y)+Lift*100;
			return P;
		};
		auto Put=[&](const TCHAR* Name,double X,double Y,double Yaw=0.,double Size=1.,double Lift=0.,bool Solid=true)
		{
			if(TownReplaces(Site.Label,Name,X,Y)) return static_cast<UStaticMeshComponent*>(nullptr);
			return Landmark(Name,At(X,Y,Lift),Site.Yaw+Yaw,FVector(Size),Solid);
		};
		auto Torch=[&](double X,double Y)
		{
			Put(TEXT("brazier"),X,Y,0,1,0,false);
			StreetLight(At(X,Y,1.5));
		};
		auto Gate=[&](double X,double Width,double Scale)
		{
			for (int Sign:{-1,1})
			{
				Put(TEXT("tower"),X,Sign*(Width+2.6*Scale),90,Scale,-.24);
				for (int J=0;J<2;++J)
					Put(TEXT("rampart_10m"),X+1,Sign*(Width+(10.1+10*J)*Scale),90,Scale,-.28);
				Torch(X-4,Sign*Width);
			}
		};
		auto Wood=[&](int Count,double Distance,bool Dark)
		{
			for (int J=0;J<Count;++J)
			{
				const double X=Random.FRandRange(-31,64), Y=(J%2?1:-1)*Random.FRandRange(Distance,Distance+27);
				const FVector P=At(X,Y,-.23);
				const float Size=Random.FRandRange(.68f,1.35f);
				const bool Fir=J%4==0;
				const FString Name=FString::Printf(TEXT("%s%d"),Fir?TEXT("fir"):TEXT("oak"),J%3);
				Place(Name,TEXT("Cone"),FVector(500,500,1800),FTransform(FRotator(0,Random.FRandRange(0,360),0),P,FVector(Size)),18500);
				AddTree(P,(Fir?40:65)*Size);
				if (J%4==1) Put(Dark ? TEXT("@dead_tree_trunk") : TEXT("@rock_moss_set_01"),X,Y*.8,Random.FRandRange(0,360),1.15,-.15,false);
			}
		};
		auto Market=[&](int Rows,double Gap)
		{
			for (int K=-2;K<Rows*3;++K) for (int Offset=-1;Offset<=1;++Offset)
				Landmark(TEXT("Cube"),At(4*K,4*Offset,-.15),0,FVector(4,4,.18),false,TEXT("cobblestone"));
			for (int Sign:{-1,1})
			{
				for (int K=0;K<Rows;++K)
				{
					const double X=K*12.-6;
					const double Y=Sign*(Gap+Random.FRandRange(-.6f,.6f));
					const double Size=Random.FRandRange(.88f,1.13f);
					// The second south-side lot has an open, furnished interior.
					if(K==1 && Sign<0) { Waylamp(At(X+3.8,Sign*(Gap-5.7)),90); continue; }
					Put((K+Sign+I)%2 ? TEXT("house_a") : TEXT("house_b"),X,Y,Sign>0?180:0,Size,-.12);
					if (K%2==0)
					{
						Put(Sign>0?TEXT("stall_canvas"):TEXT("stall_red"),X,Sign*(Gap-6.2),Sign>0?180:0);
						for (int J=0;J<3;++J)
							Put(J==1?TEXT("crate"):TEXT("barrel"),X+2.8+J*.88,Sign*(Gap-6.4),J*52);
					}
					else Waylamp(At(X,Sign*(Gap-5.5)),Sign* -90);
				}
			}
			Put(TEXT("cart"),-1,Gap-6,11);
			Put(TEXT("notice_board"),4,-Gap+6,14);
			for (int K=0;K<Rows;++K)
			{
				const double X=K*12.+.4;
				const double Side=K%2?1.:-1.;
				Put(TEXT("@wooden_crate_02"),X,Side*6.9,24*K,.95,0,false);
				Put(TEXT("@wicker_basket_01"),X+.83,Side*6.6,53*K,1.2,0,false);
				Put(TEXT("@wooden_barrels_01"),X+1.8,-Side*7.2,66*K,1.,0,false);
				if (K%2==1) Torch(X+2.,Side*6.15);
			}
		};
		auto Pillar=[&](double X,double Y,double H)
		{
			Landmark(TEXT("Cube"),At(X,Y,-.16),Site.Yaw,FVector(1.6,1.6,.7),true,TEXT("castle_wall"));
			Landmark(TEXT("Cube"),At(X,Y,.54),Site.Yaw,FVector(1.04,1.04,H),true,TEXT("castle_wall"));
			Landmark(TEXT("Cube"),At(X,Y,H+.54),Site.Yaw,FVector(1.4,1.4,.45),false,TEXT("castle_wall"));
		};

		// Scatter ground cover in uneven groups. Keep the approach to each hunt clear.
		// Keep the snowy passes open along the ridge while framing the skyline with broken rock.
		if (I==4 || I==5 || I==15)
		{
			FRandomStream Crags(I*5711);
			for (int Side:{-1,1}) for (int K=0;K<16;++K)
			{
				const double X=K*6.-18.;
				const double Y=Side*(Crags.FRandRange(21.f,39.f)+(I==4?15.:0.));
				const double H=Crags.FRandRange(4.f,18.f)*(1.+.45*FMath::Sin(K*.7));
				if(!TownReplaces(Site.Label,TEXT("@boulder_01"),X,Y) && !(I==4 && !CliffCells.IsEmpty()) && !OnBrink(At(X,Y),1000.))
				Landmark(TEXT("@boulder_01"),At(X,Y,-2.4),Crags.FRandRange(0,360),
					FVector(6.8,Crags.FRandRange(3.5f,9.f),H),true,FString(),Crags.FRandRange(-13.f,13.f));
				const float Lump=Crags.FRandRange(.5f,2.3f);
				if(!(I==4 && !CliffCells.IsEmpty()) && !OnBrink(At(X,Y*.67),500.)) Put(TEXT("@boulder_01"),X,Y*.67,62*K,Lump,-.24);
			}
			for (int K=0;K<18;++K)
			{
				const double X=Crags.FRandRange(-6,32), Y=(K%2?1:-1)*Crags.FRandRange(4,10);
				Put(TEXT("@rock_moss_set_02"),X,Y,K*51,Crags.FRandRange(.33f,1.15f),-.12,false);
			}
		}
		const bool Woods=I==2 || I==7 || I==9 || I==12 || I==13 || (I==14 && !HasSpiderLair());
		const bool Field=I==1 || I==6 || I==10 || I==11;
		if (Woods || Field)
		{
			FRandomStream Understory(I*2527);
			for (int J=0;J<(Woods?72:36);++J)
			{
				const double Y=(J%2?1:-1)*Understory.FRandRange(4.8f,22.f);
				const double X=Understory.FRandRange(-9.f,44.f);
				auto Scatter=[&](const TCHAR* Kind,double East,double North,float Scale,float Depth)
				{
					const auto T=FTransform(FRotator(0,Understory.FRandRange(0,360),0),At(East,North,Depth),FVector(Scale));
					Place(Kind,TEXT("Sphere"),FVector(70,70,60),T,5500.f);
				};
				const float S=Understory.FRandRange(.52f,1.5f);
				if (J%4==0) Scatter(J%8?TEXT("rock_moss_set_02"):TEXT("rock_moss_set_01"),X,Y,S,-.09f);
				if (Woods && J%7==0) Scatter(J%3?TEXT("tree_stump_01"):TEXT("root_cluster_01"),X,Y,S,-.14f);
				if (J%3==1) Scatter(TEXT("shrub_03"),X,Y,S*.78f,-.08f);
				for (int K=0;K<4;++K)
					Scatter(Woods?TEXT("fern_02"):(K%2?TEXT("dandelion_01"):TEXT("weed_plant_02")),
						X+Understory.FRandRange(-1.5f,1.5f),Y+Understory.FRandRange(-1.3f,1.3f),S*Understory.FRandRange(.63f,1.33f),-.03f);
			}
		}
		RaiseTown(Site);
		const FString& Name=Site.Label;
		if (Name==TEXT("Alder Hollow"))
		{
			Wood(92,32,false);
			for (int H=0;H<10;++H)
			{
				const double Angle=(H-4.5)*.493;
				const double X=17+26*FMath::Cos(Angle),Y=25*FMath::Sin(Angle);
				Put(H==5?TEXT("smithy"):H%2?TEXT("house_a"):TEXT("house_b"),X,Y,90+Angle*180/PI,.91,-.25);
				Waylamp(At(17+18*FMath::Cos(Angle),17*FMath::Sin(Angle)),180+Angle*180/PI);
			}
			Put(TEXT("hall"),64,0,135,1.25,-.15);
			Put(TEXT("cook_fire"),15,0,12);
			StreetLight(At(15,0,1.3));
			Put(TEXT("stall_red"),7,-6,0);
			Put(TEXT("cart"),8,8,22);
			for (int Sign:{-1,1}) for (int K=0;K<5;++K)
			{
				Put(TEXT("picket_fence"),-2-2.6*K,Sign*5);
				Put(TEXT("@shrub_03"),-2-2.6*K,Sign*6,33*K,1.21,-.09,false);
			}
			for (int K=0;K<12;++K)
				Put(K%2 ? TEXT("crate"):TEXT("sack"),6+K*.75,-6.3-K%3,24*K,.86);
		}
		else if (Name==TEXT("Frostmere"))
		{
			Gate(46,5.5,1.35);
			// Leave the gate axis open for both the traveller and the trailing
			// camera. The hall's two wings now frame the south court.
			Put(TEXT("hall"),82,23,135,1.04,-.14);
			for(int K=0;K<4;++K)
			{
				const int Side=K%2 ? 1:-1;
				Waylamp(At(55+K*11,Side*5.6),-90*Side);
			}
			for (int Side:{-1,1})
			{
				for (int K=0;K<5;++K)
				{
					const double X=K*12-9;
					Put(K%2 ? TEXT("house_b"):TEXT("house_a"),X,Side*(15+K%2*3),Side>0?180:0,.91,-.33);
					Put(TEXT("tower"),X+3,Side*35,90,1.+K*.14,-.7);
					if (K%2) Torch(X,Side*6);
					else Waylamp(At(X,Side*7),-90*Side);
					for(int N=0;N<3;++N)
					{
						Put(TEXT("@fir1"),X+N*3,Side*(23+N),K*45,1.1+N*.23,-.39,false);
						AddTree(At(X+N*3,Side*(23+N)),float(43.*(1.1+N*.23)));
					}
				}
				for (int K=0;K<8;++K)
					Landmark(TEXT("@boulder_01"),At(K*10-6,Side*51,-4),K*41,FVector(8,10,9+K*2),false);
			}
			Put(TEXT("smithy"),28,7,180,.82);
			Put(TEXT("weapon_rack"),22,6,160);
		}
		else if (Name==TEXT("Rivergate Quay"))
		{
			for (int Side:{-1,1})
			{
				for (int K=0;K<5;++K)
				{
					const double X=-15-K*12;
					Put(K%2?TEXT("house_b"):TEXT("house_a"),X,Side*14,Side>0?180:0,1.02,-.27);
					Waylamp(At(X,Side*6),Side>0?-90:90);
					Put(TEXT("@wooden_barrels_01"),X+2,Side*7,17*K);
				}
				for (int K=0;K<4;++K)
				{
					Put(K%2?TEXT("stall_canvas"):TEXT("stall_red"),1-K*2,Side*(10+7*K),90,.96);
					Put(TEXT("@wooden_crate_02"),4-K*2,Side*(9+7*K),51*K);
				}
				Put(TEXT("tower"),74,Side*12,0,1.34,-.45);
				Put(TEXT("house_a"),87,Side*16,Side>0?180:0);
			}
			Put(TEXT("hall"),102,0,135,1.5,-.38);
		}
		else if (Name==TEXT("Sunfield Meadows") || Name==TEXT("Meadow Watchtower") || Name==TEXT("Greenvale"))
		{
			const bool Farm=Name==TEXT("Greenvale");
			const bool Dressed=!Farm && HasOpenCountry();
			// The stones and the tower on the rise are laid by DressOpenCountry.
			if(Dressed && Name==TEXT("Meadow Watchtower")) continue;
			if(!Dressed) Put(TEXT("tower"),49,9,18,1.18,-.25);
			Put(TEXT("house_a"),36,20,-18,1.12,-.12);
			Put(TEXT("cart"),-2,-8,28);
			for (int J=0;J<13;++J)
			{
				if (J==5 || J==6 || Dressed) continue;
				Put(TEXT("picket_fence"),J*2.6-4,-8.8,0,.94);
			}
			for (int J=0;J<(Farm?1250:420);++J)
			{
				const FVector Spot=At(Random.FRandRange(-8,31),Random.FRandRange(-21,-9.5),-.08);
				Place(TEXT("wheat"),TEXT("Cone"),FVector(35,35,80),FTransform(FRotator(0,Random.FRandRange(0,360),0),Spot,FVector(Random.FRandRange(.85f,1.32f))),6500);
			}
			if (Farm)
			{
				for (int K=0;K<4;++K) Put(TEXT("house_b"),12*K,32,185,1,-.14);
				Put(TEXT("smithy"),36,-18,0,1,-.1);
			}
			for (int K=0;K<(Dressed?0:14);++K)
				Put(TEXT("@boulder_01"),Random.FRandRange(2,61),Random.FRandRange(9,31),K*27,Random.FRandRange(.5f,1.6f),-.4);
		}
		else if (Name==TEXT("Rivers Bend") || Name==TEXT("Baywatch") || Name==TEXT("Shadowfen"))
		{
			const bool City=Name==TEXT("Rivers Bend");
			Market(City?6:4,City?17:15);
			Put(TEXT("hall"),City?68:47,-3,135,1.2,-.08);
			if (City)
			{
				Gate(50,6,1.14);
				for (int Sign:{-1,1})
					for (int K=0;K<6;++K) Put(TEXT("rampart_10m"),K*10,-Sign*30,0,1,-.2);
			}
			else if (Name==TEXT("Shadowfen")) Wood(68,23,true);
			else
			{
				Put(TEXT("tower"),39,19,50,1.5,-.15);
				for (int K=0;K<10;++K) Put(TEXT("terrace_wall_4m"),4*K,-21,0,1,-.16);
			}
		}
		else if (Name==TEXT("North Pass") || Name==TEXT("Ironridge"))
		{
			const bool City=Name==TEXT("Ironridge");
			if (City) Market(4,15);
			Gate(36,4.7,1.46);
			Gate(64,3.4,1.75);
			for (int Sign:{-1,1}) for (int K=0;K<4;++K)
				Put(TEXT("rampart_10m"),K*10+2,Sign*(City?22:10),0,1.03,-.4);
			Put(TEXT("hall"),79,0,135,1.6,-.15);
			for (int K=0;K<22;++K)
				Put(TEXT("@boulder_01"),Random.FRandRange(-16,50),(K%2?1:-1)*Random.FRandRange(24,38),K*67,Random.FRandRange(1.2f,3.f),-.68);
		}
		else if (Name==TEXT("East Lantern") || Name==TEXT("Lanternwood Trail"))
		{
			Wood(118,8,false);
			for (int K=0;K<42;++K)
			{
				const FVector Spot=At(Random.FRandRange(64,105),Random.FRandRange(-42,42),-.24);
				Place(K%2 ? TEXT("oak2"):TEXT("fir2"),TEXT("Cone"),FVector(450,450,1500),
					FTransform(FRotator(0,K*63,0),Spot,FVector(Random.FRandRange(.8f,1.3f))),18000);
				AddTree(Spot,54);
			}
			for (int K=0;K<9;++K)
			{
				const int Sign=K%2 ? 1:-1;
				// The checkpoint has its own iron lamps and no fields to fence.
				if (Name==TEXT("Lanternwood Trail") && CageLamp(At(K*7.8-5,Sign*4.7,-.05),Site.Yaw-90*Sign)) continue;
				Waylamp(At(K*7.8-5,Sign*4.7),Site.Yaw-90*Sign);
				if (K!=4 || Name!=TEXT("East Lantern")) Put(TEXT("picket_fence"),K*7.8-3,Sign*5.2,0,.96);
			}
			Put(TEXT("house_b"),35,11,180,.84,-.2);
			Put(TEXT("cook_fire"),33,5,20,1,0,false);
			StreetLight(At(33,5,.9));
		}
		else if (Name==TEXT("Standing Stones") || Name==TEXT("Mountain Shrine"))
		{
			const bool Shrine=Name==TEXT("Mountain Shrine");
			for (int K=0;K<12;++K)
			{
				const double A=K*PI/6.;
				const double X=15+FMath::Cos(A)*15,Y=FMath::Sin(A)*15;
				if (FMath::Abs(Y)<3) continue;
				if (Shrine) Pillar(X,Y,5.6);
				else if(!HasOpenCountry()) Landmark(TEXT("@boulder_01"),At(X,Y,-.5),K*51,FVector(1.2,1.4,Random.FRandRange(2.8f,5.f)));
				if (K%2) Torch(X,Y*.78);
			}
			Put(TEXT("steps"),32,0,90,1.25);
			if (Shrine) Put(TEXT("tower"),41,0,0,1.48,-.2);
		}
		else if (Name==TEXT("Spider Cave"))
		{
			// BuildSpiderLair carves the cave once its models are there.
			if (HasSpiderLair()) continue;
			Wood(78,9,true);
			for (int K=0;K<28;++K)
			{
				const double A=K*PI/14;
				if (K>=12 && K<=16) continue;
				const double X=27+FMath::Cos(A)*16,Y=FMath::Sin(A)*12;
				Landmark(TEXT("@boulder_01"),At(X,Y,-1),K*19,FVector(4.6,4.8,Random.FRandRange(5.f,9.f)));
			}
			for (int K=0;K<3;++K)
				Landmark(TEXT("@boulder_01"),At(22+K*7,0,5.1),95,FVector(9,5,3.6));
			Torch(9,5); Torch(9,-5);
		}
		else
		{
			const bool Abbey=Name==TEXT("Flooded Cathedral");
			const bool Dark=Name==TEXT("Sorcerer Ruin");
			if(Abbey && HasArenas()) continue;   // the cathedral itself stands here, see DBTitanArenas.cpp
			Wood(Abbey?28:82,14,Dark);
			for (int Sign:{-1,1})
			{
				for (int K=0;K<7;++K)
				{
					const double Height=Abbey?8.2:Random.FRandRange(1.3f,5.8f);
					Pillar(4+K*5,Sign*7,Height);
					if (K%2==0) Put(TEXT("terrace_wall_4m"),6+K*5,Sign*9,2,1,-.5);
					if (Abbey && K<6) Landmark(TEXT("Cube"),At(6.5+K*5,Sign*7,9.1),0,FVector(5.1,1.4,.8),false,TEXT("castle_wall"));
				}
				Torch(6,Sign*5);
				Torch(29,Sign*5);
			}
			Gate(39,3,Dark?1.2:.84);
			if (Abbey)
			{
				for (int K=-2;K<10;++K)
					Landmark(TEXT("Cube"),At(4*K,0,-.12),0,FVector(4.01,4.9,.23),false,TEXT("cobblestone"));
				for (int K=0;K<4;++K)
				{
					const double X=4+10*K;
					for (int Stone=0;Stone<17;++Stone)
					{
						const double A=(Stone+.5)*PI/17.;
						Landmark(TEXT("Cube"),At(X,7*FMath::Cos(A),8.9+7*FMath::Sin(A)),
							90,FVector(1.33,1.12,1.03),false,TEXT("castle_wall"),90.-A*180./PI);
					}
				}
			}
			if (Dark) Put(TEXT("@dead_tree_trunk"),32,0,75,2.1,-.18);
		}
	}
	ClearTownLots();
	LayDrifts();
}
