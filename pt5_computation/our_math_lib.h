#include <math.h>
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <x86intrin.h>  // compile with: -march=native
#include <sys/time.h>
#include <stdbool.h>
#include "cgen.h"
typedef uint64_t u64;
typedef uint32_t u32;
typedef uint16_t u16;
typedef uint8_t  u8;

typedef int64_t i64;
typedef int32_t i32;
typedef int16_t i16;
typedef int8_t  i8;

typedef float  f32;
typedef double f64;

typedef uint8_t b8;


#define array_count(arr) (sizeof(arr) / sizeof(arr[0]))



const static __m256i avx_lane_mask[] =
{
    {0, 0, 0, 0},      // unused
    {-1, 0, 0, 0},      // load one
    {-1, -1, 0, 0},    // load two
    {-1, -1, -1, 0},    // load three
    {-1, -1, -1, -1}    // load four
};

const static __m256i avx_fabs_mask = {INT64_MIN -1, INT64_MIN -1, INT64_MIN -1, INT64_MIN -1};
void avx_fabs(f64* buffer, const u8 count)
{
    const i64* b = (i64*)buffer;

    __m256i v = _mm256_maskload_epi64(b, avx_lane_mask[count]);

    v = _mm256_and_si256(avx_fabs_mask, v);

    _mm256_maskstore_epi64(b, avx_lane_mask[count], v);

}

#define TEST_SIZE 21
#define AVX_LOOP_BIT_MASK 0b11
void test_fabs_avx()
{
    CGenerator* g = cgen_create(cgen_f64);

    f64* buffer = (f64*)cgen_get(g, TEST_SIZE, 0);

    printf("before:\n");
    cgen_pretty_print_multi(g, buffer, TEST_SIZE);

    for (i32 i = 22, ptr = 0; i > 0; i -=4, ptr +=4)
        avx_fabs(&buffer[ptr], i > 4 ? 4 : i);

    printf("\nafter:\n");
    cgen_pretty_print_multi(g, buffer, TEST_SIZE);

    cgen_destroy(g);
}


f64 our_sine_with_prefix(f64 a, f64 b, f64 c)
{
    f64 x = fma(a, b, c);
    f64 x2 = x*x;

    f64 R = 0x1.883c1c5deffbep-49;
    R = fma(R, x2, -0x1.ae43dc9bf8ba7p-41);
    R = fma(R, x2, 0x1.6123ce513b09fp-33);
    R = fma(R, x2, -0x1.ae6454d960ac4p-26);
    R = fma(R, x2, 0x1.71de3a52aab96p-19);
    R = fma(R, x2, -0x1.a01a01a014eb6p-13);
    R = fma(R, x2, 0x1.11111111110c9p-7);
    R = fma(R, x2, -0x1.5555555555555p-3);
    R = fma(R, x2, 0x1p0);
    R *= x;

    return R;
}

f64 our_asin_from_squared(f64 x2)
{
    f64 x = _mm_cvtsd_f64(_mm_sqrt_sd(_mm_setzero_pd(), _mm_set_sd(x2)));

    f64 R = 0x1.dfc53682725cap-1;
    R = fma(R, x2, -0x1.bec6daf74ed61p1);
    R = fma(R, x2, 0x1.8bf4dadaf548cp2);
    R = fma(R, x2, -0x1.b06f523e74f33p2);
    R = fma(R, x2, 0x1.4537ddde2d76dp2);
    R = fma(R, x2, -0x1.6067d334b4792p1);
    R = fma(R, x2, 0x1.1fb54da575b22p0);
    R = fma(R, x2, -0x1.57380bcd2890ep-2);
    R = fma(R, x2, 0x1.69b370aad086ep-4);
    R = fma(R, x2, -0x1.21438ccc95d62p-8);
    R = fma(R, x2, 0x1.b8a33b8e380efp-7);
    R = fma(R, x2, 0x1.c37061f4e5f55p-7);
    R = fma(R, x2, 0x1.1c875d6c5323dp-6);
    R = fma(R, x2, 0x1.6e88ce94d1149p-6);
    R = fma(R, x2, 0x1.f1c73443a02f5p-6);
    R = fma(R, x2, 0x1.6db6db3184756p-5);
    R = fma(R, x2, 0x1.3333333380df2p-4);
    R = fma(R, x2, 0x1.555555555531ep-3);
    R = fma(R, x2, 0x1p0);
    R *= x;

    return R;
}

#define EARTH_RADIUS_KM 6372.8
static f64 our_haversine(f64* points, const u64 count)
{
    f64 sum = 0;
    f64 sum_coef = (2.0*EARTH_RADIUS_KM) / (f64)(count);
    const u64 pair_count = count <<2;

    for(u64 i = 0; i < pair_count; i +=4)
    {
        f64 lat1 = points[i];
        f64 lon1 = points[i +1];

        f64 lat2 = points[i +2];
        f64 lon2 = points[i +3];

        f64 RadC = 0.01745329251994329577;
        f64 HalfRadC = RadC/2.0;
        f64 HalfPi = M_PI_2;
        f64 Deg180 = 180.0;

        f64 SLC1 = (lat1 < 0) ? RadC : -RadC;
        f64 SLC2 = (lat2 < 0) ? RadC : -RadC;

        f64 DLat = fabs(lat2 - lat1);
        f64 DLon = fabs(lon2 - lon1);
        f64 SLC0 = (DLat < Deg180) ? HalfRadC : -HalfRadC;
        f64 SLC3 = (DLon < Deg180) ? HalfRadC : -HalfRadC;
        f64 ALC0 = (DLat < Deg180) ? 0 : M_PI;
        f64 ALC3 = (DLon < Deg180) ? 0 : M_PI;

        f64 S1 = our_sine_with_prefix(SLC1, lat1, HalfPi);
        f64 S2 = our_sine_with_prefix(SLC2, lat2, HalfPi);
        f64 S0 = our_sine_with_prefix(SLC0, DLat, ALC0);
        f64 S3 = our_sine_with_prefix(SLC3, DLon, ALC3);

        f64 a = fma(S0, S0, S1*S2*S3*S3);

        b8 NeedsTransform = (a > 0.5);
        f64 RangeA = NeedsTransform ? (1.0 - a) : a;
        f64 R = our_asin_from_squared(RangeA);
        f64 RangeR = NeedsTransform ? (1.57079632679489661923 - R) : R;

        sum = fma(sum_coef, RangeR, sum);
    }

    return sum;
}


