/* The cube as a solver sees it, and a two phase (Kociemba) solver on top.

   Nothing here touches OpenGL: the state is the 54 sticker colours, the moves
   are quarter turns of a face, and everything the solver needs is derived from
   where those stickers sit in space, so the tables below are built rather than
   typed in. */

#include "cube.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <vector>

namespace {

/* ------------------------------------------------------------- geometry -- */

// Outward normal of every face, in the renderer's face order.
const int FACE_NORMAL[6][3] = {
    {0, 1, 0}, {0, -1, 0}, {-1, 0, 0}, {1, 0, 0}, {0, 0, 1}, {0, 0, -1},
};

int FaceAxis(int face)
{
    for (int i = 0; i < 3; ++i)
        if (FACE_NORMAL[face][i]) return i;
    return 0;
}

int FaceToward(int axis, int sign)
{
    for (int f = 0; f < 6; ++f)
        if (FACE_NORMAL[f][axis] == sign) return f;
    return -1;
}

int FaceFromNormal(const int n[3])
{
    for (int f = 0; f < 6; ++f)
        if (n[0] == FACE_NORMAL[f][0] && n[1] == FACE_NORMAL[f][1] &&
            n[2] == FACE_NORMAL[f][2])
            return f;
    return -1;
}

/* Rotate a grid vector by whole quarter turns about a face normal, with the
   sign convention of the renderer: a positive angle about the outward normal
   turns counter clockwise seen from outside that face, so the move the solver
   calls clockwise (the usual U, R, F, ...) is power 1. */
void Rotate(const int axis[3], int power, const int v[3], int out[3])
{
    const int d = axis[0] * v[0] + axis[1] * v[1] + axis[2] * v[2];
    if (power == 2) {
        for (int i = 0; i < 3; ++i)
            out[i] = 2 * axis[i] * d - v[i];
        return;
    }
    const int c[3] = {
        axis[1] * v[2] - axis[2] * v[1],
        axis[2] * v[0] - axis[0] * v[2],
        axis[0] * v[1] - axis[1] * v[0],
    };
    const int s = power == 1 ? -1 : 1;
    for (int i = 0; i < 3; ++i)
        out[i] = s * c[i] + axis[i] * d;
}

const int CORNER_POS[8][3] = {
    { 1,  1,  1}, {-1,  1,  1}, {-1,  1, -1}, { 1,  1, -1},
    { 1, -1,  1}, {-1, -1,  1}, {-1, -1, -1}, { 1, -1, -1},
};

const int EDGE_POS[12][3] = {
    { 1,  1, 0}, { 0,  1,  1}, {-1,  1, 0}, { 0,  1, -1},
    { 1, -1, 0}, { 0, -1,  1}, {-1, -1, 0}, { 0, -1, -1},
    { 1,  0, 1}, {-1,  0,  1}, {-1,  0, -1}, { 1,  0, -1},
};

/* The faces of a corner in the order the orientation number counts them: the
   up or down face first, then the two side faces clockwise seen from outside.
   Corners whose three coordinates multiply to -1 need the side faces the other
   way round to stay clockwise. */
void CornerFaces(int c, int f[3])
{
    const int *p = CORNER_POS[c];
    f[0] = FaceToward(1, p[1]);
    const int fx = FaceToward(0, p[0]);
    const int fz = FaceToward(2, p[2]);
    if (p[0] * p[1] * p[2] > 0) {
        f[1] = fx;
        f[2] = fz;
    } else {
        f[1] = fz;
        f[2] = fx;
    }
}

/* An edge counts the up or down face first if it has one, and the front or
   back face otherwise; that is the choice that makes the edge orientation a
   property of the cube rather than of the way the cube is held. */
void EdgeFaces(int e, int f[2])
{
    const int *p = EDGE_POS[e];
    if (p[1]) {
        f[0] = FaceToward(1, p[1]);
        f[1] = FaceToward(p[0] ? 0 : 2, p[0] ? p[0] : p[2]);
    } else {
        f[0] = FaceToward(2, p[2]);
        f[1] = FaceToward(0, p[0]);
    }
}

// Which of the nine stickers of a face covers a given grid position.
int StickerAt(int face, const int pos[3])
{
    const int n = FaceAxis(face);
    return (pos[(n + 1) % 3] + 1) * 3 + (pos[(n + 2) % 3] + 1);
}

/* ---------------------------------------------------------- cubie state -- */

// Same slot numbering as above: corner 0 is the one at (+1, +1, +1), and so on.
struct Cubie {
    int cp[8];    // cubie at each corner slot
    int co[8];    // index of the slot face its up/down sticker sits on
    int ep[12];   // cubie at each edge slot
    int eo[12];   // index of the slot face its first sticker sits on
};

/* What one quarter turn does to the cubie state: where the cubie in a slot
   goes, and how much its orientation number changes on the way. */
struct Move {
    int cpos[8];
    int cori[8];
    int epos[12];
    int eori[12];
};

struct Tables {
    bool ready;
    Move move[18];
    std::vector<unsigned short> twistMove;   // [2187][18]
    std::vector<unsigned short> flipMove;    // [2048][18]
    std::vector<unsigned short> sliceMove;   // [495][18]
    std::vector<unsigned short> cpMove;      // [40320][10], phase two moves only
    std::vector<unsigned short> epMove;      // [40320][10]
    std::vector<unsigned short> spMove;      // [24][10]
    std::vector<unsigned char> twistSlice;   // [2187 * 495]
    std::vector<unsigned char> flipSlice;    // [2048 * 495]
    std::vector<unsigned char> cpSlice;      // [40320 * 24]
    std::vector<unsigned char> epSlice;      // [40320 * 24]
    int sliceOfMask[4096];
    int maskOfSlice[496];
    int solvedSlice;
    int nodeBudget;
};

Tables g;

// The ten quarter turns that keep a cube in the solved twist/flip/slice group:
// half turns of the four side faces, any turn of the up and down faces.
const int PHASE2_MOVES[10] = {0, 1, 2, 3, 4, 5, 7, 10, 13, 16};

/* How much longer than the distance tables suggest the second phase is allowed
   to be: they bound its two halves separately, so their maximum can be a
   couple of moves short of what the phase really needs. */
const int PHASE2_SLACK = 2;

int PopCount(int m)
{
    int n = 0;
    for (; m; m >>= 1) n += m & 1;
    return n;
}

int Factorial(int n)
{
    int f = 1;
    for (int i = 2; i <= n; ++i) f *= i;
    return f;
}

// Rank of a permutation of 0..n-1 in lexicographic order.
int PermRank(const int *p, int n)
{
    int idx = 0;
    for (int i = 0; i < n - 1; ++i) {
        int smaller = 0;
        for (int j = i + 1; j < n; ++j)
            if (p[j] < p[i]) ++smaller;
        idx = idx * (n - i) + smaller;
    }
    return idx;
}

void PermUnrank(int idx, int n, int *p)
{
    int avail[12];
    for (int i = 0; i < n; ++i) avail[i] = i;
    int left = n;
    for (int i = 0; i < n; ++i) {
        const int f = Factorial(n - 1 - i);
        const int k = idx / f;
        idx %= f;
        p[i] = avail[k];
        for (int j = k; j + 1 < left; ++j) avail[j] = avail[j + 1];
        --left;
    }
}

int PermParity(const int *p, int n)
{
    int swaps = 0;
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j)
            if (p[j] < p[i]) ++swaps;
    return swaps & 1;
}

