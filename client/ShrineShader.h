#pragma once

namespace tee {

// All coordinates are relative to the picture height. The only inputs are
// the cast clock, the viewport and the foreground/background pass.
inline constexpr char kShrineShader[] = R"hlsl(
float paperInk(float2 p) {
    return inkNoise(p)*.60+inkNoise(p*2.73)*.27+inkNoise(p*8.17)*.13;
}

float inkBand(float d,float w) {
    return 1-smoothstep(w,w+.002,abs(d));
}

// The ragged footing is continuous across the change of camera. The tall
// points travel outwards with the gate instead of flickering in screen space.
float inkFooting(float2 p,float t) {
    float grow=smoothstep(1.18,1.84,t);
    float x=p.x/(.265+.25*grow);
    float tooth=abs(frac(x*16)-.5);
    float height=hashInk(float2(floor(x*16),5));
    float crown=.61-.43*smoothstep(1.18,1.51,t)-.27*grow+.07*x*x;
    crown+=.34*(1-smoothstep(1.14,1.29,t));
    crown-=.105*height*(1-tooth*1.4);
    crown-=.26*(1-smoothstep(.0,.055,abs(abs(x)-.976)));
    crown-=.17*(1-smoothstep(.0,.088,abs(x+.49)));
    return (1-smoothstep(.998,1.023,abs(x)))*smoothstep(-.004,.004,p.y-crown);
}

float4 inkSeal(float2 p,float t,float grain,bool front) {
    float r=length(p);
    float a=atan2(p.y,p.x+.00001)-2.8*r+4.4*t;
    float2 k=float2(cos(a),sin(a));
    float bristle=inkNoise(k*32+r*7);
    float wind=paperInk(k*4+r*1.8);
    float edge=r/(.50+.74*wind+.17*bristle);
    if(front) {
        if(t<.88) {
            float eat=1-smoothstep(.63,.84,t);
            float mask=smoothstep(eat*.61,eat*.61+.022,edge);
            return float4(.005,.001,.008,mask*smoothstep(.65,.76,t));
        }
        // Pillars clear the wrists first, crest, and then close inwards.
        float rise=smoothstep(.94,1.16,t);
        float fan=smoothstep(1.09,1.37,t);
        float dist=abs(abs(p.x)-lerp(.47,.52,fan)+p.y*.021);
        float width=.079+fan*.413;
        float lip=p.y-.58+rise*1.26;
        float lit=1-smoothstep(.25*width,width+.041,dist);
        float g=(.45+.54*lit)*(.36+.64*rise);
        g=lerp(g,.97-.14*length(p)-.19*smoothstep(.13,.16,p.y),fan*fan);
        float mask=(1-smoothstep(width-.012,width+.038,dist))*smoothstep(-.05,.06,lip);
        float footing=inkFooting(p,t);
        g=lerp(g,.115+.103*p.y,footing);
        return float4((g+.024*grain).xxx,max(mask,footing));
    }
    float stain=paperInk(p*float2(4,13)+t*.55);
    float3 bg=lerp(float3(.035,.002,.014),float3(.59,.027,.019),
                   saturate(.34-p.y+.5*(stain-.5)));
    float f=smoothstep(.02,.64,t);
    float rim=.038+f*.442-edge;
    float flare=smoothstep(-.028,.02,rim);
    float thread=smoothstep(.62,.76,bristle)*smoothstep(-.123,.02,rim);
    bg+=float3(.93,.012,.009)*(flare*(.31+wind)+thread);
    float ink=.105*f+1.68*smoothstep(.46,.89,t);
    bg*=smoothstep(ink,ink+.004,edge);
    return float4(bg+.017*grain,1);
}

float4 inkPillars(float2 p,float t,float grain,bool front) {
    float grow=smoothstep(1.345,1.87,t);
    float rough=inkNoise(p*float2(74,5));
    if(!front) {
        float white=1-smoothstep(.83,1.17,abs(p.x)-grow*.34);
        float horizon=smoothstep(.13,.16,p.y)*.19*(1-grow);
        return float4((white*(1.01-.17*length(p)-horizon+.031*grain)).xxx,1);
    }
    float x=abs(p.x)+.006*(rough-.5);
    float throat=.035+.076*grow+1.62*smoothstep(1.84,2.11,t);
    float wipe=1-smoothstep(throat,throat+.018,x+.24*p.y*smoothstep(1.84,2.11,t));
    float density=max(inkFooting(p,t),wipe);
    float g=(.032+.103*saturate(p.y+.6)+.032*rough)*(1-smoothstep(1.80,2.10,t));
    return float4((g+grain*.016).xxx,density);
}

// A changing pressure basin rather than radial repeats: the near lip spills
// left, the far lip folds right, then the hollow fills from below.
float4 inkQuake(float2 p,float t,float grain) {
    float swell=smoothstep(2.08,2.92,t);
    float rise=smoothstep(2.79,3.89,t);
    float2 q=p-float2(.055*(1-swell),.31-.184*swell);
    float2 flow=q*float2(1,1.68);
    float rad=length(flow);
    float twist=(1-saturate(rad))*(3.37-2.61*swell)-2.2*swell;
    float si=sin(twist),co=cos(twist);
    float2 uv=float2(flow.x*co-flow.y*si,flow.y*co+flow.x*si);
    float silt=paperInk(uv*float2(2.7,6.6)+swell);
    float grit=inkNoise(uv*float2(15,43)+silt);
    float crest=rad-.31-.57*swell-.61*(silt-.47)-.13*grit+.24*rise;
    float channel=length((uv-float2(.035,-.071))*float2(.87,1.08))-.12*silt;
    float hollow=(1-smoothstep(.10,.28,channel))*(1-smoothstep(2.49,2.83,t));
    float light=.012+.29*swell+.21*rise;
    float gray=light*(.43+.33*silt+.52*p.y)*(1-smoothstep(-.01,.002,crest))*(1-hollow);
    float fissures=abs(inkNoise(uv*float2(12,6)+silt*.56)-.5);
    gray*=1-.79*inkBand(fissures,.014)*step(.44,grit);
    gray*=1-smoothstep(.25,.72,-p.y+rise*.24);
    float seam=abs(inkNoise(uv*float2(6,18)+.25*grit)-.49);
    gray*=1-.67*(1-smoothstep(.0,.028,seam))*step(.5,silt);
    // The crown is a single mass at first. Tooth seams only become visible
    // once it has broken through the layer of ash.
    float up=smoothstep(2.77,3.39,t);
    float2 rock=float2(p.x,p.y+.94*rise);
    float jag=paperInk(rock*float2(23,5));
    float shoulder=.14+.197*rise+.064*up;
    float top=.027-.36*up-.34*rise;
    float2 dome=float2(p.x+.016*sin(9*p.y+rise),min(0,p.y-top-shoulder*1.34)*.74);
    float contour=length(dome)-shoulder+.061*(jag-.5)+.012*grit+.32*p.y*p.y;
    float crown=1-smoothstep(-.002,.002,contour);
    float lip=.118-.31*p.x+.115*(silt-.48)+.27*rise+.047*(grit-.5);
    lip-=smoothstep(.033,.28,abs(p.x))*(.104+.067*jag);
    float reveal=smoothstep(.0,.008,lip-p.y)*smoothstep(2.78,2.96,t);
    float cut=p.y+.13*p.x+.02*(jag-.5)-lerp(-.72,.31,smoothstep(3.15,3.57,t));
    float bone=.86-.09*abs(p.x)/shoulder+.13*p.y-.13*jag;
    bone*=lerp(1,.43+.65*saturate(p.y+.39),smoothstep(3.30,3.61,t));
    float fissure=abs(frac(p.x*10+.23*jag+.041*grit)-.5);
    bone*=1-.53*(1-smoothstep(.006,.026,fissure))*smoothstep(.48,.63,jag);
    float split=abs(inkNoise(rock*float2(11,4)+jag*.45)-.46);
    bone*=1-.44*inkBand(split,.007)*step(.57,grit);
    bone*=1-.35*step(.46,grain)*step(.61,jag);
    gray=lerp(gray,bone,crown*reveal);
    float sweep=smoothstep(3.16,3.22,t)*(1-smoothstep(3.43,3.73,t));
    float width=.007+.016*grit+.085*smoothstep(3.32,3.61,t);
    gray=lerp(gray,.97,sweep*inkBand(cut,width));
    float2 bank=float2(p.x*5,p.y*26+t*4.2);
    float spray=paperInk(bank);
    float water=p.y+.13*p.x-.37+.19*rise+.13*(spray-.5);
    gray=lerp(gray,.52+.43*step(.38,spray),smoothstep(0,.006,water)*
              smoothstep(3.34,3.62,t)*(1-crown*reveal));
    float debris=smoothstep(.25,.64,abs(p.x))*(1-smoothstep(.01,.4,p.y));
    gray*=1-.39*debris*step(.51,grit);
    return float4((gray+.035*grain).xxx,1);
}

// Ash still clings to the chin when the teeth break the surface. A back
// layer fills the silhouette behind the mesh instead of obscuring the seam.
float4 inkMouth(float2 p,float t,float grain) {
    float open=smoothstep(3.92,4.13,t);
    float ash=paperInk(p*float2(9,13)+float2(0,t*2));
    float x=abs(p.x);
    float chin=p.y+.13-.69*x*x-.23*open+.065*(ash-.5);
    float rock=(1-smoothstep(.39,.405,x+(.51-ash)*.11+.42*p.y*p.y))*
               smoothstep(-.003,.002,chin);
    float r=length(p*float2(1,.83));
    float swirl=atan2(p.y,p.x+.0001)-r*5.3+t*3;
    float2 uv=float2(cos(swirl),sin(swirl));
    float dust=paperInk(uv*float2(3,10)+r*3);
    float curl=1-smoothstep(.0,.005,abs(r-.43+.08*p.y)-.019-.24*(dust-.33));
    float gray=max(rock*(.84+.16*ash),curl*(.39+.32*ash));
    gray*=1-smoothstep(4.03,4.59,t);
    return float4((.022+gray+.03*grain).xxx,1);
}

// Two speeds and opposite directions of parallax. Sharp tops cut across
// the lower incisors while the skulls are still hidden inside the dust.
float4 inkFoam(float2 p,float t,float grain) {
    float blast=smoothstep(3.31,3.93,t)*(1-smoothstep(4.39,5.58,t));
    float x=abs(p.x);
    float2 plume=float2(x-p.y*.49+.13*p.y*p.y,p.y+t*.61);
    float mass=paperInk(plume*float2(17,5)+sign(p.x)*2.8);
    float wisps=inkNoise(plume*float2(90,7)+mass*3);
    float2 nearP=float2(p.x*13,p.y*8+t*4);
    float ripple=paperInk(nearP);
    float lip=p.y-.53+blast*(.118+.19*mass+.081*wisps)+.12*ripple-.12*x;
    float nearLip=p.y-.55+(.06+.33*ripple+.07*wisps)*blast-.17*x;
    float coverage=smoothstep(-.003,.003,lip);
    float gray=lerp(.79-.28*mass,.22+.25*ripple,smoothstep(-.002,.003,nearLip));
    gray*=1-.54*inkBand(lip-.004,.001);
    // The wave shears around both sides of the emerging mouth.
    float curl=smoothstep(3.75,4.03,t)*(1-smoothstep(4.13,4.48,t));
    float crest=length((p-float2(.015,-.11))*float2(1.02,.77));
    float edge=crest-.43-.096*mass-.045*wisps+.164*p.y;
    float wake=inkBand(edge,.012+.07*mass)*smoothstep(-.42,.17,p.y)*curl;
    float after=smoothstep(4.32,4.76,t)*(1-smoothstep(4.76,5.54,t));
    float plumeEdge=p.y-.51+(.12+.21*ripple+.12*mass)*after-.16*x;
    float rolling=smoothstep(-.003,.003,plumeEdge)*after;
    return float4((gray+.05*grain).xxx,max(max(coverage*blast,wake),rolling));
}

// A thin blade crosses the visible temple before the two dark edges
// swallow it. Keep the silhouette legible right up to the strike.
float4 inkSlash(float2 p,float t,float grain) {
    float tip=lerp(-1.2,1.2,saturate((t-6.37)/.17));
    float stroke=1-smoothstep(tip-.022,tip,p.x);
    float y=p.y+.215*p.x+.046;
    float d=abs(y);
    float close=smoothstep(6.51,6.855,t);
    float chip=(inkNoise(p*float2(88,9))-.5)*.061;
    float mask=1-smoothstep(-.003,.003,d-(.82+chip)*close);
    float gleam=exp2(-135*d-9*abs(p.x-tip));
    float blade=stroke*(1-smoothstep(.001,.004,d));
    float fire=saturate(gleam*3+stroke*.42*exp2(-47*d));
    float alpha=max(mask*step(6.51,t),max(blade,fire));
    float3 c=float3(.007,.004,.009)+.016*grain;
    float3 spark=float3(1,.055,.017)*(fire+stroke*exp2(-97*d));
    spark+=float3(1,.95,.85)*(blade+gleam*4);
    return float4(c+spark*(1-smoothstep(6.67,6.86,t)),alpha);
}

float4 inkCut(float2 p,float t,float grain) {
    float streak=inkNoise(p*float2(78,3)+t*2);
    float torn=inkNoise(p*float2(33,15)+t)+.44*streak;
    float gray=.007;
    if(t>=6.98) {
        float shock=smoothstep(6.98,7.20,t)*(1-smoothstep(7.22,7.36,t));
        float rake=abs(abs(p.x)-.47-.3*p.y);
        float scar=abs(p.y-.21*p.x*p.x-.08);
        gray+=.24*shock*max(inkBand(rake,.027+.045*torn),inkBand(scar,.034+.036*streak));
        float burst=1-smoothstep(0,.006,length(p-float2(0,.72))-.45-.049*torn);
        gray+=burst*smoothstep(7.16,7.28,t)*(1-smoothstep(7.30,7.36,t));
        float gap=lerp(.337,.007,smoothstep(7.36,7.598,t))*(1-.41*p.y);
        float splinter=inkNoise(float2(abs(p.x)*27-p.y*4,p.y*4.8+t*13));
        float split=abs(p.x)-gap+.013*(torn-.7)+.19*max(0,splinter-.67);
        gray+=smoothstep(7.30,7.36,t)*(1-smoothstep(-.001,.003,split));
        gray+=.39*exp2(-54*abs(split))*smoothstep(7.32,7.55,t);
        gray+=.31*inkBand(rake,.077*torn)*step(.63,splinter)*smoothstep(7.21,7.33,t);
    }
    return float4((gray+.019*grain).xxx,1);
}

float4 inkSea(float2 p,float t,float grain,bool front) {
    float kick=t-7.60;
    float r=length(p);
    float pulse=exp2(-kick*11);
    float2 ray=p/max(.003,r);
    if(front) {
        float tails=inkNoise(ray*145+r*2.5-t);
        float speed=smoothstep(.28,.97,r)*step(.62,tails);
        float frontEdge=r-.18-kick*4.4-.19*tails;
        float shards=inkBand(frontEdge,.003+.013*tails)*step(.37,tails);
        float fade=saturate((speed*.58+shards)*(1-smoothstep(.09,.65,kick)));
        return float4(1,.43,.33,fade);
    }
    float smoke=paperInk(p*float2(5,3)+float2(0,kick*.42));
    float glow=exp2(-abs(p.y-.165)*6.4);
    float3 crimson=float3(.99,.023,.012);
    float3 sky=float3(.048,.001,.015)+crimson*(.16+.86*glow)*(.42+smoke);
    sky+=float3(.86,.126,.034)*smoothstep(.46,.86,smoke)*glow;
    float d=p.y-.193;
    if(d>0) {
        float2 water=float2(p.x,1)/(d+.047);
        float waves=paperInk(water*float2(1.3,3.7)+float2(0,t*4));
        float dark=1-smoothstep(.31,.49,abs(p.x)+.24*(waves-.42)-d*.45);
        sky=lerp(crimson*.61,float3(.061,.002,.008),dark)*(.31+waves);
        sky+=float3(1,.33,.14)*step(.67,waves)*(.33+glow);
        sky+=float3(.99,.64,.38)*step(.76,waves)*dark;
    }
    sky*=1-.36*r;
    return float4(sky+float3(1,.26,.23)*pulse+.032*grain,1);
}

float4 PSVeil(Out i):SV_TARGET {
    float2 p=(i.uv-.5)*float2(1,uScreen.y/uScreen.x)/.45;
    float t=uParams.y;
    bool front=uParams.z>.5;
    float grain=hashInk(floor(i.p.xy)+floor(t*24))-.5;
    if(t<1.35) return inkSeal(p,t,grain,front);
    if(t<2.12) return inkPillars(p,t,grain,front);
    if(t<5.57 && front) return inkFoam(p,t,grain);
    if(t<3.887) return inkQuake(p,t,grain);
    if(t<4.59) return inkMouth(p,t,grain);
    if(t<6.86) {
        if(front) return inkSlash(p,t,grain);
        float glow=.18*exp2(-abs(p.y-.38)*5.2);
        if(t>5.50) {
            float smoke=paperInk(p*float2(4,7)+float2(0,t*.57));
            glow+=.33*smoke*smoothstep(5.50,6.26,t)*exp2(-abs(p.y+.09)*2);
        }
        return float4((.009+glow+.019*grain).xxx,1);
    }
    if(t<7.60) return inkCut(p,t,grain);
    return inkSea(p,t,grain,front);
}
)hlsl";

} // namespace tee
