#ifndef TESTCASE_007_H
#define TESTCASE_007_H

#include "testcase.h"

// Diplomacy (bunmei's TC019, plus the dialog): land seizure, open borders and blocked entry per
// the DefCon table; first contact raises the peace offer; the dialog answers OfferTreatyOrder and the 'k' key
// can push SetDiplomacyOrder, which only accepts war.
class TestCase_007 : public TestCase
{
public:
    TestCase_007();
    virtual ~TestCase_007();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_007_H
