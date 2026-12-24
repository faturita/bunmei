#ifndef TESTCASE_038_H
#define TESTCASE_038_H

#include "testcase.h"

// A Worker's Clean ('L'): Swamp/Jungle -> Grassland, Forest -> Plains
// (BuildCleanOrder, BuildClean, cleanTile()).
class TestCase_038 : public TestCase
{
public:
    TestCase_038();
    virtual ~TestCase_038();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_038_H
