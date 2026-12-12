#version 330 core

// Input vertex data, different for all executions of this shader.
layout(location = 0) in vec3 vertexPosition_modelspace;
layout(location = 1) in vec3 vertexColor;

// Output data ; will be interpolated for each fragment.
out vec3 fragmentColor;
out vec3 worldPosition;
// Values that stay constant for the whole mesh.
uniform mat4 MVP;
uniform mat4 R;

void main(){

	// The model matrix is the identity, so the per cube rotation R turns the
	// vertex straight into world space. The fragment shader needs this for
	// lighting and for the screen space face normal.
	vec4 world = R * vec4(vertexPosition_modelspace, 1);
	worldPosition = world.xyz;

	// Output position of the vertex, in clip space : MVP * position
	gl_Position = MVP * world;

	// The color of each vertex will be interpolated
	// to produce the color of each fragment
	fragmentColor = vertexColor;
}
