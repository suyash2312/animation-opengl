#version 330 core

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoord;
in vec4 FragPosLightSpace;

out vec4 FragColor;

uniform vec3 objectColor;
uniform vec3 viewPosition;
uniform sampler2D diffuseTexture;
uniform bool hasTexture;

uniform int nightMode;
uniform vec3 streetLightPositions[4];
uniform sampler2D shadowMap;
uniform mat4 lightSpaceMatrix;
uniform bool shadowsEnabled;

// Four independent point-shadow cubemaps, one per streetlight.
uniform samplerCube pointShadowMap0;
uniform samplerCube pointShadowMap1;
uniform samplerCube pointShadowMap2;
uniform samplerCube pointShadowMap3;
uniform vec3 pointShadowLightPositions[4];
uniform float pointShadowFarPlane;
uniform bool pointShadowsEnabled;

float calculateShadow(vec3 normal, vec3 lightDirection)
{
    if (!shadowsEnabled)
        return 0.0;

    vec3 projected = FragPosLightSpace.xyz / FragPosLightSpace.w;
    projected = projected * 0.5 + 0.5;

    if (projected.z > 1.0 ||
        projected.x < 0.0 || projected.x > 1.0 ||
        projected.y < 0.0 || projected.y > 1.0)
        return 0.0;

    float bias = max(0.0018 * (1.0 - dot(normal, lightDirection)), 0.00035);
    vec2 texelSize = 1.0 / vec2(textureSize(shadowMap, 0));
    float shadow = 0.0;

    for (int x = -1; x <= 1; ++x)
    {
        for (int y = -1; y <= 1; ++y)
        {
            float closestDepth = texture(shadowMap,
                projected.xy + vec2(x, y) * texelSize).r;
            shadow += (projected.z - bias > closestDepth) ? 1.0 : 0.0;
        }
    }
    return shadow / 9.0;
}

float calculateVisibility(vec3 normal, vec3 lightDirection)
{
    return 1.0 - calculateShadow(normal, lightDirection);
}

float calculatePointShadow(vec3 fragPos, int lightIndex)
{
    if (!pointShadowsEnabled)
        return 0.0;

    vec3 fragToLight = fragPos - pointShadowLightPositions[lightIndex];
    float currentDepth = length(fragToLight);

    // Use explicit sampler selection for GLSL 330 compatibility.
    float closestDepth = 1.0;
    if (lightIndex == 0)
        closestDepth = texture(pointShadowMap0, fragToLight).r;
    else if (lightIndex == 1)
        closestDepth = texture(pointShadowMap1, fragToLight).r;
    else if (lightIndex == 2)
        closestDepth = texture(pointShadowMap2, fragToLight).r;
    else
        closestDepth = texture(pointShadowMap3, fragToLight).r;

    closestDepth *= pointShadowFarPlane;
    const float bias = 0.15;
    return (currentDepth - bias > closestDepth) ? 1.0 : 0.0;
}

const vec3 dayLightDirection = normalize(vec3(-0.5, 1.0, 0.7));

float hash21(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float noise2D(vec2 p)
{
    vec2 cell = floor(p);
    vec2 local = fract(p);
    local = local * local * (3.0 - 2.0 * local);

    float a = hash21(cell);
    float b = hash21(cell + vec2(1.0, 0.0));
    float c = hash21(cell + vec2(0.0, 1.0));
    float d = hash21(cell + vec2(1.0, 1.0));

    return mix(mix(a, b, local.x), mix(c, d, local.x), local.y);
}

void main()
{
    vec3 albedo = objectColor;
    if (hasTexture)
        albedo *= texture(diffuseTexture, TexCoord).rgb;

    vec3 N = normalize(Normal);
    vec3 V = normalize(viewPosition - FragPos);

    bool isGroundTop =
        (FragPos.y > -0.505 && FragPos.y < -0.495 && N.y > 0.90);

    if (isGroundTop)
    {
        float broadVariation = noise2D(FragPos.xz * 0.38);
        float fineVariation = noise2D(FragPos.xz * 3.2);
        albedo *= mix(0.88, 1.10, broadVariation);
        albedo *= mix(0.96, 1.04, fineVariation);
    }

    vec3 lighting;

    if (nightMode == 0)
    {
        vec3 L = normalize(dayLightDirection);
        vec3 H = normalize(L + V);
        float visibility = calculateVisibility(N, L);

        float diffuseStrength = max(dot(N, L), 0.0);
        float specularStrength = pow(max(dot(N, H), 0.0), 40.0);
        float skyFill = 0.10 * (0.5 + 0.5 * N.y);

        vec3 ambient = (0.40 + skyFill) * albedo;
        vec3 diffuse = 0.76 * diffuseStrength * visibility * albedo;
        vec3 specular = 0.16 * specularStrength * visibility * vec3(1.0, 0.97, 0.91);
        lighting = ambient + diffuse + specular;
    }
    else
    {
        float skyFill = 0.025 * max(N.y, 0.0);
        lighting = (0.035 + skyFill) * albedo;

        for (int i = 0; i < 4; ++i)
        {
            vec3 toLight = streetLightPositions[i] - FragPos;
            float distanceToLight = length(toLight);
            vec3 L = normalize(toLight);
            vec3 H = normalize(L + V);

            float diffuseStrength = max(dot(N, L), 0.0);
            float specularStrength = pow(max(dot(N, H), 0.0), 28.0);
            float attenuation = 1.0 / (1.0
                + 0.12 * distanceToLight
                + 0.045 * distanceToLight * distanceToLight);

            vec3 warmLightColor = vec3(1.0, 0.76, 0.45);
            float visibility = 1.0 - calculatePointShadow(FragPos, i);

            lighting += attenuation * warmLightColor * visibility *
                (2.65 * diffuseStrength * albedo +
                 0.10 * specularStrength * vec3(1.0));
        }
    }

    bool isWindowGlass =
        objectColor.r > 0.27 && objectColor.r < 0.34 &&
        objectColor.g > 0.57 && objectColor.g < 0.68 &&
        objectColor.b > 0.72 && objectColor.b < 0.84;

    if (nightMode == 1 && isWindowGlass)
        lighting += vec3(0.55, 0.82, 1.05);

    bool isLampPanel =
        objectColor.r > 0.92 &&
        objectColor.g > 0.72 && objectColor.g < 0.90 &&
        objectColor.b > 0.35 && objectColor.b < 0.52;

    if (nightMode == 1 && isLampPanel)
        lighting += vec3(1.15, 0.78, 0.35);

    lighting = lighting / (vec3(1.0) + max(lighting, vec3(0.0)) * 0.12);
    lighting = pow(max(lighting, vec3(0.0)), vec3(1.0 / 2.2));

    FragColor = vec4(lighting, 1.0);
}
