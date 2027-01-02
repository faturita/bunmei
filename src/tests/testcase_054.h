#ifndef TESTCASE_054_H
#define TESTCASE_054_H

#include "testcase.h"

// Irrigation, mines and railroads need Agriculture, Mining and Railroad.
class TestCase_054 : public TestCase
{
public:
    TestCase_054();
    virtual ~TestCase_054();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_054_H
