$input v_color0 
$input v_texcoord0

#include <bgfx_shader.sh>

const int BLUR_SIZE = 1;

//SAMPLER2D(u_texColor, 0);
SAMPLER2D(colorTexture, 0);

void main()
{ 
    vec2 texelSize = 1.0 / vec2(textureSize(colorTexture, 0)); 
    vec2 uv_coord = (v_texcoord0) / 2;
    // Sample the color from Pass 1 (raymarch output)
    vec4 color = texture2D(colorTexture, v_texcoord0 / 2);
    vec4 colorAccumulated = vec4(0, 0, 0, 0);
    for(int x = -BLUR_SIZE; x < BLUR_SIZE; x++) {
      for(int y = -BLUR_SIZE; y < BLUR_SIZE; y++) {
        colorAccumulated += texture2D(colorTexture, uv_coord + vec2(x, y) * texelSize);
      }
    }
    colorAccumulated /= BLUR_SIZE * BLUR_SIZE;

    // Invert RGB, keep alpha
    gl_FragColor = vec4(colorAccumulated.xyz, 1);
}
