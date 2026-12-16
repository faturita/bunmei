#ifndef TESTCASE_021_H
#define TESTCASE_021_H

#include "testcase.h"

// GoTo and the rules of entry: the path search obeys borders and enemies as moveUnit() does, an
// unarmed unit crosses empty hostile land, and a path is searched again when its next step closes.
class TestCase_021 : public TestCase
{
public:
    TestCase_021();
    virtual ~TestCase_021();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_021_H
