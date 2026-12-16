#ifndef TESTCASE_023_H
#define TESTCASE_023_H

#include "testcase.h"

// Trade without a screen: an AI faction's Transports load, travel, sell, buy and unload with orders
// only, and cargo orders that break the rules are refused.
class TestCase_023 : public TestCase
{
public:
    TestCase_023();
    virtual ~TestCase_023();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_023_H
