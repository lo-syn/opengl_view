/*{
	"DESCRIPTION": "Basic horizontal wipe between two image inputs",
	"CREDIT": "Custom ISF",
	"ISFVSN": "2.0",
	"CATEGORIES": [
		"Transition"
	],
	"INPUTS": [
		{
			"NAME": "inputImage",
			"TYPE": "image"
		},
		{
			"NAME": "endImage",
			"TYPE": "image"
		},
		{
			"NAME": "progress",
			"TYPE": "float",
			"DEFAULT": 0.5,
			"MIN": 0.0,
			"MAX": 1.0
		},
		{
			"NAME": "softness",
			"TYPE": "float",
			"DEFAULT": 0.01,
			"MIN": 0.0,
			"MAX": 0.5
		}
	]
}*/

void main() {
	vec2 uv = isf_FragNormCoord;
	
	// Sample both input textures at the current normalized coordinate
	vec4 img1 = IMG_NORM_PIXEL(inputImage, uv);
	vec4 img2 = IMG_NORM_PIXEL(endImage, uv);
	
	// Calculate wipe edge with optional feathering/softness
	float edge = smoothstep(progress - softness, progress + softness, uv.x);
	
	// Mix between the end image (left of wipe) and start image (right of wipe)
	gl_FragColor = mix(img2, img1, edge);
}