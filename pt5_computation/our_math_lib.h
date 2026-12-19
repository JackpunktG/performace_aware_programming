#include <math.h>
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <x86intrin.h>  // compile with: -march=native
#include <sys/time.h>
#include <stdbool.h>
#define PBT_LIB_IMPLEMENTATION
#include "PBT_lib.h"

#include "SIMD_cmp.inl"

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

#define EARTH_RADIUS_KM 6372.8

const static __m256i avx_lane_mask[] =
{
    {0, 0, 0, 0},     // unused
    {-1, 0, 0, 0},    // load one
    {-1, -1, 0, 0},   // load two
    {-1, -1, -1, 0},  // load three
    {-1, -1, -1, -1}  // load four
};

static inline void m256d_print(const char* str, const __m256d val)
{
    printf("%s: {%0.12f, %0.12f, %0.12f, %0.12f}\n", str, val[0], val[1], val[2], val[3]);
}


#define AVX_FABS_MASK (__m256i){0x7fffffffffffffff, 0x7fffffffffffffff,0x7fffffffffffffff, 0x7fffffffffffffff}
void avx_fabs(f64* buffer, const u8 count)
{
    __m256d v = _mm256_maskload_pd(buffer, avx_lane_mask[count]);

    v = _mm256_and_pd(v, _mm256_castsi256_pd(AVX_FABS_MASK));

    _mm256_maskstore_pd(buffer, avx_lane_mask[count], v);
}

void avx_cmp_test_logic_ops(f64* buffer, const u8 count)
{
    __m256d v = _mm256_maskload_pd(buffer, avx_lane_mask[count]);

    /* (a < 0) 7 : -1 */
    __m256d mask = _mm256_cmp_pd(v, _mm256_setzero_pd(), SIMD_LE);

    __m256d tVal = _mm256_set1_pd(7);
    __m256d fVal = _mm256_set1_pd(-1);

    v = _mm256_or_pd(_mm256_and_pd(tVal, mask), _mm256_andnot_pd(mask, fVal));

    _mm256_maskstore_pd(buffer, avx_lane_mask[count], v);
}
void avx_cmp_test_blend(f64* buffer, const u8 count)
{
    __m256d v = _mm256_maskload_pd(buffer, avx_lane_mask[count]);

    /* (a < 0) 7 : -1 */
    __m256d mask = _mm256_cmp_pd(v, _mm256_setzero_pd(), SIMD_LE);
    __m256d tVal = _mm256_set1_pd(7);
    __m256d fVal = _mm256_set1_pd(-1);

    v = _mm256_blendv_pd(fVal, tVal, mask);

    _mm256_maskstore_pd(buffer, avx_lane_mask[count], v);
}



PROPERTY_TEST(avx_cmp, test)
{
    typedef struct
    {
        u8 count;
        f64 value[4];
    } Test_Struct;
    Test_Struct* t = (Test_Struct*)test;

    // for (u8 i = 0; i < t->count; ++i)
    //     printf("%f, ", t->value[i]);
    // printf("\n");
    f64 cmp_logic[t->count];
    f64 cmp_blend[t->count];
    memcpy(cmp_blend, t->value, sizeof(f64)* t->count);
    memcpy(cmp_logic, t->value, sizeof(f64)* t->count);

    avx_cmp_test_blend(cmp_blend, t->count);
    avx_cmp_test_logic_ops(cmp_logic, t->count);

    // oracle
    for (u8 i = 0; i < t->count; ++i)
        t->value[i] = (t->value[i] < 0) ? 7 : -1;

    prop("avx_cmp worked")
    {
        for (u8 i = 0; i < t->count; ++i)
        {
            // printf("oracle: %f - blend: %f - logic: %f\n", t->value[i], cmp_blend[i], cmp_logic[i]);
            if (t->value[i] != cmp_blend[i] || t->value[i] != cmp_logic[i])
                prop_Failed;
        }

    }


}

#define TEST_MAX 4
void test_avx_cmp()
{
    init_Prop_Test(NULL, NULL, NULL)
    add_RNG(1, pbt_tag(pbt_struct("struct", 2,
                                  pbt_uint(1, 4, 1),
                                  pbt_array(pbt_f64, TEST_MAX)), "dbls"));
    PROP_RUN(avx_cmp, NULL, NULL, NULL, 500, 0, "SIMD fabs avx");
}


