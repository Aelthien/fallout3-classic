#pragma once
#include <cstring>

inline bool IsOverworld(const char* id)
{
	return id && (!_stricmp(id, "ClassicOverworld") || !_stricmp(id, "FEOverworld"));
}

inline bool IsTownWorld(const char* id)
{
	return id && (!_strnicmp(id, "ClassicTown_", 12) || !_strnicmp(id, "FEMap_", 6) ||
		!_stricmp(id, "FEIronclad") || !_stricmp(id, "FEOldYork") ||
		!_stricmp(id, "FEFoundry") || !_stricmp(id, "FEMausoleum") || !_stricmp(id, "FEBoston"));
}

inline bool IsTravelSection(const char* id)
{
	return id && (!_strnicmp(id, "ClassicSection_", 15) ||
		(!strncmp(id, "FE", 2) && id[2] >= 'A' && id[2] <= 'Z' && !IsOverworld(id) && !IsTownWorld(id)));
}
