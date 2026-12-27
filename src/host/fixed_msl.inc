/* Included by dxso.c to share its varying layout, alpha test and fog. */
#include "fixed.h"
#define MSL(...) #__VA_ARGS__ "\n"

static void fixed_vertex(sb *o) {
    sb_add(o, "%s", MSL(
        struct Inputs {
            float4 pos [[attribute(0)]], diffuse [[attribute(1)]], specular [[attribute(2)]];
            float3 normal [[attribute(3)]];
            float4 t0 [[attribute(4)]], t1 [[attribute(5)]], t2 [[attribute(6)]], t3 [[attribute(7)]];
            float4 t4 [[attribute(8)]], t5 [[attribute(9)]], t6 [[attribute(10)]], t7 [[attribute(11)]];
        };
        struct Light {
            uint type;
            packed_float4 diffuse, specular, ambient;
            packed_float3 position, direction;
            float range, falloff, a0, a1, a2, theta, phi;
        };
        struct Vertex {
            float4x4 world, view, projection, textureMatrix[8];
            float4 viewport;
            uint transformed, diffuse, specular, lighting;
            uint coords[8], flags[8], ambient, colorVertex, source[4];
            packed_float4 material[4];
            float power;
            uint enabled[8];
            Light light[8];
            uint fogMode, rangeFog, dimensions[8];
        };
        vertex dxso_varyings dxso_main(Inputs v [[stage_in]], constant Vertex& F [[buffer(0)]],
                                      constant dxso_params& P [[buffer(3)]]) {
            dxso_varyings out;
            out.d0 = F.diffuse ? v.diffuse : float4(1);
            out.d1 = F.specular ? v.specular : float4(0);
            out.fog = F.transformed && F.specular ? v.specular.a : 1.0;
            float4 world = F.world * float4(v.pos.xyz, 1);
            float4 eye = F.view * world;
            float3 normal = (F.world * float4(v.normal, 0)).xyz;
            normal *= rsqrt(max(dot(normal, normal), 1e-20f));
            if (F.transformed) {
                float2 xy = (v.pos.xy - F.viewport.xy + 0.5) / F.viewport.zw;
                out.pos = float4(xy * float2(2,-2) + float2(-1,1), v.pos.z, 1);
                if (v.pos.w != 0) out.pos /= v.pos.w;
            } else {
                out.pos = F.projection * eye;
                out.pos.xy += P.half_pixel * out.pos.w;
                if (F.lighting) {
                    float4 mat[4];
                    for (int j=0; j<4; ++j) {
                        uint src = F.colorVertex ? F.source[j] : 0;
                        mat[j] = src == 1 && F.diffuse ? v.diffuse :
                                 src == 2 && F.specular ? v.specular : float4(F.material[j]);
                    }
                    float3 rgb = mat[3].rgb + mat[1].rgb * argb(F.ambient).rgb;
                    float3 spec = 0;
                    for (int j=0; j<8; ++j) {
                        if (!F.enabled[j]) continue;
                        constant Light& l = F.light[j];
                        float3 dir = -float3(l.direction);
                        float weight = 1;
                        if (l.type != 3) {
                            dir = float3(l.position) - world.xyz;
                            float dist = length(dir);
                            if (dist > l.range) continue;
                            dir /= max(dist, 1e-8f);
                            weight = 1 / max(l.a0 + dist*(l.a1 + dist*l.a2), 1e-8f);
                            if (l.type == 2) {
                                float outer = cos(l.phi*0.5), inner = cos(l.theta*0.5);
                                float c = dot(-dir, float3(l.direction));
                                weight *= c <= outer ? 0.0 : pow(saturate((c-outer)/max(inner-outer,1e-8f)), l.falloff);
                            }
                        }
                        float ndl = saturate(dot(normal, dir));
                        rgb += weight * (mat[1].rgb * float4(l.ambient).rgb + ndl * mat[0].rgb * float4(l.diffuse).rgb);
                        if (ndl > 0 && F.power > 0) {
                            float3 halfDir = normalize((F.view * float4(dir,0)).xyz - normalize(eye.xyz));
                            spec += weight * mat[2].rgb * float4(l.specular).rgb *
                                pow(saturate(dot((F.view * float4(normal,0)).xyz,halfDir)),F.power);
                        }
                    }
                    out.d0 = saturate(float4(rgb, mat[0].a));
                    out.d1 = saturate(float4(spec,0));
                }
            }
            if (!F.transformed && F.fogMode) {
                float z = F.rangeFog ? length(eye.xyz) : abs(eye.z);
                float x = z * P.density;
                if (F.fogMode == 1) out.fog = exp(-x);
                if (F.fogMode == 2) out.fog = exp(-x*x);
                if (F.fogMode == 3) out.fog = P.end == P.start ? float(z <= P.end) : saturate((P.end-z)/(P.end-P.start));
            }
            float4 uv[8] = {v.t0,v.t1,v.t2,v.t3,v.t4,v.t5,v.t6,v.t7}, tc[8];
            for (int i=0; i<8; i++) {
                uint index = F.coords[i] & 7;
                float4 t = uv[index];
                if ((F.flags[i]&255) && F.dimensions[index] == 2) t = float4(t.xy,1,0);
                if ((F.flags[i]&255) && F.dimensions[index] == 1) t = float4(t.x,1,0,0);
                float3 n = (F.view * float4(normal,0)).xyz;
                switch (F.coords[i] >> 16) {
                case 1: t = float4(n,1); break;
                case 2: t = eye; break;
                case 3: t = float4(reflect(normalize(eye.xyz),n),1); break;
                case 4: {
                    float3 r = reflect(normalize(eye.xyz),n) + float3(0,0,1);
                    t = float4(0.5 + float2(0.5,-0.5)*normalize(r).xy, 1, 0);
                    break;
                }
                }
                if (F.flags[i] & 255) t = F.textureMatrix[i] * t;
                tc[i] = t;
            }
            out.t0=tc[0]; out.t1=tc[1]; out.t2=tc[2]; out.t3=tc[3];
            out.t4=tc[4]; out.t5=tc[5]; out.t6=tc[6]; out.t7=tc[7];
            return out;
        }
    ));
}

