#ifndef TESTCASE_008_H
#define TESTCASE_008_H

#include "testcase.h"

// Worker land improvements (bunmei's TC022, TC024, TC027, TC038, TC039): the keys push the
// Build orders, which check the tile; the work takes several turns (processWork()); a click
// interrupts it; a built improvement is not built twice.
class TestCase_008 : public TestCase
{
public:
    TestCase_008();
    virtual ~TestCase_008();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_008_H
