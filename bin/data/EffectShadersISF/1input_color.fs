/*{
  "DESCRIPTION": "Basic 1-input ISF color and brightness shader",
  "CREDIT": "ISF Example",
  "ISFVSN": "2",
  "VSN": "1.0",
  "INPUTS": [
    {
      "NAME": "inputImage",
      "TYPE": "image"
    },
    {
      "NAME": "brightness",
      "TYPE": "float",
      "DEFAULT": 0.5,
      "MIN": 0.0,
      "MAX": 2.0
    },
    {
      "NAME": "tint",
      "TYPE": "color",
      "DEFAULT": [1.0, 1.0, 1.0, 1.0]
    }
  ]
}*/

void main(){
  vec4 src=IMG_THIS_PIXEL(inputImage);
  vec3 color=src.rgb*tint.rgb*brightness;
  gl_FragColor=vec4(color,src.a);
}