
#version 330 core
in vec3 worldPosition;
in vec3 worldNormal;
in vec2 uv;

uniform sampler2D diffuseTexture;
uniform bool hasTexture;
uniform vec3 baseColor;
uniform vec3 tint;
uniform vec3 lightPosition;
uniform bool nightMode;

out vec4 FragColor;

void main()
{
    vec3 albedo = baseColor;

    if (hasTexture)
        albedo *= texture(diffuseTexture, uv).rgb;

    albedo *= tint;

    vec3 N = normalize(worldNormal);
    vec3 L = normalize(lightPosition - worldPosition);
    vec3 V = normalize(vec3(19.0, 17.0, 22.0) - worldPosition);
    vec3 H = normalize(L + V);

    float diffuseStrength = max(dot(N, L), 0.0);
    float specularStrength =
        pow(max(dot(N, H), 0.0), 32.0);

    vec3 lighting;

    if (nightMode)
    {
        // Low ambient illumination.
        vec3 ambient = 0.12 * albedo;

        // Warm streetlight illumination with distance falloff.
        float distanceToLight = length(lightPosition - worldPosition);

        float attenuation =
            1.0 / (1.0
                + 0.10 * distanceToLight
                + 0.035 * distanceToLight * distanceToLight);

        vec3 warmLightColor = vec3(1.0, 0.78, 0.52);

        vec3 diffuse =
            1.15 * attenuation * diffuseStrength
            * warmLightColor * albedo;

        // Subtle reflective highlights.
        vec3 specular =
            0.10 * attenuation * specularStrength
            * vec3(1.0, 0.86, 0.68);

        lighting = ambient + diffuse + specular;
    }
    else
    {
        // Original daytime lighting.
        float specular = specularStrength * 0.22;

        lighting =
            albedo * (0.30 + 0.75 * diffuseStrength)
            + vec3(specular);
    }

    FragColor = vec4(lighting, 1.0);
}
