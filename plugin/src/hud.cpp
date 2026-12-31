// The bottom bar, laid out like Fallout 1's and drawn in Fallout 3's HUD style: a message log, the
// action points as a row of lights, health, the weapon in hand, and buttons for the inventory, the
// character sheet, the map and for ending a turn. The game's own HUD parts are not drawn. Its layout is in the HUD's menu
// file (the "IsoBar" block that tools/build_menus.py adds to hud_main_menu.xml); this file fills it
// and handles the mouse on it. Positions are read back from the layout, so they live in one place.
#include "iso.h"
#include "screen.h"
#include "fose/GameTiles.h"
#include "fose/GameMenus.h"
#include "fose/GameInterface.h"
#include <deque>
#ifdef GAME_NV
#include <algorithm>
#include "travel_view.h"
#include "travel_world.h"
#include "fose/GameExtraData.h"
#endif
#include <set>
#include <map>
#include <vector>

// Engine: HUD menu object 0x010762B4 (its root tile at +4), Tile::GetValue 0x00BECF40 (see main.cpp).
static Tile* HudRoot()
{
	UInt8* hud = *(UInt8**)G(0x010762B4, 0x011D96C0);
	return hud ? *(Tile**)(hud + 4) : nullptr;
}

// The optional Fallout 1-style interface, a separate download: metal pictures alone in
// Data\textures\interface\isometric\classic. With them there the HUD file's metal blocks (IsoBarClassic,
// IsoAimClassic, IsoHeadClassic; their children have the plain ones' names) are used in place of the plain
// ones; deleting the folder brings the plain look back. Looked for once, at the first use.
bool Classic()
{
	static int found = -1;
	if (found < 0)
	{
		found = GetFileAttributesA((g_gameDir + "Data\\textures\\interface\\isometric\\classic\\bar.dds").c_str()) != INVALID_FILE_ATTRIBUTES;
		Log("hud: Fallout 1-style interface add-on %s", found ? "found: the metal bar, aim panel and head frame" : "not installed");
	}
	return found != 0;
}

static Tile* Bar()
{
	Tile* root = HudRoot();
	return root ? root->GetChild(Classic() ? "IsoBarClassic" : "IsoBar") : nullptr;
}

static Tile* Aim()
{
	Tile* root = HudRoot();
	return root ? root->GetChild(Classic() ? "IsoAimClassic" : "IsoAim") : nullptr;
}

// Fallout 3's own HUD parts that the bar replaces are not drawn while the mode is on: the health bar
// with its compass, the action point bar with the ammunition count, the "E) Open" prompt, the
// enemy's health bar, the crosshair, and the sneak, radiation and experience meters (the bar
// shows SNEAK and RAD, and its log reports experience gained). Called every frame just before the menus are drawn. It sets the "not drawn"
// bit of each part's scene node (tile +0x2C, node flags +0x30); the parts' own "visible" values are
// left alone, because on these the game keeps flags in them (seen with "!hudtree").
static float Trait(Tile* tile, UInt32 id);

void HudBeforeDraw()
{
	static bool hiding = false;
	Tile* root = HudRoot();
	if (!root) return;
	if (Tile* hint = root->GetChild("IsoFpHint"))
		if (hint->GN(niNode, node) && Trait(hint, kTileValue_visible) != 0)
			*(UInt32*)((UInt8*)hint->GN(niNode, node) + 0x30) &= ~1u;
	if (!g_iso && !hiding) return;
	// From DDTIcon on, New Vegas's own (damage threshold icons by the old bars, the ammo type, the condition arrows);
	// its hardcore needs (HardcoreMode) stay, the bar has no place for them. The icons and the ammo type come back
	// as their visible trait has them (shown only now and then); the older parts have no such trait in the file.
	int i = 0;
	for (const char* name : { "HitPoints", "ActionPoints", "Info", "EnemyHealth", "ReticleCenter", "SneakMeter", "RadiationMeter", "XPMeter",
		"CNDArrows", "DDTIcon", "DDTIconAP", "DDTIconEnemy", "DDTIconEnemyAP", "AmmoTypeLabel" })
	{
		Tile* part = root->GetChild(name);
		UInt8* node = part ? (UInt8*)part->GN(niNode, node) : nullptr;
		if (++i, !node) continue;
		UInt32* flags = (UInt32*)(node + 0x30);
		*flags = g_iso || i > 9 && Trait(part, kTileValue_visible) == 0 ? *flags | 1 : *flags & ~1u;
	}
	// Opening the Pip-Boy sets the same bit on the bar's node, and the game only clears it again some
	// seconds after the Pip-Boy has closed (logged 2026-11-18: flags 8000E -> 8000F, traits unchanged).
	// Only while the bar is meant to be seen: hiding it (visible 0) sets the same bit.
	Tile* bar = g_iso ? Bar() : nullptr;
	if (bar && bar->GN(niNode, node) && Trait(bar, kTileValue_visible) != 0) *(UInt32*)((UInt8*)bar->GN(niNode, node) + 0x30) &= ~1u;
	hiding = g_iso;
	// The quest pop-ups and the place name go to the bar's log (HudCornerTick), as Fallout 1 printed
	// them there: their corners are not drawn while the mode is on.
	// So does the game's message box ("Messages"): most messages are caught before they reach it
	// (main.cpp's OnUIMessage), but some arrive another way ("Raider Torso Crippled", with the Vault Boy).
	// Over a Pip-Boy page the bar is hidden, and the box is left to the game.
	static bool cornersHidden = false;
	bool page = MenuVisible(kMenuType_Inventory) || MenuVisible(kMenuType_Stats) || MenuVisible(kMenuType_Map);
	for (const char* name : { "QuestReminder", "Region_Location", "Messages" })
	{
		Tile* corner = root->GetChild(name);
		if (corner && corner->GN(niNode, node) && (g_iso || cornersHidden))
		{
			bool hide = g_iso && !(page && !strcmp(name, "Messages"));
			UInt32* flags = (UInt32*)((UInt8*)corner->GN(niNode, node) + 0x30);
			*flags = hide ? *flags | 1 : *flags & ~1u;
		}
	}
	cornersHidden = g_iso;
}