int TwistOf(const Cubie &c)
{
    int t = 0;
    for (int i = 6; i >= 0; --i) t = t * 3 + c.co[i];
    return t;
}

int FlipOf(const Cubie &c)
{
    int f = 0;
    for (int i = 10; i >= 0; --i) f = f * 2 + c.eo[i];
    return f;
}

int SliceOf(const Cubie &c)
{
    int mask = 0;
    for (int i = 0; i < 12; ++i)
        if (c.ep[i] >= 8) mask |= 1 << i;
    return g.sliceOfMask[mask];
}

// The permutation of the four slice edges over the four slice slots.
int SlicePermOf(const Cubie &c)
{
    int p[4];
    for (int i = 0; i < 4; ++i) p[i] = c.ep[8 + i] - 8;
    return PermRank(p, 4);
}

bool IsSolvedCubie(const Cubie &c)
{
    for (int i = 0; i < 8; ++i)
        if (c.cp[i] != i || c.co[i]) return false;
    for (int i = 0; i < 12; ++i)
        if (c.ep[i] != i || c.eo[i]) return false;
    return true;
}

void ApplyMove(const Cubie &in, int m, Cubie &out)
{
    const Move &mv = g.move[m];
    for (int i = 0; i < 8; ++i) {
        const int d = mv.cpos[i];
        out.cp[d] = in.cp[i];
        out.co[d] = (in.co[i] + mv.cori[i]) % 3;
    }
    for (int i = 0; i < 12; ++i) {
        const int d = mv.epos[i];
        out.ep[d] = in.ep[i];
        out.eo[d] = (in.eo[i] + mv.eori[i]) & 1;
    }
}

