#ifndef TESTCASE_026_H
#define TESTCASE_026_H

#include "testcase.h"

// A ship that sinks takes its passengers with it, with a message and sounds/sink.wav; in its own
// port they are safe.
class TestCase_026 : public TestCase
{
public:
    TestCase_026();
    virtual ~TestCase_026();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_026_H
