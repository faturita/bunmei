#ifndef INTRO_H
#define INTRO_H

// The opening screen (bunmei's view 5).  The generated world is shown as a turning globe at
// dawn, with the title on top.  initIntro() must be called after buildMapMesh(): it captures
// the map that drawMap() draws into a texture once.
void initIntro();

// Draw the intro filling the framebuffer; t is the number of seconds since it started.
void drawIntro(float t, int fbw, int fbh);

#endif // INTRO_H
