/*{
    "DESCRIPTION": "Composites inputImage over backgroundImage using a luma key.",
    "CREDIT": "Custom ISF",
    "ISFVSN": "2.0",
    "CATEGORIES": [
        "Composite",
        "Keying"
    ],
    "INPUTS": [
        {
            "NAME": "inputImage",
            "LABEL": "Foreground",
            "TYPE": "image"
        },
        {
            "NAME": "backgroundImage",
            "LABEL": "Background",
            "TYPE": "image"
        },
        {
            "NAME": "threshold",
            "LABEL": "Luma Threshold",
            "TYPE": "float",
            "DEFAULT": 0.2,
            "MIN": 0.0,
            "MAX": 1.0
        },
        {
            "NAME": "softness",
            "LABEL": "Edge Softness",
            "TYPE": "float",
            "DEFAULT": 0.05,
            "MIN": 0.0,
            "MAX": 0.5
        },
        {
            "NAME": "invertKey",
            "LABEL": "Invert Key",
            "TYPE": "bool",
            "DEFAULT": false
        }
    ]
}*/

void main() {
    // Sample both input textures using normalized coordinates
    vec4 fg = IMG_NORM_PIXEL(inputImage, isf_FragNormCoord);
    vec4 bg = IMG_NORM_PIXEL(backgroundImage, isf_FragNormCoord);

    // Calculate perceptual luminance (Rec. 709)
    float luma = dot(fg.rgb, vec3(0.2126, 0.7152, 0.0722));

    // Create a smooth alpha mask based on threshold and softness
    float alpha = smoothstep(threshold - softness, threshold + softness, luma);

    // Optionally invert the key to knock out bright areas instead
    if (invertKey) {
        alpha = 1.0 - alpha;
    }

    // Factor in the foreground's existing alpha channel
    alpha *= fg.a;

    // Blend foreground over background
    gl_FragColor = mix(bg, vec4(fg.rgb, 1.0), alpha);
}