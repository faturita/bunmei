#ifndef TESTCASE_024_H
#define TESTCASE_024_H

#include "testcase.h"

// The treaty handshake (OfferTreatyOrder): two factions agree on the lower of their offers, or refuse,
// or let the offer expire; an AI answers when its turn starts, a human through the dialog.
class TestCase_024 : public TestCase
{
public:
    TestCase_024();
    virtual ~TestCase_024();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_024_H
