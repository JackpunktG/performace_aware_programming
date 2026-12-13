#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdarg.h>
#include <math.h>
#include <x86intrin.h>

typedef uint8_t u8;
typedef uint32_t u32;
typedef uint64_t u64;

typedef int32_t b32;

typedef float f32;
typedef double f64;

#include "../repetition_tester.h"

#define ArrayCount(Array) (sizeof(Array)/sizeof((Array)[0]))

#define PretendToWrite(Variable) asm volatile ("" : "+v"(Variable))
#define PretendToRead(Variable) asm volatile ("" : : "v"(Variable))

static void FMADepChain(u32 ChainCount, u32 ChainLength)
{
    for(u32 ChainIndex = 0; ChainIndex < ChainCount; ChainIndex += 1)
    {
        f64 X2 = 0;
        f64 M = 0;
        f64 R0 = 0;

        PretendToWrite(X2);
        PretendToWrite(M);
        PretendToWrite(R0);

        for(u32 LengthIndex = 0; LengthIndex < ChainLength; LengthIndex += 8)
        {
            R0 = fma(R0, X2, M);
            R0 = fma(R0, X2, M);
            R0 = fma(R0, X2, M);
            R0 = fma(R0, X2, M);
            R0 = fma(R0, X2, M);
            R0 = fma(R0, X2, M);
            R0 = fma(R0, X2, M);
            R0 = fma(R0, X2, M);
        }

        PretendToRead(R0);
    }
}

#define NUMBER_OF_FMA_UNITS   2
#define FMA_COMPLETION_CYCLES 4
#define NUMBER_TO_INIT (NUMBER_OF_FMA_UNITS * FMA_COMPLETION_CYCLES)
static void FMADepChain_Interleaved(u32 ChainCount, u32 ChainLength)
{
    for(u32 ChainIndex = 0; ChainIndex < ChainCount; ChainIndex += 8)
    {
        f64 X2[NUMBER_TO_INIT] = {0};
        f64 M[NUMBER_TO_INIT] = {0};
        f64 R0[NUMBER_TO_INIT] = {0};

        for (u8 i = 0; i < NUMBER_TO_INIT; ++i)
        {
            PretendToWrite(X2[i]);
            PretendToWrite(M[i]);
            PretendToWrite(R0[i]);
        }

        for(u32 LengthIndex = 0; LengthIndex < ChainLength; LengthIndex += 1)
        {

            R0[0] = fma(R0[0], X2[0], M[0]);
            R0[1] = fma(R0[1], X2[1], M[1]);
            R0[2] = fma(R0[2], X2[2], M[2]);
            R0[3] = fma(R0[3], X2[3], M[3]);
            R0[4] = fma(R0[4], X2[4], M[4]);
            R0[5] = fma(R0[5], X2[5], M[5]);
            R0[6] = fma(R0[6], X2[6], M[6]);
            R0[7] = fma(R0[7], X2[7], M[7]);

        }

        for (u8 i = 0; i < NUMBER_TO_INIT; ++i)
            PretendToRead(R0[i]);
    }
}

int main(void)
{

    Repetition_tester tester = repetition_tester_init(NULL, 0, 5);

    char tmp[16];
    uint32_t cpu_1;
    uint32_t cpu_2;

    for(u32 ChainLength = 8; ChainLength <= 256; ChainLength += 8)
    {
        u32 RepCount = 1024*1024*8;
        u32 ChainCount = RepCount / ChainLength;

        // NOTE(casey): Remultiply here just to make sure we count
        // our statistics fairly for divides with remainders
        RepCount = ChainCount * ChainLength;

        snprintf(tmp, sizeof(tmp), "len: %u", ChainLength);

        test_begin(&tester, tmp);
        while (tester.state == TESTER_TESTING)
        {
            const uint64_t start = get_rdtscp(&cpu_1);
            FMADepChain_Interleaved(ChainCount, ChainLength);
            const uint64_t end = get_rdtscp(&cpu_2);
            while_testing(&tester, end - start, RepCount, cpu_2 == cpu_1);
        }
        print_results(&tester);
    }

    return 0;
}