#define AVX_LOOP_BIT_MASK 0b11
PROPERTY_TEST(fabx_avx, test)
{
    typedef struct
    {
        u8 count;
        f64 value[4];
    } Test_Struct;
    Test_Struct* t = (Test_Struct*)test;

    f64 values[4];
    memcpy(values, t->value, sizeof(f64)* TEST_MAX);
    avx_fabs(values, t->count);

    prop("not negativie numbers stay the same")
    {
        for (u8 i = 0; i < t->count; ++i)
        {
            if (t->value[i] >= 0 && t->value[i] != values[i])
            {
                prop_Failed;
                counter("value: %f != %f", t->value[i], values[i]);
            }
        }
    }

    prop("negativie numbers results == oracle math.fabs")
    {
        for (u8 i = 0; i < t->count; ++i)
        {
            if (t->value[i] < 0 && fabs(t->value[i]) != values[i])
            {
                prop_Failed;
                counter("value: %f, fabs(%f) != %f", t->value[i], fabs(t->value[i]), values[i]);
            }
        }
    }

}

void test_fabs_avx()
{
    init_Prop_Test(NULL, NULL, NULL)
    add_RNG(1, pbt_tag(pbt_struct("struct", 2,
                                  pbt_uint(1, 4, 1),
                                  pbt_array(pbt_f64, TEST_MAX)), "dbls"));
    PROP_RUN(fabx_avx, NULL, NULL, NULL, 300, 0, "SIMD fabs avx");
}




#define simd_flt_masking(a, b, pred) _mm256_cmp_pd((a), (b), (pred))

static const char* simd_bits_to_binary(i64 bits)
{
    static char buf[4][6];
    static u8 slot = 0;
    char* s = buf[slot];
    slot = (slot + 1) % array_count(buf);

    strcpy(s, (bits != 0) ? "true" : "false");
    return s;
}

static inline b8 simd_mask_is_true(i64 lane)
{
    return lane != 0;
}

#define SIMD_CMP_PRINT(a, b, pred) \
    __m256i mask__##pred = _mm256_castpd_si256(simd_flt_masking((a), (b), pred)); //\
