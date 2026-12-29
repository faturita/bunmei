#ifndef TESTCASE_045_H
#define TESTCASE_045_H

#include "testcase.h"

// Stable: one horse makes two, and VETERAN_RIDER gives the RIDERS built in its city attack +50%.
class TestCase_045 : public TestCase
{
public:
    TestCase_045();
    virtual ~TestCase_045();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_045_H
