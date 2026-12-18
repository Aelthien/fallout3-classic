// Optional packs: ini switches for sets of files that are not this mod's own.
//
//   isometric.ini  [Sound] ClassicMusic=1    the "Classic Fallout Music" mod's tracks
//
// A pack's files are in Data\FOSE\Plugins\isometric_skins\<name>, laid out like Data. They are put
// into Data when the game starts and taken out again when the ini no longer asks for them. The game
// reads a menu's files when it first opens that menu, so this runs at plugin load.
// What was copied is listed in a record file next to the dll (first line: the pack's name). Only
// those copies are ever removed. A file that is already in Data, such as another interface mod's,
// is never overwritten; the music pack alone replaces the game's own files, and then the original
// is first moved aside (name + ".iso_original") and moved back when the pack is taken out.
#include "iso.h"
#include <fstream>

static const char* kAside = ".iso_original";

static void CopyTree(const std::string& from, const std::string& to, const std::string& rel, std::ofstream& list, bool replace)
{
	WIN32_FIND_DATAA found;
	HANDLE search = FindFirstFileA((from + rel + "*").c_str(), &found);
	if (search == INVALID_HANDLE_VALUE) return;
	do
	{
		std::string name = found.cFileName, target = to + rel + name;
		if (name == "." || name == "..") continue;
		if (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
		{
			CreateDirectoryA(target.c_str(), nullptr);
			CopyTree(from, to, rel + name + "\\", list, replace);
			continue;
		}
		// Moving aside fails when an original is already set aside; then the file is left alone below.
		if (replace) MoveFileA(target.c_str(), (target + kAside).c_str());
		if (CopyFileA((from + rel + name).c_str(), target.c_str(), TRUE))	// TRUE: fail if the file exists
			list << rel << name << "\n";
		else
			Log("skin: left Data\\%s%s alone (already there, or cannot be written)", rel.c_str(), name.c_str());
	} while (FindNextFileA(search, &found));
	FindClose(search);
}

// Makes Data hold the pack called wanted ("" = none), going by what the record says is there now.
static void ApplyPack(const std::string& gameDir, const char* wanted, const char* record, bool replace)
{
	std::string plugins = gameDir + "Data\\FOSE\\Plugins\\", listPath = plugins + record;
	std::string current, line;
	std::vector<std::string> files;
	{
		std::ifstream list(listPath);
		std::getline(list, current);
		while (std::getline(list, line))
			if (!line.empty()) files.push_back(line);
	}
	if (_stricmp(current.c_str(), wanted) == 0)
	{
		// Already in: refresh the copies whose file in the pack is newer (a rebuilt font, say). CopyFile
		// keeps the source's time, so a refreshed copy is not copied again.
		// shortcut: a file added to the pack later only arrives when the pack is switched off and on.
		std::string from = plugins + "isometric_skins\\" + wanted + "\\";
		int refreshed = 0;
		for (const std::string& file : files)
		{
			WIN32_FILE_ATTRIBUTE_DATA source, copy;
			std::string s = from + file, d = gameDir + "Data\\" + file;
			if (GetFileAttributesExA(s.c_str(), GetFileExInfoStandard, &source) && GetFileAttributesExA(d.c_str(), GetFileExInfoStandard, &copy)
				&& CompareFileTime(&source.ftLastWriteTime, &copy.ftLastWriteTime) > 0 && CopyFileA(s.c_str(), d.c_str(), FALSE))
				++refreshed;
		}
		if (refreshed) Log("skin: %s: %d file(s) refreshed from the pack", wanted, refreshed);
		return;
	}

	for (const std::string& file : files)
	{
		std::string path = gameDir + "Data\\" + file;
		SetFileAttributesA(path.c_str(), FILE_ATTRIBUTE_NORMAL);	// a pack's file may be read-only, and then it would stay
		DeleteFileA(path.c_str());
		MoveFileA((path + kAside).c_str(), path.c_str());	// the original back, if one was set aside
	}
	DeleteFileA(listPath.c_str());
	if (!current.empty()) Log("skin: took out %s (%d files)", current.c_str(), (int)files.size());

	if (!wanted[0]) return;
	std::string from = plugins + "isometric_skins\\" + wanted + "\\";
	if (GetFileAttributesA(from.c_str()) == INVALID_FILE_ATTRIBUTES)
	{
		Log("skin: '%s' is asked for but Data\\FOSE\\Plugins\\isometric_skins\\%s does not exist", wanted, wanted);
		return;
	}
	std::ofstream list(listPath);
	list << wanted << "\n";
	CopyTree(from, gameDir + "Data\\", "", list, replace);
	Log("skin: put in %s", wanted);
}

void ApplySkin(const std::string& gameDir)
{
	std::string ini = gameDir + "Data\\FOSE\\Plugins\\isometric.ini";
	bool music = GetPrivateProfileIntA("Sound", "ClassicMusic", 0, ini.c_str()) != 0;
	// The game keeps its own interface and fonts: the Revelation skin and the classic font, which earlier
	// versions put in on request, are taken out if a record says they are still in Data.
	ApplyPack(gameDir, "", "isometric_skin_files.txt", false);
	ApplyPack(gameDir, "", "isometric_fonts_files.txt", false);
	ApplyPack(gameDir, music ? "ClassicMusic" : "", "isometric_music_files.txt", true);
}
