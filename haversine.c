#define PERFORMACE_AWARE_PROGRAMMING_HELPER_IMPLEMENTATION
#include "json_parser.h"
#include "easy_args.h"
#include "repetition_tester.h"

/* Json Values create */
#define MIN_X_LAT -90.0
#define MAX_X_LAT 90.0
#define MIN_Y_LON -180.0
#define MAX_Y_LON 180.0

static double rand_double(double min, double max)
{
    return min + ((double)rand() / (double)RAND_MAX * (max - min));
}

double* create_points_json(uint64_t count)
{
    srand(time(NULL));

    printf("{\n\"points_on_earth\":[");

    double* points = (double*)malloc(sizeof(double) *count *4);

    uint64_t total = 0;
    for(uint64_t i = 0; i < count -1; ++i)
    {
        points[total] = rand_double(MIN_X_LAT, MAX_X_LAT);
        points[total +1] = rand_double(MIN_Y_LON, MAX_Y_LON);
        points[total +2] = rand_double(MIN_X_LAT, MAX_X_LAT);
        points[total +3] =rand_double(MIN_Y_LON, MAX_Y_LON);

        printf("\n{\"x1\":%0.12lf, \"y1\":%0.12lf, \"x2\":%0.12lf, \"y2\":%0.12lf},", points[total], points[total +1], points[total +2], points[total +3]);
        total += 4;
    }

    points[total] = rand_double(MIN_X_LAT, MAX_X_LAT);
    points[total +1] = rand_double(MIN_Y_LON, MAX_Y_LON);
    points[total +2] = rand_double(MIN_X_LAT, MAX_X_LAT);
    points[total +3] =rand_double(MIN_Y_LON, MAX_Y_LON);

    printf("\n{\"x1\":%0.12lf, \"y1\":%0.12lf, \"x2\":%0.12lf, \"y2\":%0.12lf}", points[total], points[total +1], points[total +2], points[total +3]);

    printf("\n]");

    return points;
}

typedef struct
{
    float x, y, r;
} Cluster_Point;

double* create_cluster_points(uint8_t clusters, uint64_t count)
{
    srand(time(NULL));

    Cluster_Point point[clusters] = {};

    for (uint8_t i = 0; i < clusters; ++i)
    {
        point[i].x = (float)rand_double(MIN_X_LAT, MAX_X_LAT);
        point[i].y = (float)rand_double(MIN_Y_LON, MAX_Y_LON);
        point[i].r = (float)rand_double(i % 2 == 0 ? 1.5 : 100, i % 2 == 0 ? 100 : 500);
        DEBUG_PRINT(printf("Cluster %d - x: %0.2f, y: %0.2f, r: %0.2f\n", i, point[i].x, point[i].y, point[i].r))
    }

    double* points = (double*)malloc(sizeof(double) * count * 4);

    printf("{\n\"points_on_earth\":[");

    uint8_t k = 0;
    uint64_t total = 0;
    uint64_t points_per_cluster = count / clusters;
    for(uint64_t i = 0; i < count -1; ++i)
    {
        points[total] = rand_double(point[k].x, point[k].x + point[k].r);
        points[total +1] = rand_double(point[k].y, point[k].y + point[k].r);
        points[total +2] = rand_double(point[k].x, point[k].x + point[k].r);
        points[total +3] = rand_double(point[k].y, point[k].y + point[k].r);
        printf("\n{\"x1\":%0.12lf, \"y1\":%0.12lf, \"x2\":%0.12lf, \"y2\":%0.12lf},", points[total], points[total +1], points[total +2], points[total +3]);
        total += 4;

        if ((i +1) % points_per_cluster == 0 && k < clusters -1)
            ++k;
    }

    points[total] = rand_double(point[k].x, point[k].x + point[k].r);
    points[total +1] = rand_double(point[k].y, point[k].y + point[k].r);
    points[total +2] = rand_double(point[k].x, point[k].x + point[k].r);
    points[total +3] = rand_double(point[k].y, point[k].y + point[k].r);
    printf("\n{\"x1\":%0.12lf, \"y1\":%0.12lf, \"x2\":%0.12lf, \"y2\":%0.12lf}", points[total], points[total +1], points[total +2], points[total +3]);

    printf("\n]");

    return points;
}

#define TOLERANCE 0.0000000000001f
static inline b8 almost_equal(f64 a, f64 b)
{
    return b >= (a - TOLERANCE) && b <= (a + TOLERANCE);
}

void test_math_lib_haversine(double* points, uint64_t count, Json_Element* json)
{
    HARNESS_BEGIN(test_json_haversine, sizeof(double)*count*4);
    double result  = calculate_haversine(points, count);
    double res_our = calculate_our_haversine(points, count);

    double truth_result = get_double_json_value(get_json_element(json, STR("result")));

    // printf("results testing our lib vs math.h\n");
    // printf("\tmath.h: %0.15f\n\tour lb: %0.15f\n\t truth: %0.15f\n\n", result, res_our, truth_result);
}

