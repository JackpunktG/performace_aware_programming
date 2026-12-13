#ifndef CGEN
#define CGEN
#pragma once

#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 202311L
#define CGEN_ENUM_BASE(type) : type
#elif (defined(__GNUC__) || defined(__clang__)) && !defined(__STRICT_ANSI__)
#define CGEN_ENUM_BASE(type) : type
#else
#define CGEN_ENUM_BASE(type)
#endif
#include <stdint.h>
#include <float.h>
#include <stdbool.h>

#define CGEN_BYTE_SIZE  1
#define CGEN_WORD_SIZE  2
#define CGEN_DWORD_SIZE 4
#define CGEN_QWORD_SIZE 8

typedef struct CGenerator CGenerator;
typedef struct CGen_Info CGen_Info;

/***************************************************************
 Generation Options

 combinator-based generators, where you can build a complex data
 type from all the based types

 see example tests for creation example

 **************************************************************/

/* Generator creation
 * it keeps an internal counter of the amount of generations
 * and grows the values (ints, flts, uints) according to the
 * small-scope hypothesis
 * -> ref: https://cdn.aaai.org/ocs/4550/4550-21794-1-PB.pdf
 * it is on by default but can be can be turned off to complete
 * random via function cgen_mode()
 *
 * generating also special cases every so often
 * - powers of 2
 * - edge values
 * whilst upholding any min and max set */
CGenerator* cgen_create(CGen_Info* info);

/* turns on or off the special generation
 * special_gen true  = on
 * special_gen false = off*/
void cgen_mode(CGenerator* generator, const bool special_gen);

/* requests the next random generation
 * the memory is reused next cgen_next call
 * so copy the value if you need to keep using it */
void* cgen_next(CGenerator* generator);

/* get total size of row generated + any strings/buffers */
uint64_t cgen_size(CGenerator* generator);
/* copies a element into the to buffer include any strings buffer
 * if to_buffer is not big enough > 0 will be sent back
 * e.g for coping a string
 * buffer[0..8) will be the char* and then the byte are buffer[8..]
 * *(char**) on the buffer to get your char* back  */

int cgen_copy(void* to_buffer, void* from, CGenerator* generator, const uint64_t to_buffer_size, const uint64_t count);

enum CGen_Get_Flags
{
    CGEN_UNIQUE = (1<<0), /* checks the buffer to make sure only unique
                           * rows are generated */
};
/* requests a buffer of an amount values
 * the buffer will be reused for the next call
 * so copy any values you need, this includes all string and buffers*/
void* cgen_get(CGenerator* generator, const uint32_t amount, const uint8_t flags);

/* destroys the Generator, its CGen_Info and all memory allocated */
void cgen_destroy(CGenerator* generator);

/***************************************************************
 Building the generator
 **************************************************************/

typedef enum CGEN_ENUM_BASE(uint8_t)
{
    CGEN_Uint,
    CGEN_Int,
    CGEN_Flt,

    CGEN_Bool,

    CGEN_Char,
    CGEN_String,

    CGEN_Buffer,

    CGEN_Array,
    CGEN_Struct,
}
CGenerator_type;

/* boolean */
CGen_Info* cgen_bool();

/* === unsigned ints === */
CGen_Info* cgen_uint(const uint64_t min, const uint64_t max, const uint8_t size);
/* helper macros for just the standard types */
#define cgen_u64 cgen_uint(0, UINT64_MAX, CGEN_QWORD_SIZE)
#define cgen_u32 cgen_uint(0, UINT32_MAX, CGEN_DWORD_SIZE)
#define cgen_u16 cgen_uint(0, UINT16_MAX, CGEN_WORD_SIZE)
#define cgen_u8  cgen_uint(0, UINT8_MAX, CGEN_BYTE_SIZE)

/* === signed ints === */
CGen_Info* cgen_int(const int64_t min, const int64_t max, const uint8_t size);
/* helper macros for just the standard types */
#define cgen_i64 cgen_int(INT64_MIN,  INT64_MAX, CGEN_QWORD_SIZE)
#define cgen_i32 cgen_int(INT32_MIN,  INT32_MAX, CGEN_DWORD_SIZE)
#define cgen_i16 cgen_int(INT16_MIN,  INT16_MAX, CGEN_WORD_SIZE)
#define cgen_i8  cgen_int(INT8_MIN,  INT8_MAX, CGEN_BYTE_SIZE)

/* === floating-points ===
 - full range - straight bit copy of u64 */
CGen_Info* cgen_flt(const double min, const double max, const uint8_t size);
/* helper macros for just the standard types */
#define cgen_f64 cgen_flt(-DBL_MAX, DBL_MAX, CGEN_QWORD_SIZE)
#define cgen_f32 cgen_flt(-FLT_MAX, FLT_MAX, CGEN_DWORD_SIZE)
/* [0 to 1) - 52 bit mantissa */
#define cgen_decimal cgen_flt(0, 0.99999999999, CGEN_QWORD_SIZE)

/* char & strings */
typedef enum CGEN_ENUM_BASE(uint8_t)
{
    CGEN_Char_Printable,
    CGEN_Char_Printable_With_Null,
    CGEN_Char_All_Without_Null,
    CGEN_Char_All
}
CGen_Char_Type;

// enum controls types of chars that can generated
CGen_Info* cgen_char(const CGen_Char_Type type);

#define CGEN_Printable 1
/* produces string length -1 and always '\0' terminated,
 * only_printable(true) or false for also control chars */
CGen_Info* cgen_str(const uint64_t size, const bool printable);

/* array
   - takes a cgen_type and the size
   - can also be a member of a struct
   - or a struct can be also arrayed
   - for char[] with char_type == CGEN_Char_Printable_Null
     it will always end the buffer with '\0'            */
CGen_Info* cgen_array(CGen_Info* type, const uint64_t count);

/* structs
 * it take a va_arg of CGEN_Info*'s and building the structure with the member's in the order given.
 * builds with all C-standard padding taken into account
 * can have nested structs/arrays*/
CGen_Info* cgen_struct(const char* name, const uint64_t field_count, ...);

/* buffer
   - provides a ptr to a buffer filled with random bytes */
CGen_Info* cgen_buf(const uint64_t size);

/* if you wish to just create a CGen_Info
 * this is the function to destroy its memory */
void cgen_destroy_info(CGen_Info* info);

/***************************************************************
 Printing of Generated Values
 **************************************************************/
enum CGen_Printing_Flags
{
    CGEN_PRINT_OFFSET  = (1<<0),
    CGEN_PRINT_SIZE    = (1<<1),
    CGEN_PRINT_PADDING = (1<<2)
};

/* straight copy of the printing flags into the
 * global context */
void cgen_set_printing(const uint8_t printing_flags);

/* prints the setup */
void cgen_setup_print(CGen_Info* gen);

/* prints the value* from the generator specification
 * by default all the printing flags are turned off
 * turn them on by calling cgen_set_printing(flags)
 *   with the flags you want */
void cgen_pretty_print(CGenerator* gen, void* value);
void cgen_pretty_print_multi(CGenerator* gen, void* value, const uint64_t count);

/* simple print of either buffer for direct char for printing
 * never prints the offset/size/padding */
const char* cgen_simple_print(CGenerator* gen, void* value);
/* returns;
 * 0 on okay
 * -1 when buffer way to small */
int cgen_fill(CGenerator* gen, void* value, char* buffer, const uint64_t size);

/* get total size of row generated + any strings/buffers */
uint64_t cgen_size(CGenerator* generator);
/* copies a element into the to buffer include any strings buffer
 * if to_buffer is not big enough > 0 will be sent back */
int cgen_copy(void* to_buffer, void* from, CGenerator* generator, const uint64_t to_buffer_size, const uint64_t count);

#endif

// #define CGEN_IMPLEMENTATION
#ifdef CGEN_IMPLEMENTATION

typedef uint64_t u64;
typedef uint32_t u32;
typedef uint16_t u16;
typedef uint8_t  u8;
typedef int64_t  i64;
typedef int32_t  i32;
typedef int16_t  i16;
typedef int8_t   i8;
typedef float    f32;
typedef double   f64;
typedef uint8_t  b8;
#define true     1
#define false    0

#include <stdio.h>
#include <time.h>
#include <string.h>
#include <math.h>
#include <assert.h>
#include <stdarg.h>
#include <limits.h>

/* CGEN_TEST_BUILD forces the build to used malloc / free
 * thus, ASan can be used for check for leeks */

#if defined(__linux__) || defined(__APPLE__)
#include <sys/random.h>
#include <sys/mman.h>
#ifdef CGEN_TEST_BUILD
void* cgen_malloc_back_up(const u64 size)
{
    void* ptr = malloc(size);
    memset(ptr, 0, size);
    return ptr;
}
#define CGENI_REQUEST_MEMORY(size) cgen_malloc_back_up(size)
#define CGENI_FREE_MEMORY(ptr, size) free(ptr)
#else
#define CGENI_FREE_MEMORY(ptr, size) munmap(ptr, size)
#define CGENI_REQUEST_MEMORY(size) mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0)
#endif
#elif defined(_WIN32)
#include <windows.h>
#define _CRT_RAND_S
#ifdef CGEN_TEST_BUILD
void* cgen_malloc_back_up(const u64 size)
{
    void* ptr = malloc(size);
    memset(ptr, 0, size);
    return ptr;
}
#define CGENI_REQUEST_MEMORY(size) cgen_malloc_back_up(size)
#define CGENI_FREE_MEMORY(ptr, size) free(ptr)
#else
#define CGENI_REQUEST_MEMORY(size) VirtualAlloc(NULL, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE)
#define CGENI_FREE_MEMORY(ptr, size) VirtualFree(ptr, 0, MEM_RELEASE)
#endif
#else

void* cgen_malloc_back_up(const u64 size)
{
    void* ptr = malloc(size);
    memset(ptr, 0, size);
    return ptr;
}
#define CGENI_REQUEST_MEMORY(size) cgen_malloc_back_up(size)
#define CGENI_FREE_MEMORY(ptr, size) free(ptr)
#endif



