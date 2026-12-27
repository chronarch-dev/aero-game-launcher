// Aero Game Launcher - the vertex shader of the Direct3D 11 engine (vs_4_0_level_9_1: runs on every Direct3D 11 feature level,
// 9_1 included). Pixels to clip space; the colour comes as R8G8B8A8_UNORM over our B, G, R, A bytes, so it is swizzled back.
cbuffer Ecran : register(b0) {
    float4 scara;  // 2 / width, -2 / height, unused, unused
};

struct Intrare {
    float2 p : POSITION;
    float2 t : TEXCOORD0;
    float4 c : COLOR0;
};

struct Iesire {
    float4 p : SV_POSITION;
    float2 t : TEXCOORD0;
    float4 c : COLOR0;
};

Iesire main(Intrare i) {
    Iesire o;
    o.p = float4(i.p.x * scara.x - 1.0, i.p.y * scara.y + 1.0, 0.0, 1.0);
    o.t = i.t;
    o.c = i.c.bgra;
    return o;
}