int NormalIndex(const int q[3], const int faces[3], int count)
{
    for (int k = 0; k < count; ++k)
        if (q[0] == FACE_NORMAL[faces[k]][0] &&
            q[1] == FACE_NORMAL[faces[k]][1] &&
            q[2] == FACE_NORMAL[faces[k]][2])
            return k;
    return -1;
}

/* Which face of the destination slot the sticker found on face index of the
   source slot lands on after the turn. This is where the move tables get their
   orientation numbers from. */
int MovedFaceIndex(const int from[3], const int to[3], int count,
                   const int axis[3], int power, int index)
{
    int q[3];
    Rotate(axis, power, FACE_NORMAL[from[index]], q);
    return NormalIndex(q, to, count);
}

/* One quarter turn moves the nine cubies of a layer and leaves every other
   cubie where it is, so a slot outside the layer maps to itself with no change
   of orientation. */
bool InLayer(int face, const int pos[3])
{
    const int n = FaceAxis(face);
    return pos[n] == FACE_NORMAL[face][n];
}

void BuildMoveTables()
{
    for (int f = 0; f < 6; ++f) {
        const int *axis = FACE_NORMAL[f];
        for (int power = 1; power <= 3; ++power) {
            Move &mv = g.move[f * 3 + power - 1];
            for (int i = 0; i < 8; ++i) {
                if (!InLayer(f, CORNER_POS[i])) {
                    mv.cpos[i] = i;
                    mv.cori[i] = 0;
                    continue;
                }
                int q[3];
                Rotate(axis, power, CORNER_POS[i], q);
                int dest = 0;
                while (dest < 8 && (CORNER_POS[dest][0] != q[0] ||
                                    CORNER_POS[dest][1] != q[1] ||
                                    CORNER_POS[dest][2] != q[2]))
                    ++dest;
                int from[3], to[3];
                CornerFaces(i, from);
                CornerFaces(dest, to);
                const int shift = MovedFaceIndex(from, to, 3, axis, power, 0);
                for (int j = 1; j < 3; ++j)
                    if (MovedFaceIndex(from, to, 3, axis, power, j) !=
                        (j + shift) % 3)
                        fprintf(stderr, "cube: corner orientation is not a turn\n");
                mv.cpos[i] = dest;
                mv.cori[i] = shift;
            }
            for (int i = 0; i < 12; ++i) {
                if (!InLayer(f, EDGE_POS[i])) {
                    mv.epos[i] = i;
                    mv.eori[i] = 0;
                    continue;
                }
                int q[3];
                Rotate(axis, power, EDGE_POS[i], q);
                int dest = 0;
                while (dest < 12 && (EDGE_POS[dest][0] != q[0] ||
                                     EDGE_POS[dest][1] != q[1] ||
                                     EDGE_POS[dest][2] != q[2]))
                    ++dest;
                int from[2] = {0, 0}, to[2] = {0, 0};
                EdgeFaces(i, from);
                EdgeFaces(dest, to);
                const int flip = MovedFaceIndex(from, to, 2, axis, power, 0);
                if (MovedFaceIndex(from, to, 2, axis, power, 1) != (1 + flip) % 2)
                    fprintf(stderr, "cube: edge orientation is not a turn\n");
                mv.epos[i] = dest;
                mv.eori[i] = flip;
            }
        }
    }
}

