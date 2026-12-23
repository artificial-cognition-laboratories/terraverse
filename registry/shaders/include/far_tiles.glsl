// The far view's tiles as it draws them all at once (far/batch/batch.h, 2026-12-23): every tile's shape in one buffer
// texture, a range of its texels each (far/batch/shapes.h, its layout far/tiles/boxes.h's), and a record each of what
// sets a tile apart, found by its draw's instance (its light's bytes are the record's place). What were a tile's
// uniforms are the record's, read once into these at a shader's start (farTile).
struct FarTile
{
	vec4 origin; // its first cell on its level's grid (x, z, wrapped), its level, its region
	vec4 hole;   // a stand-in: only its part over the hole, cells from its corner (x0, z0, x1, z1); x0 −1 all
	vec4 cell;   // its cells' size (blocks), its level to tint by (far_view_debug_levels; −1 none), 1 smooth, unused
	vec4 grid;   // its first block on its grid (TileKey::painted), its grid to the mask's (cells)
	ivec4 shape; // its shape's first texel
};
uniform highp samplerBuffer farShapes; // (read through the texture cache: as a storage buffer, ~12% more GPU time)
layout(std430, binding = 3) readonly buffer FarTiles { FarTile farTiles[]; };

const int SHAPE_W = 48; // Boxes::SHAPE_W
const int TILE = 32;    // far::TILE

highp vec4 farOrigin;
highp vec4 farHole;
float farCell;
float farLevel;
float farSmooth;
highp vec2 farBlocks;
vec2 farMaskShift;
int farShapeBase;
int farPlantsRow; // its plants' first row in its shape, −1 none (Boxes::plants)

#ifdef FAR_TILE_VARYINGS
// The fragment's: the tile's record as the vertex shader passed it on (far_globe_shader), flat. Read from the records
// for every pixel, it was ~15% more of the far view's GPU time than the uniforms it had been
flat VARYING_ highp vec4 varTileOrigin;
flat VARYING_ highp vec4 varTileCell;
flat VARYING_ highp vec4 varTileGrid;
flat VARYING_ ivec2 varTileShape;
#endif

void farTile(int slot)
{
	FarTile t = farTiles[slot];
	farOrigin = t.origin;
	farHole = t.hole;
	farCell = t.cell.x;
	farLevel = t.cell.y;
	farSmooth = t.cell.z;
	farBlocks = t.grid.xy;
	farMaskShift = t.grid.zw;
	farShapeBase = t.shape.x;
	farPlantsRow = t.shape.y;
}

#if defined(FAR_TILE_VARYINGS) && defined(FAR_TILE_OUT)
// the vertex shader's: its tile's record passed on to the fragment's
void farTileOut()
{
	varTileOrigin = farOrigin;
	varTileCell = vec4(farCell, farLevel, farSmooth, 0.0);
	varTileGrid = vec4(farBlocks, farMaskShift);
	varTileShape = ivec2(farShapeBase, farPlantsRow);
}
#elif defined(FAR_TILE_VARYINGS)
// the fragment's: its tile's, as passed on
void farTileIn()
{
	farOrigin = varTileOrigin;
	farCell = varTileCell.x;
	farLevel = varTileCell.y;
	farSmooth = varTileCell.z;
	farBlocks = varTileGrid.xy;
	farMaskShift = varTileGrid.zw;
	farShapeBase = varTileShape.x;
	farPlantsRow = varTileShape.y;
}
#endif

// a texel of the tile's shape, as Boxes lays them (x across, y its row)
vec4 shapeAt(ivec2 texel)
{
	return texelFetch(farShapes, farShapeBase + texel.y * SHAPE_W + texel.x);
}

// A corner's place (which 0) or its up (1): two texels a corner, packed from row CORNERS (Boxes)
const int CORNERS = 32; // Boxes::CORNERS
vec3 cornerTexel(ivec2 k, int which)
{
	int at = 2 * (k.y * (TILE + 1) + k.x) + which;
	return shapeAt(ivec2(at % SHAPE_W, CORNERS + at / SHAPE_W)).rgb;
}
