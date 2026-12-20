#pragma once

namespace tee {

// Appended to the common vertex/pixel interface. The sky receives a view ray;
// the plate receives world-space positions, so looking or moving never drags
// the grid with the camera. Both return display-space colours.
inline constexpr char kBackdropShader[] = R"hlsl(
static const float SkyTurn = 6.28318530718;
static const float3 SkyHorizon = float3(0.812, 0.919, 0.976);

float SkyDither(float2 pixel)
{
    // Sub-LSB dither prevents the long blue gradients from displaying rings.
    return (frac(52.982 * frac(dot(pixel, float2(0.06711, 0.005837)))) - 0.5) / 255.0;
}

// Each cloud has one continuous curved underside and a scalloped crown. The
// two lobes on the ends form little wind-swept tails. Distances are local.
float SkyCloud(float2 p, float shape)
{
    float sides = max(abs(p.x - 0.025) - 0.703, 0.0);
    float d = length(float2(sides, max(1.35 * p.y, -0.76 * p.y))) - 0.135;
    d = min(d, length(p - float2(-0.546, 0.016)) - (0.208 - shape * 0.060));
    d = min(d, length(p - float2(-0.205, 0.096 + shape * 0.056)) - (0.303 + shape * 0.059));
    d = min(d, length(p - float2( 0.125, 0.076 - shape * 0.027)) - (0.263 - shape * 0.038));
    d = min(d, length(p - float2( 0.405, 0.022)) - (0.186 - shape * 0.034));
    d = min(d, length(p - float2( 0.622, 0.002)) - 0.136);
    return max(d, -p.y - 0.142 + 0.104 * p.x * p.x);
}

float3 SkyCloudBand(float3 sky, float azimuth, float altitude, float pixel,
                    float count, float offset, float level, float radius, float opacity,
                    float backlight)
{
    // Integral cell counts and periodic variation make the seam at +/- pi
    // invisible. Never differentiate the wrapped azimuth for anti-aliasing.
    float stepSize = SkyTurn / count;
    float u = (azimuth - offset) / stepSize + 0.5;
    float phase = floor(u) * stepSize;
    float shape = cos(phase * 2.0 + 0.35);
    float scale = radius * (1.0 + 0.13 * shape);
    float y = level - sin(phase * 2.0) * 0.024;
    float2 p = float2((frac(u) - 0.5) * stepSize, altitude - y) / scale;
    p.x *= cos(phase + 0.5) < 0.0 ? -1.0 : 1.0;
    p.y *= 1.10 + shape * 0.18;
    float aa = pixel / scale;
    float edge = 1.0 - smoothstep(-aa, aa, SkyCloud(p, shape));
    float light = smoothstep(-aa, aa, p.y + 0.033 - 0.082 * (p.x - 0.13) * (p.x - 0.13));
    float3 cloud = lerp(float3(0.795, 0.898, 0.964), float3(0.994, 0.998, 1.000), light);
    // Thin clouds become warm and translucent as they drift past the sun.
    cloud = lerp(cloud, float3(1.0, 0.980, 0.868), 0.74 * backlight);
    return lerp(sky, cloud, edge * opacity * (1.0 - 0.38 * backlight));
}

float4 PSSky(Out i) : SV_TARGET
{
    float3 ray = normalize(i.world);
    if(uDomain.w>0) {
        float2 p=ray.xz*4+ray.y*1.3;
        float t=uEyeTime.w*.11;
        float soot=inkNoise(p+t)+.46*inkNoise(p*3.4-t)+.17*inkNoise(p*13);
        float fire=saturate(1.17-abs(ray.y)*1.65+.46*(soot-.93));
        float3 blood=lerp(float3(.021,.001,.012),float3(.99,.039,.026),fire*fire);
        blood*=.62+.38*smoothstep(.24,.91,soot);
        return float4(lerp(SkyHorizon,blood,uDomain.w)+SkyDither(i.p.xy)*3,1);
    }
    float pixel = max(0.0001, 0.6 * (length(ddx(ray)) + length(ddy(ray))));
    if (ray.y <= 0.0)
        return float4(SkyHorizon, 1.0);
    float elevation = ray.y;
    float3 sky = lerp(SkyHorizon, float3(0.247, 0.572, 0.865), 1.0 - exp2(-6.6 * elevation));
    sky.g += 0.034 * saturate(5.0 * elevation) * (1.0 - elevation);

    // A fixed sun in direction space, not a flare glued to the screen.
    float3 sun = normalize(float3(0.47, 0.235, -1.0));
    float3 east = normalize(float3(-sun.z, 0.0, sun.x));
    float3 north = cross(east, sun);
    float2 tangent = float2(dot(ray, east), dot(ray, north));
    float dist = length(ray - sun);
    float glow = exp2(-12.0 * dist * dist);
    float angle = atan2(tangent.y, tangent.x + 0.000001);
    float rays = smoothstep(-0.09, 0.09, cos(angle * 14.0));
    float shafts = rays * (1.0 - smoothstep(0.09, 0.69, dist)) * smoothstep(0.0, 0.12, elevation);
    sky = lerp(sky, float3(1.0, 0.976, 0.817), 0.28 * glow + 0.065 * shafts);

    // i.world is the unnormalised ray on the camera's unit-depth plane.
    // Project only the centre, then measure the radius on that plane to keep
    // the disc round even when looking well away from the sun. The square
    // root preserves its apparent area without stretching either axis.
    float depth = saturate(dot(sun, uWorld[3].xyz));
    float areaScale = sqrt(max(depth, 0.6));
    float3 offset = (i.world * depth - sun) * areaScale;
    float radius = length(offset);
    float aa = max(0.0001, 0.85 * uScreen.z * depth * areaScale);
    float backlight = exp2(-72.0 * radius * radius);
    sky = lerp(sky, float3(1.0, 0.981, 0.804), 0.27 * backlight);
    float halo = 1.0 - smoothstep(0.072 - aa, 0.072 + aa, radius);
    sky = lerp(sky, float3(1.0, 0.987, 0.848), halo * 0.47);
    float disc = 1.0 - smoothstep(0.062 - aa, 0.062 + aa, radius);
    float3 gold = lerp(float3(1.0, 0.898, 0.558), float3(1.0, 0.994, 0.803),
                       saturate(0.5 + dot(offset, normalize(uWorld[1].xyz)) * 8.0));
    sky = lerp(sky, gold, disc);

    if (elevation < 0.36)
    {
        float azimuth = atan2(ray.x, 0.000001 - ray.z);
        float t = uEyeTime.w;
        sky = SkyCloudBand(sky, azimuth, elevation, pixel, 12.0, -0.07 + t * 0.0013, 0.065, 0.085, 0.48, 0.0);
        sky = SkyCloudBand(sky, azimuth, elevation, pixel, 6.0, -0.42 + t * 0.0021, 0.157, 0.162, 0.85, backlight);
    }
    return float4(sky + SkyDither(i.p.xy), 1.0);
}

// Integrate the alternating sign over a pixel, instead of sampling the parity
// of one tile. This keeps the long rows near the horizon from shimmering.
float2 PlateParity(float2 tile, float2 footprint)
{
    float2 a = abs(frac(tile * 0.5 - footprint * 0.25) - 0.5);
    float2 b = abs(frac(tile * 0.5 + footprint * 0.25) - 0.5);
    return (b - a) * (2.0 / footprint) * saturate(1.5 - footprint);
}

float PlateGrid(float2 tile, float2 footprint, float lineWidth)
{
    float2 d = abs(frac(tile + 0.5) - 0.5);
    float2 width = max(lineWidth, footprint);
    float2 coverage = saturate((0.5 * width - d) / footprint + 0.5);
    coverage *= (lineWidth / width) * saturate(1.0 - 2.5 * footprint);
    return max(coverage.x, coverage.y);
}

float4 PSPlate(Out i) : SV_TARGET
{
    cutSurface(i.world);
    float2 tile = i.world.xz / 2.5;
    float2 footprint = max(fwidth(tile), 0.00001);
    float2 parity = PlateParity(tile, footprint);
    float major = PlateGrid(tile, footprint, 0.0085);
    float fine = PlateGrid(tile * 4.0, footprint * 4.0, 0.020);
    float3 colour = float3(0.509, 0.573, 0.661) + 0.032 * parity.x * parity.y;
    colour -= 0.059 * major + 0.044 * fine;

    float distanceToEye = length(i.world - uEyeTime.xyz);
    float mist = 1.0 - exp2(-distanceToEye * (0.0073 + 0.000045 * distanceToEye));
    colour = lerp(colour, SkyHorizon - float3(0.040, 0.060, 0.044), mist);
    if(uDomain.w>0) colour=shrineGround(colour,i.world);
    return float4(colour + SkyDither(i.p.xy), 1.0);
}
)hlsl";

} // namespace tee
