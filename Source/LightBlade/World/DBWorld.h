#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Templates/Function.h"
#include "World/DBDaylight.h"
#include "DBWorld.generated.h"

struct FDBWildlife;
struct FDBRoadTraffic;
class FDBNightMarch;
class UDirectionalLightComponent;
class UPoseableMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UExponentialHeightFogComponent;
class UHierarchicalInstancedStaticMeshComponent;
class UPointLightComponent;
class UPostProcessComponent;
class UProceduralMeshComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;

/** A wild animal hit by one blow. Gold is zero while it is still on its feet. */
struct FDBQuarry { FString Name; FVector At; int32 Gold = 0; };

/** Builds the yard, farmland, trail and forest, and lights them for day or night. */
UCLASS()
class ADBWorld : public AActor
{
	GENERATED_BODY()

public:
	/** How far the eye has opened beyond a clear noon, in stops. */
	float EyeOpening() const { return FMath::Max(0.f, Exposure + .38f); }
	ADBWorld();
	void Build();
	bool bFrontier = false;
	struct FStop { FString Label; FVector Position; float Yaw; };
	TArray<FStop> Stops;
	float Elevation(double X, double Y) const;
	FVector MoveOnGround(const FVector& From, const FVector& To, float Radius) const;
	/** Relocate only a position buried in a sealed guild hall. */
	bool RecoverGuildHall(FVector& Position) const;
	FString Region(const FVector& At) const;
	FColor ChartColour(double X,double Y) const;
	void ChartDetails(const FVector& Origin,FColor* Pixels) const;
	void RefreshMeadow(const FVector& At);
	bool InTown(const FVector& At) const;
	/** How far the town's own buildings reach either side of its street, in metres. */
	double TownEdge(const FString& Town,double From,double To) const;
	/** Centimetres below the nearest river or the sea. Negative on dry land and on bridges. */
	double WaterDepth(const FVector& P) const;
	/** Walking pace on this ground as a share of the normal pace. Water, deep snow and steep climbs are slower. */
	float Footing(const FVector& P, const FVector& Way) const;
	bool TooDeep(const FVector& From, const FVector& To) const;
	void UpdateWake(const FVector& At, float DeltaSeconds);
	FVector Hearth() const { return bFrontier ? FVector(224234,22558,6866) : HearthLocation(); }
	/** Jump to the fixed hour that stands for day or night. */
	void SetNight(bool bInNight);
	/** Hours on a 24 hour clock. The Frontier derives its light, sky and lamps from this. */
	void SetHour(float NewHour);
	void AdvanceClock(float DeltaSeconds);
	float GetHour() const { return Hour; }
	float GetRain() const { return Weather.Rain; }
	/** Living creatures near the hero. Flames react to them before the eye finds them. */
	void SetProwlers(TArray<FVector>&& Near) { Prowlers = MoveTemp(Near); }
	/** Things that make the night frightening. Chance lets them start by themselves; scripted pictures keep it off. */
	void UpdateDread(const FVector& At, float DeltaSeconds, bool Chance);
	void RaiseGust(const FVector& At);
	void HoldFlash(float Strength) { FlashHeld = Strength; }
	/** Lightning now, from 0 to 1. Thunder can follow it. */
	float GetFlash() const { return Flash; }
	/** For the comparison pictures, which hold the clock still. */
	void SetWeather(float Cloud, float Rain, float Mist) { Weather = {Cloud, Rain, Mist}; Wetness = Rain; SetHour(Hour); }
	int32 GetDay() const { return DayCount; }
	void SetDay(int32 Day) { DayCount = FMath::Max(0, Day); Weather = DBDaylight::WeatherAt(DayCount, Hour); }
	bool IsNight() const { return bNight; }
	int NearbyVendor(const FVector& Here) const;
	int NearbyLocal(const FVector& Here) const;
	/** Returns the convoy's origin stop, or INDEX_NONE outside talking distance. */
	int NearbyCaravan(const FVector& Here) const;
	bool CaravanPosition(FVector& Position, FVector& Forward) const;
	void HailCaravan();
	void UpdateRoadTraffic(const FVector& Hero, float DeltaSeconds);
	/** The unrecorded wild animal closest to the middle of the unobstructed view. */
	UPrimitiveComponent* SurveySubject(const APawn& Observer,const FVector& Eye,const FVector& Forward,
		uint8 Recorded,uint8& OutKind) const;
	/** Hits every wild animal for which InBlow(centre, girth) is true, once for each blow. */
	TArray<FDBQuarry> StrikeWildlife(TFunctionRef<bool(const FVector&,double)> InBlow,const FVector& From,int32 Blow,int32 Power);
	/** Chest positions of the wild animals in view of this point. */
	TArray<FVector> Quarry(const FVector& Here,double Range) const;
	/** Forest cover and road wear from 0 to 255. */
	uint8 WoodCover(const FVector& At) const;
	uint8 RoadWear(const FVector& At) const;
	/** The marcher closest to a point, for a monster of this kind to step into. False if none is near. */
	bool NearestMarcher(int32 Who, const FVector& At, double Within, int32& Index, FVector& Stands, float& Yaw) const;
	/** Takes one out of the ranks, or lets him join again from the far end. */
	void TakeMarcher(int32 Index, bool bTaken);
	/** True once the cave has been imported. Otherwise the old boulder ring stands there. */
	bool HasSpiderLair() const;
	TArray<FVector> LocalPositions;
	TArray<FString> LocalNames,LocalLines;
	/** Blends fog and exposure for the zone the hero is in. */
	void UpdateZone(float HeroX, float DeltaSeconds);
	/** Keeps a round body on the path and outside trees, rocks and walls. */
	FVector Resolve(const FVector& Location, float Radius) const;
	/** How far a camera can sit from a point, along a flat direction, before a tree or wall gets in the way. */
	float ClearDistance(const FVector& From, const FVector& Direction, float Wanted) const;
	/** 0 under the open sky, 1 well inside a house. */
	float GetIndoors() const { return Indoors; }
	/** True once the models of the three boss arenas are in the game. */
	bool HasArenas() const;
	bool InArena(const FVector& P, double Margin = 2.) const;
	bool OnRoomFloor(const FVector& P) const;                    // inside a house that can be entered: no grass here
	bool AtRoomDoor(const FVector& P,double Reach) const;        // in the way of someone who wants to go in
	bool FindRoom(const FString& Trade,const FVector& From,FVector& Step,double& Yaw,double& Depth) const;
	double TrunkFraction(const FVector& From,const FVector& To) const;
#if !UE_BUILD_SHIPPING
	const auto& TreeGrid() const { return Trunks; }
#endif
	bool InLamplight(const FVector& Location) const;
	/** Places one piece of the gallows fort kit with its walls and lights. False when it is not imported. */
	bool GallowsPiece(const TCHAR* Name,const FTransform& Where,bool bLights=true);

