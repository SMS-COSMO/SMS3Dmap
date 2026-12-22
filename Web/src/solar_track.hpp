#pragma once

// 用户只包含此头文件。绝不 include "SolTrack.h"。
// 所有类型和函数位于 namespace solTrack 下。

namespace solTrack {

    struct Time {
        int    year=2000;
        int    month=1;
        int    day=1;
        int    hour=0;
        int    minute=0;
        double second=0.0;
    };

    struct Location {
        double longitude=0.0;   // 东经为正（单位由 useDegrees 决定）
        double latitude=0.0;   // 北纬为正
        double pressure=101.0; // hPa，用于大气折射修正
        double temperature=283.0; // K，用于大气折射修正
    };

    struct Position {
        double julianDay=0.0,tJD=0.0,tJC=0.0,tJC2=0.0;
        double longitude=0.0,distance=0.0;
        double obliquity=0.0,cosObliquity=0.0,nutationLon=0.0;
        double rightAscension=0.0,declination=0.0;
        double hourAngle=0.0,agst=0.0;
        double altitude=0.0,altitudeRefract=0.0,azimuthRefract=0.0;
        double hourAngleRefract=0.0,declinationRefract=0.0;
    };

    // 太阳位置。参数语义与原 SolTrack 一致：
    //   useDegrees            1 = 度，0 = 弧度
    //   useNorthEqualsZero    1 = 方位角北=0，0 = 南=0
    //   computeRefrEquatorial 1 = 同时计算折射修正后的时角/赤纬
    //   computeDistance       1 = 计算日地距离（AU）
    void ComputePosition(Time time,Location location,Position* position,
        int useDegrees=1,
        int useNorthEqualsZero=0,
        int computeRefrEquatorial=0,
        int computeDistance=0);

} // namespace solTrack