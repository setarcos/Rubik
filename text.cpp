#include "text.hpp"

#include <cstring>
#include <vector>

#include "shader.hpp"

struct Glyph {
    char letter;
    unsigned char row[7];   // one byte per row, bit 0 is the leftmost column
};

// The glyphs of "YOU WIN!", which is the only thing this programme writes.
static const Glyph GLYPHS[] = {
    {'Y', {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}},
    {'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'W', {0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11}},
    {'I', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x1F}},
    {'N', {0x11, 0x13, 0x15, 0x19, 0x11, 0x11, 0x11}},
    {'!', {0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04}},
};

Text::Text(void): program(0), vbo(0), screenId(0), vcount(0)
{
}

Text::~Text(void)
{
    if (vbo) glDeleteBuffers(1, &vbo);
    if (program) glDeleteProgram(program);
}

void Text::Init(void)
{
    program = LoadShaders("TextVert.sl", "TextFrag.sl");
    screenId = glGetUniformLocation(program, "screen");
    glGenBuffers(1, &vbo);
}

void Text::Draw(const char *s, int width, int height, float top, float scale)
{
    std::vector<GLfloat> corners;
    const float advance = 6.0f * scale;    // five columns and a gap between letters
    const int letters = (int)strlen(s);
    float x = ((float)width - letters * advance + scale) * 0.5f;
    const float y = (float)height - top;   // the top row of pixels, from the bottom

    // One rectangle per lit pixel, in pixels from the bottom left corner.
    auto pixel = [&](float px, float py) {
        const GLfloat quad[12] = {
            px, py, px + scale, py, px + scale, py + scale,
            px, py, px + scale, py + scale, px, py + scale,
        };
        corners.insert(corners.end(), quad, quad + 12);
    };
    for (int i = 0; i < letters; ++i) {
        for (size_t g = 0; g < sizeof(GLYPHS) / sizeof(GLYPHS[0]); ++g) {
            if (GLYPHS[g].letter != s[i]) continue;
            for (int r = 0; r < 7; ++r)
                for (int b = 0; b < 5; ++b)
                    if (GLYPHS[g].row[r] & (1 << b))
                        pixel(x + b * scale, y - (r + 1) * scale);
            break;
        }
        x += advance;
    }
    vcount = (GLsizei)(corners.size() / 2);
    if (!vcount) return;

    glUseProgram(program);
    glUniform2f(screenId, (float)width, (float)height);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, corners.size() * sizeof(GLfloat), corners.data(),
                 GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(GLfloat), (void *)0);
    // The cube left its colour attribute enabled, pointing into a buffer far
    // too short for this many vertices; leave only what is drawn here enabled.
    glDisableVertexAttribArray(1);

    // The sign is not part of the scene, so it ignores the depth buffer.
    glDisable(GL_DEPTH_TEST);
    glDrawArrays(GL_TRIANGLES, 0, vcount);
    glEnable(GL_DEPTH_TEST);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
}
