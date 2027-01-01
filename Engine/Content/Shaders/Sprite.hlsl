#include "ShaderBindings.h"
#include "Lighting.hlsl"

cbuffer SpriteConstants : DEIMOS_B(DEIMOS_SLOT_OBJECT_CONSTANTS)
{
    float4x4 SpriteWorldMatrix;
    float4 SpriteColor;
    float4 SpriteParams;
};

Texture2D SpriteTexture : DEIMOS_T(DEIMOS_SLOT_BASE_COLOR_MAP);
Texture2D SpriteNormalMap : DEIMOS_T(DEIMOS_SLOT_NORMAL_MAP);
SamplerState SpriteSampler : DEIMOS_S(DEIMOS_SLOT_BASE_COLOR_SAMPLER);

struct SpriteInput
{
    float3 position : POSITION;
    float2 uv : TEXCOORD0;
    float4 color : COLOR0;
};

struct SpriteOutput
{
    float4 position : SV_Position;
    float2 uv : TEXCOORD0;
    float4 color : COLOR0;
    float3 worldPosition : TEXCOORD1;
};

SpriteOutput SpriteVS(SpriteInput input)
{
    SpriteOutput output;
    float4 world = mul(float4(input.position, 1.0), SpriteWorldMatrix);
    output.position = mul(world, ViewProjectionMatrix);
    output.uv = input.uv;
    output.color = input.color * SpriteColor;
    output.worldPosition = world.xyz;
    return output;
}

float3 SpriteNormal(SpriteOutput input, float3 facing)
{
    float3 deltaX = ddx(input.worldPosition);
    float3 deltaY = ddy(input.worldPosition);
    float2 uvX = ddx(input.uv);
    float2 uvY = ddy(input.uv);
    float determinant = uvX.x * uvY.y - uvX.y * uvY.x;
    float handedness = determinant < 0.0 ? -1.0 : 1.0;
    float3 right = normalize((deltaX * uvY.y - deltaY * uvX.y) * handedness);
    float3 down = normalize((deltaY * uvX.x - deltaX * uvY.x) * handedness);
    float3 normal = normalize(cross(right, down));
    normal = dot(normal, facing) < 0.0 ? -normal : normal;
    if (SpriteParams.y < 0.5)
    {
        return normal;
    }
    float3 sampled = SpriteNormalMap.Sample(SpriteSampler, input.uv).xyz * 2.0 - 1.0;
    return normalize(sampled.x * right - sampled.y * down + sampled.z * normal);
}

float SpriteLightAttenuation(LightData light, float3 offset)
{
    if ((int)light.DirectionType.w == LIGHT_DIRECTIONAL)
    {
        return 1.0;
    }
    float range = light.PositionRange.w;
    float distanceSquared = dot(offset, offset);
    float ratio = distanceSquared / (range * range);
    float window = saturate(1.0 - ratio * ratio);
    float attenuation = window * window / (1.0 + distanceSquared);
    if ((int)light.DirectionType.w == LIGHT_SPOT)
    {
        float cosAngle = dot(-offset * rsqrt(max(distanceSquared, 1e-8)), light.DirectionType.xyz);
        attenuation *= smoothstep(light.SpotShadow.y, light.SpotShadow.x, cosAngle);
    }
    return attenuation;
}

float3 SpriteLighting(SpriteOutput input)
{
    float3 normal = SpriteNormal(input, -ViewDirectionAt(input.worldPosition));
    float3 total = SampleSky(normal) * AmbientParams.x;
    int count = (int)LightCounts.x;
    for (int i = 0; i < count; ++i)
    {
        LightData light = Lights[i];
        float3 offset = light.PositionRange.xyz - input.worldPosition;
        float3 toLight = (int)light.DirectionType.w == LIGHT_DIRECTIONAL ? -light.DirectionType.xyz : offset * rsqrt(max(dot(offset, offset), 1e-8));
        float facing = SpriteParams.y > 0.5 ? saturate(dot(normal, toLight)) : 1.0;
        total += light.ColorIntensity.rgb * light.ColorIntensity.w * SpriteLightAttenuation(light, offset) * facing / PI;
    }
    return total;
}

float4 SpritePS(SpriteOutput input) : SV_Target0
{
    float4 color = SpriteTexture.Sample(SpriteSampler, input.uv) * input.color;
    if (SpriteParams.x > 0.5 && ViewFlags.x < 0.5)
    {
        color.rgb *= SpriteLighting(input);
    }
    return float4(color.rgb * color.a, color.a);
}