// What the game's hidden parts would have shown: health as numbers, and the weapon in hand with its
// ammunition count, which is read from the game's own (hidden) text so that it is exactly what the
// game would show.
static std::string Stats(std::string* weapon)
{
	TESObjectREFR* player = PlayerCharacter::GetSingleton();
	Tile* root = HudRoot();
	if (!player || !root) return "";
	char text[64];
	float health = ActorValue(player, 16), share = (float)Condition("GetHealthPercentage", player);
	sprintf(text, "HP %.0f/%.0f  AC %d", health, share > 0.01f ? health / share : health, CombatPlayerAC());
	std::string stats = text;
	*weapon = CombatWeaponName(player).substr(0, 16);
	if (Tile* points = root->GetChild("ActionPoints"))
		for (tList<Tile::ChildNode>::Iterator it = points->childList.Begin(); !it.End(); ++it)
		{
			Tile::Value* value = *it && it->child ? it->child->GetValue(kTileValue_string) : nullptr;
			Tile::Value* shown = value ? it->child->GetValue(kTileValue_visible) : nullptr;
			if (value && value->str && strchr(value->str, '/') && (!shown || shown->num != 0))
				*weapon += std::string(" ") + value->str;
		}
	char cost[32];
	sprintf(cost, "  (%.0f AP)", CombatAttackAP(player));	// Fallout 1's hand slot showed what using it cost
	*weapon += cost;
	return stats;
}

// Rounds the player has for the weapon in hand, in it and in reserve together, from the same hidden
// text ("8/36"); -1 when the game shows no count (fists, a blade).
int HudAmmo()
{
	Tile* root = HudRoot();
	Tile* points = root ? root->GetChild("ActionPoints") : nullptr;
	if (!points) return -1;
	for (tList<Tile::ChildNode>::Iterator it = points->childList.Begin(); !it.End(); ++it)
	{
		Tile::Value* value = *it && it->child ? it->child->GetValue(kTileValue_string) : nullptr;
		Tile::Value* shown = value ? it->child->GetValue(kTileValue_visible) : nullptr;
		int loaded = 0, reserve = 0;
		if (value && value->str && (!shown || shown->num != 0) && sscanf(value->str, "%d/%d", &loaded, &reserve) == 2) return loaded + (std::max)(reserve, 0);	// the reserve can read negative ("12/-12" after the rounds were taken away by script)
	}
	return -1;
}

static float Trait(Tile* tile, UInt32 id) { return ((float (__thiscall*)(Tile*, UInt32))G(0x00BECF40, 0x00A011B0))(tile, id); }
static void SetNumber(Tile* tile, UInt32 id, float value) { CALL_MEMBER_FN(tile, SetFloatValue)(id, value, true); }

// Text is set only when it changes: the game lays the text out again on every set.
static void SetText(Tile* parent, const char* name, const std::string& text)
{
	static std::map<Tile*, std::string> shown;
	Tile* tile = parent->GetChild(name);
	if (!tile || shown.count(tile) && shown[tile] == text) return;
	shown[tile] = text;
	CALL_MEMBER_FN(tile, SetStringValue)(kTileValue_string, text.c_str(), true);
}

static std::deque<std::string> g_events;	// the last things that happened, newest last
// How many characters fit across the bar's log (about 700 units, up to the buttons) in the HUD's font.
// shortcut: a count of characters, not their real widths (the font is not monospaced): the limit leaves
// room for a line of wide letters. Measure the text if lines still run over or break too early.
static size_t BarChars() { return Classic() ? 40 : 44; }	// the metal bar's log screen is narrower (about 550 units)

// A message for the bar's log. One too long for the screen goes on to the next line, broken at a space
// (it ran on over the weapon's screen before, user 2026-11-23).
void HudLog(const char* text)
{
	static std::string last;
	if (last == text) return;
	last = text;
	std::string rest = text;
	// The game's texts use the typewriter's curly quotes and dashes (Windows-1252: "Dads holotapes"),
	// which the bar's fonts do not have: they drew as a box. Put as plain ones.
	for (char& c : rest)
	{
		unsigned char u = (unsigned char)c;
		c = u == 0x91 || u == 0x92 ? 39 : u == 0x93 || u == 0x94 ? 34 : u == 0x96 || u == 0x97 ? '-' : u == 0x85 ? '.' : c;	// 39, 34: the plain quotes
	}
	const size_t limit = BarChars();
	while (!rest.empty())
	{
		size_t cut = rest.size();
		if (cut > limit)
		{
			cut = rest.rfind(' ', limit);
			if (cut == std::string::npos || cut < limit / 2) cut = limit;	// one long word: cut it
		}
		g_events.push_back(rest.substr(0, cut));
		if (g_events.size() > 3) g_events.pop_front();
		rest.erase(0, rest.find_first_not_of(' ', cut) == std::string::npos ? rest.size() : rest.find_first_not_of(' ', cut));
	}
}

// The live line is one line: a name too long for it is shortened ("Sergeant Benja... - click to walk up
// and use"), and what is still too long is cut.
static std::string FitStatus(std::string status)
{
	const size_t limit = BarChars();
	if (status.size() <= limit) return status;
	size_t dash = status.find(" - ");
	if (dash != std::string::npos && status.size() - dash + 6 <= limit)
		return status.substr(0, limit - (status.size() - dash) - 3) + "..." + status.substr(dash);
	return status.substr(0, limit - 3) + "...";
}

static const char* g_pending = nullptr;	// a button's console line, run on the next tick

// A button of the bar and what it does. TapKey takes DirectInput key codes: 59 to 61 are F1 to F3,
// the game's own keys for the three Pip-Boy pages.
static const struct { const char* tile; const char* line; } kButtons[] = {
	{ "IsoBtnInv", "TapKey 60" },	// F2: items
	{ "IsoBtnCha", "TapKey 59" },	// F1: stats
	{ "IsoBtnMap", "TapKey 61" },	// F3: data, which opens on the maps
	{ "IsoBtnFirst", nullptr },		// switch to first person for tight navigation
	{ "IsoBtnEnd", nullptr },		// end the turn
};

// Mouse at (x, y) in window pixels, the window clientHeight pixels high. True when the cursor is on
// the bar, so that the click is not also a walk or attack order.
// Which of a panel's buttons is at (ux, uy) in interface units, lighting it up; -1 for none.
// *onPanel: the point is on the panel at all.
static int ButtonAt(Tile* panel, const std::vector<std::string>& names, float ux, float uy, bool* onPanel)
{
	float bx = ux - Trait(panel, kTileValue_x), by = uy - Trait(panel, kTileValue_y);
	*onPanel = Trait(panel, kTileValue_visible) != 0 && bx >= 0 && by >= 0
		&& bx <= Trait(panel, kTileValue_width) && by <= Trait(panel, kTileValue_height);
	int at = -1;
	for (size_t i = 0; i < names.size(); ++i)
	{
		Tile* tile = panel->GetChild(names[i].c_str());
		if (!tile) continue;
		float tx = bx - Trait(tile, kTileValue_x), ty = by - Trait(tile, kTileValue_y);
		bool over = *onPanel && Trait(tile, kTileValue_visible) != 0 && tx >= 0 && ty >= 0
			&& tx <= Trait(tile, kTileValue_width) && ty <= Trait(tile, kTileValue_height);
		if (Tile* glow = tile->GetChild("over"))	// the button lights up under the pointer
			if ((Trait(glow, kTileValue_alpha) != 0) != over) SetNumber(glow, kTileValue_alpha, over ? 70.0f : 0.0f);
		if (over) at = (int)i;
	}
	return at;
}

