#include "MotionMath.h"
#include <cassert>
#include <cstdio>
#include <limits>
int main(){using namespace motionmath;Vec3 root{0,0,0},elbow{.3f,-.1f,0},wrist{.6f,0,0};unsigned cases{};for(int x=-5;x<=5;++x)for(int y=-5;y<=5;++y)for(int z=-5;z<=5;++z){Vec3 target{x*.1f,y*.1f,z*.1f};auto arm=Solve(root,elbow,wrist,target,{0,-1,-.2f});assert(arm.valid);assert(std::abs(Length(arm.elbow-root)-Length(elbow-root))<.0001f);assert(std::abs(Length(arm.hand-arm.elbow)-Length(wrist-elbow))<.0001f);assert(Length(arm.hand-root)<=Length(elbow-root)+Length(wrist-elbow)+.0001f);++cases;}
 auto target=Vec3{.2f,.2f,.2f};auto arm=Solve(root,elbow,wrist,target,{0,-1,0});assert(Length(arm.hand-target)<.0001f&&!arm.clamped);assert(!Solve(root,root,wrist,target,{0,-1,0}).valid);assert(!Solve(root,elbow,wrist,{NAN,0,0},{0,-1,0}).valid);
 for(auto destination:{Vec3{0,0,1},Vec3{0,0,-1},Vec3{1,0,0},Vec3{0,1,0}}){auto q=FromTo({0,0,1},destination);assert(Valid(q));assert(Length(Rotate(q,{0,0,1})-destination)<.0001f);}
 Quat heading=Yaw({0,.70710678f,0,.70710678f});Vec3 local{.2f,-.4f,-.5f},camera{12,4,-3},recenter{.1f,1.5f,.2f};auto world=WorldPosition(local,camera,heading,recenter);auto reverse=GamePointToXR(world,camera,heading,recenter);assert(Length(reverse-local)<.00001f);assert(Valid(WorldRotation({0,0,0,1},heading)));
 auto left=Shoulder({1,2,3},{},0),right=Shoulder({1,2,3},{},1);assert(std::abs(Length(right-left)-.36f)<1e-5f);assert(std::abs(left.y-1.8f)<1e-5f&&std::abs(left.z-2.92f)<1e-5f);auto moved=Shoulder({3,4,5},{},0);assert(Length((moved-left)-Vec3{2,2,2})<1e-5f);auto yawShoulder=Shoulder({1,2,3},heading,0);assert(std::abs(Length(yawShoulder-Vec3{1,2,3})-Length(left-Vec3{1,2,3}))<1e-5f);
 printf("Motion math: %u two-bone reach/length cases, degenerate rejection, antiparallel rotations, shoulder anchors and shared XR/world mapping pass\n",cases);
}
