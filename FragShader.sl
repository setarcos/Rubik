#version 330 core

// Interpolated values from the vertex shaders
in vec3 fragmentColor;  // sticker colour, or (2, u, v) on the logo face
in vec3 worldPosition;  // model matrix is the identity, so this is world space
// Ouput data
out vec3 color;

uniform sampler2D mySampler;
uniform vec3 eyePosition;
uniform float time;

// Key light above and right of the camera, a dimmer fill from behind.
const vec3 KEY_DIR   = normalize(vec3( 0.45, 0.85, 0.55));
const vec3 FILL_DIR  = normalize(vec3(-0.70, 0.20,-0.45));
const vec3 RIM_COLOR = vec3(0.35, 0.55, 1.00);

// A soft box placed where the camera is mirrored off the front stickers. A flat
// face only catches a specular highlight if the box sits exactly there, so it
// is mirrored by hand from the eye position (3, 2.5, 3.5).
const vec3 BOX_DIR = normalize(vec3(-0.55,-0.50, 0.65));

// Gamma 2.0 stand in for the sRGB curve, cheap and close enough here.
vec3 toLinear(vec3 c) { return c * c; }
vec3 toSRGB(vec3 c)   { return sqrt(c); }

// Fake studio environment: cool sky above, dark floor below, plus a soft box.
// This is what makes the stickers read as glossy plastic instead of flat colour.
vec3 envColor(vec3 r)
{
	vec3 c = mix(vec3(0.10, 0.13, 0.20), vec3(0.34, 0.50, 0.92),
	             smoothstep(0.0, 0.85, r.y));
	c = mix(vec3(0.02, 0.02, 0.03), c, smoothstep(-0.6, 0.05, r.y));
	c += vec3(1.00, 0.98, 0.94) * pow(max(dot(r, BOX_DIR), 0.0), 90.0);
	return c;
}

// Filmic curve, keeps the saturated stickers from clipping to flat blobs.
vec3 tonemap(vec3 x)
{
	return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14),
	             0.0, 1.0);
}

void main()
{
	// Every cube face is made of flat triangles, so the geometric normal
	// taken from the screen space derivatives is exact and costs no extra
	// vertex attribute.
	vec3 n = normalize(cross(dFdx(worldPosition), dFdy(worldPosition)));
	vec3 v = normalize(eyePosition - worldPosition);
	if (dot(n, v) < 0.0) n = -n;  // only front faces reach the fragment stage

	// Sticker colour, with the logo face replaced by the texture.
	float logo = step(1.5, fragmentColor.r);
	vec3 albedo = toLinear(mix(fragmentColor,
	                           texture(mySampler, fragmentColor.gb).rgb,
	                           logo));

	// Two light diffuse, plus ambient that is stronger facing upwards
	float keyD    = max(dot(n, KEY_DIR),  0.0);
	float fillD   = max(dot(n, FILL_DIR), 0.0) * 0.35;
	float ambient = 0.14 + 0.10 * (n.y * 0.5 + 0.5);

	// Fresnel rim, gently breathing so the cube never looks like a static mesh
	float fresnel = pow(1.0 - max(dot(n, v), 0.0), 5.0);
	float pulse   = 0.85 + 0.15 * sin(time * 1.7);

	// Gloss comes from the reflected environment: mostly a faint sheen head on,
	// much stronger at the grazing edges of every sticker.
	vec3 env = envColor(reflect(-v, n));

	vec3 col = albedo * (keyD * 0.95 + fillD + ambient);
	col += env * (0.05 + 0.40 * fresnel);
	col += RIM_COLOR * fresnel * 0.12 * pulse;

	color = toSRGB(tonemap(col));
}
