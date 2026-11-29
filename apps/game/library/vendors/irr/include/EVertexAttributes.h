#pragma once

namespace video
{

//! Enumeration for all vertex attributes there are.
enum E_VERTEX_ATTRIBUTES
{
	EVA_POSITION = 0,
	EVA_NORMAL,
	EVA_COLOR,
	EVA_AUX,
	EVA_TCOORD0,
	EVA_TCOORD1,
	EVA_TANGENT,
	EVA_BINORMAL,
	EVA_WEIGHTS,
	EVA_JOINT_IDS,
	// Terraverse: an instance's (IVideoDriver::drawInstanced): its world's four columns, its light
	EVA_INSTANCE0,
	EVA_INSTANCE1,
	EVA_INSTANCE2,
	EVA_INSTANCE3,
	EVA_INSTANCE_LIGHT,
	EVA_COUNT
};

//! Array holding the built in vertex attribute names
const char *const sBuiltInVertexAttributeNames[] = {
		"inVertexPosition",
		"inVertexNormal",
		"inVertexColor_raw", // (BGRA <-> RGBA swapped)
		"inVertexAux",
		"inTexCoord0",
		"inTexCoord1",
		"inVertexTangent",
		"inVertexBinormal",
		"inVertexWeights",
		"inVertexJointIDs",
		"inInstance0",
		"inInstance1",
		"inInstance2",
		"inInstance3",
		"inInstanceLight_raw", // (BGRA, as inVertexColor_raw)
		0,
	};

} // end namespace video