static void fixed_pixel(sb *o, uint32_t textures) {
    sb_add(o, "%s", MSL(
        struct Pixel { uint stage[8][33], factor, specular; };
        float4 arg(uint sel, thread float4 *values) {
            float4 a = values[min(sel & 15u, 6u)];
            if (sel & 32) a = a.aaaa;
            return sel & 16 ? 1-a : a;
        }
        float4 combine(uint op, float4 a, float4 b, float4 c, thread float4 *v) {
            switch (op) {
            case 2: return a;
            case 3: return b;
            case 4: return a*b;
            case 5: return 2*a*b;
            case 6: return 4*a*b;
            case 7: return a+b;
            case 8: return a+b-0.5;
            case 9: return 2*(a+b-0.5);
            case 10: return a-b;
            case 11: return a+b-a*b;
            case 12: return mix(b,a,v[0].a);
            case 13: return mix(b,a,v[2].a);
            case 14: return mix(b,a,v[3].a);
            case 15: return a+b*(1-v[2].a);
            case 16: return mix(b,a,v[1].a);
            case 18: return a+a.a*b;
            case 19: return a*b+a.a;
            case 20: return a+(1-a.a)*b;
            case 21: return (1-a)*b+a.a;
            case 24: return float4(dot(2*a.rgb-1,2*b.rgb-1));
            case 25: return a*b+c;
            case 26: return mix(b,a,c);
            default: return v[1];
            }
        }
        ));
    sb_add(o, "fragment float4 dxso_main(dxso_varyings in [[stage_in]], constant Pixel& F [[buffer(0)]], constant dxso_params& P [[buffer(3)]]");
    for (int i=0; i<8; i++) {
        unsigned kind = textures >> (4*i) & 15;
        if (kind) sb_add(o, ", %s<float> s%d [[texture(%d)]], sampler z%d [[sampler(%d)]]\n",
                         kind == 4 ? "depth2d" : kind == 2 ? "texturecube" : kind == 3 ? "texture3d" : "texture2d", i,i,i,i);
    }
    sb_add(o, ") {\n");
    sb_add(o, "%s", MSL(
            float4 v[7] = {in.d0,in.d0,float4(1),argb(F.factor),in.d1,float4(0),float4(0)};
            float4 scale = 1;
            float2 offset = 0;
            float4 tc[8] = {in.t0,in.t1,in.t2,in.t3,in.t4,in.t5,in.t6,in.t7};
            for (int i=0; i<8; i++) {
                constant uint *s = F.stage[i];
                if (s[1] <= 1) break;
                float4 uv = tc[i];
                if (s[24] & 256) uv /= uv[clamp(s[24]&255u,1u,4u)-1];
                uv.xy += offset;
                offset = 0;
                bool missing = false;
                switch (i) {
    ));
    for (int i=0; i<8; i++) {
        unsigned kind = textures >> (4*i) & 15;
        if (kind == 4) sb_add(o, "case %d: v[2] = float4(s%d.sample_compare(z%d, uv.xy, uv.z)); break;\n", i,i,i);
        else if (kind) sb_add(o, "case %d: v[2] = s%d.sample(z%d, uv.%s); break;\n", i,i,i,kind==1?"xy":"xyz");
    }
    sb_add(o, "%s", MSL(
                default:
                    if ((s[2]&15) == 2 && s[1] != 3) missing = true;
                    v[2] = float4(1);
                }
                if (missing) break;
                v[2] *= scale;
                scale = 1;
                if (s[1] == 17) { scale = v[2]; continue; }
                if (s[1] == 22 || s[1] == 23) {
                    offset = float2x2(as_type<float>(s[7]),as_type<float>(s[9]),
                                      as_type<float>(s[8]),as_type<float>(s[10])) * v[2].xy;
                    if (s[1] == 23) scale.rgb = saturate(v[2].b*as_type<float>(s[22]) + as_type<float>(s[23]));
                    continue;
                }
                v[6] = argb(s[32]);
                float4 c = combine(s[1],arg(s[2],v),arg(s[3],v),arg(s[26],v),v);
                c.a = combine(s[4],arg(s[5],v),arg(s[6],v),arg(s[27],v),v).a;
                v[s[28] == 5 ? 5 : 1] = saturate(c);
            }
            float4 col = v[1];
            if (F.specular) col.rgb = saturate(col.rgb + in.d1.rgb);
    ));
    metal_finish(o);
    sb_add(o, "return col; }\n");
}

char *dxso_fixed(int pixel, uint32_t textures) {
    sb o = {0};
    head(NULL, &o);
    sb_add(&o, "%s", MSL(
        float4 argb(uint c) { return float4((c>>16)&255,(c>>8)&255,c&255,c>>24)/255.0; }
    ));
    if (pixel) fixed_pixel(&o, textures);
    else fixed_vertex(&o);
    return o.p;
}
#undef MSL
