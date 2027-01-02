#pragma once

#include "CoreMinimal.h"

/** Every Blender model the crowd drawing uses. Each has a mesh called /Game/Models/SM_<name>. */
#define SCRAP_MODELS(X) \
	X(CrabBody) X(CrabLeg) X(Claw) X(MiteBody) X(MiteLeg) X(BruteBody) X(BruteArm) X(BruteLeg) X(TurretBody) X(RamBody) X(Wheel) \
	X(BombBody) X(DroneBody) X(Rotor) X(MedicBody) X(MortarBody) X(MortarBarrel) X(NestBody) X(BossBody) X(BossJaw) X(BossArm) X(BossTread) \
	X(CaroBase) X(CaroTop) X(CaroHorse) X(DredgeBody) X(DredgeArm) X(DredgeBucket) X(RexBody) X(RexHead) X(RexJaw) X(RexLeg) X(RexTail) \
	X(LordBody) X(LordHead) X(LordArm) X(LordLeg) X(LordCane) X(LordCase) X(ChickenBody) X(ChickenHead) X(ChickenLeg) X(Egg) \
	X(MagnetBody) X(MagnetHead) X(SawWheel) X(SawYoke) X(SirenBody) X(SirenLamp) X(BoilerBody) X(BoilerCrown) \
	X(BotBody) X(BotFoot) X(Char_Pip) X(Char_Bulwark) X(Char_Zipper) X(Char_Tallow) X(Char_Hoarder) X(Char_Fuse) X(Char_LoneGear) X(Char_Magpie) \
	X(Char_Octave) X(Char_Knuckles) X(Char_Tinker) X(Char_Gambit) X(Char_Matchbox) X(Char_Cooper) X(Char_Acres) X(Char_Sardine) X(Char_Leo) X(Char_Carter) X(Char_Sievert) X(Char_Chungus) X(Char_Soldier) X(Foot_Chungus) \
	X(Gun_Rifle) X(Gun_Smg) X(Gun_Shotgun) X(Gun_Sniper) X(Gun_Launcher) X(Gun_Welder) X(Gun_Saw) X(Gun_Flame) X(Gun_Fist) X(Gun_Needle) \
	X(Gun_Revolver) X(Gun_Minigun) X(Gun_Laser) X(Gun_Cooler) X(Gun_Bow) X(Gun_Hubcap) X(Gun_Rocket) \
	X(Gun_Wrench) X(Gun_Blade) X(Gun_Snips) X(Gun_Sledge) X(Gun_Chainsaw) X(Gun_Prod) X(Gun_Poker) X(Gun_Pan) X(Gun_Flail) X(Gun_Mallet) X(Gun_Drill) \
	X(BanditBody) X(SlinkerBody) X(RiotBody) X(RiotShield) X(OilerBody) X(LongshotBody) X(HatchBody) X(PinballBody) X(SentryBase) X(SentryHead) X(Mine) X(Hubcap) \
	X(SawBlade) X(FistHead) X(Shell) X(BoltDrop) X(RepairKit) X(ChunkGear) X(ChunkPlate) X(ChunkSpring) X(DataCenterBody) X(MysteryBox) \
	X(Gun_Eruptor) X(Gun_Ladle) X(Gun_Nuke) X(Gun_Gamma) X(Gun_FuelRod) X(Gun_Spanner) X(Gun_Plunger) X(NukeShell) X(Vent)

enum class EScrapModel : uint16
{
#define SCRAP_ENTRY(Name) Name,
	SCRAP_MODELS(SCRAP_ENTRY)
#undef SCRAP_ENTRY
	Count,
	None
};

/** The colours of one copy of a model. */
struct FScrapPaint
{
	FLinearColor Paint = FLinearColor(0.5f, 0.5f, 0.5f);
	FLinearColor Accent = FLinearColor(1.f, 0.75f, 0.1f);
	/** Above 0 turns it white, below 0 turns it green. */
	float Flash = 0.f;
	/** Brightness of eyes, furnaces and lamps. */
	float Glow = 1.1f;
};

/** Flat pictures drawn by M_ScrapLight and M_ScrapMark. The numbers match Content/Python/make_materials.py. */
enum class EScrapSprite : uint8 { Glow, Ring, Star, Scorch, Danger, Target, Flame, Smoke };

namespace ScrapModels
{
	const TCHAR* Name(EScrapModel Model);
	/** The model called Prefix + Id, or None. */
	EScrapModel Find(const FString& Name);
	class UStaticMesh* Load(const TCHAR* Name);
	/** The version made for a map, such as SM_Fire_CrabBody, or the normal one when there is none. */
	class UStaticMesh* LoadFor(const FString& Prefix, const TCHAR* Name);
}
