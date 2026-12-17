#pragma once
#include <math.h>

// Sunrise and sunset, calculated on the device (NOAA approximation, ±2 min).
// Result in minutes after local midnight, -1 during polar day or night.
inline void sunTimes(float lat, float lon, int yday /*1..366*/, int tzOffsetMin, int &rise,
                     int &set) {
  const float D2R = M_PI / 180.0f, R2D = 180.0f / M_PI;
  auto calc = [&](bool rising) -> int {
    float lngHour = lon / 15.0f;
    float t = yday + ((rising ? 6.0f : 18.0f) - lngHour) / 24.0f;
    float M = 0.9856f * t - 3.289f;
    float L = M + 1.916f * sinf(M * D2R) + 0.020f * sinf(2 * M * D2R) + 282.634f;
    L = fmodf(L + 360.0f, 360.0f);
    float RA = R2D * atanf(0.91764f * tanf(L * D2R));
    RA = fmodf(RA + 360.0f, 360.0f);
    RA += floorf(L / 90.0f) * 90.0f - floorf(RA / 90.0f) * 90.0f;
    RA /= 15.0f;
    float sinDec = 0.39782f * sinf(L * D2R);
    float cosDec = cosf(asinf(sinDec));
    float cosH = (cosf(90.833f * D2R) - sinDec * sinf(lat * D2R)) / (cosDec * cosf(lat * D2R));
    if (cosH > 1 || cosH < -1) return -1;
    float H = rising ? 360.0f - R2D * acosf(cosH) : R2D * acosf(cosH);
    H /= 15.0f;
    float T = H + RA - 0.06571f * t - 6.622f;
    float UT = fmodf(T - lngHour + 48.0f, 24.0f);
    int m = (int)lroundf(UT * 60.0f) + tzOffsetMin;
    return ((m % 1440) + 1440) % 1440;
  };
  rise = calc(true);
  set = calc(false);
}