#ifdef CGEN_NO_PRINT
#define CGEN_WARNING(fmt, ...)
#define CGEN_ERROR(fmt, ...)
#else
#define CGEN_RED     "\033[31m"
#define CGEN_YELLOW  "\033[33m"
#define CGEN_RESET   "\033[0m"
#define CGEN_ERROR(fmt, ...) printf(CGEN_RED "[CGEN_ERROR] " fmt CGEN_RESET, ##__VA_ARGS__)
#define CGEN_WARNING(fmt, ...) printf(CGEN_YELLOW "[CGEN_WARNING] " fmt CGEN_RESET, ##__VA_ARGS__)
#endif


#define CGEN_INTERNAL_FAILURE(fmt, ...) {printf(CGEN_RED "[CGEN_INTERNAL_FAILURE] " fmt CGEN_RESET, ##__VA_ARGS__); assert(0);}


/***************************************************************
 RNG and Context engine Implementation
 **************************************************************/
typedef struct CGen_Rng
{
    u64 state;    //current RNG state
    u64 inc;      //stream selector, must be odd
} CGen_Rng;

typedef enum CGEN_ENUM_BASE(u8)
{
    C_Gen_Ctx_Uninitialised,
    C_Gen_Ctx_Initialised,
    C_Gen_Ctx_Error
}
C_Gen_State;



typedef struct
{
    CGen_Rng rng;
    u64 seed;
    C_Gen_State state;
    u8 printing_flags;
} C_Gen_Ctx;

static C_Gen_Ctx cgeni_global_ctx = {0};

void cgen_set_printing(const uint8_t flags)
{
    cgeni_global_ctx.printing_flags = flags;
}

