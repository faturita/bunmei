#ifndef TESTCASE_056_H
#define TESTCASE_056_H

#include "testcase.h"

// The engine decides nothing for an AI: emissaries and refused units are its own business.
class TestCase_056 : public TestCase
{
public:
    TestCase_056();
    virtual ~TestCase_056();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_056_H