#ifdef GAME_NV
namespace {
constexpr int travelRows = 8;
struct Destination
{
	std::string name;
	TESObjectREFR* marker;
};
int travelPage;
UInt32 travelIds[travelRows], pendingTravel;
bool teleportPending;
UInt32 nearbyId, pendingEntry;
TravelStop stop;

TESObjectREFR* Arrival(TESObjectREFR* marker)
{
	// FNV ExtraLinkedRef (XLKR) holds the resolved REFR after BSExtraData.
	struct LinkedRef : BSExtraData { TESObjectREFR* target; };
	auto* link = reinterpret_cast<LinkedRef*>(marker->extraDataList.GetByType(0x51));
	auto* ref = link ? link->target : nullptr;
	return ref && ref->baseForm && ref->baseForm->refID == 0x3b ? ref : nullptr;
}

bool TravelMouse(float x, float y, bool pressed)
{
	auto* prompt = HudRoot()->GetChild("ClassicEntry");
	if (nearbyId && prompt && Trait(prompt, kTileValue_visible))
	{
		static const std::vector<std::string> entryButtons = { "EnterLocation" };
		bool over;
		int hit = ButtonAt(prompt, entryButtons, x, y, &over);
		if (pressed && hit == 0) pendingEntry = nearbyId;
		if (over) return true;
	}
	Tile* panel = HudRoot()->GetChild("ClassicTravel");
	if (!panel || !Trait(panel, kTileValue_visible)) return false;
	static const auto names = [] {
		std::vector<std::string> buttons = { "Previous", "Next" };
		for (int i = 0; i < travelRows; ++i)
		{
			buttons.push_back("Move" + std::to_string(i));
			buttons.push_back("Teleport" + std::to_string(i));
		}
		return buttons;
	}();
	bool inside;
	int button = ButtonAt(panel, names, x, y, &inside);
	if (pressed && button >= 0)
	{
		if (button < 2) travelPage += button ? 1 : -1;
		else
		{
			// Carry only the form ID from camera input to the next gameplay tick.
			pendingTravel = travelIds[(button - 2) / 2];
			teleportPending = button % 2 != 0;
		}
	}
	return inside;
}

bool TravelTick(bool show)
{
	UInt32 entry = pendingEntry;
	pendingEntry = nearbyId = 0;
	UInt32 request = pendingTravel;
	pendingTravel = 0;
	Tile* panel = HudRoot()->GetChild("ClassicTravel");
	auto* prompt = HudRoot()->GetChild("ClassicEntry");
	if (!panel)
	{
		if (prompt) SetNumber(prompt, kTileValue_visible, 0);
		stop = {};
		return false;
	}
	auto* player = PlayerCharacter::GetSingleton();
	RECT client;
	auto* cell = show && OnTravelMap(player) && CombatWalkBudget() < 0 &&
		GetGameClientRect(client) && client.bottom > 0 ? player->parentCell->worldSpace->cell : nullptr;
	bool local = cell && InTravelTown(player);
	static UInt32 previousCell;
	if (cell && cell->refID != previousCell) { travelPage = 0; previousCell = cell->refID; }
	std::vector<Destination> places;
	// The persistent cell contains map markers even outside the loaded grid.
	if (cell) for (auto node = cell->objectList.Head(); node; node = node->next)
	{
		auto* ref = node->data;
		if (!ref || !ref->baseForm || ref->baseForm->refID != 0x10) continue;
		auto* extra = reinterpret_cast<ExtraMapMarker*>(ref->extraDataList.GetByType(kExtraData_MapMarker));
		auto* name = extra && extra->data ? extra->data->fullName.name.m_data : nullptr;
		if (name && *name && (!local || Arrival(ref))) places.push_back({ name, ref });
	}
	// Re-resolve the town entrance so a save loaded on a section map can leave.
	// Legacy maps reserve local form 000E01 for the overworld.
	static UInt32 overworld, entrance;
	TESObjectREFR* exitMarker = nullptr;
	if (cell && !local) overworld = player->parentCell->worldSpace->refID;
	if (local)
	{
		auto* town = player->parentCell->worldSpace;
		UInt32 id = overworld ? overworld : ((town->refID & 0xff000000) | 0xe01);
		auto* form = LookupFormByID(id);
		auto* root = form && form->typeID == kFormType_TESWorldSpace ? static_cast<TESWorldSpace*>(form) : nullptr;
		// The source persistent cell can detach after MoveToMarker.
		auto* saved = entrance ? LookupFormByID(entrance) : nullptr;
		if (saved && saved->typeID == kFormType_TESObjectREFR)
		{
			auto* ref = static_cast<TESObjectREFR*>(saved);
			auto* target = ref->baseForm && ref->baseForm->refID == 0x10 ? Arrival(ref) : nullptr;
			if (target && target->parentCell && target->parentCell->worldSpace == town) exitMarker = ref;
		}
		if (!exitMarker && root && root->cell && root->str0C0.m_data && IsOverworld(root->str0C0.m_data))
			for (auto node = root->cell->objectList.Head(); node; node = node->next)
			{
				auto* ref = node->data;
				if (!ref || !ref->baseForm || ref->baseForm->refID != 0x10) continue;
				auto* target = Arrival(ref);
				if (target && target->parentCell && target->parentCell->worldSpace == town)
				{
					exitMarker = ref;
					break;
				}
			}
		if (exitMarker) places.push_back({ "Back to Overworld", exitMarker });
	}
	float radius = prompt && cell && !local ? TravelEntryRadius() : 0.f;
	if (stop.ready(radius > 0, player ? player->posX : 0, player ? player->posY : 0, GetTickCount()))
	{
		TravelNearest nearest(radius);
		const Destination* selected = nullptr;
		for (const auto& place : places)
		{
			auto* ref = place.marker;
			if (!Arrival(ref)) continue;
			nearest.consider(ref->refID, ref->posX - player->posX, ref->posY - player->posY);
			if (nearest.id == ref->refID) selected = &place;
		}
		if (selected)
		{
			nearbyId = nearest.id;
			SetNumber(prompt, kTileValue_x, (MenuWidth(client) - Trait(prompt, kTileValue_width)) / 2);
			if (auto* button = prompt->GetChild("EnterLocation"))
				SetText(button, "label", "Enter Location  -  " + selected->name);
		}
	}
	if (prompt) SetNumber(prompt, kTileValue_visible, nearbyId != 0);
	// Recheck the exact displayed target after input, including distance and motion.
	if (entry && entry == nearbyId) { request = entry; teleportPending = true; }
	SetNumber(panel, kTileValue_visible, places.empty() ? 0.f : 1.f);
	if (places.empty()) return false;
	std::sort(places.begin(), places.end(), [](const Destination& a, const Destination& b) {
		int order = _stricmp(a.name.c_str(), b.name.c_str());
		return order ? order < 0 : a.marker->refID < b.marker->refID;
	});
	int last = ((int)places.size() - 1) / travelRows;
	travelPage = std::clamp(travelPage, 0, last);
	int first = travelPage * travelRows;
	int count = (std::min)(travelRows, (int)places.size() - first);
	SetNumber(panel, kTileValue_x, MenuWidth(client) - Trait(panel, kTileValue_width) - 24);
	SetNumber(panel, kTileValue_height, 36.f + count * 38);
	std::string title = local ? "Sections" : "Locations";
	SetText(panel, "Title", last ? title + "  " + std::to_string(travelPage + 1) + "/" + std::to_string(last + 1) : title);
	if (auto* prev = panel->GetChild("Previous")) SetNumber(prev, kTileValue_visible, travelPage > 0);
	if (auto* next = panel->GetChild("Next")) SetNumber(next, kTileValue_visible, travelPage < last);
	for (int i = 0; i < travelRows; ++i)
	{
		travelIds[i] = i < count ? places[first + i].marker->refID : 0;
		for (std::string action : { "Move", "Teleport" })
		{
			auto* button = panel->GetChild((action + std::to_string(i)).c_str());
			if (!button) continue;
			SetNumber(button, kTileValue_visible, i < count && !(local && action == "Move"));
			if (i < count)
			{
				bool enter = action == "Teleport" && Arrival(places[first + i].marker);
				auto& place = places[first + i];
				SetText(button, "label", place.marker == exitMarker ? place.name : (enter ? "Enter" : action) + "  " + place.name);
			}
		}
	}
	if (request) for (auto& place : places)
		if (place.marker->refID == request)
		{
			if (local && !teleportPending) break;
			auto* target = place.marker == exitMarker ? exitMarker :
				(local || teleportPending) ? Arrival(place.marker) : nullptr;
			if (entry && !target) break;
			if (!local && target) entrance = place.marker->refID;
			nearbyId = 0;
			stop = {};
			if (prompt) SetNumber(prompt, kTileValue_visible, 0);
			ClassicTravel(player, target ? target : place.marker, target || teleportPending);
			break;
		}
	return true;
}
}

