#include <stdio.h>
#include <stdlib.h>

#include "openglutils.h"

GLuint loadBMP_custom(const char * imagepath){
    printf("Reading image %s\n", imagepath);

    unsigned char header[54]; // BMP header is 54 bytes
    unsigned int dataPos;
    unsigned int width, height;
    unsigned int imageSize;
    unsigned char * data;

    FILE * file = fopen(imagepath,"rb");
    if (!file){printf("%s could not be opened.\n", imagepath); return 0;}

    if ( fread(header, 1, 54, file)!=54 ){
        printf("Not a correct BMP file\n");
        return 0;
    }
    if ( header[0]!='B' || header[1]!='M' ){
        printf("Not a correct BMP file\n");
        return 0;
    }
    dataPos    = *(int*)&(header[0x0A]);
    imageSize  = *(int*)&(header[0x22]);
    width      = *(int*)&(header[0x12]);
    height     = *(int*)&(header[0x16]);
    if (imageSize==0) imageSize=width*height*3;
    if (dataPos==0) dataPos=54;
    data = new unsigned char [imageSize];
    fread(data,1,imageSize,file);
    fclose(file);

    GLuint textureID;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_2D, textureID);
    glTexImage2D(GL_TEXTURE_2D, 0,GL_RGB, width, height, 0, GL_BGR, GL_UNSIGNED_BYTE, data);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);  
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);  
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    delete [] data;

    return textureID;
}

// Same logic as wakuseibokan getTimedFPS but using glfwGetTime() instead of glutGet(GLUT_ELAPSED_TIME)
float getTimedFPS(float fps, unsigned long timer)
{
    static double timebase = 0.0;
    static unsigned long frame = 0;
    double time = glfwGetTime();
    if (time - timebase > 1.0) {
        fps = (float)(timer - frame) / (float)(time - timebase);
        timebase = time;
        frame = timer;
    }
    return fps;
}

// bunmei's getFPS(), with glfwGetTime() instead of glutGet(GLUT_ELAPSED_TIME).
float getFPS()
{
    int time=0;
    
    static int frame = 0;
    static int timebase=0;
    static float fps=0;
    
    frame++;
	time=(int)(glfwGetTime()*1000);
	if (time - timebase > 1000) {
        fps=((float)frame*1000.0/(time-timebase));
		timebase = time;
		frame = 0;
	}
    
    return fps;
}

#include <algorithm>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

GLuint loadTextureArray(const std::vector<std::string> &files, int size, std::vector<float> &uscale, std::vector<float> &vscale)
{
    GLuint textureID;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_2D_ARRAY, textureID);
    glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, size, size, (GLsizei)files.size(), 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);

    uscale.assign(files.size(), 1.0f);
    vscale.assign(files.size(), 1.0f);

    std::vector<unsigned char> layer(size*size*4);
    for (size_t i = 0; i < files.size(); i++)
    {
        int w, h, n;
        unsigned char *data = stbi_load(files[i].c_str(), &w, &h, &n, 4);  // Force RGBA
        if (!data) { printf("Failed to load PNG: %s\n", files[i].c_str()); continue; }

        // The PNG as it is in the top-left corner (row 0 of the PNG is the top of the tile),
        // the rest of the layer transparent.
        int cw = w < size ? w : size, ch = h < size ? h : size;
        std::fill(layer.begin(), layer.end(), 0);
        for (int y = 0; y < ch; y++)
            for (int x = 0; x < cw; x++)
                for (int c = 0; c < 4; c++)
                    layer[(y*size+x)*4+c] = data[(y*w + x)*4+c];
        uscale[i] = cw/(float)size;
        vscale[i] = ch/(float)size;

        glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, (GLint)i, size, size, 1, GL_RGBA, GL_UNSIGNED_BYTE, layer.data());
        stbi_image_free(data);
    }

    // Pixel art: no filtering, no wrapping.
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    return textureID;
}
