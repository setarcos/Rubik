#include "onecube.hpp"
#include <GL/glew.h>
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <cstdio>

OneCube::OneCube(float x, float y, float z): vbo(0),
    px(x), py(y), pz(z), angle(glm::mat4(1.0f)), theta(0)
{
}

OneCube::~OneCube(void)
{
    if (vbo) glDeleteBuffers(1, &vbo);
}

void OneCube::Init(GLuint m)
{
    theta = m;
    GLfloat vbodata[12 * 3 * 6];
    static const GLfloat basec[] =
    {
        0.0f, 1.0f, 0.0f, // Green
        0.0f, 0.0f, 1.0f, // Blue
        1.0f, 0.5f, 0.0f, // Oriange
        1.0f, 0.0f, 0.0f, // Red
        1.0f, 1.0f, 1.0f, // White
        1.0f, 1.0f, 0.0f, // Yellow
    };
    static const float CS = 0.29f;

    /* A face that points at a neighbour is only ever seen edge on, through the
       gap between two small cubes, and the ends of that gap are the two edges
       this face shares with outer faces. Paint an edge in the sticker colour it
       runs along, so both sides of the gap continue the faces around it. A face
       that ends on two different stickers is split along the diagonal that runs
       through the corner where they meet, which leaves each sticker its own
       half instead of smearing the two together. */
    const bool outer[6] = {
        px < -0.5f, px > 0.5f, pz < -0.5f, pz > 0.5f, py > 0.5f, py < -0.5f,
    };
    static const int faxis[6] = {0, 0, 2, 2, 1, 1};      // -x, +x, -z, +z, +y, -y
    static const int fsign[6] = {-1, 1, -1, 1, 1, -1};
    static const int faceidx[3][2] = {{0, 1}, {5, 4}, {2, 3}};  // [axis][sign > 0]

    int sticker = 0;  // what faces buried inside the cube fall back to
    for (int i = 0; i < 6; ++i)
        if (outer[i]) { sticker = i; break; }

    for (int i = 0; i < 6; ++i) {
        const int n = faxis[i], u = (n + 1) % 3, v = (n + 2) % 3;

        /* Where the two families of edges end up on the hull (su and sv are
           whichever side of the face that is) and in which sticker colour. A
           face with only one end is painted in that colour everywhere. */
        int su = 1, sv = 1, cu = i, cv = i;  // a sticker is one colour
        if (!outer[i]) {
            su = 0;
            sv = 0;
            cu = sticker;
            cv = sticker;
            if (outer[faceidx[u][1]]) { su =  1; cu = faceidx[u][1]; }
            else if (outer[faceidx[u][0]]) { su = -1; cu = faceidx[u][0]; }
            if (outer[faceidx[v][1]]) { sv =  1; cv = faceidx[v][1]; }
            else if (outer[faceidx[v][0]]) { sv = -1; cv = faceidx[v][0]; }
            if (!su) { su = sv ? sv : 1; cu = cv; }
            if (!sv) { sv = su; cv = cu; }
        }

        /* Triangle 1 holds the edge on the u side, triangle 2 the one on the v
           side, and the corner they share ends up on the diagonal. */
        const int corner[6][2] = {
            {su, sv}, {su, -sv}, {-su, -sv},
            {su, sv}, {-su, -sv}, {-su, sv},
        };
        for (int j = 0; j < 6; ++j) {
            GLfloat p[3];
            p[n] = (GLfloat)fsign[i];
            p[u] = (GLfloat)corner[j][0];
            p[v] = (GLfloat)corner[j][1];
            const GLfloat *col = basec + (j < 3 ? cu : cv) * 3;
            vbodata[i * 36 + j * 6] = p[0] * CS + px;
            vbodata[i * 36 + j * 6 + 1] = p[1] * CS + py;
            vbodata[i * 36 + j * 6 + 2] = p[2] * CS + pz;
            for (int k = 0; k < 3; ++ k)
                vbodata[i * 36 + j * 6 + 3 + k] = col[k];
        }
    }

    /* Embed texture UV coordinate in the color attribute of the top face of
       the middle top cube. Face 4 is its Top face, r > 1 tells the fragment
       shader that g and b hold the UV coordinates. */
    if ((px == 0) && (std::abs(py - 0.6) < 0.1) && (pz == 0)) {
        for (int j = 0; j < 6; ++j) {
            GLfloat *vert = &vbodata[4 * 36 + j * 6];
            /* this cube sits on the y axis, so x and z are the face coords */
            vert[3] = 2.0f;
            vert[4] = (vert[0] / CS + 1.0f) * 0.5f;
            vert[5] = (1.0f - vert[2] / CS) * 0.5f;
        }
    }

    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vbodata), vbodata, GL_STATIC_DRAW);
}

void OneCube::Render()
{
    glUniformMatrix4fv(theta, 1, GL_FALSE, &angle[0][0]);

    // 1rst attribute buffer : vertices
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(
        0,
        3,                  // size
        GL_FLOAT,           // type
        GL_FALSE,           // normalized?
        6 * sizeof(GLfloat), // stride
        (void*)0            // array buffer offset
    );

    // 2nd attribute buffer : colors
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(
        1,
        3,                 // size
        GL_FLOAT,          // type
        GL_FALSE,          // normalized?
        6 * sizeof(GLfloat), // stride
        (void*)(3 * sizeof(GLfloat)) // array buffer offset
    );

    // Draw the triangle !
    glDrawArrays(GL_TRIANGLES, 0, 12*3); // 12*3 indices starting at 0 -> 12 triangles
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void OneCube::AddAngle(const glm::mat4& a)
{
    angle = a * angle;
}

void OneCube::FitAngle(void)
{
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; ++j) {
            if (angle[i][j] > 0.99) angle[i][j] = 1;
            if (angle[i][j] < -0.99) angle[i][j] = -1;
            if (std::abs(angle[i][j]) < 0.1) angle[i][j] = 0;
        }
    }
}
