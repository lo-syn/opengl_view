/*{
	"DESCRIPTION": "Distorts and blends between two video inputs using luminance displacement.",
	"CREDIT": "AI Assistant",
	"ISFVSN": "2.0",
	"CATEGORIES": [
		"Transition",
		"Distortion Effect"
	],
	"INPUTS": [
		{
			"NAME": "inputImage",
			"TYPE": "image",
			"LABEL": "Start Image"
		},
		{
			"NAME": "endImage",
			"TYPE": "image",
			"LABEL": "End Image"
		},
		{
			"NAME": "progress",
			"TYPE": "float",
			"DEFAULT": 0.0,
			"MIN": 0.0,
			"MAX": 1.0,
			"LABEL": "Transition Progress"
		},
		{
			"NAME": "distortAmount",
			"TYPE": "float",
			"DEFAULT": 0.25,
			"MIN": 0.0,
			"MAX": 1.0,
			"LABEL": "Distortion Strength"
		},
		{
			"NAME": "directional",
			"TYPE": "bool",
			"DEFAULT": false,
			"LABEL": "Directional Push"
		}
	]
}*/

// Helper function to get brightness (luminance) of a pixel
float getLuma(vec4 color) {
	return dot(color.rgb, vec3(0.299, 0.587, 0.114));
}

void main() {
	vec2 uv = isf_FragNormCoord.xy;
	
	// Sample the original un-distorted images to get their brightness maps
	vec4 baseA = IMG_NORM_PIXEL(inputImage, uv);
	vec4 baseB = IMG_NORM_PIXEL(endImage, uv);
	
	float lumaA = getLuma(baseA);
	float lumaB = getLuma(baseB);
	
	// Calculate displacement vectors
	// Center luma around 0.0 (-0.5 to 0.5) so it pushes in both directions
	vec2 dispA = vec2(lumaB - 0.5);
	vec2 dispB = vec2(lumaA - 0.5);
	
	// Optional: Make it push horizontally instead of diagonally
	if (directional) {
		dispA = vec2(lumaB - 0.5, 0.0);
		dispB = vec2(-(lumaA - 0.5), 0.0);
	}
	
	// Image A distorts more as progress approaches 1.0
	vec2 uvA = uv + (dispA * progress * distortAmount);
	
	// Image B starts distorted and settles into place as progress approaches 1.0
	vec2 uvB = uv + (dispB * (1.0 - progress) * distortAmount);
	
	// Sample the images at their new distorted coordinates
	// clamp() prevents ugly edge-wrapping artifacts
	vec4 finalA = IMG_NORM_PIXEL(inputImage, clamp(uvA, 0.001, 0.999));
	vec4 finalB = IMG_NORM_PIXEL(endImage, clamp(uvB, 0.001, 0.999));
	
	// Crossfade between the two distorted images
	gl_FragColor = mix(finalA, finalB, progress);
}