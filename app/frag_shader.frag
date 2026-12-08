#version 430 core

/*default camera matrices. do not modify.*/
layout(std140) uniform camera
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
layout(std140) uniform lights
{
	vec4 amb;
	ivec4 lt_att; // lt_att[0] = number of lights
	light lt[4];
};
struct Camera {
    vec3 pos;
    vec3 forward;
    vec3 up;
    vec3 right;
};

in vec2 v_uv;
out vec4 fragColor;

Camera camera;
uniform int u_triCount;
uniform vec3 u_lightDir; // Normalized direction toward light
uniform float u_aspect;
uniform float u_fovScale; // tan(fovY * 0.5)

layout(std430, binding = 0) buffer TriangleBuffer {
    vec4 verts[]; // 3 vec4s per triangle: v0, v1, v2
};

struct Hit {
    bool hit;
    float t;
    vec3 normal;
};

vec4 shading_sun(vec3 texture_color)
{
    light li = lt[0];

    vec3 ambColor = ka * li.amb.rgb * texture_color;
    vec3 difColor = kd * li.dif.rgb * texture_color;

    return vec4(ambColor + difColor, 1.0);
}

vec4 shading_phong(light li, vec3 e, vec3 p, vec3 s, vec3 n, vec3 texture_color)
{
    vec3 N = normalize(n);
    vec3 V = normalize(e - p);
    vec3 ldiff = s - p;
    vec3 L = normalize(ldiff);
    vec3 R = normalize(reflect(-L, N));

    float dist = dot(ldiff, ldiff);

    float nDotL = max(dot(N, L), 0.0);
    float specExp = max(shininess, 1.0);
    float rDotV = max(dot(R, V), 0.0);

    vec3 ambColor = ka * li.amb.rgb * texture_color;
    vec3 difColor = kd * li.dif.rgb * nDotL * (texture_color / dist);
    vec3 specFactor = (nDotL > 0.0) ? vec3(pow(rDotV, specExp)) : vec3(0.0);
    vec3 specColor = ks * li.spec.rgb * (specFactor / dist);

    return vec4(ambColor + difColor + specColor, 1.0);
}

vec3 read_normal_texture(vec2 uv)
{
    vec3 normal = texture(tex_normal, uv).rgb;
    normal = normalize(normal * 2.0 - 1.0);
    return normal;
}

vec3 calc_perturbed_normal(mat3 TBN, vec3 normal) 
{
    vec3 perturbed_normal = vec3(0.0);

    perturbed_normal = TBN * normal;
    
    return perturbed_normal;
}

vec3 calc_bitangent(vec3 N, vec3 T) 
{
    vec3 B = vec3(0.0);

    B = normalize(cross(N, T));
    
    return B;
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
bool intersectTriangle(vec3 orig, vec3 dir, vec3 v0, vec3 v1, vec3 v2, out float t, out vec3 n) {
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
    if (hitT > EPS) {
        t = hitT;
        n = normalize(cross(e1, e2));
        if (dot(n, dir) > 0.0) n = -n; // Face-forward normal
        return true;
    }
    return false;
}

Hit traceScene(vec3 orig, vec3 dir, float maxDist) {
    Hit closest;
    closest.hit = false;
    closest.t = maxDist;
    closest.normal = vec3(0.0);

    for (int i = 0; i < u_triCount; i++) {
        int idx = i * 3;
        vec3 v0 = verts[idx + 0].xyz;
        vec3 v1 = verts[idx + 1].xyz;
        vec3 v2 = verts[idx + 2].xyz;

        float t;
        vec3 n;
        if (intersectTriangle(orig, dir, v0, v1, v2, t, n) && t < closest.t) {
            closest.hit = true;
            closest.t = t;
            closest.normal = n;
        }
    }
    return closest;
}

void main() {
    mat3 invViewRot = transpose(mat3(view));
    camera = Camera(
        -invViewRot * view[3].xyz,
        -invViewRot[2],
        invViewRot[1],
        invViewRot[0]
    );
    
    // Map UV from [0, 1] to NDC [-1, 1]
    vec2 ndc = v_uv * 2.0 - 1.0;
    vec3 rayDir = normalize(
        camera.forward +
        ndc.x * u_aspect * u_fovScale * camera.right +
        ndc.y * u_fovScale * camera.up
    );

    Hit hit = traceScene(camera.pos, rayDir, 1e30);

    if (!hit.hit) {
        // Simple sky gradient
        float skyT = 0.5 * (rayDir.y + 1.0);
        vec3 sky = mix(vec3(0.75, 0.82, 0.92), vec3(0.20, 0.45, 0.85), skyT);
        fragColor = vec4(sky, 1.0);
        return;
    }

    vec3 hitPos = camera.pos + rayDir * hit.t;
    vec3 L = normalize(u_lightDir);

    // Shadow ray offset slightly along normal to prevent self-intersection ("acne")
    Hit shadowHit = traceScene(hitPos + hit.normal * 1e-4, L, 1e30);
    float visibility = shadowHit.hit ? 0.15 : 1.0;

    float diff = max(dot(hit.normal, L), 0.0);
    vec3 baseColor = vec3(0.8, 0.55, 0.35);
    vec3 ambient = baseColor * 0.12;
    vec3 litColor = ambient + baseColor * diff * visibility;

    fragColor = vec4(litColor, 1.0);
}