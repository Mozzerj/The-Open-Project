// Frame lighting converts the public climate calendar into one lunar sample
// shared by the sky, materials and shadow pass. Hours are local mean solar time.
#pragma once
#include "math.hpp"
#include "weather.hpp"

namespace top::range {
struct Moon {
    Vec direction{},toSun{};
    float light{},disc{};

    static Moon sample(const Climate& m,double elapsed,float rotation,float clouds) {
        using namespace std::chrono;
        constexpr double rad=std::numbers::pi/180;
        const double local=m.clock.hour+elapsed;
        const double d=(sys_days{m.clock.start()}-sys_days{year{2000}/January/1}).count()
                       +local/24-.5-m.longitude/360.;
        // Leading periodic terms of the Astronomical Almanac lunar approximation.
        // Work in double until the final local vectors to preserve slow motion.
        const double a=rad*(134.963+13.064993*d),f=rad*(93.272+13.229350*d);
        const double e=rad*(297.850+12.190749*d),g=rad*(357.529+.98560028*d);
        const double lon=rad*(218.316+13.176396*d+6.289*sin(a)+1.274*sin(2*e-a)
                             +.658*sin(2*e)+.214*sin(2*a)-.186*sin(g)-.114*sin(2*f));
        const double lat=rad*(5.128*sin(f)+.280*sin(a+f)+.277*sin(a-f)+.173*sin(2*e-f));
        const double solar=rad*(280.460+.9856474*d+1.915*sin(g)+.020*sin(2*g));
        const double tilt=rad*(23.439-.00000036*d),phi=rad*m.latitude;
        const double sidereal=rad*(280.460618+360.985647366*d+m.longitude);
        const double c=cos(rotation),s=sin(rotation);
        auto horizontal=[&](double l,double b) {
            double x=cos(l)*cos(b),y=sin(l)*cos(b)*cos(tilt)-sin(b)*sin(tilt);
            double z=sin(l)*cos(b)*sin(tilt)+sin(b)*cos(tilt);
            double meridian=x*cos(sidereal)+y*sin(sidereal),east=y*cos(sidereal)-x*sin(sidereal);
            double south=meridian*sin(phi)-z*cos(phi),up=meridian*cos(phi)+z*sin(phi);
            return Vec{float(c*east+s*south),float(up),float(c*south-s*east)};
        };
        Moon result{horizontal(lon,lat),horizontal(solar,0)};
        float fraction=float(.5-.5*cos(lat)*cos(lon-solar));
        // No visible sliver at conjunction. Attenuate near the horizon and
        // through cloud, keeping the disc readable longer than its ground light.
        if(m.moonGain>0 && fraction>.003f && result.direction.y>0) {
            float h=result.direction.y;
            result.disc=saturate(h*14)*(1-.97f*clouds);
            result.light=m.moonGain*result.disc*fraction*fraction*h/(h+.13f);
        }
        return result;
    }
};
}
