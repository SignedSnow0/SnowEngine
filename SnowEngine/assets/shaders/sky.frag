#version 460

layout(location = 0) in vec2 inPosition;

layout(location = 0) out vec4 outColor;

layout(binding = 0) uniform Settings {
    mat4 inverseViewProjection;
    vec3 sunDirection;
    float time;
    float sunIntensity;
} uSettings;

float hash(vec3 p) {
    p = fract(p * .3183099 + vec3(.1, .2, .3));
    p *= 17.;
    return fract(p.x * p.y * p.z * (p.x + p.y + p.z));
}

float noise(vec3 x) {
    vec3 i = floor(x);
    vec3 f = fract(x);
    f = f * f * (3. - 2. * f);

    float n = mix(
            mix(mix(hash(i + vec3(0, 0, 0)), hash(i + vec3(1, 0, 0)), f.x),
                mix(hash(i + vec3(0, 1, 0)), hash(i + vec3(1, 1, 0)), f.x), f.y),
            mix(mix(hash(i + vec3(0, 0, 1)), hash(i + vec3(1, 0, 1)), f.x),
                mix(hash(i + vec3(0, 1, 1)), hash(i + vec3(1, 1, 1)), f.x), f.y),
            f.z);
    return n;
}

float fbm(vec3 p) {
    float f = 0.;
    float amp = .5;
    for (int i = 0; i < 4; i++) {
        f += amp * noise(p);
        p *= 2.02;
        amp *= .5;
    }
    return f;
}

void main() {
    vec4 ndcPos = vec4(inPosition * 2. - 1., 1., 1.);
    vec4 worldPos = uSettings.inverseViewProjection * ndcPos;
    vec3 rayDir = normalize(worldPos.xyz / worldPos.w);

    float sunDot = dot(rayDir, normalize(uSettings.sunDirection));

    vec3 zenithColor = vec3(.15, .35, .65);
    vec3 horizonColor = vec3(.68, .82, .95);
    vec3 groundColor = vec3(.1, .1, .1);

    float upFactor = rayDir.y;
    vec3 skyColor = mix(horizonColor, zenithColor, max(upFactor, 0.));

    if (upFactor < 0.) {
        skyColor = mix(horizonColor, groundColor, min(-upFactor * 2., 1.));
    }

    float sunDisc = smoothstep(.998, .999, sunDot);
    float sunGlow = pow(max(sunDot, 0.), 32.) * .5;
    vec3 sunColor =
        vec3(1., .95, .8) * (sunDisc * 50. + sunGlow) * uSettings.sunIntensity;
    skyColor += sunColor * max(upFactor, 0.);

    if (upFactor > 0.) {
        vec3 cloudPos = rayDir / (upFactor + .1) * 2.;
        cloudPos.xz += uSettings.time * .05;

        float cloudDensity = fbm(cloudPos * .7);
        cloudDensity = smoothstep(.4, .8, cloudDensity);

        vec3 cloudColor = vec3(1.) * (.5 + .5 * max(sunDot, 0.));
        skyColor = mix(skyColor, cloudColor,
                cloudDensity * smoothstep(0., .2, upFactor));
    }

    outColor = vec4(skyColor, 1.);
}
