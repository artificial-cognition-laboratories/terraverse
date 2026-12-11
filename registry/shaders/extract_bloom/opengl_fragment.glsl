#define rendered texture0

struct ExposureParams {
	float compensationFactor;
};

uniform sampler2D rendered;
uniform mediump float bloomStrength;
uniform ExposureParams exposureParams;

CENTROID_ VARYING_ mediump vec2 varTexCoord;

#ifdef ENABLE_AUTO_EXPOSURE
VARYING_ float exposure; // linear exposure factor, see vertex shader
#endif

void main(void)
{
	vec2 uv = varTexCoord.st;
	vec3 color = texture2D(rendered, uv).rgb;
	// translate to linear colorspace (approximate)
#ifdef GL_ES
	// clamp color to [0,1] range in lieu of centroids
	color = pow(clamp(color, 0.0, 1.0), vec3(2.2));
#else
	color = pow(color, vec3(2.2));
#endif

	color *= exposureParams.compensationFactor * bloomStrength;

#ifdef ENABLE_AUTO_EXPOSURE
	color *= exposure;
#endif

	// Terraverse (sprint 161): only what's brighter than lit ground glows (the star, the sky by it, a lamp, sun on
	// snow), eased in over a knee so nothing pops; all of the picture blurred in was a haze over everything
	const float THRESHOLD = 0.85; // linear: sunlit sand's about 0.6, the sky beside the sun 0.8 (0.75 bloomed it all into a haze)
	const float KNEE = 0.1;
	float bright = max(color.r, max(color.g, color.b));
	float soft = clamp(bright - THRESHOLD + KNEE, 0.0, 2.0 * KNEE);
	soft = soft * soft / (4.0 * KNEE + 1e-5);
	color *= max(soft, bright - THRESHOLD) / max(bright, 1e-5);

	gl_FragColor = vec4(color, 1.0); // force full alpha to avoid holes in the image.
}
