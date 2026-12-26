#include "Motion.h"

namespace tee::motion {
namespace {

struct Key {
    float time;
    V3 grip, axis, across;
};

// Hand-driven sweep from the left shoulder, finishing in a mirrored rest
// pose. The head lags the wrist on the way up and overshoots after contact.
// The return takes a different path, so a combo never runs the clip backwards.
constexpr Key swing[] = {
    {0,          {-.55f,-.27f,-.98f}, { .76f, .65f, .04f}, { .65f,-.76f, .21f}},
    {.035f,      {-.79f,-.20f,-.79f}, { .34f, .90f,-.38f}, { .92f,-.34f, .24f}},
    {.067f,      {-.99f, .01f,-.33f}, {-.62f, .72f,-.32f}, { .77f, .63f,-.22f}},
    {.096f,      {-.91f, .19f, .49f}, {-.565f,.414f,.76f}, { .71f, .60f, .38f}},
    {StrikeTime, {-.53f, .055f,.95f}, { .34f,-.106f,.938f},{ .94f, .1f, -.35f}},
    {.153f,      { .36f,-.025f,1.06f},{ .79f,-.21f, .51f}, { .62f, .03f,-.86f}},
    {.185f,      { .92f,-.10f, .566f},{ .887f,-.13f,-.428f},{-.33f,.42f,-.90f}},
    {.222f,      { .98f,-.066f,-.50f},{ .51f, .48f,-.74f}, { .12f, .83f, .54f}},
    {.271f,      { .68f,-.18f,-.93f}, {-.35f, .865f,-.28f},{ .94f, .35f,-.06f}},
    {.301f,      { .52f,-.28f,-.99f}, {-.81f, .60f, .08f}, { .60f, .81f,-.23f}},
    {SwingTime,  { .55f,-.27f,-.98f}, {-.76f, .65f, .04f}, { .65f, .76f,-.21f}}
};

constexpr Key viewSwing[] = {
    {0,          {-.49f,-.502f,1.03f},{ .34f,.92f,.18f},{ .92f,-.34f,.19f}},
    {.053f,      {-.54f,-.39f, .98f}, {-.19f,.98f,.11f},{ .98f, .19f,.16f}},
    {.093f,      {-.38f,-.31f, .96f}, {-.53f,.79f,.42f},{ .85f, .51f,.03f}},
    {StrikeTime, {-.13f,-.235f,1.07f},{ .34f,.57f,.75f},{ .94f, .02f,-.36f}},
    {.163f,      { .27f,-.345f,1.05f},{ .78f,.16f,.59f},{ .57f, .32f,-.82f}},
    {.211f,      { .54f,-.46f, .98f}, { .29f,.69f,.66f},{ .91f,-.41f,.11f}},
    {.286f,      { .47f,-.49f,1.04f}, {-.39f,.92f,.16f},{ .92f, .39f,-.2f}},
    {SwingTime,  { .49f,-.502f,1.03f},{-.34f,.92f,.18f},{ .92f, .34f,-.19f}}
};

template<size_t N>
HammerPose Sample(const Key (&track)[N], float age, float scale)
{
    size_t k=0;
    while(k+2<N && age>track[k+1].time) ++k;
    const Key &a=track[k], &b=track[k+1];
    const Key &before=track[k ? k-1 : k], &after=track[std::min(k+2,N-1)];
    const float dt=b.time-a.time;
    const float t=std::clamp((age-a.time)/dt,0.f,1.f);
    // Hermite interpolation with time-aware, shared endpoint tangents.
    auto curve=[&](V3 Key::*field) {
        const V3 m0=k==0 ? V3{} : (b.*field-before.*field)*(dt/(b.time-before.time));
        const V3 m1=k+2>=N ? V3{} : (after.*field-a.*field)*(dt/(after.time-a.time));
        return Lerp(a.*field,b.*field,t*t*(3-2*t)) +
            m0*(t*(1-t)*(1-t)) - m1*(t*t*(1-t));
    };
    return {curve(&Key::grip),curve(&Key::axis),curve(&Key::across),scale};
}

float Ease(float time)
{
    const float t=std::clamp(time,0.f,1.f);
    return t*t*(3-2*t);
}

HammerPose Path(float age, float aim, bool firstPerson)
{
    HammerPose pose = firstPerson ? Sample(viewSwing,age,.235f) : Sample(swing,age,1.f);
    pose.axis=Normalize(pose.axis);
    if(firstPerson) {
        // The view model is already in camera space. Give it a small
        // wrist lift at rest without rotating by camera pitch twice.
        const float rest=1-Ease(age/.086f)*Ease((SwingTime-age)/.120f);
        pose.palm.y+=.072f*aim*rest;
    } else {
        // The parked head sits behind the shoulder, so lifting the wrist
        // there takes the opposite rotation from a strike in front.
        const float reach=Ease((age-.087f)/.038f)*Ease((.232f-age)/.041f);
        pose.palm+=Normalize(pose.Head())*(.20f*reach);
        const float sweep=Ease(age/.050f)*Ease((SwingTime-age)/.161f);
        const float pitch=std::asin(std::clamp(aim,-1.f,1.f));
        const float angle=std::lerp(-.42f*aim,pitch,sweep);
        const float c=std::cos(angle),s=std::sin(angle);
        auto tilt=[&](V3 p){ return V3{p.x,c*p.y+s*p.z,c*p.z-s*p.y}; };
        pose.palm=tilt(pose.palm);
        pose.axis=tilt(pose.axis);
        pose.across=tilt(pose.across);
    }
    return pose;
}

} // namespace

HammerPose SampleHammer(float age, float aim, bool firstPerson)
{
    HammerPose pose=Path(age,aim,firstPerson);
    pose.across=Normalize(pose.across-pose.axis*Dot(pose.axis,pose.across));
    // The ends of the cylinder are interchangeable. Choose the same end
    // throughout the swing, including the turn out of the wind-up.
    if(!firstPerson) pose.across=-pose.across;
    const float follow=firstPerson
        ? Ease((age-.061f)/.034f)*Ease((.187f-age)/.033f)
        : Ease((age-.025f)/.035f)*Ease((.283f-age)/.056f);
    if(follow<=0) return pose;

    // Use animation time rather than the previous rendered frame. Keep the
    // original head path, point its round face down the tangent, then solve
    // back to the wrist. Projecting the tangent onto the old handle instead
    // would still make the motion glance sideways at the middle of the arc.
    constexpr float h=.002f;
    const V3 head=pose.Head();
    const V3 tangent=Normalize(Path(age+h,aim,firstPerson).Head()-
                               Path(age-h,aim,firstPerson).Head());
    pose.across=Normalize(Lerp(pose.across,tangent,follow));
    pose.axis=Normalize(pose.axis-pose.across*Dot(pose.axis,pose.across));
    pose.palm=head-pose.axis*(HammerPose::GripToHead*pose.size);
    return pose;
}

BladePose SampleBlade(float age,float aim,bool firstPerson)
{
    // The hand starts on the same shoulder as the mallet. Lead with the
    // wrist, cut up through the aim ray, then carry the tip over the back.
    constexpr Key draw[]={
        {0,    {-.55f,-.27f,-.98f},{ .76f, .65f, .04f}, {-.65f,.76f,0}},
        {.03f, {-.91f,-.35f,-.72f},{ .10f, .61f,-.79f}, { .12f,.8f,.6f}},
        {.065f,{-1.1f,-.46f, .10f},{-.87f, .04f,-.50f}, { .04f,1,0}},
        {.088f,{-.86f,-.36f, .75f},{-.83f,-.19f, .54f}, {-.15f,1,0}},
        {.12f, {-.20f,-.12f,1.15f},{ .095f,.057f,1},   {-.5f,.87f,0}},
        {.16f, { .73f, .30f, .83f},{ .69f, .57f, .45f}, {-.6f,.8f,0}},
        {.20f, { .97f, .42f, .38f},{ .72f, .68f, .13f}, {-.65f,.75f,0}},
        {.27f, { .97f, .30f,-.38f},{ .33f, .91f,-.25f}, {-.85f,.32f,.2f}},
        {.36f, { .48f, .01f,-1.0f},{ .19f, .85f,-.49f}, {-.95f,.2f,0}},
        {.44f, {-.32f,-.20f,-1.07f},{.66f, .72f,-.19f}, {-.74f,.67f,0}},
        {BladeTime,{-.55f,-.27f,-.98f},{.76f,.65f,.04f},{-.65f,.76f,0}}
    };
    constexpr Key view[]={
        {0,    {-.59f,-.54f,.82f},{-.82f,.42f,.36f},{.4f,.9f,.1f}},
        {.065f,{-.38f,-.32f,.85f},{-.78f,.15f,.61f},{.1f,1,0}},
        {.09f, {-.27f,-.24f,.91f},{-.58f,.05f,.81f},{-.12f,1,0}},
        {.12f, {-.16f,-.18f,.96f},{ .24f,.29f,.93f},{-.5f,.87f,0}},
        {.16f, { .25f,-.08f,.91f},{ .69f,.64f,.34f},{-.6f,.8f,0}},
        {.21f, { .44f,-.11f,.86f},{ .73f,.64f,.23f},{-.68f,.74f,0}},
        {.31f, { .77f,-.49f,.76f},{ .87f,.48f,.13f},{-.48f,.87f,0}},
    };
    auto key=firstPerson ? Sample(view,age,.31f) : Sample(draw,age,1.f);
    const float pitch=firstPerson ? 0 : std::asin(std::clamp(aim,-1.f,1.f))*
        Ease(age/.078f)*Ease((.31f-age)/.11f);
    const float c=std::cos(pitch),s=std::sin(pitch);
    auto tilt=[&](V3 v){return V3{v.x,c*v.y+s*v.z,c*v.z-s*v.y};};
    const V3 axis=Normalize(tilt(key.axis));
    const V3 spine=tilt(key.across);
    V3 palm=tilt(key.palm);
    // Leave clearance for the pommel when the shaft points radially out.
    if(!firstPerson)
        palm+=Normalize(palm)*(.32f*Ease((age-.042f)/.035f)*Ease((.32f-age)/.055f));
    return {palm,axis,Normalize(spine-axis*Dot(axis,spine)),key.size};
}

} // namespace tee::motion