bool PickTravelDestination(PlayerCharacter* player, float x, float y)
{
	auto* cell = player->parentCell->worldSpace->cell;
	if (!cell) return false;
	UInt32 best = 0;
	float nearest = 0;
	for (auto node = cell->objectList.Head(); node; node = node->next)
	{
		auto* ref = node->data;
		if (!ref || !ref->baseForm || ref->baseForm->refID != 0x10 || !Arrival(ref)) continue;
		// NVBridge draws a 48-unit cube at four times reference scale.
		float dx = x - ref->posX, dy = y - ref->posY, half = 96 * ref->scale;
		if (dx < -half || dx > half || dy < -half || dy > half) continue;
		float d = dx * dx + dy * dy;
		if (!best || d < nearest) { best = ref->refID; nearest = d; }
	}
	if (!best) return false;
	pendingTravel = best;
	teleportPending = true;
	return true;
}
#endif

static float g_clientHeight = 720;	// window height in pixels, last seen by the mouse code
static const int kAimRows = 6;

bool HudMouse(float x, float y, float clientHeight, bool pressed)
{
	Tile* bar = g_iso ? Bar() : nullptr;
	if (!bar || clientHeight <= 0) return false;
	g_clientHeight = clientHeight;
	float units = 960 / clientHeight;	// the interface is laid out 960 units high
	// The aimed-shot panel, while it is open, takes every click: a body part fires, anywhere else closes it.
	Tile* aim = Aim();
	if (aim && Trait(aim, kTileValue_visible) != 0)
	{
		static std::vector<std::string> rows;
		if (rows.empty()) for (int i = 0; i < kAimRows; ++i) rows.push_back("IsoAimRow" + std::to_string(i));
		bool onPanel;
		int row = ButtonAt(aim, rows, x * MenuScaleX(), y * units, &onPanel);
		if (pressed && row >= 0) CombatAimChoose(row);
		else if (pressed) CombatAimCancel();
		return true;
	}
	#ifdef GAME_NV
	if (TravelMouse(x * MenuScaleX(), y * units, pressed)) return true;
#endif
	if (Trait(bar, kTileValue_visible) == 0) return false;
	static std::vector<std::string> names;
	if (names.empty()) for (const auto& button : kButtons) names.push_back(button.tile);
	bool onBar;
	int at = ButtonAt(bar, names, x * MenuScaleX(), y * units, &onBar);
	if (at >= 0 && pressed)
	{
		if (kButtons[at].line) g_pending = kButtons[at].line;
		else if (!strcmp(kButtons[at].tile, "IsoBtnFirst")) IsoToggleFirstPerson(true);
		else CombatEndTurn();
	}
	return onBar;
}

