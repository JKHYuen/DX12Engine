/// From PBR pipeline
Texture2D AlbedoTex : register(t0);
Texture2D NormalTex : register(t1);
Texture2D MaterialTex : register(t2); // [r: ao, g: metallic, b: roughness, a: height]

struct PixelInputType {
    float4 position : SV_POSITION;
    float4 color : COLOR;
    float3 tangent : TANGENT;
    float3 bitangent : BITANGENT;
    float3 normal : NORMAL0;
    float2 uv : TEXCOORD0;
    float4 worldPosition : TEXCOORD1;
    float4 cameraPosition : TEXCOORD2;
    float4 directionalLightViewPosition : TEXCOORD3;
    float3 tangentViewDirection : TEXCOORD4;
};
///

cbuffer BentNormalCB : register(b0) {
    float SampleCount;
};

#define PI 3.14159265358979323846
#define PIOVER2 1.57079632679489661923
#define PIOVER4 0.78539816339744830961

// Interleaved Gradiant Noise
// source: https://blog.demofox.org/2022/01/01/interleaved-gradient-noise-a-different-kind-of-low-discrepancy-sequence/
float IGN(float2 seed) {
    return frac( 52.9829189 * frac(dot(seed, float2(0.06711056, 0.00583715))) );
}

// Hash Without Sin
// source: https://www.shadertoy.com/view/4djSRW
float2 Hash22(float2 p) {
    float3 p3 = frac(float3(p.xyx) * float3(.1031, .1030, .0973));
    p3 += dot(p3, p3.yzx + 33.33);
    return frac((p3.xx + p3.yz) * p3.zy);
}

// source: https://pbr-book.org/4ed/Sampling_Algorithms/Sampling_Multidimensional_Functions#SampleUniformDiskConcentric
float2 ConcentricSampleDisk(float2 uv) {
    float2 offset = 2.0 * uv - 1.0;
    if(offset.x == 0.0 && offset.y == 0.0)
        return float2(0, 0);
    float theta, r;
    if(abs(offset.x) > abs(offset.y)) {
        r = offset.x;
        theta = PIOVER4 * (offset.y / offset.x);
    }
    else {
        r = offset.y;
        theta = PIOVER2 - PIOVER4 * (offset.x / offset.y);
    }
    return r * float2(cos(theta), sin(theta));
}

// Sample cosine weighted hemisphere
float3 SampleCosHemisphere(float2 uv) {
    float2 d = ConcentricSampleDisk(uv);
    return float3(d, sqrt(max(0.0, 1.0 - dot(d, d))));
}

float4 main(PixelInputType i) : SV_TARGET {
    float3 rayDirectionSum = float3(0, 0, 0);
    float rayCount = 0;
    
    for(int n = 0; n < SampleCount; n++) {
        float2 rand2 = Hash22(i.uv);
        float3 randomDirection = SampleCosHemisphere(rand2);

    }
    
    return float4(1.0f, 1.0f, 1.0f, 1.0f);
}