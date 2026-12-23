#ifndef TESTCASE_031_H
#define TESTCASE_031_H

#include "testcase.h"

// The tile info box: Ctrl+click on a map tile pops up its terrain, bioma, resources,
// improvements, ownership and culture share per faction (tileinfoui.cpp).
class TestCase_031 : public TestCase
{
public:
    TestCase_031();
    virtual ~TestCase_031();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_031_H
