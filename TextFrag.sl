#version 330 core

// Output data
out vec3 color;

void main()
{
    // Warm white, to sit next to the stickers rather than glare at them.
    color = vec3(1.0, 0.97, 0.90);
}