// Buttons under a flat Pip-Boy page for its three pages: another page is one click away instead of closing
// the Pip-Boy and opening it again (user, 2026-12-17). The game draws no HUD over a page, so they are their
// own menu file (tools/build_menus.py), read into each page as it opens by the game's own XML reader
// (Tile::ReadXML 0x00BF37B0, the one FOSE's GameTiles.cpp names), into its GLOW_BRANCH. They press the
// pages' own keys, as the bar's buttons do. The open page's button has a box round it, the one under the
// pointer a fainter one. Hidden on the 3D Pip-Boy, which has its own buttons.
static void PipTabsTick()
{
	static const struct { const char* tile; UInt32 page; const char* line; } kTabs[] = {
		{ "IsoTabStats", kMenuType_Stats, "TapKey 59" }, { "IsoTabItems", kMenuType_Inventory, "TapKey 60" }, { "IsoTabData", kMenuType_Map, "TapKey 61" } };
	static bool wasDown = false;
	bool down = GetForegroundWindow() == g_hwnd && MouseButtonDown(VK_LBUTTON);
	bool pressed = down && !wasDown;
	wasDown = down;
	static Tile* failed = nullptr;	// the page the file could not be read into (not tried again, nor logged)
	for (const auto& page : kTabs)
	{
		Menu* menu = MenuVisible(page.page) ? (Menu*)InterfaceManager::GetMenuByType(page.page) : nullptr;
		Tile* root = menu ? (Tile*)menu->GN(tileMenu, tile) : nullptr;
		Tile* glow = root ? root->GetChild("GLOW_BRANCH") : nullptr;
		if (!glow) continue;
		Tile* tabs = glow->GetChild("IsoPipTabs");
		if (!tabs && g_flatPipboy && failed != glow)
		{
			((Tile* (__thiscall*)(Tile*, const char*))G(0x00BF37B0, 0x00A01B00))(glow, "Data\\Menus\\isometric\\pip_tabs.xml");
			tabs = glow->GetChild("IsoPipTabs");
			if (!tabs) failed = glow;
			Log("pip-boy: page buttons %s", tabs ? "read in" : "not read: Data\\Menus\\isometric\\pip_tabs.xml missing?");
		}
		if (!tabs) continue;
		if ((Trait(tabs, kTileValue_visible) != 0) != g_flatPipboy) SetNumber(tabs, kTileValue_visible, g_flatPipboy ? 1.0f : 0.0f);
		RECT client;
		POINT cursor;
		if (!g_flatPipboy || !GetGameClientRect(client) || client.bottom <= 0 || !GetCursorClientPos(cursor)) continue;
		float units = 960.0f / client.bottom;	// the page's place is in units of a screen 960 high (main.cpp's PlacePipboyPages)
		float bx = cursor.x * MenuWidth(client) / client.right - Trait(root, kTileValue_x) - Trait(glow, kTileValue_x) - Trait(tabs, kTileValue_x);
		float by = cursor.y * units - Trait(root, kTileValue_y) - Trait(glow, kTileValue_y) - Trait(tabs, kTileValue_y);
		for (const auto& tab : kTabs)
		{
			Tile* button = tabs->GetChild(tab.tile);
			if (!button) continue;
			float tx = bx - Trait(button, kTileValue_x), ty = by - Trait(button, kTileValue_y);
			bool over = tx >= 0 && ty >= 0 && tx <= Trait(button, kTileValue_width) && ty <= Trait(button, kTileValue_height);
			bool open = tab.page == page.page;
			float alpha = open ? 255.0f : over ? 120.0f : 0.0f;
			if (Tile* box = button->GetChild("box"))
				for (const char* side : { "top", "bottom", "left", "right" })
					if (Tile* line = box->GetChild(side))
						if (Trait(line, kTileValue_alpha) != alpha) SetNumber(line, kTileValue_alpha, alpha);
			if (over && pressed && !open)
			{
				Log("pip-boy: %s button", tab.tile);
				g_pending = tab.line;
			}
		}
	}
}

// The aimed-shot panel (the "IsoAim" block of the HUD file): shown while the combat code has it open.
static void AimPanelTick()
{
	Tile* panel = Aim();
	if (!panel) return;
	std::string title;
	std::vector<std::pair<std::string, int>> rows;
	bool open = g_iso && CombatAimPanel(&title, &rows);
	bool was = Trait(panel, kTileValue_visible) != 0;
	SetNumber(panel, kTileValue_visible, open ? 1.0f : 0.0f);
	if (!open) return;
	SetText(panel, "IsoAimTitle", title);
	float units = 960 / g_clientHeight;
	for (int i = 0; i < kAimRows; ++i)
	{
		Tile* row = panel->GetChild(("IsoAimRow" + std::to_string(i)).c_str());
		if (!row) continue;
		bool used = i < (int)rows.size();
		SetNumber(row, kTileValue_visible, used ? 1.0f : 0.0f);
		if (!used) continue;
		SetText(row, "part", rows[i].first);
		SetText(row, "hit", std::to_string(rows[i].second) + "%");
#ifdef CLASSIC_DIAGNOSTICS
		if (!was)	// for tests that drive the mouse: where each row is in the window
			Log("aim panel: row %d %s %d%% at %.0f %.0f", i, rows[i].first.c_str(), rows[i].second,
				(Trait(panel, kTileValue_x) + Trait(row, kTileValue_x) + Trait(row, kTileValue_width) / 2) / MenuScaleX(),
				(Trait(panel, kTileValue_y) + Trait(row, kTileValue_y) + Trait(row, kTileValue_height) / 2) / units);
#endif
	}
}

// The player's own ring, and in a fight on the player's turn a thin ring as far out as the action points
// left would carry them in a straight line (a walk round something costs more). main.cpp draws them on
// the floor. Only in a fight or while the highlight key is held (user, 2026-12-16).
static void RingTick(bool show)
{
	TESObjectREFR* player = PlayerCharacter::GetSingleton();
	float reach = CombatWalkBudget();	// game units; 0 on an enemy's turn, -1 outside a fight
	show = show && player && (reach >= 0 || HighlightKeyHeld() || Condition("IsInCombat", player) != 0);
	IsoRingWanted(show, show && reach > 34 ? reach : 0);
}

// Every tick: what the bar shows. status = the live line (whose turn it is, or what is under the cursor).
// The text a tile and its children show (visible ones only), in order. A run of one-letter children
// is one word drawn a letter at a time (the quest-added title types itself out): joined, not split.
static void ShownTexts(Tile* tile, std::vector<std::string>& out, int depth = 0)
{
	if (!tile || depth > 8) return;
	Tile::Value* shown = tile->GetValue(kTileValue_visible);
	if (shown && shown->num == 0) return;
	Tile::Value* text = tile->GetValue(kTileValue_string);
	if (text && text->str && text->str[0] && strcmp(text->str, " ")) out.push_back(text->str);
	std::string letters;
	for (tList<Tile::ChildNode>::Iterator it = tile->childList.Begin(); !it.End(); ++it)
	{
		if (!*it || !it->child) continue;
		std::vector<std::string> inner;
		ShownTexts(it->child, inner, depth + 1);
		Tile::Value* one = it->child->GetValue(kTileValue_string);
		if (inner.size() <= 1 && one && one->str && strlen(one->str) == 1)
		{
			// The letter tiles are kept from one title to the next: a shorter title leaves the longer
			// one's last letters in place with alpha 0 ("TAKE IT BACK! LIFE" after "THE WATERS OF LIFE").
			// So only letters that are showing count; a title fading in or out (all at 0) reads as nothing.
			Tile::Value* alpha = it->child->GetValue(kTileValue_alpha);
			if (!alpha || alpha->num > 0) letters.insert(0, one->str);	// the list runs last letter first
			continue;
		}
		if (!letters.empty()) { out.push_back(letters); letters.clear(); }
		out.insert(out.end(), inner.begin(), inner.end());
	}
	while (!letters.empty() && letters.back() == ' ') letters.pop_back();
	while (!letters.empty() && letters.front() == ' ') letters.erase(0, 1);
	if (!letters.empty()) out.push_back(letters);
}

