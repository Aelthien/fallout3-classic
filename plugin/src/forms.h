// Form types and tile values under one name for both games. FOSE and xNVSE spell them differently, and
// one name means two things: FOSE's kFormType_Creature is the creature base form (0x2B), xNVSE's is a
// creature reference (0x3C). The plugin uses only the kForm_ names below.
#pragma once
#include "fose/GameForms.h"
#include "fose/GameTiles.h"
#ifdef GAME_NV
enum : UInt8 {
	kForm_NPC = kFormType_TESNPC, kForm_Creature = kFormType_TESCreature,
	kForm_Reference = kFormType_TESObjectREFR, kForm_ACHR = kFormType_Character, kForm_ACRE = kFormType_Creature,
	kForm_Activator = kFormType_TESObjectACTI, kForm_TalkingActivator = kFormType_BGSTalkingActivator,
	kForm_Terminal = kFormType_BGSTerminal, kForm_Armor = kFormType_TESObjectARMO, kForm_Book = kFormType_TESObjectBOOK,
	kForm_Clothing = kFormType_TESObjectCLOT, kForm_Container = kFormType_TESObjectCONT, kForm_Door = kFormType_TESObjectDOOR,
	kForm_Light = kFormType_TESObjectLIGH, kForm_Misc = kFormType_TESObjectMISC, kForm_Static = kFormType_TESObjectSTAT,
	kForm_MoveableStatic = kFormType_BGSMovableStatic, kForm_Tree = kFormType_TESObjectTREE, kForm_Weapon = kFormType_TESObjectWEAP,
	kForm_Ammo = kFormType_TESAmmo, kForm_Key = kFormType_TESKey, kForm_AlchemyItem = kFormType_AlchemyItem,
	kForm_Note = kFormType_BGSNote, kForm_Faction = kFormType_TESFaction, kForm_Global = kFormType_TESGlobal,
	kForm_Quest = kFormType_TESQuest, kForm_EffectShader = kFormType_TESEffectShader,
	kForm_ImageSpaceModifier = kFormType_TESImageSpaceModifier,
};
using enum Tile::eTileValue;	// xNVSE keeps the tile values inside Tile
#else
enum : UInt8 {
	kForm_NPC = kFormType_NPC, kForm_Creature = kFormType_Creature,
	kForm_Reference = kFormType_Reference, kForm_ACHR = kFormType_ACHR, kForm_ACRE = kFormType_ACRE,
	kForm_Activator = kFormType_Activator, kForm_TalkingActivator = kFormType_TalkingActivator,
	kForm_Terminal = kFormType_Terminal, kForm_Armor = kFormType_Armor, kForm_Book = kFormType_Book,
	kForm_Clothing = kFormType_Clothing, kForm_Container = kFormType_Container, kForm_Door = kFormType_Door,
	kForm_Light = kFormType_Light, kForm_Misc = kFormType_Misc, kForm_Static = kFormType_Static,
	kForm_MoveableStatic = kFormType_MoveableStatic, kForm_Tree = kFormType_Tree, kForm_Weapon = kFormType_Weapon,
	kForm_Ammo = kFormType_Ammo, kForm_Key = kFormType_Key, kForm_AlchemyItem = kFormType_AlchemyItem,
	kForm_Note = kFormType_Note, kForm_Faction = kFormType_Faction, kForm_Global = kFormType_Global,
	kForm_Quest = kFormType_Quest, kForm_EffectShader = kFormType_EffectShader,
	kForm_ImageSpaceModifier = kFormType_ImageSpaceModifier,
};
#endif
