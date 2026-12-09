#ifndef TESTCASE_010_H
#define TESTCASE_010_H

#include "testcase.h"

// The Dependency Evaluation Engine (dee.h): contexts, register/verify/unregister, the /enable
// teletype command and RegisterDependencyOrder's checks.
class TestCase_010 : public TestCase
{
public:
    TestCase_010();
    virtual ~TestCase_010();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_010_H