static f64 our_haversine_reduced(f64* points, const u64 count)
{
    f64 sum = 0;
    f64 sum_coef = (2.0*EARTH_RADIUS_KM) / (f64)(count);
    const u64 pair_count = count <<2;

    for(u64 i = 0; i < pair_count; i +=4)
    {
        f64 lat1 = points[i];
        f64 lon1 = points[i +1];

        f64 lat2 = points[i +2];
        f64 lon2 = points[i +3];

        f64 RadC = 0.01745329251994329577;
        f64 HalfRadC = RadC/2.0;
        f64 HalfPi = M_PI_2;
        f64 Deg180 = 180.0;

        // f64 SLC1 = (lat1 < 0) ? RadC : -RadC;
        // f64 SLC2 = (lat2 < 0) ? RadC : -RadC;

        f64 DLat    = fabs(lat2 - lat1);
        f64 DLon    = fabs(lon2 - lon1);
        f64 absLat1 = fabs(lat1);
        f64 absLat2 = fabs(lat2);
        // f64 SLC0 = (DLat < Deg180) ? HalfRadC : -HalfRadC;
        // f64 SLC3 = (DLon < Deg180) ? HalfRadC : -HalfRadC;
        f64 ALC0 = (DLat < Deg180) ? 0 : -M_PI;
        f64 ALC3 = (DLon < Deg180) ? 0 : -M_PI;

        f64 S1 = our_sine_with_prefix(-RadC, absLat1, HalfPi);
        f64 S2 = our_sine_with_prefix(-RadC, absLat2, HalfPi);
        f64 S0 = our_sine_with_prefix(HalfRadC, DLat, ALC0);
        f64 S3 = our_sine_with_prefix(HalfRadC, DLon, ALC3);

        // f64 S0 = our_sine_with_prefix(SLC0, DLat, ALC0);
        // f64 S3 = our_sine_with_prefix(SLC3, DLon, ALC3);

        f64 a = fma(S0, S0, S1*S2*S3*S3);

        b8 NeedsTransform = (a > 0.5);
        f64 RangeA = NeedsTransform ? (1.0 - a) : a;
        f64 R = our_asin_from_squared(RangeA);
        f64 RangeR = NeedsTransform ? (1.57079632679489661923 - R) : R;

        sum = fma(sum_coef, RangeR, sum);
    }

    return sum;
}
static f64 our_haversine_test(f64* points, const u64 count)
{
    f64 sum = 0;
    f64 sum_coef = (2.0*EARTH_RADIUS_KM) / (f64)(count);
    const u64 pair_count = count <<2;

    for(u64 i = 0; i < pair_count; i +=4)
    {
        f64 lat1 = points[i];
        f64 lon1 = points[i +1];

        f64 lat2 = points[i +2];
        f64 lon2 = points[i +3];

        f64 RadC = 0.01745329251994329577;
        f64 HalfRadC = RadC/2.0;
        f64 HalfPi = M_PI_2;
        f64 Deg180 = 180.0;

        // f64 SLC1 = (lat1 < 0) ? RadC : -RadC;
        // f64 SLC2 = (lat2 < 0) ? RadC : -RadC;

        f64 DLat    = fabs(lat2 - lat1);
        f64 DLon    = fabs(lon2 - lon1);
        f64 absLat1 = fabs(lat1);
        f64 absLat2 = fabs(lat2);
        // f64 SLC0 = (DLat < Deg180) ? HalfRadC : -HalfRadC;
        // f64 SLC3 = (DLon < Deg180) ? HalfRadC : -HalfRadC;
        f64 ALC0 = (DLat < Deg180) ? 0 : -M_PI;
        f64 ALC3 = (DLon < Deg180) ? 0 : -M_PI;

        f64 S1 = our_sine_with_prefix(-RadC, absLat1, HalfPi);
        f64 S2 = our_sine_with_prefix(-RadC, absLat2, HalfPi);
        f64 S0 = our_sine_with_prefix(HalfRadC, DLat, ALC0);
        f64 S3 = our_sine_with_prefix(HalfRadC, DLon, ALC3);

        // f64 S0 = our_sine_with_prefix(SLC0, DLat, ALC0);
        // f64 S3 = our_sine_with_prefix(SLC3, DLon, ALC3);

        f64 a = fma(S0, S0, S1*S2*S3*S3);

        b8 NeedsTransform = (a > 0.5);
        f64 RangeA = NeedsTransform ? (1.0 - a) : a;
        f64 R = our_asin_from_squared(RangeA);
        f64 RangeR = NeedsTransform ? (1.57079632679489661923 - R) : R;

        sum = fma(sum_coef, RangeR, sum);
    }

    return sum;
}
