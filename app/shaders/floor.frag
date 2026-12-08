#version 330 core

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

/*input variables*/
in vec3 vtx_normal; // vtx normal in world space
in vec3 vtx_position; // vtx position in world space
in vec3 vtx_model_position; // vtx position in model space
in vec4 vtx_color;
in vec2 vtx_uv;
in vec3 vtx_tangent;

uniform vec3 ka;            /* object material ambient */
uniform vec3 kd;            /* object material diffuse */
uniform vec3 ks;            /* object material specular */
uniform float shininess;    /* object material shininess */

uniform sampler2D tex_color;   /* texture sampler for color */
uniform sampler2D tex_normal;   /* texture sampler for normal vector */

/*output variables*/
out vec4 frag_color;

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

vec2 uv(vec3 p)
{
    vec3 scaled = mod(120 - p - vec3(60), 5.0) / 5.0;
    p = vec3(-round(p.x * 10000) / 10000, p.y, -round(p.z* 10000) / 10000);
    if (p.y >= 9.9999)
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

void main()
{
    vec3 e = position.xyz;              //// eye position
    vec3 p = vtx_position;              //// surface position
    vec3 N = normalize(vtx_normal);     //// normal vector
    vec3 T = normalize(vtx_tangent);    //// tangent vector

    vec2 uv = uv(vtx_model_position);
    vec3 texture_color = texture(tex_color, uv).rgb;
    vec3 normal_texture = read_normal_texture(uv);
    
    vec3 B = calc_bitangent(N, T);
    
    mat3 TBN = calc_TBN_matrix(T, B, N);

    vec3 perturbed_normal = calc_perturbed_normal(TBN, normal_texture);

    frag_color = shading_sun(texture_color);
    for (int i = 0; i < lt_att[0]; i++) {
        frag_color += shading_phong(lt[i], e, p, lt[i].pos.xyz, perturbed_normal, texture_color);
    }
}