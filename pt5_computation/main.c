#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdarg.h>
#include <math.h>
#include <x86intrin.h>
#include "our_math_lib.h"
#include "PBT_lib.h"

#include "../json_parser.h"
#include "../repetition_tester.h"
#include "../helper_functions.h"

#define ArrayCount(Array) (sizeof(Array)/sizeof((Array)[0]))

#define TOLERANCE 0.0000000000001f
static inline b8 almost_equal(f64 a, f64 b)
{
    return b >= (a - TOLERANCE) && b <= (a + TOLERANCE);
}

typedef f64 (*Haversine_Func)(f64* points, const u64 count);
typedef struct
{
    Haversine_Func func;
    char* str;
    f64 result;
    f64 time;
} Test_Info;

static Test_Info tests[] =
{
    {calculate_haversine, "oracle"},
    {our_haversine, "simplified"},
    {our_haversine_reduced, "reduced"},

    {our_haversine_simd, "simd"},
    {our_haversine_simd_2preds, "simd_2preds"},
    {our_haversine_simd_gather, "simd_gather"}
};


i32 main(i32 argc, char* argv[])
{
    PBT_START(NULL, 0);
    test_fabs_avx();
    test_simd_flt_masking();
    test_avx_cmp();
    // return 0;

    Repetition_tester tester = repetition_tester_init(NULL, 0, 5); // TEST_PAGE_FAULTS
    u32 cpu_1, cpu_2;

    Arena* arena        = (Arena*)arena_init(ARENA_BLOCK_SIZE, 64);
    String* json_string = NULL;
    Json_Element* json  = parse_json("test.json", &json_string, arena);

    u64 count;
    f64* points = get_points_from_json(json, &count, NULL);
    f64 truth_result = get_double_json_value(get_json_element(json, STR("result")));

    for (u32 i = 0; i < array_count(tests); ++i)
    {
        f64 result;
        test_begin(&tester, tests[i].str);
        while (tester.state == TESTER_TESTING)
        {
            const uint64_t start = get_rdtscp(&cpu_1);
            result = tests[i].func(points, count);

            const uint64_t end = get_rdtscp(&cpu_2);


            while_testing(&tester, end - start, count * sizeof(f64), cpu_2 == cpu_1);
        }

        tests[i].result = result;
        tests[i].time   = tester.results.min;
        print_results(&tester);
    }


    printf("\tresults testing\n");
    printf("\t%15s: %21.15f\n", "truth", truth_result);
    for (u32 i = 0; i < array_count(tests); ++i)
        printf("\t%15s: %21.15f, %6.2f%%, diff: %17.15f\n", tests[i].str, tests[i].result, tests[i].time / tests[0].time *100, truth_result - tests[i].result);


    arena_destroy(arena);
}
// S0: -0.237719, S3: -0.865128
// S0: -0.821294, S3: -0.427683
// S0: -0.071066, S3: -0.261439
// S0: -0.238135, S3: -0.860828
// S0: -0.174196, S3: -0.990671
// S0: -0.094889, S3: -0.829672
// S0: -0.094630, S3: -0.946006
// S0: -0.044158, S3: -0.232797
// S0: -0.597339, S3: -0.670474
// S0: -0.146407, S3: -0.330685
// S0: -0.296257, S3: -0.303192
// S0: -0.782143, S3: -0.847384
// S0: -0.209953, S3: -0.523231
// S0: -0.211803, S3: -0.853723
// S0: -0.108746, S3: -0.982855
// S0: -0.839082, S3: -0.988834
// S0: -0.881254, S3: -0.002947
// S0: -0.169171, S3: -0.213048
// S0: -0.258402, S3: -0.986239
// S0: -0.195567, S3: -0.994564
// S0: -0.846482, S3: -0.98022