/* ------------------------------------------------------------ coordinates -- */

const int SLICE_SIZE = 495;   // ways to put four slice edges in twelve slots

void BuildSliceMap()
{
    int n = 0;
    for (int m = 0; m < 4096; ++m) g.sliceOfMask[m] = -1;
    for (int m = 0; m < 4096; ++m)
        if (PopCount(m) == 4) {
            g.sliceOfMask[m] = n;
            g.maskOfSlice[n] = m;
            ++n;
        }
    g.solvedSlice = g.sliceOfMask[0xF00];   // the four slot 8..11 positions
}

// A cubie state with the given slice mask and nothing else in particular, used
// to turn the move tables for the slice coordinate.
void EdgeStateFromMask(int mask, int ep[12])
{
    int sliceEdge = 8, other = 0;
    for (int i = 0; i < 12; ++i)
        ep[i] = (mask & (1 << i)) ? sliceEdge++ : other++;
}

void BuildCoordMoves()
{
    g.twistMove.assign(2187 * 18, 0);
    g.flipMove.assign(2048 * 18, 0);
    g.sliceMove.assign(SLICE_SIZE * 18, 0);
    g.cpMove.assign(40320 * 10, 0);
    g.epMove.assign(40320 * 10, 0);
    g.spMove.assign(24 * 10, 0);

    Cubie c;
    for (int t = 0; t < 2187; ++t) {
        int x = t, sum = 0;
        for (int i = 0; i < 7; ++i) {
            c.co[i] = x % 3;
            sum += c.co[i];
            x /= 3;
        }
        c.co[7] = (3 - sum % 3) % 3;
        for (int m = 0; m < 18; ++m) {
            Cubie n;
            ApplyMove(c, m, n);
            g.twistMove[t * 18 + m] = (unsigned short)TwistOf(n);
        }
    }
    for (int f = 0; f < 2048; ++f) {
        for (int i = 0; i < 11; ++i) c.eo[i] = (f >> i) & 1;
        int sum = 0;
        for (int i = 0; i < 11; ++i) sum += c.eo[i];
        c.eo[11] = sum & 1;
        for (int m = 0; m < 18; ++m) {
            Cubie n;
            ApplyMove(c, m, n);
            g.flipMove[f * 18 + m] = (unsigned short)FlipOf(n);
        }
    }
    for (int s = 0; s < SLICE_SIZE; ++s) {
        EdgeStateFromMask(g.maskOfSlice[s], c.ep);
        for (int i = 0; i < 12; ++i) c.eo[i] = 0;
        for (int m = 0; m < 18; ++m) {
            Cubie n;
            ApplyMove(c, m, n);
            g.sliceMove[s * 18 + m] = (unsigned short)SliceOf(n);
        }
    }
    for (int p = 0; p < 40320; ++p) {
        PermUnrank(p, 8, c.cp);
        for (int i = 0; i < 8; ++i) c.co[i] = 0;
        for (int k = 0; k < 10; ++k) {
            Cubie n;
            ApplyMove(c, PHASE2_MOVES[k], n);
            g.cpMove[p * 10 + k] = (unsigned short)PermRank(n.cp, 8);
        }
    }
    for (int p = 0; p < 40320; ++p) {
        PermUnrank(p, 8, c.ep);
        for (int i = 8; i < 12; ++i) c.ep[i] = i;
        for (int i = 0; i < 12; ++i) c.eo[i] = 0;
        for (int k = 0; k < 10; ++k) {
            Cubie n;
            ApplyMove(c, PHASE2_MOVES[k], n);
            g.epMove[p * 10 + k] = (unsigned short)PermRank(n.ep, 8);
        }
    }
    for (int p = 0; p < 24; ++p) {
        int perm[4];
        PermUnrank(p, 4, perm);
        for (int i = 0; i < 8; ++i) c.ep[i] = i;
        for (int i = 0; i < 4; ++i) c.ep[8 + i] = 8 + perm[i];
        for (int i = 0; i < 12; ++i) c.eo[i] = 0;
        for (int k = 0; k < 10; ++k) {
            Cubie n;
            ApplyMove(c, PHASE2_MOVES[k], n);
            g.spMove[p * 10 + k] = (unsigned short)SlicePermOf(n);
        }
    }
}

