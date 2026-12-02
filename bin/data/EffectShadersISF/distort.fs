/*{
  "DESCRIPTION": "Wave distortion filter for a single input image",
  "CREDIT": "ISF",
  "ISFVSN": "2",
  "INPUTS": [
    {
      "NAME": "inputImage",
      "TYPE": "image"
    },
    {
      "NAME": "amount",
      "TYPE": "float",
      "DEFAULT": 0.02,
      "MIN": 0.0,
      "MAX": 1
    },
    {
      "NAME": "frequency",
      "TYPE": "float",
      "DEFAULT": 12.0,
      "MIN": 1.0,
      "MAX": 50.0
    },
    {
      "NAME": "speed",
      "TYPE": "float",
      "DEFAULT": 2.0,
      "MIN": 0.0,
      "MAX": 10.0
    }
  ]
}*/

void main() {
  vec2 uv = isf_FragNormCoord;

  vec2 offset;
  offset.x = sin(uv.y * frequency + TIME * speed) * (amount/10.0);
  offset.y = cos(uv.x * frequency + TIME * speed) * (amount/10.0);

  vec2 distortedUV = clamp(uv + offset, 0.0, 1.0);
  gl_FragColor = IMG_NORM_PIXEL(inputImage, distortedUV);
}