// The quest pop-ups and the place name, to the bar's log: one line per corner ("Quest added: NAME"),
// logged once it has stayed the same for 0.7 s (the title types itself out first), and again only
// after it has gone.
static void HudCornerTick(Tile* root)
{
	struct Seen { DWORD since; bool logged; };
	static std::map<std::string, Seen> seen;
	DWORD now = GetTickCount();
	std::map<std::string, bool> lines;	// what is shown now; true = a quest reminder
	float ap, maxAP;
	bool playersTurn, fighting = CombatState(&ap, &maxAP, &playersTurn);
	bool page = MenuVisible(kMenuType_Inventory) || MenuVisible(kMenuType_Stats) || MenuVisible(kMenuType_Map);
	if (g_iso)
		for (const char* name : { "QuestReminder", "Region_Location", "Messages" })
			if (Tile* corner = strcmp(name, "Messages") || !page ? root->GetChild(name) : nullptr)
				for (tList<Tile::ChildNode>::Iterator it = corner->childList.Begin(); !it.End(); ++it)
				{
					std::vector<std::string> parts;
					if (*it && it->child) ShownTexts(it->child, parts);
					std::string line;
					for (const std::string& part : parts) line += (line.empty() ? "" : ": ") + part;
					// In a fight the combat code reports crippled limbs itself ("Raider's torso is crippled.").
					if (fighting && line.find("Crippled") != std::string::npos) continue;
					if (!line.empty()) lines[line] = !strcmp(name, "QuestReminder");
				}
	for (auto it = seen.begin(); it != seen.end();)
		it = lines.count(it->first) ? std::next(it) : seen.erase(it);
	for (const auto& shown : lines)
	{
		const std::string& line = shown.first;
		Seen& s = seen.insert({ line, Seen{ now, false } }).first->second;
		if (s.logged || now - s.since < 700) continue;
		s.logged = true;
		// Part of a line logged in the last 10 s (the title stays on after its "Quest added" heading goes).
		// A quest reminder is good for five minutes: with three objectives open the game shows them in
		// turn, each every 30 s, and they pushed everything else off the bar's four lines (Tranquility
		// Lane, 2026-11-24: "Find Dad." 52 times in an hour).
		static std::deque<std::pair<std::string, DWORD>> recent;	// line, good until
		for (auto it = recent.begin(); it != recent.end();) it = (int)(now - it->second) > 0 ? recent.erase(it) : std::next(it);
		bool repeat = false;
		for (auto& r : recent) repeat = repeat || r.first.find(line) != std::string::npos;
		if (repeat) continue;
		recent.push_back({ line, now + (shown.second ? 300000 : 10000) });
		Log("hud: corner text '%s'", line.c_str());
		HudLog(line.c_str());
	}
}

// ---- Speech over heads ---------------------------------------------------------------------------
// Fallout 1 wrote what people said in passing over their heads. The game has the words: with its
// general subtitles on, each such line goes to the HUD's Subtitles box ("justify_center_text", one line
// at a time). Each new line is taken from there and floated over its speaker ("IsoFloat0..3" in the HUD
// file) for a time that goes by its length; the game's own box is kept off screen. A line whose speaker
// is not found near by (a radio, an intercom) goes to the bar's log instead.
bool g_floatText = true;	// isometric.ini [Interface] FloatText
struct FloatLine { UInt32 speaker; std::string text; DWORD until; };
static FloatLine g_float[4];

// Who says it: the game writes "Name: words" for some lines and the bare words for others, so the one
// near by who is talking now (the game's own IsTalking), the name's owner first if there is a name.
static TESObjectREFR* Speaker(std::string* text)
{
	size_t colon = text->find(": ");
	std::string name = colon != std::string::npos && colon < 40 ? text->substr(0, colon) : "";
	TESObjectREFR* named = nullptr, *talking = nullptr;
	for (TESObjectREFR* a : NearbyActors())
	{
		// Within earshot only (2500 units): a loudspeaker's words were put over a captive 7000 units off who
		// happened to be talking, and showed nowhere (Project Purity, 2026-11-24).
		TESObjectREFR* player = PlayerCharacter::GetSingleton();
		if (hypotf(a->posX - player->posX, a->posY - player->posY) > 2500) break;	// nearest first: the rest are further
		bool isNamed = !name.empty() && name == RefName(a), talks = Condition("IsTalking", a) != 0;
		if (isNamed && talks) { named = a; break; }
		if (isNamed && !named) named = a;
		if (talks && !talking) talking = a;
	}
	if (named) text->erase(0, colon + 2);	// the name is over whose head it is
	return named ? named : name.empty() ? talking : nullptr;
}

void HudFloat(UInt32 speaker, const char* words)
{
	FloatLine* slot = &g_float[0];
	for (FloatLine& f : g_float)
	{
		if (f.speaker == speaker) { slot = &f; break; }
		if (f.until < slot->until) slot = &f;	// else the oldest
	}
	// Fallout 1 left a line up longer the longer it was.
	*slot = { speaker, words, GetTickCount() + (std::min)(9000UL, 2500UL + 60UL * (DWORD)strlen(words)) };
}

