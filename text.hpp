#pragma once

#include <GL/glew.h>

/* A sign writer, not a font library: it draws the letters of the one message
   this programme shows, as quads in a plain 5 by 7 bitmap font. */
class Text
{
    private:
        GLuint program;
        GLuint vbo;
        GLuint screenId;
        GLsizei vcount;

    public:
        Text(void);
        ~Text(void);

        void Init(void);
        /* Draw s in capitals, centred horizontally, its top edge top pixels
           below the top of a width by height viewport, each font pixel being
           scale pixels wide and tall. */
        void Draw(const char *s, int width, int height, float top, float scale);
};
