$input v_color0 
$input v_texcoord0

#include <bgfx_shader.sh>

// Simple sphere definition
const vec3 sphereCenter = vec3(0.0, 0.0, -3.0);
const float sphereRadius = 1.0;

// Convert screen UV (0..1) → NDC (-1..1), fix aspect ratio
vec3 getRayDir(vec2 uv, float aspect)
{
    vec2 ndc = uv * 2.0 - 1.0; // [-1,1]
    ndc.x *= aspect;

    vec3 rayDir = normalize(vec3(ndc, -1.0)); // Camera looks down -Z
    return rayDir;
}

// Sphere intersection: returns distance t, or -1 if no hit
float intersectSphere(vec3 ro, vec3 rd, vec3 center, float radius)
{
    vec3 oc = ro - center;
    float b = dot(oc, rd);
    float c = dot(oc, oc) - radius*radius;
    float h = b*b - c;
    if (h < 0.0) return -1.0;
    return -b - sqrt(h);
}

void main()
{
    float aspect = 1280.0 / 720.0; // TODO: replace with uniform if dynamic
    vec3 rayOrigin = vec3(0.0, 0.0, 0.0);
    vec3 rayDir = getRayDir(v_texcoord0, aspect);

    float t = intersectSphere(rayOrigin, rayDir, sphereCenter, sphereRadius);

    if (t > 0.0)
    {
        // Hit point
        vec3 p = rayOrigin + rayDir * t;
        vec3 normal = normalize(p - sphereCenter);

        // Simple shading: lambert with light at (1,1,1)
        vec3 lightDir = normalize(vec3(1.0, 1.0, 1.0));
        float diff = max(dot(normal, lightDir), 0.0);

        gl_FragColor = vec4(vec3(0.2, 0.5, 1.0) * diff, 1.0);
    }
    else
    {
        // Miss → background
        gl_FragColor = vec4(0.2, 0.3, 1.0, 1.0);
    }
}

