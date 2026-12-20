#pragma once

namespace tee {
// Colors are deliberately authored in display space. The atlas, the cel
// palette and HUD share the same UNORM target, so a flat swatch stays exact.
inline constexpr char kShader[] = R"hlsl(
cbuffer Scene : register(b0) {
    row_major float4x4 uMVP;
    row_major float4x4 uWorld;
    row_major float4x4 uNormal;
    float4 uTint;
    float4 uEyeTime;
    float4 uParams;
    float4 uUv;
    float4 uScreen;
    float4 uDomain;
}
struct In {
    float3 p:POSITION;
    float3 n:NORMAL;
    float4 c:COLOR;
    float2 uv:TEXCOORD;
};
struct Out {
    float4 p:SV_POSITION;
    float3 n:NORMAL;
    float4 c:COLOR;
    float2 uv:TEXCOORD;
    float3 world:TEXCOORD1;
    float3 local:TEXCOORD2;
};

Texture2D Atlas:register(t0);
SamplerState LinearClamp:register(s0);

// Bound only for the original map, never for actors or lifted chunks.
// Restrict the plane tests to the tiny patch around each cut.
cbuffer Sockets : register(b1) {
    uint4 sliceCount;
    float4 slices[20*9];
}
void cutSurface(float3 world) {
    [loop] for(uint j=0;j<sliceCount.x;++j) {
        uint k=j*9;
        float4 base=slices[k];
        float3 p=world-base.xyz;
        if(abs(p.x)>3.15 || abs(p.z)>3.15 || p.y>.39 || p.y<-base.w-.001) continue;
        float outside=-100;
        [unroll] for(int i=1;i<=8;++i) {
            float3 plane=slices[k+i].xyz;
            outside=max(outside,dot(plane.xy,p.xz)-plane.z);
        }
        clip(outside);
    }
}

Out VS(In i) {
    Out o;
    float3 n = mul(float4(i.n,0),uNormal).xyz;
    o.n = n * rsqrt(max(dot(n,n),1.e-10));
    // Temple skulls store their rest pivots in otherwise unused UVs. Give
    // each a rigid roll without rebuilding the ossuary or bending its horns.
    if(uParams.y==9 && i.uv.y>0 && uDomain.x<1) {
        float delay=.029*abs(i.uv.x);
        float lift=sin(3.14159*saturate((uDomain.x-delay)/(1-delay)));
        float a=lift*clamp(i.uv.x*.18,-.78,.78);
        float2 q=i.p.xy-i.uv;
        float2 c=float2(cos(a),sin(a));
        i.p.xy=i.uv+c*q.x+float2(-c.y,c.x)*q.y;
        i.p.y+=lift*(.63-.21*abs(i.uv.x));
        i.p.z-=1.15*lift;
        float2 normal=i.n.xy;
        i.n.xy=c*normal.x+float2(-c.y,c.x)*normal.y;
        o.n=normalize(mul(float4(i.n,0),uNormal).xyz);
    }
    o.world = mul(float4(i.p,1),uWorld).xyz;
    // Keep thin ink strokes visible as the target recedes. Surface and ink
    // use the same depth test, so other solids still occlude the silhouette.
    float ink = uParams.x;
    if(ink>0) {
        ink = max(ink, min(ink*2.2, length(o.world-uEyeTime.xyz)*uScreen.z*.84));
        o.world += o.n * ink;
    }
    o.p = mul(float4(o.world,1),uMVP);
    o.c = i.c*uTint;
    o.uv = lerp(uUv.xy,uUv.zw,i.uv);
    o.local = i.p;
    return o;
}
Out VSSky(In i) {
    Out o = VS(i);
    o.p = float4(i.p.xy*2,.99999,1);
    return o;
}
Out VSUI(In i) {
    Out o = (Out)0;
    o.p = float4(i.p,1);
    o.n = i.n;
    o.c = i.c;
    o.uv = i.uv;
    return o;
}

float hashInk(float2 p) {
    float3 h=frac(p.xyx * float3(.1031,.1030,.0973));
    h += dot(h,h.yzx+33.33);
    return frac((h.x+h.y)*h.z);
}
float inkNoise(float2 p) {
    float2 i=floor(p), f=frac(p);
    f=f*f*(3-2*f);
    return lerp(lerp(hashInk(i),hashInk(i+float2(1,0)),f.x),
                lerp(hashInk(i+float2(0,1)),hashInk(i+1),f.x),f.y);
}
float3 shrineGround(float3 color,float3 at) {
    float power=uDomain.w;
    float luma=dot(color,float3(.30,.58,.12));
    float2 p=at.xz-uDomain.xz;
    float radius=length(p);
    float wave=sin(3.1*radius-uEyeTime.w*5+inkNoise(p*1.5)*4);
    // Preserve the natural ledge colours in shadow; only actual strokes
    // leave luminous seams. No repeating grid projected up the walls.
    float soot=inkNoise(p*.41+at.y*.37);
    float3 red=float3(.026,.003,.014)+float3(.69,.064,.037)*luma*luma;
    red+=float3(.079,.008,.003)*(wave*.5+.5+soot);
    red+=color*float3(.083,.048,.052);
    return lerp(color,red,power);
}
float woodWave(float phase, float width) {
    float edge = max(fwidth(phase),.005);
    return (1 - smoothstep(width-edge, width+edge, abs(frac(phase+.5)-.5)))
           * (1 - smoothstep(.30,.85,edge));
}
float3 woodColor(Out i, float3 body, bool logEnd) {
    float2 st = i.uv;
    float u = st.x * 20;
    float v = st.y;
    float wave = .17*sin(9*v+2.1*u) + .09*sin(16*v-u*3.77);
    float2 grainUv = float2(frac(st.x*4)-.5,(v-.51)*.62);
    float knot = length(grainUv*float2(1.8,1));
    float g = u + wave + .23*sin(u*.942 + v*5);
    float veins = woodWave(g,.051) + .32*woodWave(g*2+.31,.03);
    if(logEnd) {
        float radial = length(i.local.xy + float2(.024,.036));
        float rings = woodWave(radial*7.7+.09*sin(28*i.local.x)+.07*cos(25*i.local.y),.065);
        return float3(.94,.71,.38) * (1 - rings*.27) * (1 - smoothstep(.397,.43,radial)*.34);
    }
    float groove = smoothstep(.19,.22,knot);
    float curl = woodWave(knot*8.3,.088) * (1-groove);
    float band = smoothstep(.425,.44,abs(i.local.z));
    return body * (1.03 - .30*veins*groove - .43*curl - .16*band + .09*cos(g*3.14159));
}
float4 PSSolid(Out i):SV_TARGET {
    float kind = uParams.y;
    float3 base = i.c.rgb;
    if(kind>.5 && kind<1.5) {
        cutSurface(i.world);
        if(uDomain.w>0) base=shrineGround(base,i.world);
        return float4(base,i.c.a);
    }

    float3 n = normalize(i.n);
    float3 v = normalize(uEyeTime.xyz-i.world);
    float3 light = normalize(float3(.55,.88,-.34) + v*.65);
    float d = dot(n,light);
    float nv = saturate(dot(n,v));
    if(kind>4.5 && kind<5.5) {
        // Perpendicular view component keeps the stripe in the middle of
        // the cylinder, including when looking almost along the beam.
        float3 axis = normalize(uWorld[2].xyz);
        float3 radial = v - axis * dot(v,axis);
        float face = abs(dot(n,radial))*rsqrt(max(1.e-7,dot(radial,radial)));
        float3 col = lerp(float3(.10,.10,.39),float3(.19,.39,1),smoothstep(.44,.65,face));
        col = lerp(col,float3(.41,.85,1),smoothstep(.72,.83,face));
        return float4(lerp(col,float3(.98,1,1),smoothstep(.89,.94,face)),1);
    }
    if(kind>5.5 && kind<6.5) {
        float hot = saturate(nv + .06 * n.y);
        float3 flame = lerp(float3(.94,.22,.04),float3(1,.51,.035),smoothstep(.16,.28,hot));
        flame = lerp(flame,float3(1,.84,.09),smoothstep(.50,.62,hot));
        flame = lerp(flame,float3(1,1,.76),smoothstep(.79,.89,hot));
        return float4(flame*base,1);
    }
    if(kind>6.5 && kind<7.5) {
        float3 col = base * (.67+.16*saturate(d)+.30*smoothstep(.0,.11,d));
        col += float3(.14,.12,.09)*smoothstep(.78,.94,d);
        return float4(col*lerp(.77,1,smoothstep(.10,.24,nv)),1);
    }
    if(kind>8.5) {
        // The ground cuts the moving mesh at the same height as its hull.
        // A negative domain denotes the monochrome close-up, not the map.
        if(uDomain.w>=0) clip(i.world.y-uDomain.y);
        if(uDomain.w<-1.5) return float4(.032,.030,.033,1);
        if(uDomain.z>0) {
            // Erode along world-space veins rather than fading hundreds
            // of overlapping opaque surfaces with alpha blending.
            float ash=inkNoise(i.world.xy*2.4+i.world.z);
            float solid=ash+.19*inkNoise(i.world.xz*8)-1.21*uDomain.z;
            clip(solid);
            if(solid<.041) return float4(1,.17,.024,1);
        }
        float edge=saturate(1-abs(dot(n,v)));
        float grain=hashInk(floor(i.p.xy));
        float hatch=inkNoise(i.local.xy*float2(43,4)+i.local.z*9);
        float shade=.46+.22*step(-.25,d)+.32*step(.34,d);
        float3 col=base*shade+float3(.48,.027,.01)*pow(edge,3)*saturate(base.r*3);
        float gray=dot(base,float3(.30,.59,.11))*(.94+.085*step(.16,d));
        gray*=1-.38*smoothstep(3.4,7.3,i.world.y);
        // Fine, broken seams anchored to bone, not to the screen.
        float split=abs(inkNoise(i.local.xy*float2(6,4)+.34*hatch+i.local.z*2)-.48);
        gray*=1-.64*(1-smoothstep(.0,.016,split))*step(.56,hatch);
        col=lerp(col,gray.xxx,saturate(-uDomain.w));
        col*=.89+.075*grain+.11*hatch;
        col*=1-.88*smoothstep(.81,.94,edge+.05*hatch);
        return float4(col,i.c.a);
    }
    if(kind>7.5) {
        // The wave is a transparent shell; render just its facing surface.
        clip(dot(n,v));
        float rim = 1-smoothstep(.025,.26,nv);
        float alpha = .016+.69*rim+.15*(1-smoothstep(.0,.55,nv));
        return float4(lerp(base,1,rim*.87),i.c.a*alpha);
    }
    // A broad warm midtone, a thin reflected-light rim and one legible
    // two-tone crescent. This is intentionally not a glossy plastic shader.
    float e = max(.015, fwidth(d)*.68);
    float fill = smoothstep(.09-e,.09+e,d);
    float3 shade = lerp(float3(.78,.735,.73),float3(1,1,1),fill);
    shade *= .955+.067*saturate(d);
    float glint = smoothstep(.925,.948,d);
    if(kind>1.5 && kind<2.5) {
        base = woodColor(i,base,abs(i.local.z)>.499);
        glint *= .33;
    } else if(kind>2.5 && kind<3.5) {
        base *= .97+.055*sin(i.uv.x*31.4159 + .35*cos(13*i.uv.y));
    }
    float3 rgb = base * shade;
    float edge = smoothstep(.72,.94,1-nv);
    rgb = lerp(rgb,float3(1,.955,.8),edge*.125 * (.3+fill*.7));
    rgb = lerp(rgb,float3(1,.983,.894),glint * (kind>3.5 ? .29 : .085));
    rgb += .022 * saturate(-n.y) * float3(.50,.68,1.0);
    return float4(rgb,i.c.a);
}
float4 PSSprite(Out i):SV_TARGET {
    // Texture mipmaps contain premultiplied RGB. Only unassociate after
    // filtering to avoid a dark fringe around alpha-cut silhouettes.
    float4 t = Atlas.Sample(LinearClamp,i.uv);
    float a = t.a * i.c.a;
    clip(a - .012);
    return float4(t.rgb/max(t.a,.001)*i.c.rgb,a);
}
float4 PSDecal(Out i):SV_TARGET {
    float2 p = i.uv*2-1;
    if(uParams.z>7.5) {
        // True world-space ribbons: x runs from the heel to the live tip,
        // y crosses the cut. Narrow, anti-aliased core with a red afterglow.
        float taper=saturate(1-p.x*p.x);
        float pen=max(.055,fwidth(p.y)*.55);
        if(i.c.b>.5) cutSurface(i.world);
        float slit=abs(p.y+.048*taper);
        float white=(1-smoothstep(.0,pen,slit-.086*taper))*i.c.r;
        float ink=1-smoothstep(0,pen,abs(p.y)-.31*taper);
        float heat=exp2(-5.1*abs(p.y))*taper;
        float tip=exp2(-9*abs(p.x-.74)-3.1*abs(p.y))*i.c.r;
        float3 col=float3(.048,.001,.012)+float3(.98,.039,.012)*(heat*i.c.g+tip);
        col+=float3(1,.91,.73)*(white+tip);
        float alpha=max(max(ink*.91,heat*.77),white+tip);
        return float4(col,i.c.a*saturate(alpha)*saturate(taper*6));
    }
    float d = length(p);
    float a = 0;
    float3 rgb = i.c.rgb;
    float kind = uParams.z;
    float param = uParams.w;
    float aa = max(fwidth(d),.001);
    if(kind<.5) {
        float inner = 1-saturate(param);
        a = (1-smoothstep(inner,1,d)) * (1-.36*d*d);
    } else if(kind<1.5) {
        // A painted spawn tile, never a collision obstacle. Match the small
        // compass motif from the supplied flat-plate reference.
        float2 q = abs(p);
        float border = max(q.x,q.y);
        float ink = 1-smoothstep(.89,.89+aa,border);
        rgb *= 1 - .21*smoothstep(.875,.89,border);
        float4 studs = float4(q-.76,p);
        float bolt = 1-smoothstep(.022,.022+aa,length(studs.xy));
        float spokes = cos(8*atan2(p.y,p.x));
        float radius = .51 + .23 * pow(saturate(spokes),3);
        float rim = smoothstep(.422-aa,.422,d)*(1-smoothstep(radius,radius+aa,d));
        float ring = 1-smoothstep(.014,.014+aa,abs(d-.34));
        rgb = lerp(rgb,float3(.215,.267,.348),max(max(rim,ring),bolt*.7));
        a = 1-smoothstep(.89,.89+aa,border);
    } else if(kind<2.5) {
        float2 k = sqrt(abs(p));
        a = 1-smoothstep(.96-aa,1.03+aa,k.x+k.y);
    } else if(kind<3.5) {
        float angle = atan2(p.x,-p.y);
        float petal = abs(frac(angle*.7957747+.5)-.5)*2;
        float edge = .38+.59*(1-petal)*(1-petal*.34);
        a = 1-smoothstep(edge-aa,edge+aa,d);
        rgb = lerp(rgb,float3(.26,.13,.08),smoothstep(edge-.145,edge-.07,d));
    } else if(kind<4.5) {
        a = saturate(1-d*d);
        a *= a*a;
    } else if(kind<5.5) {
        a = 1-smoothstep(param-aa,param+aa,abs(d-(.96-param)));
    } else if(kind<6.5) {
        float band = saturate(1-abs(p.y));
        a = band*band*(1-smoothstep(.96,1,abs(p.x)));
    } else {
        // A black brush cut, a narrow white cutting edge and a hot leading tip.
        float taper=max(0,1-abs(p.x));
        float y=p.y+.08*taper*(hashInk(floor(p*float2(86,1)))-.5);
        float coverage=1-smoothstep(.0,max(fwidth(y),.014),abs(y)-.67*taper);
        float shine=1-smoothstep(.0,.16,abs(y+.23*taper)-.09*taper);
        float glow=exp2(-abs(y)*6)*taper;
        rgb=lerp(float3(.034,.005,.016),float3(1,.055,.016),glow*param);
        rgb=lerp(rgb,float3(1,.95,.85),shine*param);
        a=coverage*(1-smoothstep(.90,1,abs(p.x)));
    }
    return float4(rgb,i.c.a*a);
}
float4 PSFont(Out i):SV_TARGET {
    float value = Atlas.Sample(LinearClamp,i.uv).r - .5;
    float2 grad = float2(ddx(value),ddy(value));
    float dist = value / max(length(grad),.0001);
    float fill = smoothstep(-.58,.58,dist);
    float stroke = smoothstep(-.58,.58,dist + i.n.x);
    float3 c = lerp(float3(.088,.128,.20),i.c.rgb,fill/max(stroke,.001));
    return float4(c,i.c.a * lerp(fill,stroke,.80));
}
float4 PSRound(Out i):SV_TARGET {
    float2 size = i.n.xy;
    float2 q = (abs(2*i.uv-1)-1)*size + i.n.z;
    float dist = length(max(q,0))+min(max(q.x,q.y),0)-i.n.z;
    return float4(i.c.rgb,i.c.a*saturate(.5-dist));
}
)hlsl";
} // namespace tee
