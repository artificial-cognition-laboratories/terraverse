// Its depth, nearest the sun least (planetarium/bench/shadows.h)
VARYING_ highp float varDepth;

void main(void)
{
	gl_FragColor = vec4(varDepth, 0.0, 0.0, 1.0);
}