	static FVector HearthLocation() { return FVector(-2600.f, -500.f, 0.f); }

private:
	struct FObstacle { FVector2D Centre; float Radius; float CoverHeight=320.f; };

	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Ground;
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY() TObjectPtr<USkyLightComponent> Sky;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Cloudbank;
	UPROPERTY() TObjectPtr<UMaterialInterface> CloudShade;
	UPROPERTY() TObjectPtr<UMaterialInterface> DayDome;
	UPROPERTY() TObjectPtr<UMaterialInterface> NightDome;
	UPROPERTY() TObjectPtr<USkyAtmosphereComponent> Atmosphere;
	UPROPERTY() TObjectPtr<UExponentialHeightFogComponent> Fog;
	UPROPERTY() TObjectPtr<UPostProcessComponent> Post;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> LampLights;
	UPROPERTY() TMap<FString, TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Batches;

	TArray<FObstacle> Obstacles;
	TArray<FVector> LampSpots;
	TArray<int32> RoadLanterns;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> LanternHaze;
	TArray<FVector> HazePoints;
	TArray<FColor> HazeTint;
	double NextHazeUpdate = 0.;
	void UpdateLanternHaze(double Time);
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> NightMist;
	TArray<FVector> MistPoints;
	TArray<FColor> MistColours;
	void UpdateNightMist(const FVector& At,double Time);
	bool bNight = false;
	float Hour = DBDaylight::FixedDay, AppliedHour = -1.f;
	FDBDaylight OpenAir, SkyCaptured; // open country now, and when the skylight last looked up
	bool bSkyCaptured = false, bLampsSet = false;
	float SkyScale = 1.f;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> SkyDome;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> CloudShadow;
	void ApplyDaylight();
	void LayDaylight(float Shade);
	void PrepareGrade();
	void TurnSky();
	FDBWeather Weather;
	float Wetness = 0.f, MoorAir = 0.f, ColdAir = 0.f, CampAir = 0.f;
	int32 DayCount = 0;
	float CapturedCloud = 0.f;
	UPROPERTY() TObjectPtr<class UMaterialParameterCollection> Collection;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> RainMesh;
	void ColourAir();
	void UpdateRain();
	float TownWeight = 0.f, AppliedTown = 0.f, AppliedForest = 0.f;
	// Ground bounce, window light and glare. See World/DBBounce.cpp.
	void LayBounce(float Step);
	void UpdateWindowGlow(const FVector& At, float DeltaSeconds);
	float HardLight() const;
	// A strong graphics card: traced light instead of painted, see DBGreatCard.cpp.
	void PrepareGreatCard();
	void LayGreatCard(float Step);
	float GreatCardEye() const;
	bool bGreatCard = false;
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> GroundBounce;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> WindowLights;
	TArray<FVector> WindowSpots;
	TArray<int32> WindowAt;
	TArray<float> WindowGlow;
	bool bWindowsFound = false;
	void UpdateHandLantern(const class APawn& Bearer, float DeltaSeconds);
	UPROPERTY() TObjectPtr<UPointLightComponent> HandLight;
	UPROPERTY() TObjectPtr<UPointLightComponent> HandRim;	// reaches the bearer only
	UPROPERTY() TObjectPtr<UStaticMeshComponent> HandCage;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> HandWick;
	float HandGlow = 0.f;
	double HandSway = 0., HandDread = 0.;
	FVector HandFrom = FVector::ZeroVector;
	TArray<int32> ShadowLamps;
	TArray<float> LampLife;
	float GustLeft(const FVector& P, int32 Salt) const;
	void GustGlass(int32 Lamp, bool Lit);
	FVector GustFrom = FVector::ZeroVector, GustWay = FVector::ForwardVector;
	double GustAge = -1., GustWait = 70., FlashAge = -1., FlashWait = 20.;
	TSet<int32> GustedGlass;
	float StalkMist = 0.f, MoonVeil = 1.f, AppliedVeil = 1.f;
	float Flash = 0.f, FlashHeld = 0.f, AppliedFlash = 0.f;
	TArray<FVector> Prowlers;
	void PickShadowLamps(const FVector& At);
	bool bCinematicSky = false;
	float ForestWeight = 0.f, HighWeight = 0.f;
	float Exposure = 0.f, FogDensity = 0.02f;