static void FloatTick(Tile* root, bool show)
{
	static bool asked = false;
	static float ownX = 0;
	static std::string last;
	Tile* box = root->GetChild("Subtitles");
	Tile* line = box ? box->GetChild("justify_center_text") : nullptr;
	DWORD now = GetTickCount();
	bool on = g_floatText && g_iso;
	// The game's setting "bGeneralSubtitles:GamePlay": its value byte, found through the name string as
	// the Pip-Boy one was (object 0x01075A24, set up at 0x00CE6710). The player's own choice is put back
	// when the mode goes off.
	UInt8* subtitles = (UInt8*)G(0x01075A28, 0x011D892C);
	static const UInt8 own = *subtitles;
	*subtitles = on ? 1 : own;
	// And "bDialogueSubtitles:GamePlay" (object 0x01075A30, set up at 0x00CE66F0): in a conversation
	// without a talking head the game's dialogue screen shows what the other one says only with it on.
	UInt8* dialogue = (UInt8*)G(0x01075A34, 0x011D8938);
	static const UInt8 ownDialogue = *dialogue;
	*dialogue = g_iso ? 1 : ownDialogue;
	if (on && !asked)
	{
		asked = true;
		if (box) ownX = Trait(box, kTileValue_x);
	}
	if (box && asked) SetNumber(box, kTileValue_x, on ? -5000.0f : ownX);
	Tile::Value* text = on && line ? line->GetValue(kTileValue_string) : nullptr;
	Tile::Value* visible = line ? line->GetValue(kTileValue_visible) : nullptr;
	std::string said = text && text->str && visible && visible->num != 0 ? text->str : "";
	while (!said.empty() && said.back() == ' ') said.pop_back();
	if (said != last)
	{
		last = said;
		if (!said.empty())
		{
			std::string words = said;
			TESObjectREFR* who = Speaker(&words);
			Log("float: '%s' by %08X %s", said.c_str(), who ? who->refID : 0, who ? RefName(who) : "(nobody near: to the bar)");
			if (!who) HudLog(said.c_str());
			else HudFloat(who->refID, words.c_str());
		}
	}
	RECT client;
	bool screen = show && on && GetGameClientRect(client) && client.bottom > 0;
	static int placedCount;	// lines placed this frame (see below)
	placedCount = 0;
	for (int i = 0; i < 4; ++i)
	{
		char name[16];
		sprintf(name, "IsoFloat%d", i);
		Tile* tile = root->GetChild(name);
		if (!tile) continue;
		FloatLine& f = g_float[i];
		TESForm* form = screen && f.speaker && (int)(f.until - now) > 0 ? LookupFormByID(f.speaker) : nullptr;
		TESObjectREFR* who = form ? (TESObjectREFR*)form : nullptr;
		UInt8* scene = who && who->parentCell == PlayerCharacter::GetSingleton()->parentCell ? SceneNode(who) : nullptr;
		POINT at;
		float top[3];
		if (scene)
		{
			// Over the head: the head bone if it has one, else twice the height of the bound's middle.
			UInt8* head = FindBone(scene, "Bip01 Head");
			float* bound = *(float**)(scene + 0x20);
			top[0] = who->posX; top[1] = who->posY;
			top[2] = head ? *(float*)(head + 0x94) + 22 : bound ? who->posZ + 2 * (bound[2] - who->posZ) : who->posZ + 120;
		}
		bool shown = scene && WorldToScreen(top, &at);
		char shadowName[24];
		sprintf(shadowName, "IsoFloatShadow%d", i);
		Tile* shadow = root->GetChild(shadowName);	// the same words in black, behind and a little down and right
		SetNumber(tile, kTileValue_visible, shown ? 1.0f : 0.0f);
		if (shadow) SetNumber(shadow, kTileValue_visible, shown ? 1.0f : 0.0f);
		if (!shown) { if (!form) f.speaker = 0; continue; }
		SetText(root, name, f.text);
		float units = 960.0f / client.bottom;
		float height = Trait(tile, kTileValue_height), x = at.x * MenuWidth(client) / client.right, y = at.y * units - height - 6;
		// Two speakers side by side: a line that would lie over one already placed this frame goes above it
		// (two Super Mutants' taunts printed over each other in Vault 87, 2026-11-24). Lines are centred and
		// at most 380 wide.
		static float placed[4][3];	// x, top, bottom of the lines placed so far this frame
		for (bool moved = true; moved;)
		{
			moved = false;
			for (int k = 0; k < placedCount; ++k)
				if (fabsf(placed[k][0] - x) < 380 && y < placed[k][2] + 2 && y + height > placed[k][1] - 2)
				{
					y = placed[k][1] - height - 4;
					moved = true;
				}
		}
		placed[placedCount][0] = x; placed[placedCount][1] = y; placed[placedCount][2] = y + height;
		++placedCount;
		SetNumber(tile, kTileValue_x, x);
		SetNumber(tile, kTileValue_y, y);
		if (shadow)
		{
			SetText(root, shadowName, f.text);
			SetNumber(shadow, kTileValue_x, x + 2);
			SetNumber(shadow, kTileValue_y, y + 2);
		}
	}
}

// The quest tracker under the minimap: the quest's name, its objective (a line in front, as a list),
// and how far its target is. The back and the lines follow the text's laid-out heights.
static void QuestLogTick(bool shown)
{
	Tile* log = HudRoot()->GetChild("IsoQuest");
	if (!log) return;
	std::string quest, objective;
	float distance;
	const float* box = MinimapBox();
	RECT client;
	shown = shown && g_questLog && box && MinimapObjective(&quest, &objective, &distance) && GetGameClientRect(client) && client.bottom > 0;
	SetNumber(log, kTileValue_visible, shown ? 1.0f : 0.0f);
	if (!shown) return;
	char far_[32] = "";
	if (distance >= 0)
		distance / 70 < 1000 ? sprintf(far_, "%.0f m", distance / 70) : sprintf(far_, "%.1f km", distance / 70000);
	SetText(log, "title", quest.empty() ? "Current objective" : quest);
	SetText(log, "goal", "- " + objective);
	SetText(log, "far", far_);
	Tile* title = log->GetChild("title"), *goal = log->GetChild("goal"), *away = log->GetChild("far");
	if (!title || !goal || !away) return;
	float y = 6 + Trait(title, kTileValue_height) + 4;
	SetNumber(goal, kTileValue_y, y);
	y += Trait(goal, kTileValue_height) + 2;
	SetNumber(away, kTileValue_y, y);
	float height = y + (far_[0] ? Trait(away, kTileValue_height) : 0) + 2;
	SetNumber(log, kTileValue_height, height);
	if (Tile* back = log->GetChild("back")) SetNumber(back, kTileValue_height, height);
	// Under the map, its right edge on the map's. Units: the screen is 960 high (as the bar's).
	float width = MenuWidth(client);
	SetNumber(log, kTileValue_x, box[2] * width - Trait(log, kTileValue_width));
	SetNumber(log, kTileValue_y, box[3] * 960 + 8);
}

