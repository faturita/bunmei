#ifndef TESTCASE_030_H
#define TESTCASE_030_H

#include "testcase.h"

// The World Model (mapmodel.h): spheroid steps, a key move across the seam is a real step (and a
// battle), and an order outside the World Model is refused.
class TestCase_030 : public TestCase
{
public:
    TestCase_030();
    virtual ~TestCase_030();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_030_H
