// The liquid layer's fine water (client/liquids.cpp), drawn from the grid's
// heights: one mesh, a tile's columns (each a top and four sides), drawn
// once per tile with water. Each vertex finds its column's top (and its
// neighbour's) in the height texture; a face not there (dry, or a side with
// nothing lower beside it) is put behind the eye and never drawn. So
// moving water is a texture upload, never a mesh rebuilt. How it's lit is
// the fragment's (water.glsl, sprint 169): this only places it.
//
// Vertex: position x, z the corner in columns within the tile, y 0 (a
// side's foot) or 1 (its head); texture x the face (0 top, 1..4 the sides
// +x −x +z −z, 5 a level tile's one top), y the column in the tile (x + 16 z).
// Two grids share it: a column's a sixteenth of a node (fine) or a quarter (coarse).
uniform sampler2D texture0; // per column: r its top as drawn, g its ground (sixteenths over the grid's base; −1e9: none), b its surface unsnapped, a its foam
uniform highp vec4 waterGrid;   // scene x, y, z of the grid's corner at its base; columns a side
uniform highp vec4 waterTile;   // the tile's first column x, z; its tops' mean; how open it is to the sky
uniform highp vec4 waterColour; // the liquid's; columns a node

VARYING_ highp vec3 eyeVec;
VARYING_ highp vec3 varPos;   // scene
VARYING_ highp vec3 varToEye; // scene
VARYING_ highp vec2 varCol;   // where in the grid's columns (a column's [c, c + 1))
VARYING_ mediump vec3 varSide; // a side's way out; a top's none
VARYING_ mediump float varOpen;

const float BS = 10.0;
const float NONE = -1.0e8;

void main(void)
{
	int face = int(inTexCoord0.x + 0.5);
	int c = int(inTexCoord0.y + 0.5);
	ivec2 col = ivec2(int(waterTile.x) + c - (c / 16) * 16, int(waterTile.y) + c / 16);
	vec4 here = texelFetch(texture0, col, 0);
	float h = here.r;
	bool shown = h > NONE;
	float y = h;
	if (face == 5) {
		y = waterTile.z; // a level tile: its one height
		shown = true;
	} else if (face > 0 && shown) {
		ivec2 step = face == 1 ? ivec2(1, 0) : face == 2 ? ivec2(-1, 0) : face == 3 ? ivec2(0, 1) : ivec2(0, -1);
		ivec2 n = col + step;
		int size = int(waterGrid.w);
		if (n.x < 0 || n.y < 0 || n.x >= size || n.y >= size) {
			shown = false; // the grid's edge: the flat water beyond meets it
		} else {
			vec2 there = texelFetch(texture0, n, 0).rg;
			float low = there.r > NONE ? there.r : there.g;
			shown = there.g > NONE && low < h;
			y = mix(low, h, inVertexPosition.y);
		}
	}
	if (!shown) {
		gl_Position = vec4(0.0, 0.0, -2.0, 1.0); // past the near plane: clipped
		eyeVec = varPos = varToEye = varSide = vec3(0.0);
		varCol = vec2(0.0);
		varOpen = 0.0;
		return;
	}
	float res = waterColour.a;
	vec4 p = vec4(waterGrid.x + (waterTile.x + inVertexPosition.x) / res * BS,
		waterGrid.y + y / 16.0 * BS,
		waterGrid.z + (waterTile.y + inVertexPosition.z) / res * BS, 1.0);
	gl_Position = mWorldViewProj * p;
	eyeVec = -(mWorldView * p).xyz;

	// (the world's transform is none: the eye's where the view takes the origin from)
	vec3 eye = -transpose(mat3(mWorldView)) * mWorldView[3].xyz;
	varPos = p.xyz;
	varToEye = eye - p.xyz;
	varCol = vec2(waterTile.x + inVertexPosition.x, waterTile.y + inVertexPosition.z);
	varSide = face >= 1 && face <= 4 ? inVertexNormal : vec3(0.0);
	varOpen = waterTile.w;
}
