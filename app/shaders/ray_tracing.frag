#version 330 core

/*default camera matrices. do not modify.*/
layout (std140) uniform camera
{
    mat4 projection;	/*camera's projection matrix*/
    mat4 view;			/*camera's view matrix*/
    mat4 pvm;			/*camera's projection*view*model matrix*/
    mat4 ortho;			/*camera's ortho projection matrix*/
    vec4 position;		/*camera's position in world space*/
};
/* set light ubo. do not modify.*/
struct light
{
    ivec4 att;
    vec4 pos; // position
    vec4 dir;
    vec4 amb; // ambient intensity
    vec4 dif; // diffuse intensity
    vec4 spec; // specular intensity
    vec4 atten;
    vec4 r;
};
layout (std140) uniform lights
{
    vec4 amb;
    ivec4 lt_att; // lt_att[0] = number of lights
    light lt[5];
};
struct Material {
    vec3 ka;
    vec3 kd;
    vec3 ks;
    int shininess;
};
layout (std140) uniform materials
{
    int mat_len;
    Material mat[5];
};

uniform vec2 iResolution;
uniform float iTime;
uniform int iFrame;
uniform int u_triCount;
in vec2 fragCoord;
out vec4 fragColor;

uniform sampler2D pyramid_color;
uniform sampler2D pyramid_normal;
uniform sampler2D floor_color;
uniform sampler2D floor_normal;
uniform sampler2D sand_color;

uniform samplerBuffer triangleData;

struct Hit
{
    vec3 normal;
    vec3 tangent;
    bool hit;
    float t;
    int txID;
};

struct Camera
{
    vec3 pos;
    vec3 forward;
    vec3 up;
    vec3 right;
};

vec2 pyramid_uv(vec3 p) {
    vec3 scaled = mod(p + vec3(50), 10.0) / 10.0;
    if (abs(p.x) < 20 && abs(p.z) < 20)
    {
        return vec2(scaled.z, scaled.x);
    }
    else if (abs(p.x) >= abs(p.z))
    {
        return vec2(scaled.z, scaled.y);
    }
    else if (abs(p.x) <= abs(p.z))
    {
        return vec2(scaled.x, scaled.y);
    }
    return vec2(0.0);
}

vec2 floor_uv(vec3 p)
{
    vec3 scaled = mod(120 - p - vec3(60), 5.0) / 5.0;
    p = vec3(-round(p.x * 10000) / 10000, p.y, -round(p.z* 10000) / 10000);
    if (p.y >= 0.24999)
    {
        return vec2(scaled.x, scaled.z);
    }
    else if (p.z == -60 || p.z == -10 || p.z == 10 || p.z == 60)
    {
        return vec2(scaled.x, scaled.y);
    }
    else if (p.x == -60 || p.x == -10 || p.x == 10 || p.x == 60)
    {
        return vec2(scaled.z, scaled.y);
    }
    return vec2(0.0);
}

vec2 sand_uv(vec3 p)
{
    vec3 scaled = abs(mod(p + vec3(2000), 20.0) - 10.0) / 20.0;
    return vec2(scaled.x, scaled.z);
}

vec3 read_normal_texture(sampler2D tex_normal, vec2 uv)
{
    vec3 normal = texture(tex_normal, uv).rgb;
    normal = normalize(normal * 2.0 - 1.0);
    return normal;
}

vec4 shading_sun(vec3 n, vec3 texture_color, Material m)
{
    vec3 ambColor = 0.125 * m.ka * texture_color;
    vec3 difColor = 0.125 * m.kd * texture_color * max(n.y / 100, 0);

    return vec4(ambColor + difColor, 1.0);
}

vec4 shading_phong(light li, vec3 e, vec3 p, vec3 s, vec3 n, vec3 texture_color, Material m)
{
    vec3 N = n;
    vec3 V = normalize(e - p);
    vec3 ldiff = s - p;
    vec3 L = normalize(ldiff);
    vec3 R = normalize(reflect(- L, N));

    float dist = 1 + dot(ldiff, ldiff) / 1000;

    float nDotL = max(dot(N, L), 0.0);
    float rDotV = max(dot(R, V), 0.0);

    vec3 ambColor = m.ka * li.amb.rgb * texture_color;
    vec3 difColor = m.kd * li.dif.rgb * nDotL * texture_color;
    vec3 specFactor = (nDotL > 0.0) ? vec3(pow(rDotV, m.shininess)) : vec3(0.0);
    vec3 specColor = m.ks * li.spec.rgb * specFactor;

    return vec4((ambColor + difColor + specColor) / dist, 1.0);
}

vec3 calc_perturbed_normal(mat3 TBN, vec3 normal) 
{
    vec3 perturbed_normal = vec3(0.0);

    perturbed_normal = TBN * normal;
    
    return perturbed_normal;
}

mat3 calc_TBN_matrix(vec3 T, vec3 B, vec3 N)
{
    mat3 TBN = mat3(0.0);

    TBN[0] = T;
    TBN[1] = B;
    TBN[2] = N;

    return TBN;
}