void test_json_haversine(double* points, uint64_t count, Json_Element* json, const b8 our_math)
{
    HARNESS_BEGIN(test_json_haversine, sizeof(double)*count*4);
    double result = our_math
                    ? calculate_our_haversine(points, count)
                    : calculate_haversine(points, count);

    double truth_result = get_double_json_value(get_json_element(json, STR("result")));

    if (almost_equal((float)result, (float)truth_result))
        printf("result is the same!! Haversine avg: %0.10f\n", (float)result);
    else
        printf("results differ... calculated: %0.10f, json truth: %0.10f\n", (float)result, (float)truth_result);
    HARNESS_END(test_json_haversine);

}


typedef f64 Haversin_Func(f64*, u64);
typedef struct
{
    Haversin_Func* func;
    const char* desc;
    f64 error;
} Test_Funtions;



void waste_remove_test(double* points, uint64_t count, Json_Element* json)
{
    Test_Funtions tests[] =
    {
        // {calculate_haversine, "truth haversine"},
        // {calculate_our_haversine, "our haversine"},
        // {our_haversine_standard, "our HS written out"},
        {our_haversine_A, "haversine A"},
        {our_haversine_B, "haversine B"},
        {our_haversine_C, "haversine vs.C"},
    };

    Repetition_tester tester = repetition_tester_init(NULL, 0, 8);

    const f64 truth_res = calculate_haversine(points, count);

    printf("truth:  %0.15f\nanswer: %0.15f\n", truth_res, get_double_json_value(get_json_element(json, STR("result"))));


    uint32_t cpu_1;
    uint32_t cpu_2;
    for (u8 i = 0; i < array_count(tests); ++i)
    {
        f64 res;
        test_begin(&tester, tests[i].desc);
        while (tester.state == TESTER_TESTING)
        {
            const uint64_t start = get_rdtscp(&cpu_1);
            res = tests[i].func(points, count);
            const uint64_t end = get_rdtscp(&cpu_2);
            while_testing(&tester, end - start, sizeof(f64)*count*4, cpu_2 == cpu_1);
        }
        print_results(&tester);
        tests[i].error = truth_res > res
                         ? truth_res - res
                         : res - truth_res;
        printf("\t\terror %0.15f\n\n", tests[i].error);
    }

    repetition_tester_close(&tester);
}



int main(int argc, char* argv[])
{
    PROFILER_START;

    Program_Flags flags  = {0};
    Arena* arena         = NULL;

    HARNESS_BEGIN(args, 0);
    if (!set_flags(&flags, argc, argv, EXPECTING_UNKNOWN))
        return 1;
    HARNESS_END(args);

    if (is_flag_set(&flags, FLAG_GENERATE))
    {
        assert(flags.unknown_arg_count > 0 && "ERROR - no amount given\n");

        double* points         = NULL;
        uint64_t count         = atoi(flags.unknown_arg[0]);
        uint64_t cluster_count = 0;

        if (is_flag_set(&flags, FLAG_CLUSTER))
        {
            assert(flags.unknown_arg_count > 1 && "ERROR - no cluster amount given\n");
            cluster_count = atoi(flags.unknown_arg[1]);
            points = create_cluster_points(count < cluster_count ? count : cluster_count, count < cluster_count ? cluster_count : count);
        }
        else
            points = create_points_json(count);

        if (!(is_flag_set(&flags, FLAG_NO_RESULT)))
            printf(",\n\"result\":%0.12lf\n}\n", calculate_haversine(points, cluster_count > count ? cluster_count : count));
        else
            printf("\n}\n");

        free(points);
    }
    else if (is_flag_set(&flags, FLAG_CALCULATE))
    {
        assert(flags.unknown_arg_count > 0 && "ERROR - no amount given\n");

        Json_Element* json = NULL;

        if (is_flag_set(&flags, FLAG_ARENA_MEMORY))
            arena = (Arena*)arena_init(ARENA_BLOCK_SIZE, 8);


        String* json_string = NULL;
        HARNESS_BEGIN(parse_json, 0);
        json = parse_json(flags.unknown_arg[0], &json_string, arena);
        HARNESS_END(parse_json);


        if (json)
        {
            DEBUG_PRINT(json_nodes_print(json))
            uint64_t count;


            HARNESS_BEGIN(get_points_from_json, sizeof(double)*5000000*4);
            double* points = get_points_from_json(json, &count, arena);
            HARNESS_END(get_points_from_json);

            if (is_flag_set(&flags, FLAG_MATH_TEST))
            {
                HARNESS_BEGIN(test_math_lib_haversine, sizeof(double)*count*4);
                test_math_lib_haversine(points, count, json);
                HARNESS_END(test_math_lib_haversine);
            }
            else if (is_flag_set(&flags, FLAG_WASTE_TEST))
                waste_remove_test(points, count, json);
            else
            {
                HARNESS_BEGIN(test_json_haversine, sizeof(double)*count*4);
                test_json_haversine(points, count, json, is_flag_set(&flags, FLAG_OUR_MATH));
                HARNESS_END(test_json_haversine);
            }

            HARNESS_BEGIN(free_json, 0);
            if (arena)
                arena_destroy(arena);
            else
            {
                json_destroy(json, json_string);
                FREE_MEMORY(points, sizeof(f64)*count);
            }
            HARNESS_END(free_json);

        }


    }
    else
        fprintf(stderr, "ERROR - args unknown\n");

    PROFILER_END;
    PROFILER_PRINT;


    return 0;
}