// printf("%10s: %s %s %s %s\n", #pred, \
//        simd_bits_to_binary(mask__##pred[0]), simd_bits_to_binary(mask__##pred[1]), \
simd_bits_to_binary(mask__##pred[2]), simd_bits_to_binary(mask__##pred[3]))


PROPERTY_TEST(simd_flt_masking_prop, test)
{
    const f64* buffer = (f64*)test;
    __m256d a = _mm256_loadu_pd(buffer);
    __m256d b = _mm256_loadu_pd(buffer +4);

#ifdef SIMD_UNORDERED
    const b8 unordered = true;
#else
    const b8 unordered = false;
#endif

#if defined(SIMD_UNORDERED) && defined(SIMD_SIGNALLING)
    const char* variant = "Unordered, Signaling";
#elif defined(SIMD_UNORDERED)
    const char* variant = "Unordered, Quiet";
#elif defined(SIMD_SIGNALLING)
    const char* variant = "Ordered, Signaling";
#else
    const char* variant = "Ordered, Quiet";
#endif

    // printf("-- %s --\n", variant);
    // printf("%10s: %15.6f %15.6f %15.6f %15.6f\n", "a", a[0], a[1], a[2], a[3]);
    // printf("%10s: %15.6f %15.6f %15.6f %15.6f\n", "b", b[0], b[1], b[2], b[3]);

    SIMD_CMP_PRINT(a, b, SIMD_EQ);
    SIMD_CMP_PRINT(a, b, SIMD_NEQ);
    SIMD_CMP_PRINT(a, b, SIMD_LT);
    SIMD_CMP_PRINT(a, b, SIMD_LE);
    SIMD_CMP_PRINT(a, b, SIMD_GE);
    SIMD_CMP_PRINT(a, b, SIMD_GT);
    SIMD_CMP_PRINT(a, b, SIMD_FALSE);
    SIMD_CMP_PRINT(a, b, SIMD_TRUE);

    prop("correct cmp")
    {
        for (u8 i = 0; i < 4; ++i)
        {
            const b8 has_nan = isnan(buffer[i]) || isnan(buffer[i +4]);

            // EQ
            if (has_nan)
            {
                if (simd_mask_is_true(mask__SIMD_EQ[i]) != unordered)
                    prop_Failed;
            }
            else if (simd_mask_is_true(mask__SIMD_EQ[i]) != (buffer[i] == buffer[i +4]))
                prop_Failed;

            // NEQ
            if (has_nan)
            {
                if (simd_mask_is_true(mask__SIMD_NEQ[i]) != unordered)
                    prop_Failed;
            }
            else if (simd_mask_is_true(mask__SIMD_NEQ[i]) != (buffer[i] != buffer[i +4]))
                prop_Failed;

            // LT
            if (has_nan)
            {
                if (simd_mask_is_true(mask__SIMD_LT[i]) != unordered)
                    prop_Failed;
            }
            else if (simd_mask_is_true(mask__SIMD_LT[i]) != (buffer[i] < buffer[i +4]))
                prop_Failed;

            // LE
            if (has_nan)
            {
                if (simd_mask_is_true(mask__SIMD_LE[i]) != unordered)
                    prop_Failed;
            }
            else if (simd_mask_is_true(mask__SIMD_LE[i]) != (buffer[i] <= buffer[i +4]))
                prop_Failed;

            // GE
            if (has_nan)
            {
                if (simd_mask_is_true(mask__SIMD_GE[i]) != unordered)
                    prop_Failed;
            }
            else if (simd_mask_is_true(mask__SIMD_GE[i]) != (buffer[i] >= buffer[i +4]))
                prop_Failed;

            // GT
            if (has_nan)
            {
                if (simd_mask_is_true(mask__SIMD_GT[i]) != unordered)
                    prop_Failed;
            }
            else if (simd_mask_is_true(mask__SIMD_GT[i]) != (buffer[i] > buffer[i +4]))
                prop_Failed;

            // FALSE: literally always-false when Ordered; "has NaN" (_CMP_UNORD_*) when Unordered
            if (unordered)
            {
                if (simd_mask_is_true(mask__SIMD_FALSE[i]) != has_nan)
                    prop_Failed;
            }
            else if (simd_mask_is_true(mask__SIMD_FALSE[i]))
                prop_Failed;

            // TRUE: literally always-true when Unordered; "no NaN" (_CMP_ORD_*) when Ordered
            if (unordered)
            {
                if (!simd_mask_is_true(mask__SIMD_TRUE[i]))
                    prop_Failed;
            }
            else if (simd_mask_is_true(mask__SIMD_TRUE[i]) != !has_nan)
                prop_Failed;
        }
    }
}


void test_simd_flt_masking()
{
    init_Prop_Test(NULL, NULL, NULL)
    add_RNG(1, pbt_tag(pbt_array(pbt_f64, 8), "dbls"));
    PROP_RUN(simd_flt_masking_prop, NULL, NULL, NULL, 300, 0, "SIMD flt cmp");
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

typedef struct
{
    __m256d lat1;
    __m256d lon1;
    __m256d lat2;
    __m256d lon2;
} Haversine_Avx;

__m256d our_sine_with_prefix_simd(__m256d a, __m256d b, __m256d c)
{
    __m256d x = _mm256_fmadd_pd(a, b, c);
    __m256d x2 = x*x;

    __m256d R = _mm256_set1_pd(0x1.883c1c5deffbep-49);
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(-0x1.ae43dc9bf8ba7p-41));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(0x1.6123ce513b09fp-33));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(-0x1.ae6454d960ac4p-26));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(0x1.71de3a52aab96p-19));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(-0x1.a01a01a014eb6p-13));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(0x1.11111111110c9p-7));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(-0x1.5555555555555p-3));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(0x1p0));
    R *= x;

    return R;
}