static u64 cgeni_prng_os_seed()
{
    u64 seed;

#ifdef __linux__
    if (getrandom(&seed, sizeof(seed), 0) == (ssize_t)sizeof(seed))
        return seed;

#elif defined(__APPLE__)
    arc4random_buf(&seed, sizeof(value));
    return seed;

#elif defined(_WIN32)
    unsigned int hi, lo;
    if (rand_s(&hi) == 0 && rand_s(&lo) == 0)
        return ((u64)hi << 32) | lo;
#endif

    //fallback if the OS call is unavailable: mix a few weak sources through splitmix64's
    //avalanche step so the result is still well distributed, rather than using time(NULL) raw
    u64 x = (u64)time(NULL);
    x ^= (u64)(uintptr_t)&seed << 16; //stack address -> ASLR entropy
    x ^= (u64)clock() << 32;

    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

static u32 cgeni_rng_gen(CGen_Rng* rng);
#define CGEN_PRNG_DEFAULT_STREAM 0xda3e39cb94b95bdbULL
static void cgeni_rng_init(const u64 seed)
{
    cgeni_global_ctx.seed = seed;

    CGen_Rng* rng   = &cgeni_global_ctx.rng;
    rng->state = 0U;
    rng->inc   = (CGEN_PRNG_DEFAULT_STREAM << 1u) | 1u;   // force odd -> selects the stream

    cgeni_rng_gen(rng);
    rng->state += seed;
    cgeni_rng_gen(rng);
}

static void cgeni_set_global_runner()
{
    cgeni_rng_init(cgeni_prng_os_seed());
    cgeni_global_ctx.state = C_Gen_Ctx_Initialised;
}

void cgen_set_seed(const u64 seed)
{
    cgeni_rng_init(seed);
    cgeni_global_ctx.state = C_Gen_Ctx_Initialised;
}

/* Random number gen */
static u32 cgeni_rng_gen(CGen_Rng* rng)
{
    u64 oldstate = rng->state;
    rng->state = oldstate * 6364136223846793005ULL + rng->inc;

    //XSH-RR: xorshift high bits down, then rotate by top 5 bits
    u32 xorshifted = (u32)(((oldstate >> 18u) ^ oldstate) >> 27u);
    u32 rot = (u32)(oldstate >> 59u);
    return (xorshifted >> rot) | (xorshifted << ((-rot) & 31u));
}


static u64 cgeni_rng_gen_u64(CGen_Rng* rng)
{
    u64 hi = cgeni_rng_gen(rng);
    u64 lo = cgeni_rng_gen(rng);
    return (hi << 32) | lo;
}

static i32 cgeni_rng_gen_i32(CGen_Rng* rng)
{
    return (i32)cgeni_rng_gen(rng);
}

static i64 cgeni_rng_gen_i64(CGen_Rng* rng)
{
    return (i64)cgeni_rng_gen_u64(rng);
}

//Lemire's debiased bounded range, avoids the modulo-bias you get from `cgen_rng_gen_u32(rng) % range`
static u64 cgeni_rng_gen_range_u64(CGen_Rng* rng, const u64 min, const u64 max)
{
    if (min >= max)
    {
        CGEN_INTERNAL_FAILURE("min(%lu) >= max (%lu)\n", min, max);
        return min;
    }

    u64 range = max - min + 1u;
    if (range == 0u)
        return min + cgeni_rng_gen_u64(rng);

    u64 threshold = (u64)(-range) % range;

    u64 r;
    do
    {
        r = cgeni_rng_gen_u64(rng);
    }
    while (r < threshold);

    return min + (r % range);
}

static i64 cgeni_rng_gen_range_i64(CGen_Rng* rng, const i64 min, const i64 max)
{
    if (min >= max)
    {
        CGEN_INTERNAL_FAILURE("min(%ld) >= max (%ld)\n", min, max);
        return min;
    }

    //bias by flipping the sign bit: maps the full i64 domain onto u64 preserving order,
    //no overflow even for min == INT64_MIN (unlike abs(), which can't represent -INT64_MIN)
    const u64 umin = (u64)min ^ 0x8000000000000000ULL;
    const u64 umax = (u64)max ^ 0x8000000000000000ULL;

    const u64 ret = cgeni_rng_gen_range_u64(rng, umin, umax);

    return (i64)(ret ^ 0x8000000000000000ULL);
}



#define MANTISSA_BITMASK 9007199254740992.0f
static f64 cgeni_rng_gen_f64_decimal(CGen_Rng* rng)
{
    //top 53 bits of a u64 -> exact, uniform [0, 1), matches double's mantissa width
    u64 x = cgeni_rng_gen_u64(rng) >> 11u;
    return (f64)x * (1.0 / MANTISSA_BITMASK); // 1.0 / 2^53
}

static f64 cgeni_rng_gen_f64(CGen_Rng* rng)
{
    u64 bits;
    f64 result;

    do
    {
        bits = cgeni_rng_gen_u64(rng);
        memcpy(&result, &bits, sizeof(result));   // straight copying
    }
    while (isnan(result) || isinf(result));

    return result;
}

static f64 cgeni_rng_gen_range_f64(CGen_Rng* rng, const f64 min, const f64 max)
{
    if (min >= max)
    {
        CGEN_INTERNAL_FAILURE("min(%0.12f) >= max (%0.12f)\n", min, max);
        return min;
    }

    return min + (max - min) * cgeni_rng_gen_f64_decimal(rng);
}

static b8 cgeni_rng_gen_bool(CGen_Rng* rng)
{
    return cgeni_rng_gen(rng) & 1u;
}

static void cgeni_rng_gen_fill_bytes(CGen_Rng* rng, void* buf, u64 size)
{
    u8* p = (u8*)buf;
    while (size >= sizeof(u64))
    {
        u64 v = cgeni_rng_gen_u64(rng);
        memcpy(p, &v, sizeof(v));
        p += sizeof(v);
        size -= sizeof(v);
    }

    if (size > 0)
    {
        u64 v = cgeni_rng_gen_u64(rng);
        memcpy(p, &v, size);
    }
}

static const char cgeni_rng_gen_random_char(CGen_Rng* rng, const CGen_Char_Type type)
{
    char c;
    do
    {
        switch (type)
        {
        case CGEN_Char_Printable:
            c = (char)cgeni_rng_gen_range_u64(rng, 32, 126);
            break;
        case CGEN_Char_Printable_With_Null:
        {
            u32 r = cgeni_rng_gen_range_u64(rng, 0, 95);
            c = (r == 0)
                ? 0
                : (char)(r + 31);
            break;
        }
        case CGEN_Char_All_Without_Null:
            c = (char)cgeni_rng_gen_range_u64(rng, 1, 127);
            break;
        case CGEN_Char_All:
            c = (char)cgeni_rng_gen_range_u64(rng, 0, 127);
            break;
        default:
            CGEN_INTERNAL_FAILURE("Unknown type by cgeni_rng_gen_random_char");
        }
    }
    while (c == '\n');
    return c;
}

static const void cgeni_rng_fill_string(CGen_Rng* rng, char* buffer, const u64 buffer_len, const b8 only_printable)
{
    u64 i = 0;
    while (i < buffer_len -1)
    {
        *buffer++ = cgeni_rng_gen_random_char(rng, only_printable ? CGEN_Char_Printable : CGEN_Char_All_Without_Null);
        ++i;
    }
    *buffer = '\0';
}

u64 cgen_random_u(const u64 min, const u64 max, CGen_Rng* rng)
{
    if (min >= max)
        return min;
    return cgeni_rng_gen_range_u64(rng, min, max);
}

i64 cgen_random_i(const i64 min, const i64 max, CGen_Rng* rng)
{
    if (min >= max)
        return min;
    return cgeni_rng_gen_range_i64(rng, min, max);
}

f64 cgen_random_f(const f64 min, const f64 max, CGen_Rng* rng)
{
    if (min >= max)
        return min;
    return cgeni_rng_gen_range_f64(rng, min, max);
}

static inline u64 cgeni_distance_between_int(const i64 lower, const i64 upper)
{
    const u64 _lower = (u64)lower ^ (1ULL << 63);
    const u64 _upper = (u64)upper ^ (1ULL << 63);

    return _upper > _lower ? _upper - _lower : _lower - _upper;
}

// adds/subtracts an unsigned span to/from a signed i64 bound without intermediate
// signed overflow - b can exceed INT64_MAX for very wide i64 ranges (e.g. the full
// INT64_MIN..INT64_MAX domain), where a plain `a + (i64)b` would overflow even
// though the true mathematical result still fits in i64. Valid as long as the
// caller guarantees the true result stays within the i64 domain (true at every
// call site here, since b is always clamped to <= the real distance between the
// generator's min/max bounds).
static inline i64 cgeni_add_i64_u64(const i64 a, const u64 b)
{
    const u64 biased = ((u64)a ^ (1ULL << 63)) + b;
    return (i64)(biased ^ (1ULL << 63));
}

static inline i64 cgeni_sub_i64_u64(const i64 a, const u64 b)
{
    const u64 biased = ((u64)a ^ (1ULL << 63)) - b;
    return (i64)(biased ^ (1ULL << 63));
}

static inline f64 cgeni_distance_between_flt(const f64 lower, const f64 upper)
{
    // upper - lower can only exceed DBL_MAX when lower is negative and
    // upper is positive (opposite signs straddling zero) — same-signed
    // values can never subtract to something larger than the bigger one.
    if (lower < 0.0 && upper > 0.0 && upper > DBL_MAX + lower)
        return DBL_MAX;

    return upper - lower;
}

// normalized percentage
static inline u64 cgeni_range_percent_uint(const u64 lower, const u64 upper, const f64 percent)
{
    return (upper - lower) *percent;
}
// normalized percentage
static inline u64 cgeni_range_percent_int(const i64 lower, const i64 upper, const f64 percent)
{
    return cgeni_distance_between_int(lower, upper) *percent;
}
// normalized percentage
static inline f64 cgeni_range_percent_flt(const f64 lower, const f64 upper, const f64 percent)
{
    return cgeni_distance_between_flt(lower, upper) *percent;
}


/***************************************************************
 CGen_Info Implementation
 **************************************************************/
typedef struct
{
    union
    {
        f64 f;
        u64 u;
        i64 i;
    };
} CGen_Value;

typedef struct CGen_Info
{
    CGenerator_type type;
    CGenerator_type arr_type;

    u16 gen_count;

    union
    {
        u32 set_up_size; /* on the head struct-like as the sizeof the complete CGen_info memory
                          * get updated as the inner struct are consumed */

        u32 offset;      // otherwise the offset
    };

    u32 arr_count;
    u32 size;

    union
    {
        CGen_Value min;

        CGen_Char_Type char_type;
        b8 string_printable;
        char* struct_name;
    };
    union
    {
        CGen_Value max;

        u64 struct_fields_count; /* for the head struct-like the total of all struct fields
                                  * get updated as the inner struct are consumed */
        u64 str_max;
        u64 buffer_max;
    };

} CGen_Info;

void cgen_destroy_info(CGen_Info* info)
{
    CGENI_FREE_MEMORY(info, (info->type == CGEN_Struct || (info->type == CGEN_Array && info->arr_type == CGEN_Struct)
                             ? info->set_up_size
                             : sizeof(CGen_Info)));

}



CGen_Info* cgen_uint(const u64 min, const u64 max, const u8 size)
{
    if (!(size == CGEN_QWORD_SIZE || size == CGEN_DWORD_SIZE || size == CGEN_WORD_SIZE || size == CGEN_BYTE_SIZE))
    {
        printf(CGEN_RED "[CGEN_ERROR] invalid size given to standard type generator, must be (1, 2, 4, 8) given: %hhu\n" CGEN_RESET, size);
        return NULL;
    }
    else if (min >= max)
    {
        printf(CGEN_RED "[CGEN_ERROR] min(%lu) >= max(%lu)\n" CGEN_RESET, min, max);
        return NULL;
    }

    CGen_Info* gen = (CGen_Info*)CGENI_REQUEST_MEMORY(sizeof(CGen_Info));

    gen->type  = CGEN_Uint;
    gen->size  = size;
    gen->max.u = max;
    gen->min.u = min;


    return gen;
}

CGen_Info* cgen_int(const i64 min, const i64 max, const u8 size)
{
    if (!(size == CGEN_QWORD_SIZE || size == CGEN_DWORD_SIZE || size == CGEN_WORD_SIZE || size == CGEN_BYTE_SIZE))
    {
        printf(CGEN_RED "[CGEN_ERROR] invalid size given to standard type generator, must be (1, 2, 4, 8) given: %hhu\n" CGEN_RESET, size);
        return NULL;
    }
    else if (min >= max)
    {
        printf(CGEN_RED "[CGEN_ERROR] min(%ld) >= max(%ld)\n" CGEN_RESET, min, max);
        return NULL;
    }


    CGen_Info* gen = (CGen_Info*)CGENI_REQUEST_MEMORY(sizeof(CGen_Info));

    gen->type  = CGEN_Int;
    gen->size  = size;
    gen->max.i = max;
    gen->min.i = min;

    return gen;
}

CGen_Info* cgen_flt(const f64 min, const f64 max, const u8 size)
{
    if (!(size == CGEN_QWORD_SIZE || size == CGEN_DWORD_SIZE))
    {
        printf(CGEN_RED "[CGEN_ERROR] invalid size given to standard type generator, must be (4, 8) given: %hhu\n" CGEN_RESET, size);
        return NULL;
    }
    else if (min >= max)
    {
        printf(CGEN_RED "[CGEN_ERROR] min(%0.12f) >= max(%0.12f)\n" CGEN_RESET, min, max);
        return NULL;
    }


    CGen_Info* gen = (CGen_Info*)CGENI_REQUEST_MEMORY(sizeof(CGen_Info));

    gen->type  = CGEN_Flt;
    gen->size  = size;
    gen->max.f = max;
    gen->min.f = min;

    return gen;
}

CGen_Info* cgen_bool()
{
    CGen_Info* gen = (CGen_Info*)CGENI_REQUEST_MEMORY(sizeof(CGen_Info));

    gen->type  = CGEN_Bool;
    gen->size  = CGEN_BYTE_SIZE;
    gen->max.u = 1;
    gen->min.u = 0;

    return gen;
}

CGen_Info* cgen_char(const CGen_Char_Type type)
{
    CGen_Info* gen = (CGen_Info*)CGENI_REQUEST_MEMORY(sizeof(CGen_Info));
    gen->type      = CGEN_Char;
    gen->char_type = type;
    gen->size      = CGEN_BYTE_SIZE;


    return gen;
}

CGen_Info* cgen_str(const u64 size, const bool printable)
{
    CGen_Info* gen = (CGen_Info*)CGENI_REQUEST_MEMORY(sizeof(CGen_Info));
    gen->string_printable = printable;
    gen->type    = CGEN_String;
    gen->str_max = size;

    gen->size = CGEN_QWORD_SIZE;
    return gen;
}

CGen_Info* cgen_array(CGen_Info* gen, const u64 count)
{
    gen->arr_type   = gen->type;
    gen->type       = CGEN_Array;
    gen->arr_count  = count;

    return gen;
}

CGen_Info* cgen_buf(const u64 size)
{
    CGen_Info* gen = (CGen_Info*)CGENI_REQUEST_MEMORY(sizeof(CGen_Info));
    gen->type       = CGEN_Buffer;

    gen->buffer_max = size;
    gen->size = CGEN_QWORD_SIZE;
    return gen;
}



// peeks ahead through an unflattened struct's own field list (as returned by
// cgen_struct/cgen_array, before it gets embedded into a parent) to find its
// overall alignment requirement - the max size among all its fields,
// recursing into nested structs - without writing/advancing anything
static u8 cgeni_peek_strictest(const CGen_Info* inner)
{
    u8  strictest = 0;
    u64 consumed  = 0;
    while (consumed < inner->struct_fields_count)
    {
        const CGen_Info* field = &inner[consumed +1];

        if (field->type == CGEN_Struct || (field->type == CGEN_Array && field->arr_type == CGEN_Struct))
        {
            const u8 nested = cgeni_peek_strictest(field);
            if (nested > strictest)
                strictest = nested;
            consumed += 1 + field->struct_fields_count;
        }
        else
        {
            if (field->size > strictest)
                strictest = field->size;
            ++consumed;
        }
    }
    return strictest;
}

// returns this (sub)struct's own strictest-member size (its required alignment),
// so a parent struct/array can account for it in its own trailing padding
static u8 cgeni_build_inner_struct(CGen_Info* setup_buffer, CGen_Info* inner, u32* fields_added, u32* offset, u32* total_size, char** name_buffer, u8* strictest_member)
{
    CGen_Info* gen = &setup_buffer[(*fields_added)++];

    if (inner->type == CGEN_Array && inner->arr_type == CGEN_Struct)
    {
        gen->type      = CGEN_Array;
        gen->arr_type  = CGEN_Struct;
        gen->arr_count = inner->arr_count;
    }
    else
        gen->type = CGEN_Struct;

    gen->struct_fields_count = inner->struct_fields_count;

    if (inner->struct_name)
    {
        const u32 name_len = strlen(inner->struct_name);
        strncpy(*name_buffer, inner->struct_name, name_len +1); // +1 so strncpy also writes the null terminator
        gen->struct_name = *name_buffer;
        *name_buffer    += (name_len +1); // matches the strlen+1 reserved per name in cgen_struct's name_buffer_size
    }

    // pad to this (sub)struct's own overall alignment BEFORE placing any of its
    // fields - otherwise the first field only gets aligned to its own size,
    // which can be looser than a later field's, breaking the uniform stride
    // needed for repeated array-of-struct elements (and misaligning whatever
    // follows this struct too)
    {
        const u8 own_strictest = cgeni_peek_strictest(inner);
        while (*offset % own_strictest != 0)
            ++(*offset);
    }

    u8  local_strictest = 0;
    u32 consumed        = 0;
    while (consumed < gen->struct_fields_count)
    {
        CGen_Info* _field = &inner[consumed +1];

        if (_field->type == CGEN_Struct || (_field->type == CGEN_Array && _field->arr_type == CGEN_Struct))
        {
            const u8 nested_strictest = cgeni_build_inner_struct(setup_buffer, _field, fields_added, offset, total_size, name_buffer, strictest_member);
            if (nested_strictest > local_strictest)
                local_strictest = nested_strictest;
            consumed += 1 + _field->struct_fields_count;
        }
        else
        {
            CGen_Info* field = &setup_buffer[(*fields_added)++];
            memcpy(field, _field, sizeof(CGen_Info));

            while (*offset % field->size != 0)
                ++(*offset);
            field->offset = *offset;
            *offset += (field->type == CGEN_Array)
                       ? (field->size * field->arr_count)
                       : field->size;

            if (field->size > local_strictest)
                local_strictest = field->size;
            if (field->size > *strictest_member)
                *strictest_member = field->size;

            ++consumed;
        }
    }
    u32 next = 0;
    while ((gen +next)->type == CGEN_Struct || ((gen +next)->type == CGEN_Array && (gen +next)->arr_type == CGEN_Struct))
        ++next;
    gen->offset = (gen +next)->offset;

    // pad to our own alignment (strictest member) before computing size, so
    // array strides and whatever follows us land on a correctly aligned offset
    while (*offset % local_strictest != 0)
        ++(*offset);

    // use gen->offset (the first real field's post-alignment offset), not offset_before,
    // so any leading inter-field padding isn't folded into our own size - otherwise it
    // corrupts the per-element stride when this is an array-of-struct
    gen->size = *offset - gen->offset;

    if (gen->type == CGEN_Array)
        *offset = gen->offset + gen->size * gen->arr_count;

    if (local_strictest > *strictest_member)
        *strictest_member = local_strictest;

    *total_size += gen->size;

    return local_strictest;
}

// struct will be a buffer of CGen_Info* with a struct at the start
CGen_Info* cgen_struct(const char* name, const u64 field_count, ...)
{
    va_list ap;
    va_start(ap, field_count);


    CGen_Info* set_up[field_count];

    u64 name_buffer_size = name ? strlen(name) +1 : 0;

    for (u64 i = 0; i < field_count; ++i)
        set_up[i] = va_arg(ap, CGen_Info*);

    va_end(ap);


    u32 total_fields = 0;
    for (u32 i = 0; i < field_count; ++i)
    {
        ++total_fields;
        if (set_up[i]->type == CGEN_Struct || (set_up[i]->type == CGEN_Array && set_up[i]->arr_type == CGEN_Struct))
        {
            total_fields += set_up[i]->struct_fields_count;

            if (set_up[i]->struct_name)
                name_buffer_size += (strlen(set_up[i]->struct_name) +1);
        }
    }

    CGen_Info* gen = (CGen_Info*)CGENI_REQUEST_MEMORY(sizeof(CGen_Info) *(total_fields +1) + sizeof(char) *name_buffer_size);
    char* name_buffer = (char*)(gen + total_fields +1);

    gen->set_up_size = sizeof(CGen_Info) *(total_fields +1) + sizeof(char) *name_buffer_size;

    if (name)
    {
        const u32 name_len = strlen(name);
        strncpy(name_buffer, name, name_len +1); // +1 so strncpy also writes the null terminator

        gen->struct_name = name_buffer;
        name_buffer     += (name_len +1); // matches the strlen+1 reserved per name in name_buffer_size
    }

    gen->type                = CGEN_Struct;
    gen->struct_fields_count = total_fields;

    u32 fields_added = 1;
    u32 total_size   = 0;
    u32 offset       = 0;

    u8 strictest_member = 0;
    for (u32 i = 0; i < field_count; ++i)
    {
        if (set_up[i]->type == CGEN_Struct || (set_up[i]->type == CGEN_Array && set_up[i]->arr_type == CGEN_Struct))
        {
            cgeni_build_inner_struct(gen, set_up[i], &fields_added, &offset, &total_size, &name_buffer, &strictest_member);
            CGENI_FREE_MEMORY(set_up[i], set_up[i]->set_up_size);
        }
        else
        {
            CGen_Info* field = &gen[fields_added++];
            memcpy(field, set_up[i], sizeof(CGen_Info));

            while (offset % field->size != 0)
                ++offset;
            field->offset = offset;
            offset += (field->type == CGEN_Array)
                      ? (field->size * field->arr_count)
                      : field->size;

            if (field->size > strictest_member)
                strictest_member = field->size;

            CGENI_FREE_MEMORY(set_up[i], sizeof(CGen_Info));
        }
    }
    while (offset % strictest_member != 0)
        ++offset;

    gen->size = offset;


    return gen;
}

/***************************************************************
 CGenerator function Implementation
 **************************************************************/

#define CGENI_BUFFER_SIZE (1024*1024)
typedef struct CGen_Buffer
{
    u64 used;
    u8* buffer;
    struct CGen_Buffer* next_buffer;
} CGen_Buffer;


enum CGenerator_Flags
{
    CGENI_STRUCT_LIKE   = (1<<0),
    CGENI_COMPLETE_RAND = (1<<1)
};

typedef struct CGenerator
{
    CGen_Info* info;

    u16 flags;
    u16 row_size;

    u32 multi_count;

    CGen_Buffer* misc_buffer; // for str's & buffer
    u8* multi_buffer;

} CGenerator;
// [Generator][row]


CGenerator* cgen_create(CGen_Info* info)
{
    if (cgeni_global_ctx.state == C_Gen_Ctx_Uninitialised)
        cgeni_set_global_runner();

    const u32 row_size = info->size * (info->type == CGEN_Array ? info->arr_count : 1);

    CGenerator* gen = (CGenerator*)CGENI_REQUEST_MEMORY(sizeof(CGenerator) +row_size); // for the one value buffer after


    gen->row_size = row_size;
    gen->info     = info;

    if (info->type == CGEN_Struct || (info->type == CGEN_Array && info->arr_type == CGEN_Struct))
        gen->flags = CGENI_STRUCT_LIKE;

    return gen;
}


void cgen_mode(CGenerator* gen, const bool special_gen)
{
    if (special_gen)
        gen->flags &= ~(CGENI_COMPLETE_RAND);
    else
        gen->flags |= CGENI_COMPLETE_RAND;
}


#define CGEN_LOOP_COUNT 128
static void cgeni_gen_member_r(CGenerator* gen, const CGen_Info* setup, u32* index, u8* row, u32 shift);
void* cgen_next(CGenerator* gen)
{
    u8* buffer = (u8*)(gen +1);

    if (gen->flags & CGENI_STRUCT_LIKE)
    {
        // setup[0] is the head slot; real fields start at setup[1]
        u32 index    = 1;
        u32 consumed = 0;
        while (consumed < gen->info->struct_fields_count)
        {
            const u32 before = index;
            cgeni_gen_member_r(gen, gen->info, &index, buffer, 0);
            consumed += index -before;
        }
    }
    else
    {
        u32 index = 0;
        cgeni_gen_member_r(gen, gen->info, &index, buffer, 0);
    }

    return buffer;
}

static inline void cgeni_reset_multi(CGenerator* gen, const u32 amount)
{
    if (gen->multi_buffer && amount > gen->multi_count) // check if we can reuse the buffer, if not precede
    {
        CGENI_FREE_MEMORY(gen->multi_buffer, gen->row_size*gen->multi_count);
        gen->multi_buffer = (u8*)CGENI_REQUEST_MEMORY(gen->row_size *amount);
        gen->multi_count  = amount;
    }
    else if (gen->multi_buffer == NULL) // for first time pass
    {
        gen->multi_buffer = (u8*)CGENI_REQUEST_MEMORY(gen->row_size *amount);
        gen->multi_count  = amount;
    }

    if (gen->misc_buffer) // zeroing out any misc_buffer's we have
    {
        CGen_Buffer* b = gen->misc_buffer;
        do
        {
            b->used = 0;
            b = b->next_buffer;
        }
        while (b);
    }
}

void* cgen_get(CGenerator* gen, const uint32_t amount, const uint8_t flags)
{
    cgeni_reset_multi(gen, amount);

    for (u64 i = 0; i < amount; ++i)
    {
        u8* buffer = gen->multi_buffer + i *gen->row_size;
        if (gen->flags & CGENI_STRUCT_LIKE)
        {
            // setup[0] is the head slot; real fields start at setup[1]
            u32 index    = 1;
            u32 consumed = 0;
            while (consumed < gen->info->struct_fields_count)
            {
                const u32 before = index;
                cgeni_gen_member_r(gen, gen->info, &index, buffer, 0);
                consumed += index -before;
            }
        }
        else
        {
            u32 index = 0;
            cgeni_gen_member_r(gen, gen->info, &index, buffer, 0);
        }

        /* checks the currently generated member against all the previous
         * if found to be the same then will regen */
        if (flags & CGEN_UNIQUE)
        {
            for (u64 k = 0; k < i; k++)
            {
                const u8* check = gen->multi_buffer + (gen->row_size *k);

                if (memcmp(check, buffer, gen->row_size) == 0)
                {
                    i--;
                    break;
                }
            }
        }
    }

    return gen->multi_buffer;
}

void cgen_destroy(CGenerator* gen)
{
    if (gen->multi_buffer)
        CGENI_FREE_MEMORY(gen->multi_buffer, gen->row_size *gen->multi_count);
    if (gen->misc_buffer)
    {
        CGen_Buffer* b = gen->misc_buffer;
        do
        {
            CGen_Buffer* next = b->next_buffer; // read before freeing b
            CGENI_FREE_MEMORY(b, sizeof(CGen_Buffer) + CGENI_BUFFER_SIZE);
            b = next;
        }
        while (b);
    }

    cgen_destroy_info(gen->info);
    CGENI_FREE_MEMORY(gen, sizeof(CGenerator) +gen->row_size);
}

/***************************************************************
 Generation Implementation
 **************************************************************/

static inline f64 cgeni_range_growth(const f64 percent)
{
    const f64 r = pow(1.3, percent -80);

    return (r > 100) ? 100 : r;
}
static inline u64 cgeni_start_small(const f64 percent)
{
    return (percent /1.1) +3;
}

static inline u64 cgeni_start_small2(const f64 percent)
{
    return (percent /0.2);
}

static inline u64 cgeni_boundary_u(const u64 min, const u64 max)
{
    const u64 range = max -min;

    if (range < 50)
        return range;
    else if (range < 100)
        return 10;
    else
        return 20;
}

static inline u64 cgeni_boundary_i(const i64 min, const i64 max)
{
    const u64 range = cgeni_distance_between_int(min, max);

    if (range < 50)
        return range;
    else if (range < 100)
        return 10;
    else
        return 20;
}

static inline f64 cgeni_boundary_f(const f64 min, const f64 max)
{
    const f64 range = cgeni_distance_between_flt(min, max);

    if (range < 50)
        return range;
    else if (range < 100)
        return 10;
    else
        return 20;
}

static inline void cgeni_uint_gen(void* memory, CGen_Info* info, const b8 scale_gen)
{
    const u32 amount = info->type == CGEN_Array
                       ? info->arr_count
                       : 1;

    const f64 count_percent = (f64)((info->gen_count++ & (CGEN_LOOP_COUNT - 1)) + 1) / CGEN_LOOP_COUNT * 100.0;

    u64 range;
    if (scale_gen)
    {
        if (count_percent > 80.0f)
            range = cgeni_range_percent_uint(info->min.u, info->max.u, cgeni_range_growth(count_percent)/100);
        else if (count_percent >50.0f)
            range = cgeni_start_small2(count_percent);
        else
            range = cgeni_start_small(count_percent);
        if (range < 1)
            range = 1;

        // clamp range
        const u64 max_range = info->max.u -info->min.u;
        if (range > max_range)
            range = max_range;
    }
    else
        range = info->max.u -info->min.u;

    for (u32 i = 0; i < amount; ++i)
    {
        u64 val = cgeni_rng_gen_range_u64(&cgeni_global_ctx.rng, info->min.u, info->min.u + range);
        if (scale_gen && count_percent > 20.f && count_percent < 30.f)
        {
            if (info->gen_count <= 38)
            {
                /* switch amount based on CGEN_LOOP_COUNT == 128, if this ever changes
                 * this will be off */
                switch (info->gen_count)
                {
                case 26:
                    val = info->max.u;
                    break;
                case 27:
                    val = info->max.u -1;
                    break;
                case 28:
                    if (range > 3 && info->min.u < info->max.u -3)
                        val = info->max.u -3;
                    break;
                case 29:
                    if (range > 5 && info->min.u < info->max.u -5)
                        val = info->max.u -5;
                    break;

                default:
                {
                    const u64 power_2 = cgen_random_u(0, 63, &cgeni_global_ctx.rng);
                    if (info->min.u < (1lu<<power_2) && info->max.u > (1lu<<power_2))
                        val = (1lu<<power_2);
                }
                }

            }
            else // boundary hits
            {
                range = cgeni_boundary_u(info->min.u, info->max.u);

                if (info->gen_count & 1) // odd
                    val = cgen_random_u(info->min.u, info->min.u +range, &cgeni_global_ctx.rng);
                else // even
                    val = cgen_random_u(info->max.u -range, info->max.u, &cgeni_global_ctx.rng);
            }
        }

        switch (info->size)
        {
        case CGEN_BYTE_SIZE:
        {
            u8* ptr = (u8*)memory +i;

            *(u8*)ptr = (u8)val;

        }
        break;

        case CGEN_WORD_SIZE:
        {
            u16* ptr = (u16*)memory +i;

            *(u16*)ptr = (u16)val;
        }
        break;

        case CGEN_DWORD_SIZE:
        {
            u32* ptr = (u32*)memory +i;

            *(u32*)ptr = (u32)val;
        }
        break;

        case CGEN_QWORD_SIZE:
        {
            u64* ptr = (u64*)memory +i;

            *(u64*)ptr = val;
        }
        break;

        default:
            assert(0);
        }
    }
}

static inline void cgeni_int_gen(void* memory, CGen_Info* info, const b8 scale_gen)
{
    const u32 amount = info->type == CGEN_Array
                       ? info->arr_count
                       : 1;

    const f64 count_percent = (f64)((info->gen_count++ & (CGEN_LOOP_COUNT - 1)) + 1) / CGEN_LOOP_COUNT * 100.0;

    u64 range;
    i64 min;
    if (scale_gen)
    {
        if (count_percent > 80.0f)
            range = cgeni_range_percent_int(info->min.i, info->max.i, cgeni_range_growth(count_percent)/100);
        else if (count_percent > 50.0f)
            range = cgeni_start_small2(count_percent);
        else
            range = cgeni_start_small(count_percent);
        if (range < 1)
            range = 1;

        // clamp max_range
        const u64 max_range = cgeni_distance_between_int(info->min.i, info->max.i);
        if (range > max_range)
            range = max_range;

        const i64 half = (i64)(range >> 1);
        min = (info->min.i <= -half && info->max.i >= half)
              ? -half
              : info->min.i;
    }
    else
    {
        range = cgeni_distance_between_int(info->min.i, info->max.i);
        min   = info->min.i;
    }

    for (u32 i = 0; i < amount; ++i)
    {
        i64 val = cgeni_rng_gen_range_i64(&cgeni_global_ctx.rng, min, cgeni_add_i64_u64(min, range));
        if (scale_gen && count_percent > 20.f && count_percent < 30.f)
        {
            if (info->gen_count <= 38)
            {
                /* switch amount based on CGEN_LOOP_COUNT == 128, if this ever changes
                 * this will be off */
                switch (info->gen_count)
                {
                case 26:
                    val = info->max.i;
                    break;
                case 27:
                    val = info->min.i;
                    break;
                case 28:
                    val = info->max.i -1;
                    break;
                case 29:
                    val = info->min.i +1;
                    break;
                case 30:
                    if (range > 3 && info->min.i < info->max.i -3)
                        val = info->max.i -3;
                    break;
                case 31:
                    if (range > 3 && info->min.i +3 < info->max.i)
                        val = info->min.i +3;
                    break;

                default:
                {
                    const u64 power_2 = cgen_random_u(0, 31, &cgeni_global_ctx.rng);
                    const i64 candidate = (i64)(1lu<<power_2);
                    if (info->min.i < candidate && info->max.i > candidate)
                        val = candidate;
                }
                }
            }
            else // boundary hits
            {
                range = cgeni_boundary_i(info->min.i, info->max.i);

                if (info->gen_count & 1) // odd
                    val = cgen_random_i(info->min.i, cgeni_add_i64_u64(info->min.i, range), &cgeni_global_ctx.rng);
                else // even
                    val = cgen_random_i(cgeni_sub_i64_u64(info->max.i, range), info->max.i, &cgeni_global_ctx.rng);
            }
        }

        switch (info->size)
        {
        case CGEN_BYTE_SIZE:
        {
            i8* ptr = (i8*)memory + i;

            *(i8*)ptr = (i8)val;

        }
        break;

        case CGEN_WORD_SIZE:
        {
            i16* ptr = (i16*)memory +i;

            *(i16*)ptr = (i16)val;
        }
        break;

        case CGEN_DWORD_SIZE:
        {
            i32* ptr = (i32*)memory +i;

            *(i32*)ptr = (i32)val;
        }
        break;

        case CGEN_QWORD_SIZE:
        {
            i64* ptr = (i64*)memory +i;

            *(i64*)ptr = val;
        }
        break;

        default:
            assert(0);
        }
    }
}
static inline void cgeni_flt_gen(void* memory, CGen_Info* info, const b8 scale_gen)
{
    const u32 amount = info->type == CGEN_Array
                       ? info->arr_count
                       : 1;

    const f64 count_percent = (f64)((info->gen_count++ & (CGEN_LOOP_COUNT - 1)) + 1) / CGEN_LOOP_COUNT * 100.0;

    f64 range;
    f64 min;
    if (scale_gen)
    {
        if (count_percent > 80.0f)
            range = cgeni_range_percent_flt(info->min.f, info->max.f, cgeni_range_growth(count_percent)/100);
        else if (count_percent > 50.0f)
            range = cgeni_start_small2(count_percent);
        else
            range = cgeni_start_small(count_percent);
        if (range < 1)
            range = 1;

        // clamp range
        const f64 max_range = cgeni_distance_between_flt(info->min.f, info->max.f);
        if (range > max_range)
            range = max_range;

        min = (info->min.f <= -(range/2) && info->max.f >= (range/2))
              ? -(range/2)
              : info->min.f;
    }
    else
    {
        range = cgeni_distance_between_flt(info->min.f, info->max.f);
        min   = info->min.f;
    }

    for (u32 i = 0; i < amount; ++i)
    {
        f64 val = cgeni_rng_gen_range_f64(&cgeni_global_ctx.rng, min, min + range);
        if (scale_gen && count_percent > 20.f && count_percent < 30.f)
        {
            if (info->gen_count <= 38)
            {
                /* switch amount based on CGEN_LOOP_COUNT == 128, if this ever changes
                 * this will be off */
                switch (info->gen_count)
                {
                case 26:
                    val = info->max.f;
                    break;
                case 27:
                    val = info->min.f;
                    break;
                case 28:
                    val = nextafter(info->max.f, -INFINITY);
                    break;
                case 29:
                    val = nextafter(info->min.f, INFINITY);
                    break;
                case 30:
                    val = nextafter(info->max.f, -INFINITY);
                    val = nextafter(val, -INFINITY);
                    break;
                case 31:
                    val = nextafter(info->min.f, INFINITY);
                    val = nextafter(val, INFINITY);
                    break;
                case 32:
                    if (range > 1)
                        val = info->max.f -1;
                    break;
                case 33:
                    if (range > 1)
                        val = info->min.f +1;
                    break;

                default:
                {
                    const u64 power_2   = cgen_random_u(0, 63, &cgeni_global_ctx.rng);
                    const f64 candidate = (f64)(1lu<<power_2);
                    if (info->min.f < candidate && info->max.f > candidate)
                        val = candidate;
                }
                }
            }
            else // boundary hits
            {
                range = cgeni_boundary_f(info->min.f, info->max.f);

                if (info->gen_count & 1) // odd
                    val = cgen_random_f(info->min.f, info->min.f +range, &cgeni_global_ctx.rng);
                else // even
                    val = cgen_random_f(info->max.f -range, info->max.f, &cgeni_global_ctx.rng);
            }
        }
        switch (info->size)
        {

        case CGEN_DWORD_SIZE:
        {
            f32* ptr = (f32*)memory +i;

            *(f32*)ptr = (f32)val;
        }
        break;

        case CGEN_QWORD_SIZE:
        {
            f64* ptr = (f64*)memory +i;

            *(f64*)ptr = val;
        }
        break;

        default:
            assert(0);
        }
    }
}

static inline void cgeni_bool_gen(void* memory, const CGen_Info* info)
{
    const u32 amount = info->type == CGEN_Array
                       ? info->arr_count
                       : 1;

    for (u32 i = 0; i < amount; ++i)
        *((b8*)memory + i) = cgeni_rng_gen_bool(&cgeni_global_ctx.rng);
}

static inline void cgeni_char_gen(void* memory, const CGen_Info* info)
{
    const u32 amount = info->type == CGEN_Array
                       ? info->arr_count
                       : 1;

    for (u32 i = 0; i < amount; ++i)
        *((char*)memory + i) = cgeni_rng_gen_random_char(&cgeni_global_ctx.rng, info->char_type);

    // if array ending with null
    if (info->type == CGEN_Array && info->char_type == CGEN_Char_Printable_With_Null)
        *((char*)memory +(amount -1)) = '\0';
}

static inline void* cgeni_get_next_ptr_advance(CGen_Buffer** buffer_ptr, const u64 size)
{
    if (*buffer_ptr == NULL)
    {
        CGen_Buffer* b = (CGen_Buffer*)CGENI_REQUEST_MEMORY(sizeof(CGen_Buffer) +CGENI_BUFFER_SIZE);
        b->buffer = (u8*)(b +1);
        *buffer_ptr = b;
    }

    CGen_Buffer* buffer = *buffer_ptr;
    while (buffer->used +size > CGENI_BUFFER_SIZE)
    {
        if (buffer->next_buffer == NULL)
        {
            CGen_Buffer* b = (CGen_Buffer*)CGENI_REQUEST_MEMORY(sizeof(CGen_Buffer) +CGENI_BUFFER_SIZE);
            b->buffer = (u8*)(b +1);

            buffer->next_buffer = b;
        }

        buffer = buffer->next_buffer;
    }

    void* ret = buffer->buffer + buffer->used;
    buffer->used += size;
    return ret;
}

static inline void cgeni_string_gen(CGenerator* gen, void* memory, const CGen_Info* info)
{
    const u32 amount = info->type == CGEN_Array
                       ? info->arr_count
                       : 1;

    for (u32 i = 0; i < amount; ++i)
    {

        char* ptr = (char*)cgeni_get_next_ptr_advance(&gen->misc_buffer, info->str_max);

        char** str = (char**)memory +i;
        cgeni_rng_fill_string(&cgeni_global_ctx.rng, ptr, info->str_max, info->string_printable);
        *str = ptr;
    }
}

static inline void cgeni_buffer_gen(CGenerator* gen, void* memory, const CGen_Info* info)
{
    const u32 amount = info->type == CGEN_Array
                       ? info->arr_count
                       : 1;

    for (u32 i = 0; i < amount; ++i)
    {
        void* data = cgeni_get_next_ptr_advance(&gen->misc_buffer, info->buffer_max);
        void** ptr = (void**)memory +i;

        cgeni_rng_gen_fill_bytes(&cgeni_global_ctx.rng, data, info->buffer_max);
        *ptr = data;
    }
}



// generates a member, if struct_like then recurse down to each member
static void cgeni_gen_member_r(CGenerator* gen, const CGen_Info* setup, u32* index, u8* row, u32 shift)
{
    CGen_Info* info = (CGen_Info*)&setup[*index];
    ++(*index);

    if (info->type == CGEN_Struct)
    {
        u32 consumed = 0;
        while (consumed < info->struct_fields_count)
        {
            const u32 before = *index;
            cgeni_gen_member_r(gen, setup, index, row, shift);
            consumed += *index -before;
        }
        return;
    }

    if (info->type == CGEN_Array && info->arr_type == CGEN_Struct)
    {
        const u32 elem_fields = info->struct_fields_count;
        const u32 start       = *index;

        for (u32 arr_i = 0; arr_i < info->arr_count; ++arr_i)
        {
            u32 struct_idx = start;
            u32 consumed   = 0;
            while (consumed < elem_fields)
            {
                const u32 before = struct_idx;
                cgeni_gen_member_r(gen, setup, &struct_idx, row, shift + (arr_i *info->size));
                consumed += struct_idx -before;
            }
        }
        *index = start +elem_fields;   // consume the array_struct
        return;
    }

    const CGenerator_type type = info->type == CGEN_Array ? info->arr_type : info->type;
    u8* memory = row +info->offset +shift;

    switch (type)
    {
    case CGEN_Uint:
        cgeni_uint_gen(memory, info, !(gen->flags & CGENI_COMPLETE_RAND));
        break;
    case CGEN_Int:
        cgeni_int_gen(memory, info, !(gen->flags & CGENI_COMPLETE_RAND));
        break;
    case CGEN_Flt:
        cgeni_flt_gen(memory, info, !(gen->flags & CGENI_COMPLETE_RAND));
        break;

    case CGEN_Bool:
        cgeni_bool_gen(memory, info);
        break;

    case CGEN_Char:
        cgeni_char_gen(memory, info);
        break;
    case CGEN_String:
        cgeni_string_gen(gen, memory, info);
        break;

    case CGEN_Buffer:
        cgeni_buffer_gen(gen, memory, info);
        break;

    default:
        assert(0);
    }
}



/***************************************************************
 Printing Implementation
 **************************************************************/

static const char* const cgen_type_name[] =
{
    "uint", "int", "flt", "bool", "char", "string", "buffer", "array", "struct"
};

static const char* const cgen_char_type_name[] =
{
    "printable", "printable_with_null", "all_without_null", "all"
};

// prints "[offset:N size:M] " / "[offset:N] " / "[size:M] " / nothing, per cgeni_global_ctx.printing_flags
static void cgeni_print_offset_size(u32 offset, u32 size)
{
    const u8 flags       = cgeni_global_ctx.printing_flags;
    const b8 show_offset = flags & CGEN_PRINT_OFFSET;
    const b8 show_size   = flags & CGEN_PRINT_SIZE;

    if (!show_offset && !show_size)
        return;

    printf("[");
    if (show_offset)
        printf("offset:%u", offset);
    if (show_offset && show_size)
        printf(" ");
    if (show_size)
        printf("size:%u", size);
    printf("] ");
}

static void cgeni_gen_setup_print_r(const CGen_Info* arr, u32* index, u32 depth)
{
    const CGen_Info* gen = &arr[*index];
    ++(*index);

    for (u32 i = 0; i < depth; ++i)
        printf("    ");

    // depth 0's own `offset` field aliases `set_up_size` (the flat buffer's byte size), not a real offset
    const u32 disp_offset = (depth == 0) ? 0 : gen->offset;

    switch (gen->type)
    {
    case CGEN_Uint:
        printf("%s ", cgen_type_name[gen->type]);
        cgeni_print_offset_size(disp_offset, gen->size);
        printf("range [%lu, %lu]\n", gen->min.u, gen->max.u);
        break;

    case CGEN_Int:
        printf("%s ", cgen_type_name[gen->type]);
        cgeni_print_offset_size(disp_offset, gen->size);
        printf("range [%ld, %ld]\n", gen->min.i, gen->max.i);
        break;

    case CGEN_Flt:
        printf("%s ", cgen_type_name[gen->type]);
        cgeni_print_offset_size(disp_offset, gen->size);
        printf("range [%e, %e]\n", gen->min.f, gen->max.f);
        break;

    case CGEN_Bool:
        printf("%s ", cgen_type_name[gen->type]);
        cgeni_print_offset_size(disp_offset, gen->size);
        printf("\n");
        break;

    case CGEN_Char:
        printf("%s ", cgen_type_name[gen->type]);
        cgeni_print_offset_size(disp_offset, gen->size);
        printf("char_type:%s\n", cgen_char_type_name[gen->char_type]);
        break;

    case CGEN_String:
        printf("%s ", cgen_type_name[gen->type]);
        cgeni_print_offset_size(disp_offset, gen->size);
        printf("max_len:%lu printable:%s\n", gen->str_max,
               gen->string_printable ? "true" : "false");
        break;

    case CGEN_Array:
    {
        char buf[64];
        switch (gen->arr_type)
        {
        case CGEN_Uint:
            snprintf(buf, sizeof(buf), "range [%lu, %lu] ", gen->min.u, gen->max.u);
            break;

        case CGEN_Int:
            snprintf(buf, sizeof(buf), "range [%ld, %ld] ", gen->min.i, gen->max.i);
            break;

        case CGEN_Flt:
            snprintf(buf, sizeof(buf), "range [%e, %e] ", gen->min.f, gen->max.f);
            break;

        case CGEN_Char:
            snprintf(buf, sizeof(buf), "char_type:%s ", cgen_char_type_name[gen->char_type]);
            break;

        case CGEN_String:
            snprintf(buf, sizeof(buf), "max_len:%lu printable:%s ", gen->str_max,
                     gen->string_printable ? "true" : "false");
            break;

        case CGEN_Buffer:
            snprintf(buf, sizeof(buf), "max:%lu ", gen->buffer_max);
            break;

        default:
            buf[0] = '\0';
            break;

        }
        printf("%s ", cgen_type_name[gen->type]);
        cgeni_print_offset_size(disp_offset, gen->size *gen->arr_count);
        printf("elem_type:%s %scount:%u\n",
               cgen_type_name[gen->arr_type], buf[0] == '\0' ? "" : buf, gen->arr_count);

        if (gen->arr_type == CGEN_Struct)
        {
            for (u32 i = 0; i < depth; ++i)
                printf("    ");
            goto print_struct_arr_label;
        }
        break;
    }

    case CGEN_Buffer:
        printf("%s ", cgen_type_name[gen->type]);
        cgeni_print_offset_size(disp_offset, gen->size);
        printf("max:%lu\n", gen->buffer_max);
        break;

    case CGEN_Struct:
    {
print_struct_arr_label:
        printf("%s %s ", cgen_type_name[gen->type], gen->struct_name ? gen->struct_name : "(anon)");
        cgeni_print_offset_size(disp_offset, gen->size);
        printf("fields:%lu\n", gen->struct_fields_count);

        u32 consumed = 0;
        while (consumed < gen->struct_fields_count)
        {
            const u32 index_before = *index;
            cgeni_gen_setup_print_r(arr, index, depth +1);
            consumed += *index - index_before;
        }
    }
    break;

    default:
        printf("[CGEN_ERROR] unknown CGenerator_type: %d\n", gen->type);
    }
}

void cgen_setup_print(CGen_Info* gen)
{
    if (!gen)
    {
        printf(CGEN_YELLOW "[CGEN_WARNING] CGen_Info: NULL\n" CGEN_RESET);
        return;
    }

    u32 index = 0;
    cgeni_gen_setup_print_r(gen, &index, 0);
}



#define CGEN_BLUE  "\033[34m"
static void cgeni_gen_print_padding(const u8* row, u32 from, u32 to, u32 depth)
{
    if (to <= from)
        return;

    for (u32 i = 0; i < depth; ++i)
        printf("    ");

    if (cgeni_global_ctx.printing_flags & CGEN_PRINT_OFFSET)
        printf(CGEN_BLUE "padding [offset:%u size:%u] bytes:" CGEN_RESET, from, to -from);
    else
        printf(CGEN_BLUE "padding bytes:" CGEN_RESET);

    for (u32 i = from; i < to; ++i)
        printf(" %02x", row[i]);
    printf("\n");
}

static void cgeni_gen_print_scalar(const CGen_Info* info, const u8* ptr)
{
    switch (info->type)
    {
    case CGEN_Uint:
        switch (info->size)
        {
        case CGEN_BYTE_SIZE:
            printf("%u", *(const u8*)ptr);
            break;
        case CGEN_WORD_SIZE:
            printf("%u", *(const u16*)ptr);
            break;
        case CGEN_DWORD_SIZE:
            printf("%u", *(const u32*)ptr);
            break;
        case CGEN_QWORD_SIZE:
            printf("%lu", *(const u64*)ptr);
            break;
        }
        break;

    case CGEN_Int:
        switch (info->size)
        {
        case CGEN_BYTE_SIZE:
            printf("%d", *(const i8*)ptr);
            break;
        case CGEN_WORD_SIZE:
            printf("%d", *(const i16*)ptr);
            break;
        case CGEN_DWORD_SIZE:
            printf("%d", *(const i32*)ptr);
            break;
        case CGEN_QWORD_SIZE:
            printf("%ld", *(const i64*)ptr);
            break;
        }
        break;

    case CGEN_Flt:
        switch (info->size)
        {
        case CGEN_DWORD_SIZE:
            printf("%#g", (f64)(*(const f32*)ptr));
            break;
        case CGEN_QWORD_SIZE:
            printf("%#g", *(const f64*)ptr);
            break;
        }
        break;

    case CGEN_Bool:
        printf("%s", *(const b8*)ptr ? "true" : "false");
        break;

    case CGEN_Char:
    {
        const char c = *(const char*)ptr;
        if (c >= 32 && c < 127)
            printf("'%c'", c);
        else if (c == '\0')
            printf("'\\0'");
        else
            printf("'\\x%02x'", (u8)c);
    }
    break;

    case CGEN_String:
    {
        char* const* str = (char* const*)ptr;
        printf("\"%s\"", *str ? *str : "(null)");
    }
    break;

    case CGEN_Buffer:
        printf("<buffer %p>", *(void* const*)ptr);
        break;

    default:
        printf("?");
    }
}

// prints one CGen_Info entry's actual generated value(s), recursing into structs/arrays-of-structs.
// `shift` re-bases absolute offsets for the k-th repetition of an array-of-struct element.
static void cgeni_gen_value_print_r(CGen_Info* arr, u32* index, const u8* row, u32* cursor, u32 depth, u32 shift)
{
    const CGen_Info* info = &arr[*index];
    ++(*index);

    // depth 0's own `offset` field aliases `set_up_size` (the flat buffer's byte size), not a real offset
    const u32 abs_offset = (depth == 0) ? 0 : info->offset +shift;

    if (info->type != CGEN_Struct && cgeni_global_ctx.printing_flags & CGEN_PRINT_PADDING)
        cgeni_gen_print_padding(row, *cursor, abs_offset, depth);

    for (u32 i = 0; i < depth; ++i)
        printf("    ");

    switch (info->type)
    {
    case CGEN_Uint:
    case CGEN_Int:
    case CGEN_Flt:
    case CGEN_Bool:
    case CGEN_Char:
    case CGEN_String:
    case CGEN_Buffer:
        printf("%s ", cgen_type_name[info->type]);
        cgeni_print_offset_size(abs_offset, info->size);
        printf("= ");
        cgeni_gen_print_scalar(info, row +abs_offset);
        printf("\n");
        *cursor = abs_offset +info->size;
        break;

    case CGEN_Array:
        if (info->arr_type == CGEN_Struct)
        {
            printf("array ");
            cgeni_print_offset_size(abs_offset, info->size *info->arr_count);
            printf("elem_type:struct count:%u\n", info->arr_count);

            const u32 elem_fields = info->struct_fields_count;
            const u32 sub_start   = *index;

            for (u32 e = 0; e < info->arr_count; ++e)
            {
                for (u32 i = 0; i < depth +1; ++i)
                    printf("    ");
                printf("[%u]\n", e);

                u32 local_index  = sub_start;
                u32 local_cursor = abs_offset +e *info->size;
                u32 consumed     = 0;
                while (consumed < elem_fields)
                {
                    const u32 before = local_index;
                    cgeni_gen_value_print_r(arr, &local_index, row, &local_cursor, depth +2, shift +e *info->size);
                    consumed += local_index -before;
                }
                if (cgeni_global_ctx.printing_flags & CGEN_PRINT_PADDING)
                    cgeni_gen_print_padding(row, local_cursor, abs_offset +(e +1) *info->size, depth +2);
            }
            *index = sub_start +elem_fields;   // consumed once, regardless of arr_count
        }
        else
        {
            printf("array ");
            cgeni_print_offset_size(abs_offset, info->size *info->arr_count);
            printf("elem_type:%s count:%u\n", cgen_type_name[info->arr_type], info->arr_count);

            CGen_Info elem = *info;
            elem.type = info->arr_type;

            for (u32 e = 0; e < info->arr_count; ++e)
            {
                for (u32 i = 0; i < depth +1; ++i)
                    printf("    ");
                printf("[%u] = ", e);
                cgeni_gen_print_scalar(&elem, row +abs_offset +e *info->size);
                printf("\n");
            }
        }
        *cursor = abs_offset +info->size *info->arr_count;
        break;

    case CGEN_Struct:
    {
        printf("struct %s ", info->struct_name ? info->struct_name : "(anon)");
        cgeni_print_offset_size(abs_offset, info->size);
        printf("\n");

        u32 consumed     = 0;
        u32 local_cursor = abs_offset;
        while (consumed < info->struct_fields_count)
        {
            const u32 before = *index;
            cgeni_gen_value_print_r(arr, index, row, &local_cursor, depth +1, shift);
            consumed += *index -before;
        }
        if (cgeni_global_ctx.printing_flags & CGEN_PRINT_PADDING)
            cgeni_gen_print_padding(row, local_cursor, abs_offset +info->size, depth +1);
        *cursor = abs_offset +info->size;
        break;
    }

    default:
        printf("[CGEN_ERROR] unknown CGenerator_type: %d\n", info->type);
    }
}

void cgen_pretty_print(CGenerator* gen, void* value)
{
    if (!gen || !value)
    {
        CGEN_WARNING("cgen_pretty_print: NULL\n");
        return;
    }

    u32 index  = 0;
    u32 cursor = 0;

    cgeni_gen_value_print_r(gen->info, &index, (const u8*)value, &cursor, 0, 0);

    if (cgeni_global_ctx.printing_flags & CGEN_PRINT_PADDING)
        cgeni_gen_print_padding((const u8*)value, cursor, gen->row_size, 1);
}

void cgen_pretty_print_multi(CGenerator* gen, void* value, const u64 count)
{
    if (!gen || !value)
    {
        CGEN_WARNING("cgen_pretty_print_multi: NULL\n");
        return;
    }

    for (u64 i = 0; i < count; ++i)
    {
        printf("[%lu]\n", i);

        const u8* row = (const u8*)value + i *gen->row_size;
        u32 index  = 0;
        u32 cursor = 0;

        cgeni_gen_value_print_r(gen->info, &index, row, &cursor, 0, 0);

        if (cgeni_global_ctx.printing_flags & CGEN_PRINT_PADDING)
            cgeni_gen_print_padding(row, cursor, gen->row_size, 1);
    }
}


// appends formatted text to buffer[len..capacity), returns the new len.
// once len >= capacity the buffer is full: skip writing and stop growing len,
// so len stays a reliable "did it fit" signal and (capacity -len) never underflows.
static u32 cgeni_str_append(u32 len, char* buffer, u32 capacity, const char* fmt, ...)
{
    if (len >= capacity)
        return len;

    va_list ap;
    va_start(ap, fmt);
    const int n = vsnprintf(buffer +len, capacity -len, fmt, ap);
    va_end(ap);

    return (n > 0) ? len +(u32)n : len;
}

static void cgeni_gen_get_scalar(const CGen_Info* info, const u8* ptr, u32* len, char* buffer, u32 capacity)
{
    switch (info->type)
    {
    case CGEN_Uint:
        switch (info->size)
        {
        case CGEN_BYTE_SIZE:
            *len = cgeni_str_append(*len, buffer, capacity, "%u", *(const u8*)ptr);
            break;
        case CGEN_WORD_SIZE:
            *len = cgeni_str_append(*len, buffer, capacity, "%u", *(const u16*)ptr);
            break;
        case CGEN_DWORD_SIZE:
            *len = cgeni_str_append(*len, buffer, capacity, "%u", *(const u32*)ptr);
            break;
        case CGEN_QWORD_SIZE:
            *len = cgeni_str_append(*len, buffer, capacity, "%lu", *(const u64*)ptr);
            break;
        }
        break;

    case CGEN_Int:
        switch (info->size)
        {
        case CGEN_BYTE_SIZE:
            *len = cgeni_str_append(*len, buffer, capacity, "%d", *(const i8*)ptr);
            break;
        case CGEN_WORD_SIZE:
            *len = cgeni_str_append(*len, buffer, capacity, "%d", *(const i16*)ptr);
            break;
        case CGEN_DWORD_SIZE:
            *len = cgeni_str_append(*len, buffer, capacity, "%d", *(const i32*)ptr);
            break;
        case CGEN_QWORD_SIZE:
            *len = cgeni_str_append(*len, buffer, capacity, "%ld", *(const i64*)ptr);
            break;
        }
        break;

    case CGEN_Flt:
        switch (info->size)
        {
        case CGEN_DWORD_SIZE:
            *len = cgeni_str_append(*len, buffer, capacity, "%#g", (f64)(*(const f32*)ptr));
            break;
        case CGEN_QWORD_SIZE:
            *len = cgeni_str_append(*len, buffer, capacity, "%#g", *(const f64*)ptr);
            break;
        }
        break;

    case CGEN_Bool:
        *len = cgeni_str_append(*len, buffer, capacity, "%s", *(const b8*)ptr ? "true" : "false");
        break;

    case CGEN_Char:
    {
        const char c = *(const char*)ptr;
        if (c >= 32 && c < 127)
            *len = cgeni_str_append(*len, buffer, capacity, "'%c'", c);
        else if (c == '\0')
            *len = cgeni_str_append(*len, buffer, capacity, "'\\0'");
        else
            *len = cgeni_str_append(*len, buffer, capacity, "'\\x%02x'", (u8)c);
    }
    break;

    case CGEN_String:
    {
        char* const* str = (char* const*)ptr;
        *len = cgeni_str_append(*len, buffer, capacity, "\"%s\"", *str ? *str : "(null)");
    }
    break;

    case CGEN_Buffer:
        *len = cgeni_str_append(*len, buffer, capacity, "<buffer %p>", *(void* const*)ptr);
        break;

    default:
        *len = cgeni_str_append(*len, buffer, capacity, "?");
    }
}

// cgen_simple_print is a compact one-line rendering: padding bytes are never shown here,
// regardless of CGEN_PRINT_PADDING (that flag only affects cgen_pretty_print's tree view).
static void cgeni_gen_get_value_r(const CGen_Info* arr, u32* index, const u8* row, u32* cursor, u32 depth, u32 shift, u32* len, char* buffer, u32 capacity)
{
    const CGen_Info* info = &arr[*index];
    ++(*index);

    // depth 0's own `offset` field aliases `set_up_size` (the flat buffer's byte size), not a real offset
    const u32 abs_offset = (depth == 0) ? 0 : info->offset +shift;

    switch (info->type)
    {
    case CGEN_Uint:
    case CGEN_Int:
    case CGEN_Flt:
    case CGEN_Bool:
    case CGEN_Char:
    case CGEN_String:
    case CGEN_Buffer:
        cgeni_gen_get_scalar(info, row +abs_offset, len, buffer, capacity);
        *cursor = abs_offset +info->size;
        break;

    case CGEN_Array:
        if (info->arr_type == CGEN_Struct)
        {
            const u32 elem_fields = info->struct_fields_count;
            const u32 sub_start   = *index;

            *len = cgeni_str_append(*len, buffer, capacity, "[");
            for (u32 e = 0; e < info->arr_count; ++e)
            {
                *len = cgeni_str_append(*len, buffer, capacity, "{");

                u32 local_index  = sub_start;
                u32 local_cursor = abs_offset +e *info->size;
                u32 consumed     = 0;
                while (consumed < elem_fields)
                {
                    const u32 before = local_index;
                    cgeni_gen_get_value_r(arr, &local_index, row, &local_cursor, depth +2, shift +e *info->size, len, buffer, capacity);
                    consumed += local_index -before;

                    *len = cgeni_str_append(*len, buffer, capacity, "%s", consumed < info->struct_fields_count ? "," : "");
                }
                *len = cgeni_str_append(*len, buffer, capacity, "}%s", e +1 == info->arr_count ? "" : ",");
            }
            *len = cgeni_str_append(*len, buffer, capacity, "]");
            *index = sub_start +elem_fields;   // consumed once, regardless of arr_count
        }
        else
        {
            CGen_Info elem = *info;
            elem.type = info->arr_type;

            *len = cgeni_str_append(*len, buffer, capacity, "[");
            for (u32 e = 0; e < info->arr_count; ++e)
            {
                cgeni_gen_get_scalar(&elem, row +abs_offset +e *info->size, len, buffer, capacity);
                *len = cgeni_str_append(*len, buffer, capacity, "%s", e +1 == info->arr_count ? "" : ",");
            }
            *len = cgeni_str_append(*len, buffer, capacity, "]");
        }
        *cursor = abs_offset +info->size *info->arr_count;
        break;

    case CGEN_Struct:
    {
        u32 consumed     = 0;
        u32 local_cursor = abs_offset;

        *len = cgeni_str_append(*len, buffer, capacity, "{");
        while (consumed < info->struct_fields_count)
        {
            const u32 before = *index;
            cgeni_gen_get_value_r(arr, index, row, &local_cursor, depth +1, shift, len, buffer, capacity);
            consumed += *index -before;
            *len = cgeni_str_append(*len, buffer, capacity, "%s", consumed < info->struct_fields_count ? "," : "");
        }

        *len = cgeni_str_append(*len, buffer, capacity, "}");
        *cursor = abs_offset +info->size;
        break;
    }

    default:
        printf("[CGEN_ERROR] unknown CGenerator_type: %d\n", info->type);
    }
}

// one-line compact rendering of a single generated row, e.g. "{1,"hi",[1,2,3]}".
// truncates with a trailing "..." if the full rendering overflows CGEN_STR_CAPACITY.
#define CGEN_STR_CAPACITY 128
const char* cgen_simple_print(CGenerator* gen, void* value)
{
    static char ret_buffer[CGEN_STR_CAPACITY];

    u32 len    = 0;
    u32 index  = 0;
    u32 cursor = 0;

    cgeni_gen_get_value_r(gen->info, &index, (const u8*)value, &cursor, 0, 0, &len, ret_buffer, CGEN_STR_CAPACITY);

    // cgeni_str_append always null-terminates within capacity, even when len grows past it;
    // on overflow just stomp the trailing bytes with the ellipsis marker.
    if (len >= CGEN_STR_CAPACITY)
        memcpy(ret_buffer +CGEN_STR_CAPACITY -4, "...", 4);

    return ret_buffer;
}

// fills caller-owned buffer[0..size) with the compact rendering of value.
// returns the number of characters written (excluding the null terminator) if it fit,
// or -1 if the rendering didn't fit in size bytes.
int cgen_fill(CGenerator* gen, void* value, char* buffer, const u64 size)
{
    u32 len    = 0;
    u32 index  = 0;
    u32 cursor = 0;

    cgeni_gen_get_value_r(gen->info, &index, (const u8*)value, &cursor, 0, 0, &len, buffer, (u32)size);

    return (len < size) ? (int)len : -1;
}

/***************************************************************
 Size request / deep copy
 **************************************************************/
/* sums the string/buffer content bytes referenced anywhere in the scheme
 * and addes them to the row_size */
static u64 cgeni_info_misc_size_r(const CGen_Info* setup, u32* index)
{
    const CGen_Info* info = &setup[*index];
    ++(*index);

    if (info->type == CGEN_Struct)
    {
        u64 total    = 0;
        u32 consumed = 0;
        while (consumed < info->struct_fields_count)
        {
            const u32 before = *index;
            total += cgeni_info_misc_size_r(setup, index);
            consumed += *index -before;
        }
        return total;
    }

    if (info->type == CGEN_Array && info->arr_type == CGEN_Struct)
    {
        const u32 elem_fields = info->struct_fields_count;
        const u32 start       = *index;
        u32 struct_idx        = start;
        u64 elem_total        = 0;
        u32 consumed          = 0;
        while (consumed < elem_fields)
        {
            const u32 before = struct_idx;
            elem_total += cgeni_info_misc_size_r(setup, &struct_idx);
            consumed   += struct_idx -before;
        }
        *index = start +elem_fields;
        return elem_total * info->arr_count;
    }

    const CGenerator_type type = info->type == CGEN_Array ? info->arr_type : info->type;
    if (type != CGEN_String && type != CGEN_Buffer)
        return 0;

    const u32 amount = info->type == CGEN_Array ? info->arr_count : 1;
    const u64 unit   = (type == CGEN_String) ? info->str_max : info->buffer_max;
    return unit * amount;
}

/* get total size of row generated + any strings/buffers */
uint64_t cgen_size(CGenerator* generator)
{
    u32 index = 0;
    return generator->row_size + cgeni_info_misc_size_r(generator->info, &index);
}

static void cgeni_copy_misc_r(const CGen_Info* setup, u32* index, u8* dst_row, u8** tail, u32 shift)
{
    const CGen_Info* info = &setup[*index];
    ++(*index);

    if (info->type == CGEN_Struct)
    {
        u32 consumed = 0;
        while (consumed < info->struct_fields_count)
        {
            const u32 before = *index;
            cgeni_copy_misc_r(setup, index, dst_row, tail, shift);
            consumed += *index -before;
        }
        return;
    }

    if (info->type == CGEN_Array && info->arr_type == CGEN_Struct)
    {
        const u32 elem_fields = info->struct_fields_count;
        const u32 start       = *index;

        for (u32 arr_i = 0; arr_i < info->arr_count; ++arr_i)
        {
            u32 struct_idx = start;
            u32 consumed   = 0;
            while (consumed < elem_fields)
            {
                const u32 before = struct_idx;
                cgeni_copy_misc_r(setup, &struct_idx, dst_row, tail, shift + (arr_i *info->size));
                consumed += struct_idx -before;
            }
        }
        *index = start +elem_fields;
        return;
    }

    const CGenerator_type type = info->type == CGEN_Array ? info->arr_type : info->type;
    if (type != CGEN_String && type != CGEN_Buffer)
        return;

    const u32 amount       = info->type == CGEN_Array ? info->arr_count : 1;
    const u64 content_size = (type == CGEN_String) ? info->str_max : info->buffer_max;
    char**    slots        = (char**)(dst_row +info->offset +shift);

    for (u32 i = 0; i < amount; ++i)
    {
        memcpy(*tail, slots[i], content_size);
        slots[i] = (char*)*tail;
        *tail   += content_size;
    }
}

/* copies a element into the to buffer include any strings buffer
 * if to_buffer is not big enough > 0 will be sent back */
int cgen_copy(void* to, void* from, CGenerator* generator, const u64 to_buffer_size, const u64 count)
{
    const u64 needed = count * cgen_size(generator);
    if (needed > to_buffer_size)
        return needed > INT_MAX ? INT_MAX : (int)needed;

    u8* tail = (u8*)to + count * generator->row_size;

    for (u64 r = 0; r < count; ++r)
    {
        u8* src_row = (u8*)from + r * generator->row_size;
        u8* dst_row = (u8*)to   + r * generator->row_size;

        memcpy(dst_row, src_row, generator->row_size);

        u32 index = 0;
        cgeni_copy_misc_r(generator->info, &index, dst_row, &tail, 0);
    }

    return 0;
}

#endif
