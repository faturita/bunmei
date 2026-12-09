/* intro.cpp -- bunmei2's opening screen (view 5).
 *
 * @NOTE: Not a copy of bunmei's intro (a still picture plus a song).  Here the world that was
 *   just generated turns as a globe while dawn sweeps over it, and the title fades in.  The map
 *   is drawn ONCE by drawMap() into a texture; everything else is one fullscreen fragment
 *   shader (shaders/intro_fragment.glsl).  The text uses a tiny built-in 5x7 pixel font,
 *   because bunmei2 has no font system yet.
 */
#include <stdio.h>
#include <assert.h>
#include <ctype.h>
#include <string.h>
#include <algorithm>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "intro.h"
#include "glheaders.h"
#include "shaderutils.h"
#include "maprenderer.h"
#include "mapgen.h"

#define INTRO_LINES 3
#define FONT_W 5
#define FONT_H 7
#define LINE_ROWS 8         // Rows per text line in the label texture (7 font rows + 1 gap).
#define MAX_WORLD_TEXTURE 4096

static const char *introText[INTRO_LINES] = {
    "BUNMEI",
    "THE JOURNEY OF CIVILIZATION",
    "PRESS ! TO BEGIN",
};

// 5x7 glyphs, '#' is a lit pixel, top row first.
struct Glyph { char c; const char *rows[FONT_H]; };
static const Glyph font[] = {
    {'A', {" ### ","#   #","#   #","#####","#   #","#   #","#   #"}},
    {'B', {"#### ","#   #","#   #","#### ","#   #","#   #","#### "}},
    {'C', {" ### ","#   #","#    ","#    ","#    ","#   #"," ### "}},
    {'D', {"#### ","#   #","#   #","#   #","#   #","#   #","#### "}},
    {'E', {"#####","#    ","#    ","#### ","#    ","#    ","#####"}},
    {'F', {"#####","#    ","#    ","#### ","#    ","#    ","#    "}},
    {'G', {" ### ","#   #","#    ","# ###","#   #","#   #"," ####"}},
    {'H', {"#   #","#   #","#   #","#####","#   #","#   #","#   #"}},
    {'I', {" ### ","  #  ","  #  ","  #  ","  #  ","  #  "," ### "}},
    {'J', {"  ###","   # ","   # ","   # ","   # ","#  # "," ##  "}},
    {'K', {"#   #","#  # ","# #  ","##   ","# #  ","#  # ","#   #"}},
    {'L', {"#    ","#    ","#    ","#    ","#    ","#    ","#####"}},
    {'M', {"#   #","## ##","# # #","# # #","#   #","#   #","#   #"}},
    {'N', {"#   #","##  #","# # #","#  ##","#   #","#   #","#   #"}},
    {'O', {" ### ","#   #","#   #","#   #","#   #","#   #"," ### "}},
    {'P', {"#### ","#   #","#   #","#### ","#    ","#    ","#    "}},
    {'Q', {" ### ","#   #","#   #","#   #","# # #","#  # "," ## #"}},
    {'R', {"#### ","#   #","#   #","#### ","# #  ","#  # ","#   #"}},
    {'S', {" ####","#    ","#    "," ### ","    #","    #","#### "}},
    {'T', {"#####","  #  ","  #  ","  #  ","  #  ","  #  ","  #  "}},
    {'U', {"#   #","#   #","#   #","#   #","#   #","#   #"," ### "}},
    {'V', {"#   #","#   #","#   #","#   #","#   #"," # # ","  #  "}},
    {'W', {"#   #","#   #","#   #","# # #","# # #","# # #"," # # "}},
    {'X', {"#   #","#   #"," # # ","  #  "," # # ","#   #","#   #"}},
    {'Y', {"#   #","#   #"," # # ","  #  ","  #  ","  #  ","  #  "}},
    {'Z', {"#####","    #","   # ","  #  "," #   ","#    ","#####"}},
    {'!', {"  #  ","  #  ","  #  ","  #  ","  #  ","     ","  #  "}},
};

static GLuint program = 0;
static GLuint vao = 0;
static GLuint worldTexture = 0;
static GLuint labelTexture = 0;
static GLint resID, timeID, worldID, labelID, lineID;

