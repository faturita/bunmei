#ifndef TESTCASE_006_H
#define TESTCASE_006_H

#include "testcase.h"

// Messages and the HUD: welcomeFaction() posts the welcome message to every faction and plays
// the song of the human one only; message() formats; the HUD's message board keeps everything
// for bunmei's ~17 s and then trims it to 5.
class TestCase_006 : public TestCase
{
public:
    TestCase_006();
    virtual ~TestCase_006();

    virtual void init();
    virtual int check(int year);

    virtual std::string title();
    virtual int number();
};

#endif // TESTCASE_006_H
