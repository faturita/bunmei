# Bunmei 文明の旅行

This is a remake of a classical game with all the stuf that I wanted to have it in the same game.  

<img width="1025" alt="Bunmei intro: the tiled world as a globe at dawn" src="images/bunmeiintro.png" />


# Compiling and Installation

## Prereqs on Mac

Install homebrew for Mac and run:

```bash
brew install premake
```

## Prereqs on Linux

**Tested on Ubuntu 20.02.4**

```bash
sudo apt-get update
sudo apt-get upgrade
sudo apt-get install libbsd-dev freeglut3-dev libasound2 libasound2-dev
sudo apt-get install git make gcc g++
sudo apt-get install python3-pip
 ```


## Requirements

* OpenGL Version 2.1 (supported natively in Linux, Mac and Windows)
* STK: The Synthesis Toolkit in C++ (Audio Library)
* C++ Boost Library (particularly the Graph Library https://github.com/boostorg/graph)
* LodePNG https://github.com/lvandeve/lodepng (Bundled internally within this codebase).


STK
---

First you need to copy the stk file from dependencies into the parent directory where you cloned the project.  Then you need
to compile this sound library.

```bash
cp dependencies/stk.tgz ../../
cd ../../
tar xvzf stk.tgz
cd stk
make clean
./configure
make 
sudo make install
```

The STK libraries are going to be copied into /usr/local/lib/.  So you need
to run the following command before executing the simulator or configure it intorc_bash or similar.

```bash
export LD_LIBRARY_PATH=/usr/local/lib/
``` 

Boost
----- 

```
git clone https://github.com/boostorg/boost
cd boost
git submodule update --init
./bootstrap.sh
./b2 headers
```

## Compiling

```bash
make 
```

 # Running

```bash
./bunmei [-nointro] [-seed seed] [-mapsize size] [-nofog] [-civs N] [-faction Name]
```

That's all folks.

# Features

* **Settle and Conquer**: Build your empire from humble beginnings.
* **Resources**: Find key resources and manufacture new ones.
* **Trade**: Trade your way out if you do not own those resources.
* **Combat Experience**: Gather experiences units across the ages.
* **Expand through culture and religion**: Allow your empire to thrive expanding your frontiers and spreading your faith.
* **Multiplayer**: play online against other players, each one with their faction civ.
* **AI**: Allow your models to propose an AI solution to the game and play against it.
* **AI2**: Allow your favourite model to connect to the game harness and to have fun with you :) !

# Game logic

See [SPEC.md](SPEC.md)


## More info and Resources
* https://forums.civfanatics.com/threads/civ1-map-generation-explained.498630/
* https://civilization.fandom.com/wiki/Terrain_(Civ1)
* https://civilization.fandom.com/wiki/List_of_units_in_Civ4
* https://artlist.io/
* https://craftpix.net/
* https://www.storyblocks.com/
* https://github.com/boostorg/graph
* https://github.com/rajko-horvat/OpenCiv1
* https://github.com/SWY1985/CivOne
* https://codeberg.org/rhorvat/OpenCivOne
