/* DrawFonts.cpp -- HUD text and marks (bunmei's font/DrawFonts.cpp, see DrawFonts.h).
 *
 * @NOTE: Both are batched per frame and drawn in screen pixels of a 1200x800 HUD with y DOWN,
 *   converted from bunmei's HUD coordinates on the way in.  Marks are sprites of a texture
 *   array (loadTextureArray()); text is triangles built from GLUT's stroke font data.
 */
#include <stdio.h>
#include <math.h>
#include <string>
#include <vector>
#include <unordered_map>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "../glheaders.h"
#include "../shaderutils.h"
#include "../openglutils.h"
#include "DrawFonts.h"

// GLUT's stroke font tables, in the classic glutstroke.h layout (checked against Apple's
// GLUT.framework: name "Roman", 128 chars, top 119.05, bottom -33.33).
typedef struct { float x, y; } CoordRec;
typedef struct { int num_coords; const CoordRec *coord; } StrokeRec;
typedef struct { int num_strokes; const StrokeRec *stroke; float center; float right; } StrokeCharRec;
typedef struct { const char *name; int num_chars; const StrokeCharRec *ch; float top; float bottom; } StrokeFontRec;
extern "C" void *glutStrokeRoman;   // GLUT_STROKE_ROMAN is &glutStrokeRoman.

#define HUD_WIDTH  1200
#define HUD_HEIGHT 800
#define HUD_LAYER  32       // Texture array layer size for the marks (7x7, 8x8, the market's 20x20 border).
#define STROKE_WIDTH 1.0f   // HUD units: one pixel of bunmei's 1200x800 window, as GLUT's default line.

// x,y = top-left corner and w,h, in screen pixels (y down).
struct ScreenSprite
{
    float x, y, w, h;
    float layer, su, sv;
};

struct TextVertex
{
    float x, y;
    float red, green, blue;
};

static GLuint spriteProgram = 0, spriteVao = 0, spriteVbo = 0, textureArray = 0;
static GLint spriteVpID, spriteSamplerID;
static GLuint textProgram = 0, textVao = 0, textVbo = 0;
static GLint textVpID;

static std::unordered_map<std::string, int> layers;
static std::vector<std::string> layerFiles;
static std::vector<float> uscale, vscale;
static int layersLoaded = 0;
static std::vector<ScreenSprite> sprites;
static std::vector<TextVertex> text;
static std::vector<TextVertex> boxes;     // placeScreenBox(): drawn before the marks.

static int layerOf(const std::string &file)
{
    auto it = layers.find(file);
    if (it != layers.end()) return it->second;
    layers[file] = (int)layerFiles.size();
    layerFiles.push_back(file);
    return (int)layerFiles.size()-1;
}

// One stroke segment as a thin quad (two triangles), screen pixels.
static void segment(float x0, float y0, float x1, float y1, float r, float g, float b)
{
    float dx = x1-x0, dy = y1-y0;
    float len = sqrtf(dx*dx + dy*dy);
    if (len == 0) return;
    float nx = -dy/len*STROKE_WIDTH/2, ny = dx/len*STROKE_WIDTH/2;

    TextVertex a = {x0+nx, y0+ny, r, g, b}, bq = {x0-nx, y0-ny, r, g, b};
    TextVertex c = {x1+nx, y1+ny, r, g, b}, d = {x1-nx, y1-ny, r, g, b};
    text.push_back(a); text.push_back(bq); text.push_back(c);
    text.push_back(c); text.push_back(bq); text.push_back(d);
}

// bunmei: glTranslatef(x,y,z); glScalef(s,s,s); glutStrokeCharacter() for every char.
void drawString(float x, float y, float z, char *string, float stroke_scale, float r, float g, float b)
{
    const StrokeFontRec *font = (const StrokeFontRec*)&glutStrokeRoman;

    float pen = 0;          // Font units: glutStrokeCharacter() advances by the char's 'right'.
    for (int i = 0; string[i]; i++)
    {
        int c = (unsigned char)string[i];
        if (c >= font->num_chars) continue;
        const StrokeCharRec &ch = font->ch[c];

        for (int s = 0; s < ch.num_strokes; s++)
        {
            const StrokeRec &st = ch.stroke[s];
            for (int k = 0; k+1 < st.num_coords; k++)
            {
                // Font y grows up; the HUD screen's y grows down from bunmei's baseline -y.
                segment(x + (pen + st.coord[k].x)*stroke_scale,   -(y + st.coord[k].y*stroke_scale),
                        x + (pen + st.coord[k+1].x)*stroke_scale, -(y + st.coord[k+1].y*stroke_scale), r, g, b);
            }
        }
        pen += ch.right;
    }
}

void drawString(float x, float y, float z, char *string, float stroke_scale)
{
    drawString(x,y,z,string,stroke_scale,1.0f,1.0f,1.0f);
}

