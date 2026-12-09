#ifndef GLHEADERS_H
#define GLHEADERS_H

// @NOTE: macOS ships every OpenGL 3.3/4.1 core function in <OpenGL/gl3.h>, so no GLEW is
//   needed (keigaiwakusei's GLEW lives outside this project). GLFW pulls gl3.h in for us.
#define GL_SILENCE_DEPRECATION
#define GLFW_INCLUDE_GLCOREARB
#include <GLFW/glfw3.h>

#endif // GLHEADERS_H
