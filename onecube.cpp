#include "onecube.hpp"
#include <GL/glew.h>
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <cstdio>
#include <vector>

#include "cube.hpp"

static const int CAP_RINGS = 2;

/* The six faces of a cubie in the order this file numbers them, with the axis
   each one faces along and the side of that axis. -x, +x, -z, +z, +y, -y. */
static const int FACE_AXIS[6] = {0, 0, 2, 2, 1, 1};
static const int FACE_SIGN[6] = {-1, 1, -1, 1, 1, -1};

// What colour a face has: green, blue, orange, red, white, yellow, which are
// the left, right, back, front, up and down faces of the solved cube.
static const unsigned char FACE_COLOR[6] = {
    FACE_L, FACE_R, FACE_B, FACE_F, FACE_U, FACE_D,
};

OneCube::OneCube(float x, float y, float z): vbo(0),
    px(x), py(y), pz(z), angle(glm::mat4(1.0f)), theta(0), vcount(0)
{
}

OneCube::~OneCube(void)
{
    if (vbo) glDeleteBuffers(1, &vbo);
}

void OneCube::Init(GLuint m)
{
    theta = m;
    static const GLfloat basec[] =
    {
        0.0f, 1.0f, 0.0f, // Green
        0.0f, 0.0f, 1.0f, // Blue
        1.45f, 0.45f, 0.0f, // Oriange
        1.0f, 0.0f, 0.0f, // Red
        1.0f, 1.0f, 1.0f, // White
        1.0f, 1.0f, 0.0f, // Yellow
    };
    static const float CS = 0.29f;   // half a cubie
    static const float RD = 0.045f;  // radius of the rounded edges

    /* No edge of the cubie that shows on the outside is left sharp: the flat
       part of a face stops RD short of it and a quarter round of two strips
       takes over, like the moulded plastic of a real cube. The edges that end
       up inside a seam are left sharp instead. A round there would either have
       to flatten out before the cubie next door, which leaves a nick in the
       ridge at every seam, or, being narrower, stick out past the round of the
       edge it meets, which leaves a burr on every corner. Left sharp, the round
       runs at full width right up to the seam and is cut off by the wall. */
    const float FL = CS - RD;                    // where the flat part ends
    const float CR = FL + RD * 0.70710678f;      // crest of the round
    const float TIP = FL + RD * 0.57735027f;     // diagonal point of a corner

    const bool outer[6] = {
        px < -0.5f, px > 0.5f, pz < -0.5f, pz > 0.5f, py > 0.5f, py < -0.5f,
    };
    static const int faceidx[3][2] = {{0, 1}, {5, 4}, {2, 3}};  // [axis][sign > 0]

    /* A face that points at a neighbour is only ever seen edge on, through the
       gap between two small cubes, and the ends of that gap are the two edges
       this face shares with outer faces. Paint it in the sticker colours it
       runs towards, so both sides of the gap continue the faces around it: the
       end on the u side takes the sticker found along u, the one on the v side
       the sticker found along v, and the diagonal between them keeps each
       sticker its own half instead of smearing the two together. */
    int sticker = 0;  // what faces buried inside the cube fall back to
    for (int i = 0; i < 6; ++i)
        if (outer[i]) { sticker = i; break; }

    std::vector<GLfloat> vbodata;

    // Cubie local position plus where this cubie sits in the whole cube.
    auto emit = [&](float x, float y, float z, float r, float g, float b) {
        vbodata.push_back(x + px);
        vbodata.push_back(y + py);
        vbodata.push_back(z + pz);
        vbodata.push_back(r);
        vbodata.push_back(g);
        vbodata.push_back(b);
    };
    auto vert = [&](const GLfloat *p, int c) {
        emit(p[0], p[1], p[2], basec[c * 3 + 0], basec[c * 3 + 1], basec[c * 3 + 2]);
    };

    // The logo face is the top face of the top middle cubie.
    const bool logo = (px == 0) && (std::abs(py - 0.6f) < 0.1f) && (pz == 0);

    /* How far the flat part of a face stops short of one of its edges: the
       radius of the round where the face next to it is one of the cube's own
       faces, nothing at all where it is a face buried in a seam. */
    auto inset = [&](int f, int axis, int s) {
        return (outer[f] && outer[faceidx[axis][s > 0]]) ? RD : 0.0f;
    };

    for (int i = 0; i < 6; ++i) {
        const int n = FACE_AXIS[i], u = (n + 1) % 3, v = (n + 2) % 3;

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

        /* Walk the border of the face. Where a face buried in a seam has an
           outer face on both sides of one of its corners, the round between
           those two faces sweeps over that corner and cuts it back into an
           arc; every other corner is a plain corner of the flat part. */
        GLfloat poly[12][3];
        int np = 0;
        static const int corner[4][2] = {{1, 1}, {-1, 1}, {-1, -1}, {1, -1}};
        for (int c = 0; c < 4; ++c) {
            const int a = corner[c][0], b = corner[c][1];
            GLfloat p[3];
            p[n] = (GLfloat)FACE_SIGN[i] * CS;
            if (!outer[i] && outer[faceidx[u][a > 0]] && outer[faceidx[v][b > 0]]) {
                /* The round between the two faces next to this corner, seen in
                   the plane of this face: an arc from the u side to the v side
                   through its crest, which is where the strips of those two
                   faces end. */
                const GLfloat arc[3][2] = {
                    {a * (a * b > 0 ? CS : FL), b * (a * b > 0 ? FL : CS)},
                    {a * CR, b * CR},
                    {a * (a * b > 0 ? FL : CS), b * (a * b > 0 ? CS : FL)},
                };
                for (int k = 0; k < 3; ++k) {
                    p[u] = arc[k][0];
                    p[v] = arc[k][1];
                    for (int j = 0; j < 3; ++j) poly[np][j] = p[j];
                    ++np;
                }
            } else {
                p[u] = (GLfloat)a * (CS - inset(i, u, a));
                p[v] = (GLfloat)b * (CS - inset(i, v, b));
                for (int j = 0; j < 3; ++j) poly[np][j] = p[j];
                ++np;
            }
        }

        // Fan the face from its middle, a colour per wedge as above.
        GLfloat mid[3] = {0.0f, 0.0f, 0.0f};
        for (int k = 0; k < np; ++k)
            for (int j = 0; j < 3; ++j)
                mid[j] += poly[k][j] / np;
        for (int k = 0; k < np; ++k) {
            const GLfloat *a = poly[k], *b = poly[(k + 1) % np];
            /* Which half of the diagonal the middle of this border edge is in.
               The half on the u side of the face takes cu, the one on the v
               side takes cv, the same split the two triangles used to make. */
            const int c = (su * (a[u] + b[u]) - sv * (a[v] + b[v]) > 0) ? cu : cv;
            if (logo && i == 4) {
                /* Embed texture UV coordinate in the color attribute instead of
                   the sticker colour: r > 1 tells the fragment shader that g
                   and b hold the UV coordinates. This face is the top one, so
                   its own x and z are the face coordinates. */
                for (int k2 = 0; k2 < 3; ++k2) {
                    const GLfloat *p = k2 == 0 ? mid : (k2 == 1 ? a : b);
                    emit(p[0], p[1], p[2], 2.0f,
                         (p[0] / CS + 1.0f) * 0.5f,
                         (1.0f - p[2] / CS) * 0.5f);
                }
            } else {
                vert(mid, c); vert(a, c); vert(b, c);
            }
        }
    }

    /* One round per edge of the cube: a strip leaving each of the two faces,
       meeting on the crest half way round. Each strip carries the sticker
       colour of the face it leaves, so the colour change happens on the crest,
       where the light already breaks, and not on a line that cuts the corner
       off. The round runs the whole length of the cubie and is cut off by the
       wall, or, where a third outer face meets it, ends at the corner patch. */
    for (int n = 0; n < 3; ++n) {
        for (int u = n + 1; u < 3; ++u) {
            const int w = 3 - n - u;      // the axis the edge runs along
            for (int sn = -1; sn <= 1; sn += 2) {
                for (int su = -1; su <= 1; su += 2) {
                    const int fn = faceidx[n][sn > 0], fu = faceidx[u][su > 0];
                    if (!outer[fn] || !outer[fu]) continue;   // sharp inside a seam
                    const GLfloat row[3][2] = {{CS, FL}, {CR, CR}, {FL, CS}};
                    const GLfloat end[2] = {
                        -(outer[faceidx[w][0]] ? FL : CS),
                         (outer[faceidx[w][1]] ? FL : CS),
                    };
                    const int cn = fn, cu = fu;
                    for (int q = 0; q < 2; ++q) {      // 0 leaves n, 1 leaves u
                        GLfloat p[4][3];
                        for (int k = 0; k < 4; ++k) {
                            const int rr = (k == 1 || k == 2) ? q + 1 : q;
                            p[k][n] = (GLfloat)sn * row[rr][0];
                            p[k][u] = (GLfloat)su * row[rr][1];
                            p[k][w] = end[k == 2 || k == 3];
                        }
                        const int c = q ? cu : cn;
                        vert(p[0], c); vert(p[1], c); vert(p[2], c);
                        vert(p[0], c); vert(p[2], c); vert(p[3], c);
                    }
                }
            }
        }
    }

    /* Where three rounded edges meet, a patch of the corner sphere of radius
       RD is left over. It is filled in bands of facets around the tip of the
       corner, each new vertex put back on the sphere, so the round runs on
       smoothly from the strips. A ring point lies on the great circle through
       the border point and the tip, so the line where two sticker colours meet
       keeps following that circle: the arc on which the two faces are equally
       far away, which is where the crest of the round leads. */
    for (int sx = -1; sx <= 1; sx += 2) {
        for (int sy = -1; sy <= 1; sy += 2) {
            for (int sz = -1; sz <= 1; sz += 2) {
                const int fx = faceidx[0][sx > 0], fy = faceidx[1][sy > 0];
                const int fz = faceidx[2][sz > 0];
                if (!outer[fx] || !outer[fy] || !outer[fz]) continue;

                const GLfloat ring[6][3] = {
                    {sx * CS, sy * FL, sz * FL},
                    {sx * CR, sy * CR, sz * FL},
                    {sx * FL, sy * CS, sz * FL},
                    {sx * FL, sy * CR, sz * CR},
                    {sx * FL, sy * FL, sz * CS},
                    {sx * CR, sy * FL, sz * CR},
                };
                // The face each stretch of the ring belongs to.
                static const int owner[6] = {0, 1, 1, 2, 2, 0};
                /* Which way each face of the corner faces: the y and z sides
                   for the x face, and so on round. */
                const int side[3] = {fx, fy, fz};
                const GLfloat ctr[3] = {sx * FL, sy * FL, sz * FL};
                const GLfloat tip[3] = {sx * TIP, sy * TIP, sz * TIP};

                GLfloat band[CAP_RINGS + 1][6][3];
                for (int i = 0; i < 6; ++i)
                    for (int j = 0; j < 3; ++j)
                        band[0][i][j] = ring[i][j];
                for (int k = 1; k <= CAP_RINGS; ++k) {
                    const float f = (float)k / (CAP_RINGS + 1);
                    for (int i = 0; i < 6; ++i) {
                        GLfloat d[3];
                        float len = 0.0f;
                        for (int j = 0; j < 3; ++j) {
                            d[j] = ring[i][j] + (tip[j] - ring[i][j]) * f - ctr[j];
                            len += d[j] * d[j];
                        }
                        const float l = RD / std::sqrt(len);
                        for (int j = 0; j < 3; ++j)
                            band[k][i][j] = d[j] * l + ctr[j];
                    }
                }
                for (int k = 0; k < CAP_RINGS; ++k) {
                    for (int i = 0; i < 6; ++i) {
                        const int j = (i + 1) % 6, c = side[owner[i]];
                        const GLfloat *a = band[k][i], *b = band[k][j];
                        const GLfloat *c1 = band[k+1][j], *c2 = band[k+1][i];
                        vert(a, c); vert(b, c); vert(c1, c);
                        vert(a, c); vert(c1, c); vert(c2, c);
                    }
                }
                for (int i = 0; i < 6; ++i) {
                    const int j = (i + 1) % 6, c = side[owner[i]];
                    vert(band[CAP_RINGS][i], c);
                    vert(band[CAP_RINGS][j], c);
                    vert(tip, c);
                }
            }
        }
    }

    vcount = (GLsizei)(vbodata.size() / 6);
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, vbodata.size() * sizeof(GLfloat),
                 vbodata.data(), GL_STATIC_DRAW);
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

    // Draw the triangles !
    glDrawArrays(GL_TRIANGLES, 0, vcount);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void OneCube::AddAngle(const glm::mat4& a)
{
    angle = a * angle;
}

void OneCube::SetAngle(const glm::mat4& a)
{
    angle = a;
}

const glm::mat4& OneCube::Angle(void) const
{
    return angle;
}

/* Which sticker this cubie shows towards a world direction. The direction is
   one of the six axis directions, and the sticker colours were painted along
   the local faces in Init, so this is the local face the direction came from
   after the cubie's accumulated turns. */
unsigned char OneCube::StickerToward(const int dir[3]) const
{
    for (int i = 0; i < 6; ++i) {
        // FACE_AXIS[i] picks the column of the rotation, FACE_SIGN[i] the end.
        int turned[3];
        for (int k = 0; k < 3; ++k)
            turned[k] = (int)std::lround(angle[FACE_AXIS[i]][k]) * FACE_SIGN[i];
        if (turned[0] == dir[0] && turned[1] == dir[1] && turned[2] == dir[2])
            return FACE_COLOR[i];
    }
    return FACE_COLOR[0];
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