// glutStrokeLength(GLUT_STROKE_ROMAN, string): the width of string in font units.
float strokeLength(const char *string)
{
    const StrokeFontRec *font = (const StrokeFontRec*)&glutStrokeRoman;
    float length = 0;
    for (int i = 0; string[i]; i++)
        if ((unsigned char)string[i] < font->num_chars)
            length += font->ch[(unsigned char)string[i]].right;
    return length;
}

void placeScreenRect(float x0, float y0, float x1, float y1, float r, float g, float b)
{
    TextVertex a = {x0, -y0, r, g, b}, bq = {x1, -y0, r, g, b}, c = {x0, -y1, r, g, b}, d = {x1, -y1, r, g, b};
    text.push_back(a); text.push_back(bq); text.push_back(c);
    text.push_back(c); text.push_back(bq); text.push_back(d);
}

void placeScreenBox(float x, float y, int sizex, int sizey, float r, float g, float b)
{
    float x0 = x - sizex/2.0f, x1 = x + sizex/2.0f, y0 = -y - sizey/2.0f, y1 = -y + sizey/2.0f;
    TextVertex a = {x0, y0, r, g, b}, bq = {x1, y0, r, g, b}, c = {x0, y1, r, g, b}, d = {x1, y1, r, g, b};
    boxes.push_back(a); boxes.push_back(bq); boxes.push_back(c);
    boxes.push_back(c); boxes.push_back(bq); boxes.push_back(d);
}

void placeScreenMark(float x, float y, int size, const char* file)
{
    sprites.push_back({x - size/2.0f, -y - size/2.0f, (float)size, (float)size, (float)layerOf(file), 1.0f, 1.0f});
}

static void init()
{
    spriteProgram = LoadShaders("shaders/hud_vertex.glsl", "shaders/hud_fragment.glsl");
    spriteVpID = glGetUniformLocation(spriteProgram, "VP");
    spriteSamplerID = glGetUniformLocation(spriteProgram, "hudSampler");

    glGenVertexArrays(1, &spriteVao);
    glGenBuffers(1, &spriteVbo);
    glBindVertexArray(spriteVao);
    glBindBuffer(GL_ARRAY_BUFFER, spriteVbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(ScreenSprite), (void*)0);
    glVertexAttribDivisor(0, 1);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(ScreenSprite), (void*)(4*sizeof(float)));
    glVertexAttribDivisor(1, 1);

    textProgram = LoadShaders("shaders/text_vertex.glsl", "shaders/text_fragment.glsl");
    textVpID = glGetUniformLocation(textProgram, "VP");

    glGenVertexArrays(1, &textVao);
    glGenBuffers(1, &textVbo);
    glBindVertexArray(textVao);
    glBindBuffer(GL_ARRAY_BUFFER, textVbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(TextVertex), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(TextVertex), (void*)(2*sizeof(float)));
}

void flushScreenSprites()
{
    if (!spriteProgram) init();

    glm::mat4 vp = glm::ortho(0.0f, (float)HUD_WIDTH, (float)HUD_HEIGHT, 0.0f, -1.0f, 1.0f);

    if (!boxes.empty())
    {
        glBindBuffer(GL_ARRAY_BUFFER, textVbo);
        glBufferData(GL_ARRAY_BUFFER, boxes.size()*sizeof(TextVertex), boxes.data(), GL_STREAM_DRAW);
        glUseProgram(textProgram);
        glUniformMatrix4fv(textVpID, 1, GL_FALSE, &vp[0][0]);
        glBindVertexArray(textVao);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)boxes.size());
        boxes.clear();
    }

    if (!sprites.empty())
    {
        // A file seen for the first time: reload the whole (small) texture array.
        if ((int)layerFiles.size() != layersLoaded)
        {
            if (textureArray) glDeleteTextures(1, &textureArray);
            textureArray = loadTextureArray(layerFiles, HUD_LAYER, uscale, vscale);
            layersLoaded = (int)layerFiles.size();
        }
        for (ScreenSprite &s : sprites)
        {
            s.su = uscale[(int)s.layer];
            s.sv = vscale[(int)s.layer];
        }

        glBindBuffer(GL_ARRAY_BUFFER, spriteVbo);
        glBufferData(GL_ARRAY_BUFFER, sprites.size()*sizeof(ScreenSprite), sprites.data(), GL_STREAM_DRAW);
        glUseProgram(spriteProgram);
        glUniformMatrix4fv(spriteVpID, 1, GL_FALSE, &vp[0][0]);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D_ARRAY, textureArray);
        glUniform1i(spriteSamplerID, 0);
        glBindVertexArray(spriteVao);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)sprites.size());
        sprites.clear();
    }

    if (!text.empty())
    {
        glBindBuffer(GL_ARRAY_BUFFER, textVbo);
        glBufferData(GL_ARRAY_BUFFER, text.size()*sizeof(TextVertex), text.data(), GL_STREAM_DRAW);
        glUseProgram(textProgram);
        glUniformMatrix4fv(textVpID, 1, GL_FALSE, &vp[0][0]);
        glBindVertexArray(textVao);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)text.size());
        text.clear();
    }
}
