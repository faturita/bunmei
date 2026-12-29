#ifndef RESOURCES_H
#define RESOURCES_H

#include <string.h>
#include <vector>
#include "shippable.h"

// How many FUNDAMENTAL RATES a faction has: the shares of a city's TRADE that endOfYear()
// converts into COINS, SCIENCE, CULTURE and LUXURY (Faction::rates, the /fundamental command).
//
// This is NOT the number of core resources, and confusing the two is how LUXURY's arrival
// wrote past the end of `float rates[4]` -- straight onto the Faction::song function pointer
// that sits after it. TRADE is the SOURCE of the conversion and FOOD/SHIELDS are not
// converted at all, so adding a core resource does not by itself add a rate. Every array and
// loop that touches rates uses this.
#define FUNDAMENTAL_RATES 4

enum CORE_RESOURCES {
    FOOD        = 0x00,
    SHIELDS     = 1,
    TRADE       = 2,
    COINS       = 3,
    SCIENCE     = 4,
    CULTURE     = 5,
    LUXURY      = 6
};

enum COMMODITIES
{
    copper     = 0x201,
    iron       = 0x202,
    silver     = 0x203,
    marble     = 0x204,
    furs       = 0x205,
    traan      = 0x206,
    gems       = 0x207,
    meat       = 0x208,
    horses     = 0x209,
    elephants  = 0x20a,
    silk       = 0x20b,
    wine       = 0x20c,
    spices     = 0x20d,
    gunpowder  = 0x20e,
    sugar      = 0x20f,
    tobacco    = 0x210,
    cotton     = 0x211,
    carbon     = 0x212,
    uranium    = 0x213,
    oil        = 0x214,
    litium     = 0x215,
    aluminium  = 0x216,
    helium_3   = 0x217
};

enum MFGOODS
{
    rum             = 0x301,
    cigars          = 0x302,
    tools           = 0x303,
    guns            = 0x304,
    textiles        = 0x305,
    steel           = 0x306,
    automobiles     = 0x307,
    plastics        = 0x308,
    pharmaceuticals = 0x309,
    electronics     = 0x30a,
    robotics        = 0x30b
};

class Resource
{ 
public:
    virtual ~Resource() {}
    Resource() {}
    Resource(int idnew, int amountnew) 
    {
        id = idnew;
        amount = amountnew;
    }

    int amount;
    public:
    int id;
};


class CoreResource : public Resource {
    public:
    char assetname[256];
    char name[256];

    CoreResource(int idnew, const char* assetnamenew, const char* namenew)
    {
        id = idnew;
        strcpy(assetname,assetnamenew);
        strcpy(name,namenew);
    }
};

class ShippableResource : public Resource, public Shippable {
    public:
    char assetname[256];
    char name[256];

    ShippableResource(int idnew, const char* assetnamenew, const char* namenew)
    {
        id = idnew;
        strcpy(assetname,assetnamenew);
        strcpy(name,namenew);
    }

    int getId() override { return id; }
    const char* getName() override { return name; }
};

class Commodity :  public ShippableResource {
    public:
    Commodity(int idnew, const char* assetnamenew, const char* namenew) : ShippableResource(idnew, assetnamenew, namenew) {}
};

class MfgGood : public ShippableResource {
    public:
    MfgGood(int idnew, const char* assetnamenew, const char* namenew) : ShippableResource(idnew, assetnamenew, namenew) {}
};

// @FIXME: Hardcode the list of resources, commodiies and manufactured goods.  This should be loaded from a file.
const int ALL_CORE_RESOURCES[] = {FOOD,SHIELDS,TRADE,COINS,SCIENCE,CULTURE, LUXURY};

// How many core resources there are, derived from the list above rather than written out, so
// a table sized by it cannot silently fall behind the enum. (It did: adding LUXURY left the
// production tables 6 wide, which quietly meant no tile could ever yield it.) Distinct from
// FUNDAMENTAL_RATES, which counts the TRADE conversion targets, not the resources.
const int CORE_RESOURCE_COUNT = (int)(sizeof(ALL_CORE_RESOURCES)/sizeof(ALL_CORE_RESOURCES[0]));

const int ALL_COMMODITIES[] = {copper, iron, silver, marble, furs, traan, gems, meat, horses, elephants, silk, wine, spices, gunpowder, sugar, tobacco, cotton, carbon, uranium, oil, litium, aluminium, helium_3};

const int ALL_MFG_GOODS[] = {rum, cigars, tools, guns, textiles, steel, automobiles, plastics, pharmaceuticals, electronics, robotics};

// Every shippable/tradable resource -- commodities first (ALL_COMMODITIES order), then mfg
// goods (ALL_MFG_GOODS order). Iterate this wherever both are handled the same way (city
// stockpile now keeps all three resource classes in one City::resources map; the id ranges
// never overlap so a plain `id >= rum` still tells a mfg good from a commodity).
const int ALL_COMMODITIES_AND_MFGGOODS[] = {
    copper, iron, silver, marble, furs, traan, gems, meat, horses, elephants, silk, wine,
    spices, gunpowder, sugar, tobacco, cotton, carbon, uranium, oil, litium, aluminium, helium_3,
    rum, cigars, tools, guns, textiles, steel, automobiles, plastics, pharmaceuticals, electronics, robotics
};

// What a city can convert into LUXURY (SPEC.md "Luxury" section), see engine.cpp:produceLuxury().
const int ALL_LUXURY_RESOURCES[] = {silver, gems, silk, spices, wine, textiles, rum, cigars};

// Display name of a commodity or mfg good (README.md spelling), e.g. for the market screen.
inline const char* resourceName(int id)
{
    switch (id)
    {
        case copper:          return "Copper";
        case iron:            return "Iron";
        case silver:          return "Silver";
        case marble:          return "Marble";
        case furs:            return "Furs";
        case traan:           return "Traan";
        case gems:            return "Gems";
        case meat:            return "Meat";
        case horses:          return "Horses";
        case elephants:       return "Elephants";
        case silk:            return "Silk";
        case wine:            return "Wine";
        case spices:          return "Spices";
        case gunpowder:       return "Gunpowder";
        case sugar:           return "Sugar";
        case tobacco:         return "Tobacco";
        case cotton:          return "Cotton";
        case carbon:          return "Carbon";
        case uranium:         return "Uranium";
        case oil:             return "Oil";
        case litium:          return "Litium";
        case aluminium:       return "Aluminium";
        case helium_3:        return "Helium-3";
        case rum:             return "Rum";
        case cigars:          return "Cigars";
        case tools:           return "Tools";
        case guns:            return "Guns";
        case textiles:        return "Textiles";
        case steel:           return "Steel";
        case automobiles:     return "Automobiles";
        case plastics:        return "Plastics";
        case pharmaceuticals: return "Pharmaceuticals";
        case electronics:     return "Electronics";
        case robotics:        return "Robotics";
        default:              return "Unknown";
    }
}

#endif // RESOURCES_H