/* Distance from every pair of coordinates to the goal, by a breadth first walk
   that runs the same moves backwards; every move has an inverse among them, so
   the graph is undirected and this is the exact number of moves needed. */
void BuildDistance(std::vector<unsigned char> &dist, int size1,
                   const std::vector<unsigned short> &move1, int size2,
                   const std::vector<unsigned short> &move2, int nmoves,
                   int goal1, int goal2)
{
    dist.assign((size_t)size1 * size2, 255);
    std::vector<int> queue;
    queue.reserve((size_t)size1 * size2);
    const int start = goal1 * size2 + goal2;
    dist[start] = 0;
    queue.push_back(start);
    for (size_t head = 0; head < queue.size(); ++head) {
        const int idx = queue[head];
        const int a = idx / size2;
        const int b = idx - a * size2;
        const unsigned char next = (unsigned char)(dist[idx] + 1);
        for (int m = 0; m < nmoves; ++m) {
            const int na = move1[a * nmoves + m];
            const int nb = move2[b * nmoves + m];
            const int nidx = na * size2 + nb;
            if (dist[nidx] == 255) {
                dist[nidx] = next;
                queue.push_back(nidx);
            }
        }
    }
}

void BuildTables()
{
    if (g.ready) return;
    const clock_t started = clock();
    BuildSliceMap();
    BuildMoveTables();
    BuildCoordMoves();
    BuildDistance(g.twistSlice, 2187, g.twistMove, SLICE_SIZE, g.sliceMove, 18,
                  0, g.solvedSlice);
    BuildDistance(g.flipSlice, 2048, g.flipMove, SLICE_SIZE, g.sliceMove, 18,
                  0, g.solvedSlice);
    BuildDistance(g.cpSlice, 40320, g.cpMove, 24, g.spMove, 10, 0, 0);
    BuildDistance(g.epSlice, 40320, g.epMove, 24, g.spMove, 10, 0, 0);
    g.nodeBudget = 40000000;
    g.ready = true;
    fprintf(stderr, "cube: solver tables built in %.2f s\n",
            (double)(clock() - started) / CLOCKS_PER_SEC);
}

int Phase1Distance(const Cubie &c)
{
    const int slice = SliceOf(c);
    return std::max<int>(g.twistSlice[TwistOf(c) * SLICE_SIZE + slice],
                         g.flipSlice[FlipOf(c) * SLICE_SIZE + slice]);
}

int Phase2Distance(const Cubie &c)
{
    const int sp = SlicePermOf(c);
    return std::max<int>(g.cpSlice[PermRank(c.cp, 8) * 24 + sp],
                         g.epSlice[PermRank(c.ep, 8) * 24 + sp]);
}

/* ------------------------------------------------------------- the search -- */

struct Search {
    std::vector<int> path;   // move indices, phase one then phase two
    long nodes;

    bool phase2(const Cubie &c, int depth, int limit, int lastFace);
    bool phase1(const Cubie &c, int depth, int limit, int lastFace);
};

bool Search::phase2(const Cubie &c, int depth, int limit, int lastFace)
{
    const int sp = SlicePermOf(c);
    const int cp = PermRank(c.cp, 8);
    const int ep = PermRank(c.ep, 8);
    if (cp == 0 && ep == 0 && sp == 0) return true;
    if (depth == limit) return false;
    const int h = std::max<int>(g.cpSlice[cp * 24 + sp], g.epSlice[ep * 24 + sp]);
    if (depth + h > limit) return false;
    if (++nodes > g.nodeBudget) return false;
    for (int k = 0; k < 10; ++k) {
        const int m = PHASE2_MOVES[k];
        if (m / 3 == lastFace) continue;
        Cubie n;
        ApplyMove(c, m, n);
        path.push_back(m);
        if (phase2(n, depth + 1, limit, m / 3)) return true;
        path.pop_back();
    }
    return false;
}

