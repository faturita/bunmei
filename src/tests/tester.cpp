/* tester.cpp -- drives one testcase inside the real game (bunmei's tests/tester.cpp).
 *
 * @NOTE: The testcase build links bunmei2.cpp (the game's main, window and update()) with THIS
 *   file instead of gamekernel.cpp.  So these are the engine hooks: initMap() does nothing
 *   (the testcase builds its own world in init()), and worldStep() runs the game's update()
 *   and then lets the testcase check the result.
 *   Exit codes are bunmei's, inverted against the shell convention: passed = exit(1), failed = exit(0).
 *
 * Usage: make testcase TC=001 && ./testcase -d -nointro
 */
#include <stdio.h>
#include <stdlib.h>

#include "../gamekernel.h"
#include "testcase.h"

extern int year;

TestCase *t = NULL;

void update(int value);         // Will be linked with bunmei2.cpp's update().

// Testcases build their own world in TestCase::init().
void initMap()
{

}

// Test cases never load a saved game.
void loadWorldModelling()
{

}

void initWorldModelling()
{
    year = -4000;

    t = pickTestCase(0);

    t->init();
}

long unsigned timer = 0;

void worldStep(int value)
{
    timer++;
    update(value);

    long unsigned starttime = 200;

    // @NOTE: bunmei posts this to the game's message log; bunmei2 has no messages yet.
    if (timer == starttime)
    {
        printf("TC%03d: %s\n", t->number(), t->title().c_str());
    }

    t->check(timer);

    if (t->done())
    {
        if (t->passed())
        {
            printf("Test Passed\n");
            exit(1);
        }
        else
        {
            printf("Test Failed: %s\n", t->failedMessage().c_str());
            exit(0);
        }
    }
}
