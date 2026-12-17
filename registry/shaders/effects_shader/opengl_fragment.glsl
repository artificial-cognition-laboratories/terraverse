// A voxel's colour: a solid one lit by the scene and its own light; a glowing one (GLOW, drawn added) its light alone,
// rolled off toward white as it brightens (keeping its hue: a bright orange stays orange, not a flat white)
VARYING_ lowp vec3 varColour;
VARYING_ mediump float varEmission;
VARYING_ mediump float varLit;

void main(void)
{
#ifdef GLOW
	gl_FragColor = vec4(1.0 - exp(-varColour * varEmission), 1.0);
#else
	gl_FragColor = vec4(varColour * (varLit + varEmission), 1.0);
#endif
}