__m256d our_sine_with_prefix_simd_(__m256d x)
{
    __m256d x2 = x*x;

    __m256d R = _mm256_set1_pd(0x1.883c1c5deffbep-49);
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(-0x1.ae43dc9bf8ba7p-41));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(0x1.6123ce513b09fp-33));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(-0x1.ae6454d960ac4p-26));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(0x1.71de3a52aab96p-19));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(-0x1.a01a01a014eb6p-13));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(0x1.11111111110c9p-7));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(-0x1.5555555555555p-3));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(0x1p0));
    R *= x;

    return R;
}
__m256d our_asin_from_squared_simd(__m256d x2)
{
    __m256d x = _mm256_sqrt_pd(x2);

    __m256d  R = _mm256_set1_pd(0x1.dfc53682725cap-1);
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(-0x1.bec6daf74ed61p1));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(0x1.8bf4dadaf548cp2));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(-0x1.b06f523e74f33p2));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(0x1.4537ddde2d76dp2));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(-0x1.6067d334b4792p1));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(0x1.1fb54da575b22p0));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(-0x1.57380bcd2890ep-2));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(0x1.69b370aad086ep-4));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(-0x1.21438ccc95d62p-8));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(0x1.b8a33b8e380efp-7));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(0x1.c37061f4e5f55p-7));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(0x1.1c875d6c5323dp-6));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(0x1.6e88ce94d1149p-6));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(0x1.f1c73443a02f5p-6));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(0x1.6db6db3184756p-5));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(0x1.3333333380df2p-4));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(0x1.555555555531ep-3));
    R = _mm256_fmadd_pd(R, x2, _mm256_set1_pd(0x1p0));
    R *= x;

    return R;
}


#define SHUFIMM_4x1(E0, E1, E2, E3) ((E0) | ((E1) << 1) | ((E2) << 2) | ((E3) << 3))
#define SHUFIMM128_x2(E0, E1) ((E0) | ((E1) << 4))
#define SHUFIMM_4x2(E0, E1, E2, E3) ((E0) | ((E1) << 2) | ((E2) << 4) | ((E3) << 6))

static f64 our_haversine_simd(f64* points, const u64 count)
{
    __m256d sum = {0};
    __m256d sum_coef = _mm256_set1_pd((2.0*EARTH_RADIUS_KM) / (f64)(count));
    const u64 pair_count = count <<2;

    for(u64 i = 0; i < pair_count; i +=16)
    {
        __m256d lat1 = {points[i],points[i+4], points[i +8], points[i+12]};
        __m256d lon1 = {points[i +1], points[i +5], points[i+9], points[i+13]};

        __m256d lat2 = {points[i +2], points[i+ 6], points[i+10], points[i+14]};
        __m256d lon2 = {points[i +3], points[i +7], points[i+11], points[i+15]};

        __m256d RadC     = _mm256_set1_pd(0.01745329251994329577);
        __m256d HalfRadC = _mm256_set1_pd(0.01745329251994329577/2.0);
        __m256d HalfPi   = _mm256_set1_pd(M_PI_2);
        __m256d Deg180   = _mm256_set1_pd(180.0);

        __m256d DLat    = _mm256_and_pd(lat2 - lat1, _mm256_castsi256_pd(AVX_FABS_MASK));
        __m256d DLon    = _mm256_and_pd(lon2 - lon1, _mm256_castsi256_pd(AVX_FABS_MASK));
        __m256d absLat1 = _mm256_and_pd(lat1, _mm256_castsi256_pd(AVX_FABS_MASK));
        __m256d absLat2 = _mm256_and_pd(lat2, _mm256_castsi256_pd(AVX_FABS_MASK));

        __m256d mask = _mm256_cmp_pd(DLat, Deg180, SIMD_LE);
        //  (DLat < Deg180) ? 0 : -M_PI;
        __m256d ALC0 = _mm256_blendv_pd(_mm256_set1_pd(-M_PI), _mm256_setzero_pd(), mask);

        mask = _mm256_cmp_pd(DLon, Deg180, SIMD_LE);
        // __m256d ALC3 = (DLon < Deg180) ? 0 : -M_PI;
        __m256d ALC3 = _mm256_blendv_pd(_mm256_set1_pd(-M_PI), _mm256_setzero_pd(), mask);

        __m256d S1 = our_sine_with_prefix_simd(-RadC, absLat1, HalfPi);
        __m256d S2 = our_sine_with_prefix_simd(-RadC, absLat2, HalfPi);
        __m256d S0 = our_sine_with_prefix_simd(HalfRadC, DLat, ALC0);
        __m256d S3 = our_sine_with_prefix_simd(HalfRadC, DLon, ALC3);

        __m256d a = _mm256_fmadd_pd(S0, S0, S1*S2*S3*S3);

        // b8 NeedsTransform = (a > 0.5);
        mask = _mm256_cmp_pd(a, _mm256_set1_pd(0.5), SIMD_GT);
        // __m256d RangeA = NeedsTransform ? (1.0 - a) : a;
        __m256d tVal = _mm256_set1_pd(1.0) - a;
        __m256d RangeA = _mm256_blendv_pd(a, tVal, mask);

        __m256d R = our_asin_from_squared_simd(RangeA);

        // __m256d RangeR = NeedsTransform ? (1.57079632679489661923 - R) : R;
        __m256d RangeR = _mm256_blendv_pd(R, _mm256_set1_pd(1.57079632679489661923) -R, mask);

        sum = _mm256_fmadd_pd(sum_coef, RangeR, sum);
    }

    __m256d tmp = _mm256_permute_pd(sum, SHUFIMM_4x1(1, 0, 1, 0));
    sum += tmp;
    tmp = _mm256_permute4x64_pd(sum, SHUFIMM_4x2(3, 0, 0, 0));
    sum += tmp;

    f64 result = _mm256_cvtsd_f64(sum);
    return result;

}

