#ifndef OPENGLUTILS_H
#define OPENGLUTILS_H

#include "glheaders.h"

GLuint loadBMP_custom(const char * imagepath);
float getTimedFPS(float fps, unsigned long timer);
// bunmei's getFPS(): call it once per drawn frame; frames per second over the last second.
float getFPS();

#include <string>
#include <vector>

// Load every PNG as one layer of a GL_TEXTURE_2D_ARRAY of size x size texels. Returns the texture id.
// Each PNG keeps its own pixels in the top-left corner of its layer (cut at size x size), and
// uscale[i], vscale[i] = w/size, h/size tell the shader how much of layer i is the sprite.
// @NOTE: Not resampled: a 15x15 sprite nearest-resampled to 16x16 repeats its first row and
//   column (an extra border on the left and top, seen on the units).  bunmei stretched every
//   PNG evenly over its quad; drawing UV [0,scale] over the quad does exactly that.
GLuint loadTextureArray(const std::vector<std::string> &files, int size, std::vector<float> &uscale, std::vector<float> &vscale);

#endif // OPENGLUTILS_H