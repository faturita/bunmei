//  testcase_001.cpp
//  bunmei2
//
//  The infrastructure: a mapsize 1 world exists and the engine keeps ticking.  Passes after
//  TICKS_TO_PASS calls to worldStep(), so it also proves the 20 ms timer runs the engine.

#include <stdio.h>

#include "testcase_001.h"
#include "../mapgen.h"
#include "../tiles.h"

#define TICKS_TO_PASS 100

TestCase_001::TestCase_001()
{

}

TestCase_001::~TestCase_001()
{

}

int TestCase_001::number()
{
    return 1;
}

std::string TestCase_001::title()
{
    return std::string("Infrastructure: world generated and engine ticking");
}

void TestCase_001::init()
{
    generateMap(1);
}

int TestCase_001::check(int year)
{
    // Here 'year' is the tester's tick counter (bunmei passes the timer too).
    if (year < TICKS_TO_PASS)
        return 0;

    isdone = true;

    if (map.maxlon - map.minlon != 72 || map.maxlat - map.minlat != 48)
    {
        message = "mapsize 1 must be 72x48";
        return 0;
    }

    int land = 0, cells = 0;
    for (int lat = map.minlat; lat < map.maxlat; lat++)
        for (int lon = map.minlon; lon < map.maxlon; lon++)
        {
            cells++;
            if (map.peek(lat, lon).code == LAND) land++;
        }
    if (land == 0 || land == cells)
    {
        message = "the generated world must have both land and ocean";
        return 0;
    }

    // Longitude wraps (the map is a spheroid): one step east of the last column is the first one.
    if (&map.peek(0, map.maxlon) != &map.peek(0, map.minlon))
    {
        message = "longitude must wrap around";
        return 0;
    }

    printf("TC001: %d ticks, %d of %d cells are land.\n", TICKS_TO_PASS, land, cells);
    haspassed = true;
    return 1;
}

TestCase *pickTestCase(int testcase)
{
    return new TestCase_001();
}