static f64 our_haversine_simd_2preds(f64* points, const u64 count)
{
    __m256d sum = {0};
    __m256d sum_coef = _mm256_set1_pd((2.0*EARTH_RADIUS_KM) / (f64)(count));
    const u64 pair_count = count <<2;

    for(u64 i = 0; i < pair_count; i +=16)
    {
        __m256d lat1 = {points[i],points[i+4], points[i +8], points[i+12]};
        __m256d lon1 = {points[i +1], points[i +5], points[i+9], points[i+13]};

        __m256d lat2 = {points[i +2], points[i+ 6], points[i+10], points[i+14]};
        __m256d lon2 = {points[i +3], points[i +7], points[i+11], points[i+15]};

        __m256d RadC     = _mm256_set1_pd(0.01745329251994329577);
        __m256d HalfRadC = _mm256_set1_pd(0.01745329251994329577/2.0);
        __m256d HalfPi   = _mm256_set1_pd(M_PI_2);
        __m256d Deg180   = _mm256_set1_pd(180.0);

        __m256d DLat    = lat2 - lat1;
        __m256d DLon    = _mm256_and_pd(lon2 - lon1, _mm256_castsi256_pd(AVX_FABS_MASK));
        __m256d absLat1 = _mm256_and_pd(lat1, _mm256_castsi256_pd(AVX_FABS_MASK));
        __m256d absLat2 = _mm256_and_pd(lat2, _mm256_castsi256_pd(AVX_FABS_MASK));

        __m256d mask = _mm256_cmp_pd(DLon, Deg180, SIMD_LE);
        // __m256d ALC3 = (DLon < Deg180) ? 0 : -M_PI;
        __m256d ALC3 = _mm256_blendv_pd(_mm256_set1_pd(-M_PI), _mm256_setzero_pd(), mask);


        __m256d S1 = our_sine_with_prefix_simd_(_mm256_fmadd_pd(-RadC, absLat1, HalfPi));
        __m256d S2 = our_sine_with_prefix_simd_(_mm256_fmadd_pd(-RadC, absLat2, HalfPi));
        __m256d S0 = our_sine_with_prefix_simd_(_mm256_mul_pd(HalfRadC, DLat));
        __m256d S3 = our_sine_with_prefix_simd_(_mm256_fmadd_pd(HalfRadC, DLon, ALC3));

        __m256d a = _mm256_fmadd_pd(S0, S0, S1*S2*S3*S3);

        // b8 NeedsTransform = (a > 0.5);
        mask = _mm256_cmp_pd(a, _mm256_set1_pd(0.5), SIMD_GT);
        // __m256d RangeA = NeedsTransform ? (1.0 - a) : a;
        __m256d tVal = _mm256_set1_pd(1.0) - a;
        __m256d RangeA = _mm256_blendv_pd(a, tVal, mask);

        __m256d R = our_asin_from_squared_simd(RangeA);

        // __m256d RangeR = NeedsTransform ? (1.57079632679489661923 - R) : R;
        __m256d RangeR = _mm256_blendv_pd(R, _mm256_set1_pd(1.57079632679489661923) -R, mask);

        sum = _mm256_fmadd_pd(sum_coef, RangeR, sum);
    }

    __m256d tmp = _mm256_permute_pd(sum, SHUFIMM_4x1(1, 0, 1, 0));
    sum += tmp;

    tmp = _mm256_permute4x64_pd(sum, SHUFIMM_4x2(3, 0, 0, 0));
    sum += tmp;

    f64 result = _mm256_cvtsd_f64(sum);
    return result;

}