// Moller-Trumbore ray-triangle intersection
bool intersectTriangle(vec3 orig, vec3 dir, vec3 v0, vec3 v1, vec3 v2, out float t)
{
    const float EPS = 1e-6;
    vec3 e1 = v1 - v0;
    vec3 e2 = v2 - v0;
    vec3 pvec = cross(dir, e2);
    float det = dot(e1, pvec);

    if (abs(det) < EPS) return false;

    float invDet = 1.0 / det;
    vec3 tvec = orig - v0;
    float u = dot(tvec, pvec) * invDet;
    if (u < 0.0 || u > 1.0) return false;

    vec3 qvec = cross(tvec, e1);
    float v = dot(dir, qvec) * invDet;
    if (v < 0.0 || u + v > 1.0) return false;

    float hitT = dot(e2, qvec) * invDet;
    if (hitT > EPS)
    {
        t = hitT;
        return true;
    }
    return false;
}

Hit traceScene(vec3 orig, vec3 dir, float maxDist)
{
    Hit closest;
    closest.txID = 0;
    closest.hit = false;
    closest.t = maxDist;
    closest.normal = vec3(0.0);
    closest.tangent = vec3(0.0);

    for (int i = 0; i < u_triCount; i++)
    {
        int idx = i * 3;
        vec4 v0 = texelFetch(triangleData, idx);
        vec3 v1 = texelFetch(triangleData, idx + 1).xyz;
        vec3 v2 = texelFetch(triangleData, idx + 2).xyz;

        float t;
        if (intersectTriangle(orig, dir, v0.xyz, v1, v2, t) && t < closest.t)
        {
            vec3 n = normalize(cross(v1 - v0.xyz, v2 - v0.xyz));
            if (dot(n, dir) > 0.0) n = -n; // Face-forward normal
            closest.txID = int(v0.w);
            closest.hit = true;
            closest.t = t;
            closest.normal = n;
            closest.tangent = normalize(v1- v2);
        }
    }
    return closest;
}

bool traceShadow(vec3 orig, vec3 dir, float maxDist)
{
    for (int i = 0; i < u_triCount; i++)
    {
        int idx = i * 3;
        vec3 v0 = texelFetch(triangleData, idx).xyz;
        vec3 v1 = texelFetch(triangleData, idx + 1).xyz;
        vec3 v2 = texelFetch(triangleData, idx + 2).xyz;

        float t;
        if (intersectTriangle(orig, dir, v0, v1, v2, t) && t < maxDist)
        {
            return true;
        }
    }
    return false;
}

void main()
{
    mat3 invViewRot = transpose(mat3(view));

    Camera cam = Camera(position.xyz, - invViewRot[2], invViewRot[1], invViewRot[0]);

    vec2 v_uv = fragCoord / iResolution.xy;
    vec2 ndc = v_uv * 2.0 - 1.0;
    // float fov_scale = tan(90 / 2);
    vec3 rayDir = normalize(cam.forward +
        ndc.x * cam.right +
        ndc.y * cam.up);

    Hit hit = traceScene(cam.pos, rayDir, 1e3);

    if (! hit.hit)
    {
        // Simple sky gradient
        float skyT = 0.5 * (rayDir.y + 0.5);
        vec3 sky = mix(vec3(0.0, 0.0, 0.0), vec3(0.20, 0.45, 0.85), skyT);
        fragColor = vec4(sky, 1.0);
        return;
    }

    vec3 hitPos = cam.pos + rayDir * hit.t;
    vec3 e = position.xyz;              //// eye position
    vec3 p = hitPos;                    //// surface position
    vec3 N = hit.normal;                //// normal vector
    vec3 T = hit.tangent;               //// tangent vector

    vec2 uv = vec2(0);
    vec3 texture_color = vec3(0);
    vec3 normal = vec3(0);

    switch (hit.txID) {
        case 1:
            uv = pyramid_uv(hitPos);
            texture_color = texture(pyramid_color, uv).rgb;
            normal = read_normal_texture(pyramid_normal, uv);
            break;
        case 3:
            uv = floor_uv(hitPos);
            texture_color = texture(floor_color, uv).rgb;
            normal = read_normal_texture(floor_normal, uv);
            break;
        case 4:
            uv = sand_uv(hitPos);
            texture_color = texture(sand_color, uv).rgb;
            normal = vec3(0, 1, 0);
            break;
        default:
            break;
    }
    
    vec3 B = normalize(cross(N, T));
    
    mat3 TBN = calc_TBN_matrix(T, B, N);

    vec3 perturbed_normal = calc_perturbed_normal(TBN, normal);

    fragColor = shading_sun(perturbed_normal, texture_color, mat[hit.txID]);
    for (int i = 0; i < lt_att[0]; i++)
    {
        vec3 lightDelta = lt[i].pos.xyz - hitPos;
        float lightDistance = length(lightDelta);
        vec3 L = lightDelta / lightDistance;

        float visibility = 1.0;
        if (dot(perturbed_normal, L) > 0) {
            // Shadow ray offset slightly along normal to prevent self-intersection ("acne")
            bool occluded = traceShadow(hitPos + hit.normal * 1e-4, L, lightDistance);
            visibility = occluded ? 0.01 : 1.0;
        }

        fragColor += shading_phong(lt[i], e, p, lt[i].pos.xyz, perturbed_normal, texture_color, mat[hit.txID]) * visibility;
    }
}