#include "solar_track.hpp"

// 只在本翻译单元内暴露 C 库。
// SolTrack.h 没有 extern "C" 保护，必须手动包裹，
// 否则 C++ 编译器会对函数名做 Name Mangling，导致链接失败。
extern "C" {
#include "SolTrack.h"
}

// 清除 SolTrack.h 引入的宏，避免污染本文件后续代码。
#undef PI
#undef TWO_PI
#undef MPI
#undef R2D
#undef R2H

namespace solTrack {
    namespace detail {

        // ---- solTrack::* -> ::* ----
        inline ::Time to_c(Time const& t) noexcept {
            ::Time r{};
            r.year=t.year;
            r.month=t.month;
            r.day=t.day;
            r.hour=t.hour;
            r.minute=t.minute;
            r.second=t.second;
            return r;
        }

        inline ::Location to_c(Location const& l) noexcept {
            ::Location r{};
            r.longitude=l.longitude;
            r.latitude=l.latitude;
            r.sinLat=0.0; // SolTrack() 内部会重新计算
            r.cosLat=0.0; // SolTrack() 内部会重新计算
            r.pressure=l.pressure;
            r.temperature=l.temperature;
            return r;
        }

        // ---- ::* -> solTrack::* ----
        inline Position from_c(::Position const& p) noexcept {
            Position r{};
            r.julianDay=p.julianDay;
            r.tJD=p.tJD;
            r.tJC=p.tJC;
            r.tJC2=p.tJC2;
            r.longitude=p.longitude;
            r.distance=p.distance;
            r.obliquity=p.obliquity;
            r.cosObliquity=p.cosObliquity;
            r.nutationLon=p.nutationLon;
            r.rightAscension=p.rightAscension;
            r.declination=p.declination;
            r.hourAngle=p.hourAngle;
            r.agst=p.agst;
            r.altitude=p.altitude;
            r.altitudeRefract=p.altitudeRefract;
            r.azimuthRefract=p.azimuthRefract;
            r.hourAngleRefract=p.hourAngleRefract;
            r.declinationRefract=p.declinationRefract;
            return r;
        }

    } // namespace detail

    void ComputePosition(Time time,Location location,Position* position,
        int useDegrees,int useNorthEqualsZero,
        int computeRefrEquatorial,int computeDistance) {
        ::Time     ct=detail::to_c(time);
        ::Location cl=detail::to_c(location);
        ::Position cp{};

        // 调用全局作用域的 C 函数 ::SolTrack（注意大小写区分）
        ::SolTrack(ct,cl,&cp,useDegrees,useNorthEqualsZero,
            computeRefrEquatorial,computeDistance);

        *position=detail::from_c(cp);
    }

} // namespace solTrack