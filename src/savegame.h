#ifndef SAVEGAME_H
#define SAVEGAME_H

#include <istream>
#include <string>

void savegame(const char* filename);

// What the savegame header said about the file that produced it.
struct SaveGameInfo
{
    unsigned int savegameVersion = 0;   // the on-disk format version
    std::string  gameVersion;           // BUNMEI::version of the build that wrote it
};

// Opens `filename`, checks its magic, length and MD5, and refuses a format version this
// build does not speak; on success `data` holds the verified savegame DATA (the payload past
// its header) for the load* functions below to read through an istringstream.
//
// Returns false on ANY of those failures, having printed the reason. A caller that gets false
// must load nothing at all -- the point of the check is to avoid a half-applied world.
bool readSaveGame(const char* filename, std::string& data, SaveGameInfo& info);
// Replaces `factions` with the saved list (ids, turn order, next id). Right after the year,
// before anything that names a faction.
void loadFactions(std::istream& in);
// Restores every faction pair's diplomatic status. Right after loadFactions() and
// initDiplomacy(diplomacy, factions.nextId()), which sizes the table.
void loadDiplomacy(std::istream& in);
void loadCities(std::istream& in);
void loadUnits(std::istream& in);

// Restore the Dependency Evaluation Engine registry (world/faction/city scopes alike) and each
// faction's tech-graph progress. Called from gamekernel.cpp:loadWorldModelling() after the
// cities and units, in the order savegame() wrote them.
void loadDependencies(std::istream& in);
void loadTechnologies(std::istream& in);

// Restore each unit's passive state (fortified/sentried/automated with its destination), the
// improvement it was building -- restarted from full effort, the counters are not saved -- and
// everything aboard a Transport: boarded units are re-boarded by id, resource cargo is rebuilt.
void loadUnitStatus(std::istream& in);

// Restore the resources each city does not let itself use (City::useresource).
// A savegame written before this block existed just hits EOF and no-ops.
void loadDisabledResources(std::istream& in);

// Restore the units' Barracks and Stable bonuses (Unit::veteran(), Unit::veteranRider()).
// A savegame written before this block existed just hits EOF and no-ops.
void loadVeterans(std::istream& in);

// Restore each city's religions (City::religion, City::sourceof).
// Last block in the file, so a savegame written before it existed just hits EOF and no-ops.
void loadReligions(std::istream& in);
void loadCityTaxes(std::istream& in);


#endif // SAVEGAME_H