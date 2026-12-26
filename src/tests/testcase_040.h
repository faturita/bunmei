#ifndef TESTCASE_040_H
#define TESTCASE_040_H

#include "testcase.h"

// saves/zulus6: a Zulu Galleon at peace with Augsburg buys Gunpowder
// (BuyResourceOrder, commerce screen).
class TestCase_040 : public TestCase
{
public:
    TestCase_040();
    virtual ~TestCase_040();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_040_H