static f64 our_haversine_simd_gather(f64* points, const u64 count)
{
    __m256d sum = {0};
    __m256d sum_coef = _mm256_set1_pd((2.0*EARTH_RADIUS_KM) / (f64)(count));
    const u64 pair_count = count <<2;

    __m256i idx = _mm256_setr_epi64x(0, 4, 8, 12);

    for(u64 i = 0; i < pair_count; i +=16, points +=16)
    {

        __m256d lat1 = _mm256_i64gather_pd(points, idx, 8);
        __m256d lon1 = _mm256_i64gather_pd(points +1, idx, 8);

        __m256d lat2 = _mm256_i64gather_pd(points +2, idx, 8);
        __m256d lon2 = _mm256_i64gather_pd(points +3, idx, 8);

        __m256d RadC     = _mm256_set1_pd(0.01745329251994329577);
        __m256d HalfRadC = _mm256_set1_pd(0.01745329251994329577/2.0);
        __m256d HalfPi   = _mm256_set1_pd(M_PI_2);
        __m256d Deg180   = _mm256_set1_pd(180.0);

        __m256d DLat    = lat2 - lat1;
        __m256d DLon    = _mm256_and_pd(lon2 - lon1, _mm256_castsi256_pd(AVX_FABS_MASK));
        __m256d absLat1 = _mm256_and_pd(lat1, _mm256_castsi256_pd(AVX_FABS_MASK));
        __m256d absLat2 = _mm256_and_pd(lat2, _mm256_castsi256_pd(AVX_FABS_MASK));

        __m256d mask = _mm256_cmp_pd(DLon, Deg180, SIMD_LE);
        // __m256d ALC3 = (DLon < Deg180) ? 0 : -M_PI;
        __m256d ALC3 = _mm256_blendv_pd(_mm256_set1_pd(-M_PI), _mm256_setzero_pd(), mask);


        __m256d S1 = our_sine_with_prefix_simd_(_mm256_fmadd_pd(-RadC, absLat1, HalfPi));
        __m256d S2 = our_sine_with_prefix_simd_(_mm256_fmadd_pd(-RadC, absLat2, HalfPi));
        __m256d S0 = our_sine_with_prefix_simd_(_mm256_mul_pd(HalfRadC, DLat));
        __m256d S3 = our_sine_with_prefix_simd_(_mm256_fmadd_pd(HalfRadC, DLon, ALC3));

        __m256d a = _mm256_fmadd_pd(S0, S0, S1*S2*S3*S3);

        // b8 NeedsTransform = (a > 0.5);
        mask = _mm256_cmp_pd(a, _mm256_set1_pd(0.5), SIMD_GT);
        // __m256d RangeA = NeedsTransform ? (1.0 - a) : a;
        __m256d tVal = _mm256_set1_pd(1.0) - a;
        __m256d RangeA = _mm256_blendv_pd(a, tVal, mask);

        __m256d R = our_asin_from_squared_simd(RangeA);

        // __m256d RangeR = NeedsTransform ? (1.57079632679489661923 - R) : R;
        __m256d RangeR = _mm256_blendv_pd(R, _mm256_set1_pd(1.57079632679489661923) -R, mask);

        sum = _mm256_fmadd_pd(sum_coef, RangeR, sum);
    }

    __m256d tmp = _mm256_permute_pd(sum, SHUFIMM_4x1(1, 0, 1, 0));
    sum += tmp;

    tmp = _mm256_permute4x64_pd(sum, SHUFIMM_4x2(3, 0, 0, 0));
    sum += tmp;

    f64 result = _mm256_cvtsd_f64(sum);
    return result;

}

