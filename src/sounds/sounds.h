#ifndef SOUNDS_H
#define SOUNDS_H


#ifdef __linux
#define PLAYSOUNDCOMMAND "mpg321"
#elif __APPLE__
#define PLAYSOUNDCOMMAND "afplay"
#include <GLUT/glut.h>
#endif

#include "../math/yamathutil.h"

#define SOUND_DISTANCE_LIMIT 1000.0


void initSound();
void clearSound();

void explosion(Vec3f source);
void blocked();
void win();
void lose();
void sink();
void march();
void built();
void discovery();

void intro();

void romans();
void russians();
void vikings();
void greeks();
void chinese();
void egyptians();
void babylonians();
void english();
void mongols();
void zulus();
void germans();
void french();
void aztec();
void americans();
void indians();
void incan();
void japanese();
void spanish();

// The songs of the religions (tools/religionsongs.cpp).
void dingir();
void hinduism();
void buddhism();
void judaism();
void christianity();
void islam();
void confucianism();

void peace();
void war();


#endif // SOUNDS_H