static const Glyph *findGlyph(char c)
{
    for (const Glyph &g : font)
        if (g.c == toupper(c)) return &g;
    return NULL;    // Space, or a character the font does not have: left blank.
}

// Rasterize every intro line into one R8 texture, one LINE_ROWS band per line, top row first.
static void buildLabelTexture()
{
    int maxChars = 0;
    for (int i = 0; i < INTRO_LINES; i++) maxChars = std::max(maxChars, (int)strlen(introText[i]));
    int w = maxChars*(FONT_W+1), h = INTRO_LINES*LINE_ROWS;

    std::vector<unsigned char> pixels(w*h, 0);
    for (int i = 0; i < INTRO_LINES; i++)
        for (int k = 0; introText[i][k]; k++)
        {
            const Glyph *g = findGlyph(introText[i][k]);
            if (!g) continue;
            for (int row = 0; row < FONT_H; row++)
                for (int col = 0; col < FONT_W; col++)
                    if (g->rows[row][col] == '#')
                        pixels[(i*LINE_ROWS + row)*w + k*(FONT_W+1) + col] = 255;
        }

    glGenTextures(1, &labelTexture);
    glBindTexture(GL_TEXTURE_2D, labelTexture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, w, h, 0, GL_RED, GL_UNSIGNED_BYTE, pixels.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
}

// Draw the whole map once (same drawMap() as the game) into a texture: the globe's skin.
// Row 0 of the texture is the south edge, so v grows to the north.
static void buildWorldTexture()
{
    float minX = map.minlon*TILE_SIZE - TILE_SIZE/2, maxX = map.maxlon*TILE_SIZE - TILE_SIZE/2;
    float minY = map.minlat*TILE_SIZE - TILE_SIZE/2, maxY = map.maxlat*TILE_SIZE - TILE_SIZE/2;

    // @NOTE: One texel per world pixel, scaled down for the big presets (mapsize 4 would be 9216 wide).
    float scale = std::min(1.0f, MAX_WORLD_TEXTURE/(maxX-minX));
    int w = (int)((maxX-minX)*scale), h = (int)((maxY-minY)*scale);

    glGenTextures(1, &worldTexture);
    glBindTexture(GL_TEXTURE_2D, worldTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);

    GLuint fbo;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, worldTexture, 0);
    assert(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);

    glViewport(0, 0, w, h);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glm::mat4 vp = glm::ortho(minX, maxX, maxY, minY, -1.0f, 1.0f);
    drawMap(vp, minX, maxX, false);     // The globe shows the whole world: no fog of war.

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &fbo);

    // Longitude wraps around the globe; latitude stops at the poles.
    glBindTexture(GL_TEXTURE_2D, worldTexture);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    printf("Intro world texture: %dx%d\n", w, h);
}

void initIntro()
{
    program = LoadShaders("shaders/intro_vertex.glsl", "shaders/intro_fragment.glsl");
    resID = glGetUniformLocation(program, "uRes");
    timeID = glGetUniformLocation(program, "uTime");
    worldID = glGetUniformLocation(program, "uWorld");
    labelID = glGetUniformLocation(program, "uLabel");
    lineID = glGetUniformLocation(program, "uLine");

    // Core profile needs a bound VAO even if the fullscreen triangle has no attributes.
    glGenVertexArrays(1, &vao);

    buildWorldTexture();
    buildLabelTexture();
}

void drawIntro(float t, int fbw, int fbh)
{
    // Text placement in screen units (y up, the screen is 1 unit tall, 0,0 is the centre):
    // x = centre x, y = centre y, z = size of one font pixel, w = number of characters.
    glm::vec4 lines[INTRO_LINES] = {
        glm::vec4(0.0f,  0.385f, 0.0105f, strlen(introText[0])),
        glm::vec4(0.0f,  0.300f, 0.0042f, strlen(introText[1])),
        glm::vec4(0.0f, -0.430f, 0.0035f, strlen(introText[2])),
    };

    glUseProgram(program);
    glUniform2f(resID, (float)fbw, (float)fbh);
    glUniform1f(timeID, t);
    glUniform4fv(lineID, INTRO_LINES, &lines[0][0]);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, worldTexture);
    glUniform1i(worldID, 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, labelTexture);
    glUniform1i(labelID, 1);
    glActiveTexture(GL_TEXTURE0);

    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}
