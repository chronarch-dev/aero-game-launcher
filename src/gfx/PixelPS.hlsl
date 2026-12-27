// Aero Game Launcher - the pixel shader of the Direct3D 11 engine (ps_4_0_level_9_1): the atlas texel (point sampled) times the
// vertex colour, both premultiplied. The blend state does ONE, INV_SRC_ALPHA, like the software rasterizer.
Texture2D atlas : register(t0);
SamplerState punct : register(s0);

struct Intrare {
    float4 p : SV_POSITION;
    float2 t : TEXCOORD0;
    float4 c : COLOR0;
};

float4 main(Intrare i) : SV_TARGET {
    return atlas.Sample(punct, i.t) * i.c;
}
