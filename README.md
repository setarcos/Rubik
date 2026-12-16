# Rubik's Cube

An interactive Rubik's Cube written in C++ with OpenGL 3.3. Some of the code
was borrowed from [opengl-tutorials](http://www.opengl-tutorial.org/).

It started as a playground for experimenting with OpenGL, so it is small on
purpose: 26 cubies, one vertex buffer each, a hand written face turn
implementation, and a two phase solver that can scramble the cube and put it
back together again.

## Build

Dependencies:

- a C++ compiler and `make`
- OpenGL 3.3 core profile and GLU
- [GLEW](http://glew.sourceforge.net/)
- [GLFW](https://www.glfw.org/) 3
- [GLM](https://glm.g-truc.net/) (header only)

On Debian/Ubuntu:

```
sudo apt install build-essential libgl1-mesa-dev libglu1-mesa-dev \
                 libglew-dev libglfw3-dev libglm-dev
```

Then:

```
make
./rubic
```

Run it from the repository root: the shaders (`VertShader.sl`,
`FragShader.sl`, `TextVert.sl`, `TextFrag.sl`) and the texture (`r.bmp`) are
opened by relative path.

## Controls

| Key | Action |
| --- | --- |
| `U` / `D` | turn the up / down face |
| `L` / `R` | turn the left / right face |
| `F` / `B` | turn the front / back face |
| `A` / `W` | rotate the whole cube |
| `Shift` (hold) | turn the other way round |
| `P` | scramble: twenty random turns, applied at once |
| `S` | solve: find a way back and play it |
| `Space` | pause or resume a scramble or a solve |
| `Left` / `Right` | undo / redo one turn of history |
| Left mouse drag | orbit the camera around the cube |
| `O` | reset the camera to its starting position |
| `Esc` | quit and save |

A face turn is counter-clockwise seen from outside that face, clockwise with
`Shift` held. Holding a key keeps turning.

The letters refer to the layers as they currently sit, not to the sticker
colours: after rotating the whole cube, `F` still turns the layer that faces
the front of the scene.

## Scrambling and solving

`P` turns twenty random layers and drops the result on the cube in one go, with
no animation, and clears the turn history. `S` looks for a way back and plays
it one turn at a time, at twice the speed of a hand turn; `Space` pauses.
`Left` / `Right` undo and redo one turn of history at any time, including after
a solution has finished or a `YOU WIN!` is showing. Every face turn, hand or
automatic, goes into that history; only `P` clears it.

The solver is Kociemba's two phase algorithm on the 54 stickers: it drives the
cube into the group where every corner and edge is oriented and the four slice
edges are in the slice, then finishes from there. It builds its distance tables
the first time it is asked, which takes about half a second, and then finds a
solution of about twenty turns in a few hundredths of a second on average, a
second at worst.

When the cube comes back together the window title says so and a `YOU WIN!`
sign is drawn over the scene, from the 5x7 bitmap font in `text.cpp`.

## Notes

- Quitting with `Esc` (or closing the window) writes the cube, the camera
  and the turn history to `rubik.state`, and the next run picks up where it
  left off. A turn still animating is finished before the state is written.
- A quarter turn takes 0.5 s; the animation is time based, so it runs at the
  same speed whatever the frame rate.
- `cube.cpp` holds no OpenGL at all: it deals in sticker colours and quarter
  turns, so the solver can be driven without a window.
- Every cubie owns a VBO and a 4x4 rotation matrix. A face turn applies the
  same rotation to the 9 affected cubies and then permutes the cubie ids of
  that layer.
- A cubie is a rounded box, not a cube: the flat part of every face stops short
  of the hull and two strips carry the surface round each edge, so no edge is
  left razor sharp. Only the edges that show on the outside of the cube get a
  round; the ones inside a seam stay sharp, which is what lets those rounds run
  at full width right up to the cubie next door. The faces buried in a seam are
  painted in the sticker colours they run towards, half each, so a seam reads as
  a continuation of the faces around it.
- The texture on the top middle cubie is `r.bmp`, a 24 bit BMP loaded by hand
  without any image library.

## License

BSD 3-Clause, see [LICENSE](LICENSE).
