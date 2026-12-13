#pragma once

#include <vector>

// The six faces in the order the renderer uses them, which is also the order
// of its layer rotation axes: up, down, left, right, front, back.
enum { FACE_U, FACE_D, FACE_L, FACE_R, FACE_F, FACE_B };

/* One face turn, counted in quarter turns as seen from outside the face: -1
   clockwise, +1 counter clockwise, and +2 or -2 for a half turn. Half turns
   are kept as one move so a solve plays back in as few steps as possible. */
struct FaceMove {
    unsigned char face;   // FACE_U .. FACE_B
    signed char quarter;
};

/* Grid coordinates of the cubies run from -1 to 1 on each axis. A sticker is
   named by the face it sits on plus a row and a column within that face: the
   row runs along axis (face + 1) % 3 and the column along axis (face + 2) % 3
   (counted 0..2). pos and normal come out in grid coordinates. */
void StickerSlot(int face, int row, int col, int pos[3], int normal[3]);

/* Which of the nine stickers of a face covers a grid position: the index into
   that face's sticker array, or -1 if the position is not on the face. The
   face's outward direction comes back in normal. */
int StickerOnFace(int face, const int pos[3], int normal[3]);

/* A sticker colour is the face it has in the solved cube, so a sticker array
   holds face indices. These are enough to describe any cube state. */
void TurnStickers(unsigned char sticker[6][9], const FaceMove& move);
bool StickersSolved(const unsigned char sticker[6][9]);

/* Quarter turns that solve the cube shown by sticker, or false if those
   colours do not describe a cube that can be solved. */
bool SolveCube(const unsigned char sticker[6][9], std::vector<FaceMove>& moves);
