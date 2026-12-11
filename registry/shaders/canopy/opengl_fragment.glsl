// Its height, lifted so 0 is none (canopy.glsl: CANOPY_LIFT; Canopy::LIFT)
VARYING_ highp float varHeight;

void main(void)
{
	gl_FragColor = vec4(varHeight + 10000.0, 0.0, 0.0, 1.0);
}