void HudTick(const std::string& status)
{
	if (g_pending)
	{
#ifdef GAME_NV
		// New Vegas's Data page opens on the tab used last, Fallout 3's F3 on the map: the world map tab is set
		// first (InterfaceManager::SetMapPageNumber 0x0070B870; tabs 0 local map, 1 world map, ... 4 radio).
		if (!strcmp(g_pending, "TapKey 61")) ((void (__thiscall*)(void*, char))0x0070B870)(InterfaceManager::GetSingleton(), 1);
#endif
		RunConsoleLine(g_pending);
		g_pending = nullptr;
	}
	PipTabsTick();
	Tile* bar = Bar();
	if (!bar) return;
	HudCornerTick(HudRoot());
	// Their boxes sit where the bar is (the pause menu's Back and Defaults buttons too; the bar showed through
	// the container window's lower panels, Raven Rock's locker, 2026-11-24).
	bool talking = MenuVisible(kMenuType_Dialog) || MenuVisible(kMenuType_Barter) || MenuVisible(kMenuType_Container) || MenuVisible(kMenuType_Start)
		|| MenuVisible(kMenuType_LevelUp) || MenuVisible(kMenuType_CharGen)	// CharGen: Intense Training's attribute page
		// and these fill the screen with the HUD left on: the ring lay on the Overseer's terminal (2026-11-24)
		|| MenuVisible(kMenuType_Computers) || MenuVisible(kMenuType_Hacking) || MenuVisible(kMenuType_LockPick) || MenuVisible(kMenuType_Book)
		|| MenuVisible(kMenuType_RaceSex);	// the face editor (Pinkerton's surgery)
#ifdef GAME_NV
	// its own: a weapon's mods, then companion wheel, trait, crafting, slot machine, blackjack, roulette, caravan, traits (their numbers lay on the bar)
	talking |= MenuVisible(kMenuType_ItemMod);
	for (UInt32 type = kMenuType_CompanionWheel; type <= kMenuType_Trait; ++type) talking |= MenuVisible(type);
#endif
	bool town = false;
#ifdef GAME_NV
	town = g_iso && InTravelTown(PlayerCharacter::GetSingleton());
#endif
	SetNumber(bar, kTileValue_visible, g_iso && !town && !talking ? 1.0f : 0.0f);
	FloatTick(HudRoot(), !talking);
	if (Tile* head = Classic() ? HudRoot()->GetChild("IsoHeadClassic") : nullptr)	// the add-on's frame round the talking head
		SetNumber(head, kTileValue_visible, TalkActive() ? 1.0f : 0.0f);
	AimPanelTick();
	RingTick(g_iso && !town && !talking);
	bool tracker = g_iso && !talking && !MenuMode();
#ifdef GAME_NV
	if (TravelTick(tracker)) tracker = false;
#endif
	QuestLogTick(tracker);	// as the minimap; the Mod Configuration Menu keeps the HUD up behind it
	if (Tile* hint = HudRoot()->GetChild("IsoFpHint"))
	{
		bool showHint = IsoFirstPersonHint() && !talking
			&& !MenuVisible(kMenuType_Inventory) && !MenuVisible(kMenuType_Stats)
			&& !MenuVisible(kMenuType_Map) && !MenuVisible(kMenuType_Repair)
			&& !MenuVisible(kMenuType_Message);
		SetNumber(hint, kTileValue_visible, showHint ? 1.0f : 0.0f);
		RECT client;
		if (showHint && GetGameClientRect(client) && client.bottom > 0)
		{
			float width = MenuWidth(client);
			SetNumber(hint, kTileValue_x, width - Trait(hint, kTileValue_width) - 18.0f);
			SetNumber(hint, kTileValue_y, 16.0f);
		}
	}
	if (!g_iso) return;
	// The HUD's blocks are placed by the game's code, not by their layout, so the mod places its own: the
	// bar at the bottom middle, and the aim panel a little above the middle. Units: the screen is 960
	// high and as wide as the window's shape says.
	RECT client;
	if (GetGameClientRect(client) && client.bottom > 0)
	{
		float width = MenuWidth(client);
		SetNumber(bar, kTileValue_x, (width - Trait(bar, kTileValue_width)) / 2);
		SetNumber(bar, kTileValue_y, 960 - Trait(bar, kTileValue_height) - 14);
		if (Tile* aim = Aim())
		{
			SetNumber(aim, kTileValue_x, (width - Trait(aim, kTileValue_width)) / 2);
			SetNumber(aim, kTileValue_y, (960 - Trait(aim, kTileValue_height)) / 2 - 60);
		}
	}

	// Three lines of events, the newest at the bottom, and under them the live line.
	char name[16];
	for (int i = 0; i < 3; ++i)
	{
		int at = (int)g_events.size() - 3 + i;
		sprintf(name, "IsoBarLine%d", i);
		SetText(bar, name, at >= 0 ? g_events[at] : "");
	}
	SetText(bar, "IsoBarStatus", FitStatus(status));
	std::string weapon;
	SetText(bar, "IsoBarStats", Stats(&weapon));
	SetText(bar, "IsoBarWeapon", weapon);

	// What the hidden sneak, radiation and experience meters told: SNEAK and RAD at the right of the
	// live line, and a log line for experience gained. Actor values: 24 experience, 54 rads.
	// Nothing is logged across a load (interface manager +0xC is 4 while loading).
	TESObjectREFR* player = PlayerCharacter::GetSingleton();
	UInt8* manager = *(UInt8**)G(0x01075B24, 0x011D8A80);
	static float lastXP = -1;
	if (!player || !manager || *(int*)(manager + 0xC) == 4) lastXP = -1;
	else
	{
		float xp = ActorValue(player, 24), rads = ActorValue(player, 54);
		char flags[40] = "";
		if (Condition("IsSneaking", player) != 0) strcat(flags, "SNEAK ");
		if (rads >= 1) sprintf(flags + strlen(flags), "RAD %.0f", rads);
		SetText(bar, "IsoBarFlags", flags);
		if (lastXP >= 0 && xp > lastXP)
		{
			char line[48];
			sprintf(line, "You gain %.0f experience points.", xp - lastXP);
			HudLog(line);
		}
		lastXP = xp;
	}

	float ap = 0, maxAP = 0;
	bool playersTurn = false, fighting = CombatState(&ap, &maxAP, &playersTurn);
	if (Tile* row = bar->GetChild("IsoBarAP"))
	{
		SetNumber(row, kTileValue_visible, fighting ? 1.0f : 0.0f);
		for (int i = 0; i < 12; ++i)
		{
			sprintf(name, "IsoAP%d", i);
			Tile* light = row->GetChild(name);
			if (!light) continue;
			SetNumber(light, kTileValue_visible, i < (int)(maxAP + 0.5f) ? 1.0f : 0.0f);
			SetNumber(light, kTileValue_alpha, i < (int)ap ? 255.0f : 60.0f);	// lit while that point is still unspent
		}
	}
	if (Tile* end = bar->GetChild("IsoBtnEnd")) SetNumber(end, kTileValue_visible, fighting && playersTurn ? 1.0f : 0.0f);
}

#ifdef CLASSIC_DIAGNOSTICS
// Debug ("!hudtree"): the HUD's tiles with their text, to find where the game keeps what it shows.
static void DumpTile(Tile* tile, int depth)
{
	Tile::Value* text = tile->GetValue(kTileValue_string);
	Tile::Value* visible = tile->GetValue(kTileValue_visible);
	Log("hud:%*s%s%s%s visible %.0f", depth * 2 + 1, "", tile->name.m_data ? tile->name.m_data : "?",
		text && text->str && text->str[0] ? " = " : "", text && text->str ? text->str : "", visible ? visible->num : -1.0f);
	if (depth < 4)
		for (tList<Tile::ChildNode>::Iterator it = tile->childList.Begin(); !it.End(); ++it)
			if (*it && it->child) DumpTile(it->child, depth + 1);
}

void HudDumpTree()
{
	UInt8* hud = *(UInt8**)G(0x010762B4, 0x011D96C0);
	if (Tile* root = hud ? *(Tile**)(hud + 4) : nullptr) DumpTile(root, 0);
}
#endif
