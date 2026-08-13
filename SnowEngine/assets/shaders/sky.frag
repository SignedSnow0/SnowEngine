#version 450

layout (location = 0) in vec2 fragCoord;
layout (location = 0) out vec4 outColor;

// Uniform buffer for camera matrices and time
layout (binding = 0) uniform SkySettings {
    mat4 inverseViewProjection;
    vec3 sunDirection;
    float time;
} settings;

// Simple hash for procedural noise
float hash(vec3 p) {
    p = fract(p * 0.3183099 + vec3(0.1, 0.2, 0.3));
    p *= 17.0;
    return fract(p.x * p.y * p.z * (p.x + p.y + p.z));
}

// 3D Value Noise for clouds
float noise(vec3 x) {
    vec3 i = floor(x);
    vec3 f = fract(x);
    f = f * f * (3.0 - 2.0 * f);
    
    float n = mix(mix(mix(hash(i + vec3(0,0,0)), hash(i + vec3(1,0,0)), f.x),
                      mix(hash(i + vec3(0,1,0)), hash(i + vec3(1,1,0)), f.x), f.y),
                 mix(mix(hash(i + vec3(0,0,1)), hash(i + vec3(1,0,1)), f.x),
                      mix(hash(i + vec3(0,1,1)), hash(i + vec3(1,1,1)), f.x), f.y), f.z);
    return n;
}

// Fractional Brownian Motion (fBm) for cloud density
float fbm(vec3 p) {
    float f = 0.0;
    float amp = 0.5;
    for (int i = 0; i < 4; i++) {
        f += amp * noise(p);
        p *= 2.02;
        amp *= 0.5;
    }
    return f;
}

void main() {
    // 1. Reconstruct world-space ray direction
    vec4 ndcPos = vec4(fragCoord * 2.0 - 1.0, 1.0, 1.0);
    vec4 worldPos = settings.inverseViewProjection * ndcPos;
    vec3 rayDir = normalize(worldPos.xyz / worldPos.w);

    // 2. Base Sky Gradient (Zenith to Horizon)
    float sunDot = dot(rayDir, normalize(settings.sunDirection));
    
    vec3 zenithColor = vec3(0.15, 0.35, 0.65);
    vec3 horizonColor = vec3(0.68, 0.82, 0.95);
    vec3 groundColor = vec3(0.1, 0.1, 0.1);

    // Blend based on ray height
    float upFactor = rayDir.y;
    vec3 skyColor = mix(horizonColor, zenithColor, max(upFactor, 0.0));
    
    // If looking below the horizon, use ground tint
    if (upFactor < 0.0) {
        skyColor = mix(horizonColor, groundColor, min(-upFactor * 2.0, 1.0));
    }

    // 3. Sun Disc and Glow
    float sunDisc = smoothstep(0.998, 0.999, sunDot);
    float sunGlow = pow(max(sunDot, 0.0), 32.0) * 0.5;
    vec3 sunColor = vec3(1.0, 0.95, 0.8) * (sunDisc * 50.0 + sunGlow);
    skyColor += sunColor * max(upFactor, 0.0);

    // 4. Procedural Clouds (Only render above horizon)
    if (upFactor > 0.0) {
        // Project ray onto a flat cloud plane
        vec3 cloudPos = rayDir / (upFactor + 0.1) * 2.0;
        cloudPos.xz += settings.time * 0.05; // Scroll clouds over time

        float cloudDensity = fbm(cloudPos * 0.7);
        cloudDensity = smoothstep(0.4, 0.8, cloudDensity); // Sharpen cloud edges

        // Lighting on clouds based on sun direction
        vec3 cloudColor = vec3(1.0) * (0.5 + 0.5 * max(sunDot, 0.0));
        skyColor = mix(skyColor, cloudColor, cloudDensity * smoothstep(0.0, 0.2, upFactor));
    }

    // 5. Tone mapping & Gamma correction
    skyColor = skyColor / (skyColor + vec3(1.0)); // Reinhard tone mapping
    skyColor = pow(skyColor, vec3(1.0 / 2.2));      // Linear to sRGB

    outColor = vec4(skyColor, 1.0);
}