/* Phase one drives the cube into the group where every corner and edge is
   oriented and the four slice edges are in the slice, one depth at a time.
   Every state it reaches there is handed to phase two, which is allowed a
   couple of moves more than its distance tables promise; one of the first few
   handovers comes back with a whole solution, which is why the search stops
   quickly and why the answer is short. */
bool Search::phase1(const Cubie &c, int depth, int limit, int lastFace)
{
    const int slice = SliceOf(c);
    const bool inGroup = TwistOf(c) == 0 && FlipOf(c) == 0 && slice == g.solvedSlice;
    if (inGroup && phase2(c, 0, Phase2Distance(c) + PHASE2_SLACK, lastFace))
        return true;
    if (depth == limit) return false;
    if (depth + Phase1Distance(c) > limit) return false;
    if (++nodes > g.nodeBudget) return false;
    for (int m = 0; m < 18; ++m) {
        if (m / 3 == lastFace) continue;
        Cubie n;
        ApplyMove(c, m, n);
        path.push_back(m);
        if (phase1(n, depth + 1, limit, m / 3)) return true;
        path.pop_back();
    }
    return false;
}

/* ------------------------------------------------------------------ state -- */

bool CubieFromStickers(const unsigned char sticker[6][9], Cubie &c)
{
    bool cornerUsed[8] = {false};
    for (int i = 0; i < 8; ++i) {
        int faces[3], colors[3];
        CornerFaces(i, faces);
        for (int k = 0; k < 3; ++k)
            colors[k] = sticker[faces[k]][StickerAt(faces[k], CORNER_POS[i])];

        int identity = -1;
        for (int j = 0; j < 8 && identity < 0; ++j) {
            int want[3];
            CornerFaces(j, want);
            bool match = true;
            for (int k = 0; k < 3; ++k) {
                bool found = false;
                for (int l = 0; l < 3; ++l)
                    if (want[k] == colors[l]) found = true;
                if (!found) match = false;
            }
            if (match) identity = j;
        }
        if (identity < 0 || cornerUsed[identity]) return false;
        cornerUsed[identity] = true;

        int first[3];
        CornerFaces(identity, first);
        c.cp[i] = identity;
        c.co[i] = 0;
        for (int k = 0; k < 3; ++k)
            if (colors[k] == first[0]) c.co[i] = k;
    }

    bool edgeUsed[12] = {false};
    for (int i = 0; i < 12; ++i) {
        int faces[2], colors[2];
        EdgeFaces(i, faces);
        for (int k = 0; k < 2; ++k)
            colors[k] = sticker[faces[k]][StickerAt(faces[k], EDGE_POS[i])];

        int identity = -1;
        for (int j = 0; j < 12 && identity < 0; ++j) {
            int want[2];
            EdgeFaces(j, want);
            if ((want[0] == colors[0] && want[1] == colors[1]) ||
                (want[0] == colors[1] && want[1] == colors[0]))
                identity = j;
        }
        if (identity < 0 || edgeUsed[identity]) return false;
        edgeUsed[identity] = true;

        int first[2];
        EdgeFaces(identity, first);
        c.ep[i] = identity;
        c.eo[i] = (colors[0] == first[0]) ? 0 : 1;
    }

    // The three invariants every reachable state obeys; a cube that breaks one
    // of them can never be solved, so the search would run forever.
    int twistSum = 0, flipSum = 0;
    for (int i = 0; i < 8; ++i) twistSum += c.co[i];
    for (int i = 0; i < 12; ++i) flipSum += c.eo[i];
    if (twistSum % 3 || flipSum % 2) return false;
    if (PermParity(c.cp, 8) != PermParity(c.ep, 12)) return false;
    return true;
}

}  // namespace

/* ------------------------------------------------------------------ public -- */

