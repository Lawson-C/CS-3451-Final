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
/* materíal ubo */
struct material {
    vec3 ka;
    vec3 kd;
    vec3 ks;
    float shininess;
};
layout (std140) uniform materials
{
    material mat[5];
};
/* portal ubo */
struct portal {
	vec4 corners[4];
	vec4 tangents[4];
    vec4 normal;
};
layout (std140) uniform portals
{
    portal ports[5];
    int num_portals;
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
uniform samplerBuffer tangentData;

struct Ray
{
    vec3 pos;
    vec3 dir;
};

struct Hit
{
    vec3 normal;
    ivec3 triangle;
    vec2 barycentrics;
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

vec4 shading_phong(vec3 amb, vec3 dif, vec3 spec, vec3 viewDirection, vec3 lightDirection, float dist,
                   vec3 n, vec3 texture_color, material m)
{
    vec3 N = n;
    vec3 R = reflect(-lightDirection, N);

    dist = 1 + dist * dist / 100;

    float nDotL = max(dot(N, lightDirection), 0.0);

    vec3 ambColor = m.ka * amb * texture_color;
    vec3 difColor = m.kd * dif * nDotL * texture_color;
    float specular = 0.0;
    if (nDotL > 0.0)
    {
        float rDotV = max(dot(R, viewDirection), 0.0);
        specular = pow(rDotV, max(m.shininess, 1.0));
    }
    vec3 specFactor = vec3(specular);
    vec3 specColor = m.ks * spec * specFactor;

    return vec4(ambColor + difColor / dist + specColor, 1.0);
}

// Moller-Trumbore ray-triangle intersection
bool intersectTriangle(Ray ray, vec3 v0, vec3 v1, vec3 v2,
                       out float t, out vec2 barycentrics)
{
    const float EPS = 1e-6;
    vec3 e1 = v1 - v0;
    vec3 e2 = v2 - v0;
    vec3 pvec = cross(ray.dir, e2);
    float det = dot(e1, pvec);

    if (abs(det) < EPS) return false;

    float invDet = 1.0 / det;
    vec3 tvec = ray.pos - v0;
    float u = dot(tvec, pvec) * invDet;
    if (u < 0.0 || u > 1.0) return false;

    vec3 qvec = cross(tvec, e1);
    float v = dot(ray.dir, qvec) * invDet;
    if (v < 0.0 || u + v > 1.0) return false;

    float hitT = dot(e2, qvec) * invDet;
    if (hitT > EPS)
    {
        t = hitT;
        barycentrics = vec2(u, v);
        return true;
    }
    return false;
}

Hit traceScene(Ray ray, float maxDist)
{
    Hit closest;
    closest.txID = 0;
    closest.hit = false;
    closest.t = maxDist;
    closest.normal = vec3(0.0);
    closest.triangle = ivec3(0.0);
    closest.barycentrics = vec2(0.0);

    for (int i = 0; i < u_triCount; i++)
    {
        int idx = i * 3;

        ivec3 triangle = ivec3(idx, idx + 1, idx + 2);

        vec4 v0 = texelFetch(triangleData, triangle.x);
        vec3 v1 = texelFetch(triangleData, triangle.y).xyz;
        vec3 v2 = texelFetch(triangleData, triangle.z).xyz;

        float t;
        vec2 barycentrics;
        if (intersectTriangle(ray, v0.xyz, v1, v2, t, barycentrics) && t < closest.t)
        {
            vec3 n = cross(v1 - v0.xyz, v2 - v0.xyz);
            if (dot(n, ray.dir) > 0.0) n = -n; // Face-forward normal
            closest.txID = int(v0.w);
            closest.hit = true;
            closest.t = t;
            closest.normal = n;
            closest.triangle = triangle;
            closest.barycentrics = barycentrics;
        }
    }
    if (closest.hit)
        closest.normal = normalize(closest.normal);
    return closest;
}

float traceShadow(Ray ray, float maxDist)
{
    for (int i = 0; i < u_triCount; i++)
    {
        int idx = i * 3;
        vec3 v0 = texelFetch(triangleData, idx).xyz;
        vec3 v1 = texelFetch(triangleData, idx + 1).xyz;
        vec3 v2 = texelFetch(triangleData, idx + 2).xyz;

        float t;
        vec2 barycentrics;
        if (intersectTriangle(ray, v0, v1, v2, t, barycentrics) && t < maxDist)
        {
            return t;
        }
    }
    return -1.f;
}

Ray checkPortal(Ray ray, out float t)
{
    Ray outRay = ray;
    t = 1e30;
    int sourceIndex = -1;
    int destinationIndex = -1;
    int triangleIndex = -1;
    vec2 hitBary = vec2(0.0);

    int pairCount = num_portals - (num_portals % 2);
    if (pairCount < 2)
    {
        return outRay;
    }

    for (int i = 0; i < num_portals; i++)
    {
        vec3 portalNormal = ports[i].normal.xyz;
        float normalLength = length(portalNormal);
        if (normalLength <= 1e-8 ||
            dot(ray.dir, portalNormal) >= -1e-6 * normalLength)
        {
            continue;
        }

        float candidateT;
        vec2 candidateBary;
        if (intersectTriangle(ray, ports[i].corners[0].xyz, ports[i].corners[1].xyz,
                              ports[i].corners[2].xyz, candidateT, candidateBary) &&
            candidateT < t)
        {
            t = candidateT;
            sourceIndex = i;
            triangleIndex = 0;
            hitBary = candidateBary;
        }

        if (intersectTriangle(ray, ports[i].corners[3].xyz, ports[i].corners[2].xyz,
                              ports[i].corners[1].xyz, candidateT, candidateBary) &&
            candidateT < t)
        {
            t = candidateT;
            sourceIndex = i;
            triangleIndex = 1;
            hitBary = candidateBary;
        }
    }

    if (sourceIndex < 0 || sourceIndex >= pairCount)
    {
        t = -1.0;
        return outRay;
    }

    destinationIndex = (sourceIndex + pairCount / 2) % pairCount;
    float w0 = 1.0 - hitBary.x - hitBary.y;
    if (triangleIndex == 0)
    {
        outRay.pos = w0 * ports[destinationIndex].corners[0].xyz +
                     hitBary.x * ports[destinationIndex].corners[1].xyz +
                     hitBary.y * ports[destinationIndex].corners[2].xyz;
    }
    else
    {
        outRay.pos = w0 * ports[destinationIndex].corners[3].xyz +
                     hitBary.x * ports[destinationIndex].corners[2].xyz +
                     hitBary.y * ports[destinationIndex].corners[1].xyz;
    }

    vec3 n1 = normalize(ports[sourceIndex].normal.xyz);
    vec3 n2 = normalize(ports[destinationIndex].normal.xyz);
    vec3 sourceUp = ports[sourceIndex].corners[1].xyz -
                    ports[sourceIndex].corners[0].xyz;
    sourceUp = normalize(sourceUp - n1 * dot(sourceUp, n1));
    vec3 sourceRight = normalize(cross(sourceUp, n1));

    vec3 destinationUp = ports[destinationIndex].corners[1].xyz -
                         ports[destinationIndex].corners[0].xyz;
    destinationUp = normalize(destinationUp - n2 * dot(destinationUp, n2));
    vec3 destinationRight = normalize(cross(destinationUp, n2));

    vec3 localDirection = vec3(dot(ray.dir, sourceRight),
                               dot(ray.dir, sourceUp),
                               dot(ray.dir, n1));
    outRay.dir = normalize(-localDirection.x * destinationRight +
                            localDirection.y * destinationUp -
                            localDirection.z * n2);
    outRay.pos += n2 * 1e-4;
    return outRay;
}

void main()
{
    mat3 invViewRot = transpose(mat3(view));

    Camera cam = Camera(position.xyz, - invViewRot[2], invViewRot[1], invViewRot[0]);

    vec2 v_uv = fragCoord / iResolution.xy;
    vec2 ndc = v_uv * 2.0 - 1.0;
    ndc.x *= iResolution.x / iResolution.y;

    Ray ray = Ray(cam.pos, normalize(cam.forward +
        ndc.x * cam.right +
        ndc.y * cam.up));

    fragColor = vec4(0);

    for (int j = 0; j < 1 /* recursive depth */; j++)
    {
        Hit hit = traceScene(ray, 1e3);
        for (int portalDepth = 0; portalDepth < 4; portalDepth++)
        {
            float portalT;
            Ray teleported = checkPortal(ray, portalT);
            float maxPortalT = hit.hit ? hit.t : 1e3;
            if (portalT < 0.0 || portalT >= maxPortalT)
            {
                break;
            }
            ray = teleported;
            hit = traceScene(ray, 1e3);
        }

        if (! hit.hit)
        {
            if (j > 0) break;
            // Simple sky gradient
            float skyT = clamp(0.5 * (ray.dir.y + 1.0), 0.0, 1.0);
            vec3 sky = mix(vec3(0.0, 0.0, 0.0), vec3(0.20, 0.45, 0.85), skyT);
            fragColor = vec4(sky, 1.0);
            return;
        }

        vec3 hitPos = ray.pos + ray.dir * hit.t;
        vec3 N = hit.normal;                //// normal vector
        ivec3 tri = hit.triangle;
        vec3 t0 = texelFetch(tangentData, tri.x).xyz;
        vec3 t1 = texelFetch(tangentData, tri.y).xyz;
        vec3 t2 = texelFetch(tangentData, tri.z).xyz;
        float w0 = 1.0 - hit.barycentrics.x - hit.barycentrics.y;
        vec3 tangent = t0 * w0 + t1 * hit.barycentrics.x + t2 * hit.barycentrics.y;
        tangent -= N * dot(N, tangent);
        vec3 fallbackAxis = abs(N.y) < 0.999 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
        vec3 T = dot(tangent, tangent) > 1e-12
            ? normalize(tangent)
            : normalize(cross(N, fallbackAxis));

        vec2 uv = vec2(0);
        vec3 texture_color = vec3(0);
        vec3 normal = vec3(0);

        switch (hit.txID) {
            case 1:
                uv = pyramid_uv(hitPos);
                texture_color = texture(pyramid_color, uv).rgb;
                normal = read_normal_texture(pyramid_normal, uv);
                break;
            case 2:
                uv = floor_uv(hitPos);
                texture_color = texture(floor_color, uv).rgb;
                normal = read_normal_texture(floor_normal, uv);
                break;
            case 3:
                uv = sand_uv(hitPos);
                texture_color = texture(sand_color, uv).rgb;
                normal = vec3(0, 1, 0);
                T = vec3(-sign(hitPos.z), 0, 0);
                break;
            default:
                break;
        }

        vec3 B = normalize(cross(N, T));
        vec3 perturbed_normal = normalize(mat3(T, B, N) * normal);

        material surface = mat[hit.txID];
        vec3 viewDirection = normalize(position.xyz - hitPos);

        // Sun Shading
        float visibility = 1.0;
        vec3 L = vec3(sign(hitPos.x), 1, sign(hitPos.z)) * vec3(.1830, .9659, .1830);
        if (dot(perturbed_normal, L) > 0) {
            // Shadow ray offset slightly along normal to prevent self-intersection ("acne")
            Ray r = Ray(hitPos + hit.normal * 1e-4, L);
            float d = traceShadow(r, 10000);
            visibility = d >= 0.0 ? min(1, d / 50) : 1.0;
        }
        fragColor += shading_phong(vec3(1,.8,.5), 50 * vec3(.25), vec3(1), viewDirection, L, 1,
                                    perturbed_normal, texture_color, surface) * visibility * pow(.01, j);

        for (int i = 0; i < lt_att[0]; i++)
        {
            vec3 lightDelta = lt[i].pos.xyz - hitPos;
            float lightDistance = length(lightDelta);
            if (lightDistance <= 1e-6)
                break;
            L = lightDelta / lightDistance;

            float visibility = 1.0;
            if (dot(perturbed_normal, L) > 0) {
                // Shadow ray offset slightly along normal to prevent self-intersection ("acne")
                Ray r = Ray(hitPos + hit.normal * 1e-4, L);
                float d = traceShadow(r, lightDistance);
                visibility = d >= 0.0 ? min(1, d / 50) : 1.0;
            }

            fragColor += shading_phong(lt[i].amb.rgb, lt[i].dif.rgb, lt[i].spec.rgb, viewDirection, L, lightDistance,
                                    perturbed_normal, texture_color, surface) * visibility * pow(.01, j);
            ray = Ray(hitPos, reflect(ray.dir, N));
        }
    }
}