	void BuildFrontier();
	void LayWaters(const TSharedPtr<class FJsonObject>& Data);
	void LayAlderYard();
	void LayMarketEarth();
	void RaiseOutlawCamp();
	// The host that crosses Blackthorn Moor by night (World/DBNightMarch.cpp).
	TSharedPtr<FDBNightMarch> March;
	void UpdateNightMarch(const FVector& At, float DeltaSeconds);
	// The spiders' cave (World/DBSpiderLair.cpp).
	void BuildSpiderLair();
	void LightSpiderLair();
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> LairLights;
	TArray<float> LairCandela;
	float LairShine = -1.f;
	UPROPERTY() TArray<TObjectPtr<class UInstancedStaticMeshComponent>> LairGlowing;
	// The flooded cathedral, the temple in the snow and the ruined terrace (World/DBTitanArenas.cpp).
	void SurveyArenas();
	void RaiseArenas();
	void UpdateArenas(const FVector& At, float DeltaSeconds);
	void StormArenas();
	float ArenaEyes() const;
	float ArenaVault() const;
	void ArenaPools(const TFunctionRef<void(const FVector&, const FVector&, const FVector&, const FVector&, double)>& Lay) const;
	mutable int32 ArenasKnown = -1;
	float ArenaRoof = 0.f, ArenaGloom = 0.f, ArenaStorm = 0.f;
	// How much of each place's own light is felt: the temple, the terrace, and the nave, which is dark from its door already.
	float ArenaMood[3] = { 0.f, 0.f, 0.f };
	float ArenaMoodSet = 0.f;
	/** What the three places do to the light of the land. Share is how far the colours go over to Haze and Tone. */
	struct FArenaAir { float Key = 1.f, Fill = 1.f, Share = 0.f, Thin = 1.f, Dome = 1.f, Eye = 0.f; FLinearColor Haze = FLinearColor::Black, Tone = FLinearColor::White; };
	FArenaAir ArenaAir() const;
	void DimDome();
	struct FArenaLamp { int32 Site; float Power; bool Flickers; };
	UPROPERTY() TArray<TObjectPtr<class ULocalLightComponent>> ArenaLights;
	TArray<FArenaLamp> ArenaPower;
	TArray<float> ArenaLevel;
	struct FReach { FVector Start, End, StartBank, EndBank; };
	TArray<FReach> RiverReaches;
	struct FWakeRing { FVector At=FVector::ZeroVector; double Born=-100.; };
	FWakeRing Wake[7];
	int32 WakeNext = 0;
	FVector WakeFrom = FVector::ZeroVector;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> WakeMesh;
	void Residents();
	void TownLighting(bool Night);
	void UpdateResidents();
	struct FResidentPose
	{
		USkeletalMeshComponent* Driver;
		UPoseableMeshComponent* Outfit;
		TArray<int32> Map;
	};
	TArray<FResidentPose> Villagers;
	// Keep the placement heading and expression timing with the live body.
	// Generated outfits still use UDBAnimInstance for their gesture layer.
	struct FResidentDriver
	{
		USkeletalMeshComponent* Mesh;
		float RestYaw = 0.f;
		float Phase = 0.f;
		float Smile = 0.f;
		bool HasFace = false;
		bool FaceActive = false;
		int32 WalkIndex = INDEX_NONE;
	};
	TArray<FResidentDriver> LocalDrivers;
	struct FVillageWalk
	{
		int32 Local;
		FVector Home, End;
		float Speed, Pause;
		bool Returning=false, Greeting=false;
		double Travelled=0.;
	};
	TArray<FVillageWalk> VillageWalks;
	void PlanVillageWalk(int32 StopIndex, int32 Local);
	bool StepVillageWalk(FResidentDriver& Driver,const FVector& Here,float Dt);
	TSharedPtr<FDBWildlife> Wildlife;
	TSharedPtr<FDBRoadTraffic> Traffic;
	void StartRoadTraffic();
	void UpdateWildlife(float DeltaSeconds);
	void RoamWildlife(const FVector& Player,float DeltaSeconds,bool Arrived);
	void Homesteads();
	// Rocks, heather, field walls, standing stones and the hill watchtower (World/DBOpenCountry.cpp).
	bool HasOpenCountry() const;
	void DressOpenCountry();
	// The graveyard, the fallen cloister, the arch and rapids on the Alder Water, the moor gateway (World/DBRuins.cpp).
	bool HasRuins() const;
	bool InRuins(const FVector& P) const;
	bool TakeRapids(const FReach& Reach);
	void DressRuins();
	mutable int32 RuinsKnown = -1;
	TArray<FReach> RuinStream;
	TArray<FBox> FarmClearings;
	struct FHearth
	{
		FVector Base;
		float Scale;
		UProceduralMeshComponent* Flame = nullptr;
		UPointLightComponent* Light = nullptr;
		double NextFrame = 0.;
		bool Indoor = false;
		bool Room = false, Asleep = false;   // in a town house, and only alight while the hero is near
	};
	TArray<FHearth> Fires;
	TArray<FVector> FlameVertices;
	TArray<FColor> FlameHeat;
	void UpdateStreetLights(const FVector& At);
	void UpdateFires(const FVector& At);
	struct FFixture
	{
		UStaticMeshComponent* Component;
		int32 Slot;
		UMaterialInterface* Original;
		UMaterialInterface* Lit;
	};
	TArray<FFixture> Fixtures;
	UPROPERTY() TArray<TObjectPtr<UMaterialInterface>> FixtureMaterials;
	void ScatterWoods();
	bool HasDeepwood() const;
	void GrowDeepwood();
	void ShadeDeepwood(const FVector& At,float Blend);
	float WoodBlack() const;
	float WoodAir() const;
	float WoodOuter() const;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> SunShafts;
	float CanopyShade = 0.f, AppliedShade = -1.f;
	void HauntDeepwood(const FVector& At,float DeltaSeconds);
	UPROPERTY() TArray<TObjectPtr<class USpotLightComponent>> MoonGaps;
	UPROPERTY() TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> LairEyes;
	UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> ForestMist;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> MoonHoles;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> MoonShafts;
	UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> MoonAir;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> TrailLamps;
	TArray<float> MoonPower, EyeStare;
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> NightAir;
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> VeilAir;
	UPROPERTY() TArray<TObjectPtr<class UMaterialInstanceDynamic>> VeilLook;
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Figures;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Passer;
	TWeakObjectPtr<class USpotLightComponent> PassMoon;
	TArray<double> FigureRest;
	float PassClock = 40.f;
	float WoodLift = 0.f, WoodEdges = 0.f, WoodTone = 0.f, WoodPit = 0.f, WoodRise = 0.f, AppliedTuning = 0.f;
	float HauntClock = 0.f, HauntSound = 12.f;
	void BuildRegions();
	// Each town's own buildings. See Settlement/DBTownBuildings.cpp.
	TMap<FString,bool> TownPlans;
	bool HasTownPlan(const FString& Town);
	bool OnTownLot(const FString& Town,double X,double Y,double Margin) const;
	static int32 TownPieceIndex(const TCHAR* Name);
	static const TCHAR* TownPieceName(int32 Index);
	bool TownReplaces(const FString& Town,const FString& Model,double X,double Y);
	class UStaticMeshComponent* TownBuilding(int32 Index,const FTransform& Given);
	void RaiseTown(const FStop& Site);
	void RaiseHearthhaven();
	void RaiseHavenSquare();
	void RaiseUpperHaven();
	void ClearTownLots();
	// The rooms inside those buildings. See Settlement/DBRooms.cpp.
	struct FRoomSite
	{
		int32 Plan = INDEX_NONE;
		FTransform House;
		FVector Door = FVector::ZeroVector;
		TArray<class UBoxComponent*> Block, Walls;   // the solid house, and the thin walls that take its place
		UStaticMeshComponent* Leaf = nullptr;
		UStaticMeshComponent* Shell = nullptr;
		TSharedPtr<struct FStreamableHandle> Load;
		int32 Fire = INDEX_NONE;
		float Open = 0.f;
		bool Awake = false;
	};
	TArray<FRoomSite> RoomSites;
	TSet<FIntPoint> RoomFloor;                                   // half-metre squares
	int32 RoomNow = INDEX_NONE;
	float Indoors = 0.f, AppliedIndoors = 0.f, RoomLit = 0.f;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> RoomGlow;
	TArray<int32> HouseRooms(const FString& Piece,FTransform& House) const;
	bool RoomOpens(int32 PlanIndex,int32 Box) const;
	void OpenHouse(int32 PlanIndex,const FTransform& House,const TArray<class UBoxComponent*>& SolidParts);
	class UBoxComponent* RoomWall(const FTransform& Frame,const FVector& Extent);
	void TurnLeaf(const FRoomSite& Site);
	void WakeRoom(FRoomSite& Site,bool Rouse);
	void UpdateRooms(class APawn& Hero,float DeltaSeconds);
	float RoomFireShare() const;
	UPROPERTY(Transient) TObjectPtr<class UHierarchicalInstancedStaticMeshComponent> TownSmoke;
	struct FHallWing
	{
		FTransform Frame;
		FVector Extent;
	};
	// Snow against the walls of the cold towns. See World/DBSnowdrifts.cpp.
	TArray<FHallWing> DriftWalls;
	TArray<FVector> DriftDoors;
	void LayDrifts();
	TArray<FHallWing> GuildWings;
	void RegisterGuildHall(UStaticMeshComponent* Mesh);
	bool InGuildHall(const FVector& Position) const;
	// The palisaded hamlet and the checkpoint. See World/DBLanternGate.cpp.
	bool HasLanternKit() const;
	void SurveyLanternGate();
	void RaiseLanternGate();
	void RaiseViaducts();
	// Every town as simple lit shapes, seen from the roads kilometres away. See World/DBFarTowns.cpp.
	struct FFarLot { int32 Piece; FTransform Where; };
	TArray<FFarLot> FarLots;
	TArray<FVector4> FarSparks; // place and size in metres
	TArray<FVector> FarChimneys;
	struct FFarWindow { class UHierarchicalInstancedStaticMeshComponent* Batch; int32 Slot; };
	TArray<FFarWindow> FarWindows;
	void RaiseFarTowns();
	void FarTownLights(bool Night);
	bool LanternPiece(const FString& Name,const FTransform& Where);
	bool CageLamp(const FVector& Foot,double Turn);
	void SurveyGallows();
	void RaiseGallows();
	bool OnGallows(const FVector& P) const;
	void TownDetail();
	void Sanctuaries();
	void Crossings(const TSharedPtr<class FJsonObject>& Data);
	void StreetLight(const FVector& P);
	struct FSpan { FVector Start, End; };
	TArray<FSpan> Bridges;
	// Bridges over the new rivers and gorges, and the edges beside them (World/DBGorge.cpp).
	struct FDeck
	{
		FVector Start=FVector::ZeroVector;
		FVector2D Way=FVector2D::ZeroVector;
		double Length=1., Half=100., StartZ=0., EndZ=0., Crown=0., Apron=0.;   // the deck runs level this far onto each bank
		double Floor(double Along) const;
	};
	TArray<FDeck> Decks;
	TSet<FIntPoint> CliffCells;
	TSharedPtr<class FJsonObject> GorgePlan;
	const FDeck* DeckAt(const FVector& P,double Margin,double& Along,double& Across) const;
	FVector2D Incline(const FVector& P) const;
	bool NearCliff(const FVector& P) const;
	bool OnBrink(const FVector& P,double Reach) const;
	bool HoldEdge(const FVector& From,FVector& P) const;
	bool RecoverGorge(FVector& Position) const;
	void ReadGorges();
	void BuildGorges(const TSharedPtr<class FJsonObject>& Data);
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> StreetLights;
	UPROPERTY() TMap<FString,TObjectPtr<UStaticMesh>> Kit;
	class UStaticMeshComponent* Landmark(const FString& Model, FVector Position, double Yaw,
		FVector Scale=FVector::OneVector, bool Solid=true, const FString& Surface=FString(), double Pitch=0);
	void Waylamp(FVector P,double Yaw,bool Timber=false);
	void BuildGround();
	TArray<uint16> Heights;
	TArray<uint8> ForestMask, RoadMask, SnowMask;
	// Cache the source grid for each instance. HISM removes by swapping the last element.
	TMap<FString,TArray<FIntPoint>> MeadowCells;
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> MeadowTiles;
	FIntPoint MeadowCentre = FIntPoint::ZeroValue;
	bool bHasMeadow = false;
	float GroundMist = 0.f;
	TMap<FIntPoint, TArray<FObstacle>> Trunks;
	float MaxTrunkRadius = 0.f;
	void AddTree(const FVector& P, float Radius, float CoverHeight=320.f);
	void BuildCity();
	void BuildLamps();
	void BuildPlants();
	void Block(const FVector& Centre, const FVector& Size, const FString& Material);
	/** Adds one instance of an imported model, or a simple shape of roughly the right size when it is missing. */
	void Place(const FString& Model, const TCHAR* Fallback, const FVector& FallbackSize, const FTransform& At, float CullDistance);
};

// Rivers get a depth with the water update. Until then every bed counts as dry.
template<class T> bool DBFlooded(const T& Land,const FVector& P,double Depth=25.)
{
	if constexpr(requires { Land.WaterDepth(P); }) return Land.WaterDepth(P)>Depth;
	else return false;
}
