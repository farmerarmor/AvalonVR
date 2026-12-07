#include "LeftReticleMath.h"
#include "ReticleTextureCache.h"
#include <cassert>
#include <limits>
int main(){using namespace leftreticle;
 auto a=WorldSize({0,0,10},{}),b=WorldSize({0,0,20},{});assert(a.width>0&&std::abs(a.width/a.height-1.5f)<1e-5f);assert(std::abs(b.width-a.width*2)<1e-6f);
 // Independent left/right targets and head translation keep world aim;
 // display size follows distance rather than DLSS/focus/peripheral pixels.
 auto translated=WorldSize({13,4,10},{3,4,0});auto expected=WorldSize({10,0,10},{});assert(std::abs(translated.width-expected.width)<1e-6f);
 assert(!WorldSize({NAN,0,0},{}).width&&!WorldSize({0,0,.1f},{}).width&&!WorldSize({0,0,1001},{}).width);
 auto native=Place({0,0,10},{},{});assert(native.center.y<0&&std::abs(native.center.y+native.size.width/18*4.7f)<1e-6f);
 Quat rolled{0,0,std::sin(.4f),std::cos(.4f)};auto roll=Place({0,0,10},{},rolled);assert(motionmath::Length((roll.center-Vec3{0,0,10})-Rotate(rolled,native.center-Vec3{0,0,10}))<1e-6f);
 reticlecache::Header h;h.width=240;h.height=140;h.format=DXGI_FORMAT_BC3_UNORM_SRGB;h.pitch=1024;h.bytes=35840;h.w=240;h.h=140;assert(reticlecache::Valid(h));
 auto bad=h;bad.pitch=10;assert(!reticlecache::Valid(bad));bad=h;bad.width=2000;assert(!reticlecache::Valid(bad));bad=h;bad.bytes++;assert(!reticlecache::Valid(bad));bad=h;bad.x=1;assert(!reticlecache::Valid(bad));bad=h;bad.w=NAN;assert(!reticlecache::Valid(bad));bad=h;bad.format=DXGI_FORMAT_UNKNOWN;assert(!reticlecache::Valid(bad));
}