void StickerSlot(int face, int row, int col, int pos[3], int normal[3])
{
    const int n = FaceAxis(face);
    for (int i = 0; i < 3; ++i) {
        pos[i] = 0;
        normal[i] = FACE_NORMAL[face][i];
    }
    pos[n] = FACE_NORMAL[face][n];
    pos[(n + 1) % 3] = row - 1;
    pos[(n + 2) % 3] = col - 1;
}

int StickerOnFace(int face, const int pos[3], int normal[3])
{
    const int n = FaceAxis(face);
    for (int i = 0; i < 3; ++i) normal[i] = FACE_NORMAL[face][i];
    if (pos[n] != FACE_NORMAL[face][n]) return -1;
    return StickerAt(face, pos);
}

void TurnStickers(unsigned char sticker[6][9], const FaceMove& move)
{
    const int *axis = FACE_NORMAL[move.face];
    const int n = FaceAxis(move.face);
    const int steps = move.quarter < 0 ? -move.quarter : move.quarter;
    const int power = move.quarter > 0 ? 3 : 1;
    unsigned char out[6][9];
    for (int s = 0; s < steps; ++s) {
        memcpy(out, sticker, sizeof(out));
        for (int f = 0; f < 6; ++f)
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j) {
                    int pos[3], normal[3];
                    StickerSlot(f, i, j, pos, normal);
                    if (pos[n] != axis[n]) continue;   // not in the layer turned
                    int q[3], d[3];
                    Rotate(axis, power, pos, q);
                    Rotate(axis, power, normal, d);
                    const int face = FaceFromNormal(d);
                    out[face][StickerAt(face, q)] = sticker[f][i * 3 + j];
                }
        memcpy(sticker, out, sizeof(out));
    }
}

bool StickersSolved(const unsigned char sticker[6][9])
{
    for (int f = 0; f < 6; ++f)
        for (int k = 1; k < 9; ++k)
            if (sticker[f][k] != sticker[f][0]) return false;
    return true;
}

bool SolveCube(const unsigned char sticker[6][9], std::vector<FaceMove>& moves)
{
    moves.clear();
    BuildTables();

    /* The centres say which colour the cube is holding each way at the moment.
       A cube that has been turned about as a whole reads as a position face
       turns can never reach, so relabel the colours until every centre sits on
       its own face: that is the same cube, read in the frame the faces are
       named in, and the moves that come out are still moves of the faces as
       they lie in the world. */
    int faceOfColor[6];
    for (int i = 0; i < 6; ++i) faceOfColor[i] = -1;
    for (int f = 0; f < 6; ++f) {
        const int color = sticker[f][4];                // the middle sticker
        if (color > 5 || faceOfColor[color] >= 0) return false;
        faceOfColor[color] = f;
    }
    unsigned char named[6][9];
    for (int f = 0; f < 6; ++f)
        for (int k = 0; k < 9; ++k) {
            const int color = sticker[f][k];
            if (color > 5) return false;
            named[f][k] = (unsigned char)faceOfColor[color];
        }

    Cubie c;
    if (!CubieFromStickers(named, c)) return false;
    if (IsSolvedCubie(c)) return true;

    /* Phase one is deepened one move at a time; every state it reaches that
       has the slice solved and every corner and edge oriented is handed to
       phase two, which may need a couple of moves more than its tables
       promise, hence the slack. The first pair that fits is the answer, so the
       first solution found is a short one and the search stops early. */
    static const signed char quarter[3] = {-1, -2, 1};   // the usual way, a half
    Search s;                                            // turn, the other way
    s.nodes = 0;
    for (int limit = Phase1Distance(c); limit <= 13; ++limit) {
        s.path.clear();
        if (s.phase1(c, 0, limit, -1)) {
            for (size_t i = 0; i < s.path.size(); ++i) {
                FaceMove m = {(unsigned char)(s.path[i] / 3),
                              quarter[s.path[i] % 3]};
                moves.push_back(m);
            }
            return true;
        }
        if (s.nodes > g.nodeBudget) return false;
    }
    return false;
}

