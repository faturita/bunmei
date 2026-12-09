/*
 * DrawFonts.h -- text and flat sprites on the HUD screen (bunmei's font/DrawFonts.h).
 *
 * @NOTE: bunmei drew text with GLUT's stroke font (GLUT_STROKE_ROMAN, glutStrokeCharacter),
 *   whose GL calls do not exist in OpenGL 3.3 core.  bunmei2 reads the SAME font data
 *   (glutStrokeRoman, linked from GLUT.framework only for that table, no GLUT call is made)
 *   and draws its strokes as thin quads, 1 HUD unit wide: the same letters, as thin as bunmei's.
 *
 *   Coordinates are bunmei's HUD ones: x = [0,1200] to the right, y = [0,-800] downwards
 *   (glOrtho(0,1200,800,0) and two 180 degree rotations), y is the text BASELINE.
 *   Everything is batched and drawn by flushScreenSprites(), once per frame.
 */

#ifndef DRAWFONTS_H_
#define DRAWFONTS_H_

void drawString(float x, float y , float xz, char *string, float stroke_scale);

void drawString(float x, float y, float z, char *string, float stroke_scale, float r, float g, float b);

// glutStrokeLength(GLUT_STROKE_ROMAN, string): its width in font units (times stroke_scale for HUD units).
float strokeLength(const char *string);

// A filled rectangle between the corners x0,y0 and x1,y1, HUD coordinates; drawn with the text.
void placeScreenRect(float x0, float y0, float x1, float y1, float r, float g, float b);

// A PNG as it is (bunmei's GL_REPLACE marks), centred at x,y, size x size, in HUD coordinates.
void placeScreenMark(float x, float y, int size, const char* file);

// bunmei's drawBox(): a filled box centred at x,y, sizex x sizey, HUD coordinates.  Drawn
// UNDER the marks and the text (a screen background, e.g. the market screen's).
void placeScreenBox(float x, float y, int sizex, int sizey, float r, float g, float b);

// Draw everything placed since the last flush (boxes, marks, then text) on top of the current frame.
void flushScreenSprites();

#endif /* DRAWFONTS_H_ */
