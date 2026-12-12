# Rubik's Cube

An interactive Rubik's Cube written in C++ with OpenGL 3.3. Some of the code
was borrowed from [opengl-tutorials](http://www.opengl-tutorial.org/).

It started as a playground for experimenting with OpenGL, so it is small on
purpose: 26 cubies, one vertex buffer each, a hand written face turn
implementation, and no solver.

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
`FragShader.sl`) and the texture (`r.bmp`) are opened by relative path.

## Controls

| Key | Action |
| --- | --- |
| `U` / `D` | turn the up / down face |
| `L` / `R` | turn the left / right face |
| `F` / `B` | turn the front / back face |
| `A` / `W` | rotate the whole cube |
| `Shift` (hold) | turn the other way round |
| `Esc` | quit |

A face turn is counter-clockwise seen from outside that face, clockwise with
`Shift` held. Holding a key keeps turning.

The letters refer to the layers as they currently sit, not to the sticker
colours: after rotating the whole cube, `F` still turns the layer that faces
the front of the scene.

## Notes

- A quarter turn takes 0.5 s; the animation is time based, so it runs at the
  same speed whatever the frame rate.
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
