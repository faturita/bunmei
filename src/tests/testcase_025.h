#ifndef TESTCASE_025_H
#define TESTCASE_025_H

#include "testcase.h"

// Ships and GoTo: leaving port, boarding at sea with GoTo, boarding in port only with BoardShipOrder
// ('B'), and leaving a docked ship.
class TestCase_025 : public TestCase
{
public:
    TestCase_025();
    virtual ~TestCase_025();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_025_H
