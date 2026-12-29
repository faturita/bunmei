#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>

#include <unordered_map>

#include <assert.h>

#include "soundtexture.h"

#include "sounds.h"

// @NOTE: bunmei includes "../camera.h" here; the camera is unused (commented out below), so bunmei2 leaves it out.
#include "../profiling.h"


//extern  Camera camera;
extern bool mute;

//std::unordered_map<std::string, SoundTexture*> soundtextures;
SoundTexture s;

struct SoundOrder {
    Vec3f source;
    char soundname[256];
} soundelement ;

bool newsound = false;

void playthissound_(Vec3f source, char fl[256]);

void playthissound(Vec3f source, char fl[256])
{
    soundelement.source = source;
    strncpy(soundelement.soundname, fl, 256);

    newsound = true;
}

void * sound_handler(void *arg)
{
    int sd;

    sd = *((int*)arg);

    while (!mute && !s.interrupt)
    {
        if (newsound)
        {
            // @NOTE: Take the order before playing it: starting a sound is slow, and one asked for
            //   meanwhile (a religion's song right after discovery()) must not be forgotten.
            newsound = false;
            SoundOrder order = soundelement;
            playthissound_(order.source, order.soundname);
        }

        usleep(100);
    }
}

// @NOTE: Stk is very tricky, particularly in linux.  So I have found that I cannot work on two buffers at the same time and I needed to serialize the access.
//   But this also makes the system so much slower, so it is just better to use a separate thread to handle the sound.
//   This way works much better and there is really no penalty in performance.
void initSound()
{
    //SoundTexture* so = new SoundTexture();
    //so->init("sounds/takeoff.wav");
    //soundtextures["takeoff"] = so;

    //so = new SoundTexture();
    //so->init("sounds/gunshot.wav");
    //soundtextures["gunshot"] = so;

    pthread_t th;

    pthread_attr_t  attr;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr,PTHREAD_CREATE_DETACHED);

    int sd=29;

    pthread_create(&th, &attr, &sound_handler, (void*)&sd);
    usleep(3000);  

}

void clearSound()
{
    if (!mute)
    {
        s.interrupt = true;
        s.close();
    }
}

void playthissound(char fl[256])
{
    try {
        if (!mute) {
            while (!s.done)
            {
                s.interrupt = true;
                Stk::sleep( 0 );
            }
            //static SoundTexture s;
            s.init(fl);
            s.amplitude = 1.0;
            s.play();
        }
    }  catch (StkError) {
        dout << "Sound error reported, but ignored." << std::endl;
    }

}

void playthissound_(Vec3f source, char fl[256])
{
    // @NOTE: Use the camera location to determine if the sound should be reproduced or not
    //   and with which intensity.
    try {
        if (!mute) {
            Vec3f dist = source - Vec3f(0,0,0);//camera.pos;
            if (dist.magnitude()<SOUND_DISTANCE_LIMIT)
            {
                StkFloat amplitude = SOUND_DISTANCE_LIMIT-dist.magnitude() / SOUND_DISTANCE_LIMIT;
                amplitude = 1.0;
                while (!s.done)
                {
                    s.interrupt = true;
                    Stk::sleep( 0 );
                }
                //static SoundTexture s;
                s.init(fl);
                s.amplitude = amplitude;
                s.play();
            }
        }
    }  catch (StkError) {
        dout << "Sound error reported, but ignored." << std::endl;
    }

}




void firesound(int times)
{
    for(int i=0;i<times;i++)
        printf ("%c", 7);

extern bool mute;

//std::unordered_map<std::string, SoundTexture*> soundtextures;
SoundTexture s;
}


void explosion(Vec3f source)
{
    playthissound(source,"sounds/explosion.wav");
}

void blocked()
{
    playthissound(Vec3f(0,0,0),"sounds/blocked.wav");
}

void win()
{
    playthissound(Vec3f(0,0,0),"sounds/win.wav");
}

void lose()
{
    playthissound(Vec3f(0,0,0),"sounds/lose.wav");
}

void sink()
{
    playthissound(Vec3f(0,0,0),"sounds/sink.wav");
}

void discovery()
{
    playthissound(Vec3f(0,0,0),"sounds/discovery.wav");
}

void intro()
{
    // @NOTE: bunmei plays sounds/babayetu.wav; bunmei2 has its own song (tools/songgen.cpp).
    // @NOTE: Queued to the sound thread like every other sound.  bunmei plays it here from the main
    //   thread, and its interrupt of a playing song also stops sound_handler() (no sound after that).
    playthissound(Vec3f(0,0,0), "sounds/bunmei.wav");
}

void march()
{
    playthissound(Vec3f(0,0,0), "sounds/march.wav");
}

void built()
{
    playthissound(Vec3f(0,0,0), "sounds/built.wav");
}

void romans()
{
    playthissound(Vec3f(0,0,0),"sounds/romans.wav");
}

void russians()
{
    playthissound(Vec3f(0,0,0), "sounds/russians.wav");
}

void vikings()
{
    playthissound(Vec3f(0,0,0), "sounds/vikings.wav");
}

void greeks()
{
    playthissound(Vec3f(0,0,0), "sounds/greeks.wav");
}

void chinese()
{
    playthissound(Vec3f(0,0,0), "sounds/chinese.wav");
}

void egyptians()
{
    playthissound(Vec3f(0,0,0), "sounds/egyptians.wav");
}

void babylonians()
{
    playthissound(Vec3f(0,0,0), "sounds/babylonians.wav");
}

void english()
{
    playthissound(Vec3f(0,0,0), "sounds/english.wav");
}

void mongols()
{
    playthissound(Vec3f(0,0,0), "sounds/mongols.wav");
}

void zulus()
{
    playthissound(Vec3f(0,0,0), "sounds/zulus.wav");
}

void germans()
{
    playthissound(Vec3f(0,0,0), "sounds/germans.wav");
}

void french()
{
    playthissound(Vec3f(0,0,0), "sounds/french.wav");
}

void aztec()
{
    playthissound(Vec3f(0,0,0), "sounds/aztec.wav");
}

void americans()
{
    playthissound(Vec3f(0,0,0), "sounds/americans.wav");
}

void indians()
{
    playthissound(Vec3f(0,0,0), "sounds/indians.wav");
}

void incan()
{
    playthissound(Vec3f(0,0,0), "sounds/incan.wav");
}

void japanese()
{
    playthissound(Vec3f(0,0,0), "sounds/japanese.wav");
}

void spanish()
{
    playthissound(Vec3f(0,0,0), "sounds/spanish.wav");
}

void dingir()
{
    playthissound(Vec3f(0,0,0), "sounds/dingir.wav");
}

void hinduism()
{
    playthissound(Vec3f(0,0,0), "sounds/hinduism.wav");
}

void buddhism()
{
    playthissound(Vec3f(0,0,0), "sounds/buddhism.wav");
}

void judaism()
{
    playthissound(Vec3f(0,0,0), "sounds/judaism.wav");
}

void christianity()
{
    playthissound(Vec3f(0,0,0), "sounds/christianity.wav");
}

void islam()
{
    playthissound(Vec3f(0,0,0), "sounds/islam.wav");
}

void confucianism()
{
    playthissound(Vec3f(0,0,0), "sounds/confucianism.wav");
}

void peace()
{
    playthissound(Vec3f(0,0,0), "sounds/peacesound.wav");
}

void war()
{
    playthissound(Vec3f(0,0,0), "sounds/warsound.wav");
}